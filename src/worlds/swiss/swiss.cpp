// SWISS POSTER: a vintage travel poster that is a real country, and a little red train living in it.
//
// One world (landscape.cpp), true geometry drawn in the flat manner of a mid-century poster: few flat tones a form, cut
// along crisp edges, flat cast shadows, each form in one haze. A lake that mirrors it, a village on its shore, a gorge
// and its stone viaduct, a hill with a chapel the line winds up to, a high shelf under snowy peaks. No lettering.
//
// The line is a loop: the viaduct over the gorge, the spiral, the shelf, a tunnel down to the lake, the shore, a tunnel
// up to the gorge. In the calm the view is a composed poster, almost still, held some half a minute, then another. Each
// cleared row leaves the well as a coach painted with its ten cells and flies to its place in the train; a quad's four
// send up a balloon in their colors too. Both stay: by the end the train winds all round the hill.
//
// The drop: the train is timed (MusicState::toDrop) to reach the tunnel under the gorge as it comes; the camera goes
// down to it, enters the tunnel with it, and bursts out over the valley on the first beat; it rides along for the
// whole section, round the spiral, and goes back to a composed view after it.
//
// The well stands on the poster's own paper, nearly opaque, with two side rules and a baseline. The pieces are its
// coaches' panels: flat color, one clean shape a piece, a pale lining inside its edge; the ghost is an outline.
//
// Layout contract: the board is drawn in a flat orthographic view at the reference camera's scale.
#include "worlds/swiss/swiss.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "worlds/registry.hpp"
#include "worlds/swiss/shaders.hpp"

namespace {

// Inter (Bold: the values; Regular: the information, the labels), SIL Open Font License, see OFL-Inter.txt: the
// HUD's own lettering when the host does not unify it (REFALL_HUD=world).
const unsigned char FONT_BOLD[] = {
#include "worlds/swiss/Inter-Bold.ttf.inc"
};
const unsigned char FONT_REG[] = {
#include "worlds/swiss/Inter-Regular.ttf.inc"
};

namespace shaders = swiss_shaders;
using swiss::hex;
using swiss::Poster;
using swiss::POSTER_COUNT;
using ugl::set2f;

// The gutter around a piece (board units, each side), the clear's slide (seconds).
constexpr float GAP = 0.055f;
constexpr float WIPE_S = 0.3f;
} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool SwissWorld::init(int width, int height) {
    progShape_ = ugl::program(shaders::SHAPE_VS, shaders::SHAPE_FS, "swiss shapes");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Shape), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glBindVertexArray(0);
    const bool ok = initCountry();
    trainOf(2);
    mix();
    resize(width, height);
    return progShape_ && ok && glGetError() == GL_NO_ERROR;
}

void SwissWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    unitPx_ = height_ / (2.f * hh);
    // the country at the scene's share of the resolution (sceneScale), upscaled under the paper and the game
    wH_ = sceneHeight(height_);
    wW_ = std::max(1, (int)std::lround((float)wH_ * width_ / height_));
    worldMs_.create(wW_, wH_, 4, GL_RGBA8);
    worldT_.create(wW_, wH_);
    if (upright_ != layout::compact || views_.empty()) {
        composeViews();
        layChase();
    }
    upright_ = layout::compact;
}

SwissWorld::~SwissWorld() {
    glDeleteProgram(progShape_);
    glDeleteVertexArrays(1, &shapeVao_);
    freeCountry();
    for (GLuint b : {quadVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void SwissWorld::setSong(const SongLook& t, float seconds) {
    (void)seconds;
    int v;
    if (t.variant >= 0) v = t.variant % POSTER_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        static const int BRIGHT[3] = {0, 1, 3}, DARK[2] = {2, 4};
        if (t.hasSong && t.minor && t.brightness < 0.45f) v = DARK[(int)(h * 2) % 2];
        else v = BRIGHT[(int)(h * 3) % 3];
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % POSTER_COUNT;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0x5A155ull);
    mix();
}

void SwissWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy;
    (void)impact;
    (void)seconds;
    level = std::clamp(level, 0, 2);
    if (!hasLevel_) lv_ = (float)level;
    hasLevel_ = true;
    level_ = level;
}

vec2 SwissWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints SwissWorld::hints() const {
    const Poster& V = poster();
    TransitionHints h;
    const vec3 bg = hex(V.skyMid);
    h.background = ugl::toLinear(bg);
    h.ink = ugl::toLinear(hex(V.ink));
    h.accent = ugl::toLinear(hex(V.accent));
    h.light = ugl::luma(bg) > 0.4f;
    h.styles = TS_TILES | TS_CURTAIN | TS_REBUILD;
    return h;
}

// =====================================================================================================
// Game events
// =====================================================================================================

// Keeps the pieces' ids in step with the board (a new board, or one changed behind our back, gets fresh ids).
void SwissWorld::syncIds(const Game& g) {
    int wrong = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (ids_[y][x] != 0)) wrong++;
    if (!wrong) return;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if (g.cell(x, y).type < 0) ids_[y][x] = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (g.cell(x, y).type < 0 || ids_[y][x]) continue;
            const int id = nextId_++;
            int stack[8][2], sp = 0, count = 0;
            stack[sp][0] = x; stack[sp][1] = y; sp++;
            ids_[y][x] = id;
            while (sp > 0 && count < 4) {
                sp--;
                const int cx = stack[sp][0], cy = stack[sp][1];
                count++;
                const int d[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& dd : d) {
                    const int nx = cx + dd[0], ny = cy + dd[1];
                    if (nx < 0 || ny < 0 || nx >= Game::W || ny >= Game::H || ids_[ny][nx]) continue;
                    if (!g.samePiece(nx, ny, x, y) || sp >= 8 || count + sp >= 4) continue;
                    ids_[ny][nx] = id;
                    stack[sp][0] = nx; stack[sp][1] = ny; sp++;
                }
            }
        }
}

void SwissWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock: {
        const int id = nextId_++;
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) ids_[c.y][c.x] = id;
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        // each cleared row closes into a flat bar and slides out, to the side of the train
        const float to = joinTrain(ev) ? 1.f : -1.f;
        for (int y = 0; y < Game::H; y++) {
            if (!rows[y]) continue;
            Wipe w;
            w.y = layout::cellPos(0.f, (float)y).y;
            for (int x = 0; x < Game::W; x++) { w.type[x] = -1; w.mask[x] = 0; }
            for (auto& c : ev.cells)
                if (c.y == y && c.x >= 0 && c.x < Game::W) w.type[c.x] = std::clamp(c.type, 0, 6);
            for (int x = 0; x < Game::W; x++) w.drop[x] = dropAt(x, y);
            w.t = 0.f;
            w.delay = 0.f;
            w.dir = to;
            wipes_.push_back(w);
        }
        // compact the ids like the game did
        {
            int nb[Game::H][Game::W] = {};
            int dst = Game::H - 1;
            for (int y = Game::H - 1; y >= 0; y--) {
                if (rows[y]) continue;
                std::memcpy(nb[dst], ids_[y], sizeof(ids_[y]));
                dst--;
            }
            std::memcpy(ids_, nb, sizeof(ids_));
        }
        break;
    }
    case GameEvent::TopOut:
        overT_ = 0.f;
        // the stack slides out row by row from the top
        for (int y = 0; y < Game::H; y++) {
            Wipe w;
            bool any = false;
            w.y = layout::cellPos(0.f, (float)y).y;
            for (int x = 0; x < Game::W; x++) { w.type[x] = -1; w.drop[x] = dropAt(x, y); }
            for (auto& c : ev.cells)
                if (c.y == y && c.x >= 0 && c.x < Game::W) {
                    w.type[c.x] = std::clamp(c.type, 0, 6);
                    any = true;
                }
            if (!any) continue;
            // the pieces keep their shapes until their row leaves
            for (int x = 0; x < Game::W; x++) {
                const int id = ids_[y][x];
                auto same = [&](int nx, int ny) {
                    return id && nx >= 0 && nx < Game::W && ny >= 0 && ny < Game::H && ids_[ny][nx] == id;
                };
                const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
                int m = 0;
                for (int i = 0; i < 8; i++)
                    if (same(x + dx[i], y + dy[i])) m |= 1 << i;
                w.mask[x] = m;
            }
            w.t = 0.f;
            w.delay = 0.5f + 0.06f * (y - Game::HIDDEN);
            w.dir = (y & 1) ? 1.f : -1.f;
            wipes_.push_back(w);
        }
        break;
    default: break;
    }
}

// =====================================================================================================
// Shapes
// =====================================================================================================

vec2 SwissWorld::px(float x, float y) const {
    return {(x - viewC_.x) * unitPx_ + width_ * 0.5f, height_ * 0.5f - (y - viewC_.y) * unitPx_};
}

void SwissWorld::rectPx(float x0, float y0, float x1, float y1, const vec3& c, float a) {
    const float clip[4] = {-1e5f, -1e5f, 1e5f, 1e5f};
    rectPxClip(x0, y0, x1, y1, c, a, clip);
}

void SwissWorld::rectPxClip(float x0, float y0, float x1, float y1, const vec3& c, float a, const float clip[4]) {
    if (a <= 0.002f || x1 <= x0 || y1 <= y0) return;
    Shape s{{x0, y0, x1, y1}, {c.x, c.y, c.z, a}, {0, 0, 0, 0}, {clip[0], clip[1], clip[2], clip[3]}};
    shapes_.push_back(s);
}

void SwissWorld::rectB(float x0, float y0, float x1, float y1, const vec3& c, float a) {
    const vec2 p0 = px(std::min(x0, x1), std::max(y0, y1)), p1 = px(std::max(x0, x1), std::min(y0, y1));
    rectPx(p0.x, p0.y, p1.x, p1.y, c, a);
}

void SwissWorld::plateB(float x0, float y0, float x1, float y1, float radius, const vec3& c, float a) {
    if (a <= 0.002f) return;
    const vec2 p0 = px(std::min(x0, x1), std::max(y0, y1)), p1 = px(std::max(x0, x1), std::min(y0, y1));
    Shape s{{p0.x, p0.y, p1.x, p1.y}, {c.x, c.y, c.z, a}, {1, radius * unitPx_, 0, 0}, {-1e5f, -1e5f, 1e5f, 1e5f}};
    shapes_.push_back(s);
}

void SwissWorld::discB(float cx, float cy, float r, const vec3& c, float a) {
    if (r <= 0.01f || a <= 0.002f) return;
    const vec2 p = px(cx, cy);
    const float rp = r * unitPx_;
    Shape s{{p.x - rp, p.y - rp, p.x + rp, p.y + rp}, {c.x, c.y, c.z, a}, {2, rp, 0, 0}, {-1e5f, -1e5f, 1e5f, 1e5f}};
    shapes_.push_back(s);
}

void SwissWorld::flushShapes() {
    if (shapes_.empty()) return;
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, shapes_.size() * sizeof(Shape), shapes_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)shapes_.size());
    shapes_.clear();
}

// =====================================================================================================
// The board
// =====================================================================================================

vec3 SwissWorld::pieceColor(int type, float drop) const {
    const vec3 own = hex(poster().pieces[std::clamp(type, 0, 6)]);
    return drop <= 0.f ? own : lerp(own, ugl::toSrgb(blockColor(own, type, 1.f)), drop);
}

// One cell of a piece: a flat square, inset by the gutter on the sides it does not share with its piece, its corner
// cut where two shared sides meet around a missing diagonal (so the piece's outline stays clean). Edges snapped to
// pixels so the cells of a piece meet without a seam. mask bits: 1 left, 2 right, 4 below, 8 above, 16 below-left,
// 32 below-right, 64 above-left, 128 above-right.
void SwissWorld::drawCell(float x, float y, float half, int m, const vec3& c, float a, bool snap) {
    const float g = GAP * half * 2.f;
    const float x0 = x - half + ((m & 1) ? 0.f : g), x1 = x + half - ((m & 2) ? 0.f : g);
    const float yb = y - half + ((m & 4) ? 0.f : g), yt = y + half - ((m & 8) ? 0.f : g);
    vec2 p0 = px(x0, yt), p1 = px(x1, yb);
    vec2 gi = px(x0 + g, yt - g), go = px(x1 - g, yb + g);
    if (snap) {
        p0 = vec2{std::round(p0.x), std::round(p0.y)};
        p1 = vec2{std::round(p1.x), std::round(p1.y)};
        gi = vec2{std::round(gi.x), std::round(gi.y)};
        go = vec2{std::round(go.x), std::round(go.y)};
    }
    const bool cutBL = (m & 1) && (m & 4) && !(m & 16), cutBR = (m & 2) && (m & 4) && !(m & 32);
    const bool cutTL = (m & 1) && (m & 8) && !(m & 64), cutTR = (m & 2) && (m & 8) && !(m & 128);
    if (!cutBL && !cutBR && !cutTL && !cutTR) { rectPx(p0.x, p0.y, p1.x, p1.y, c, a); return; }
    // three slabs: top (y p0..gi), middle, bottom (go..p1)
    rectPx(cutTL ? gi.x : p0.x, p0.y, cutTR ? go.x : p1.x, gi.y, c, a);
    rectPx(p0.x, gi.y, p1.x, go.y, c, a);
    rectPx(cutBL ? gi.x : p0.x, go.y, cutBR ? go.x : p1.x, p1.y, c, a);
}

// The rule that runs inside a piece's edge, `in` board units from its cells' sides, `th` pixels wide: one closed line. A
// side runs to the inset corner where the piece turns outward, straight on into its neighbor's side where it goes on, and
// across its neighbor's rule where it turns inward.
void SwissWorld::drawRule(float x, float y, float half, int m, float in, float th, const vec3& c, float a) {
    auto X = [&](float bx) { return std::round(px(bx, 0.f).x); };
    auto Y = [&](float by) { return std::round(px(0.f, by).y); };
    const float xl = x - half, xr = x + half, yb = y - half, yt = y + half;
    const float L = X(xl + in), R = X(xr - in), T = Y(yt - in), B = Y(yb + in);
    const bool l = m & 1, r = m & 2, d = m & 4, u = m & 8;
    auto topEnd = [&](bool diag) { return !u ? T : diag ? Y(yt + in) - th : Y(yt); };
    auto botEnd = [&](bool diag) { return !d ? B : diag ? Y(yb - in) + th : Y(yb); };
    auto leftEnd = [&](bool diag) { return !l ? L : diag ? X(xl - in) - th : X(xl); };
    auto rightEnd = [&](bool diag) { return !r ? R : diag ? X(xr + in) + th : X(xr); };
    if (!l) rectPx(L, topEnd(m & 64), L + th, botEnd(m & 16), c, a);
    if (!r) rectPx(R - th, topEnd(m & 128), R, botEnd(m & 32), c, a);
    if (!u) rectPx(leftEnd(m & 64), T, rightEnd(m & 128), T + th, c, a);
    if (!d) rectPx(leftEnd(m & 16), B - th, rightEnd(m & 32), B, c, a);
}

// A cell of a piece, as a coach's panel: its color, the pale lining inside its edge. At the drop's hit another print comes over
// it, a band rising in each of its cells.
void SwissWorld::drawPiece(float x, float y, float half, int m, int type, float drop, float a) {
    const vec3 c = lerp(pieceColor(type, drop), ugl::toSrgb(bridge_.ink), toInk_);
    if (drop > 0.f && drop < 1.f) {
        drawCell(x, y, half, m, lerp(pieceColor(type), ugl::toSrgb(bridge_.ink), toInk_), a);
        const size_t from = shapes_.size();
        drawCell(x, y, half, m, lerp(pieceColor(type, 1.f), ugl::toSrgb(bridge_.ink), toInk_), a);
        const float top = std::round(px(0.f, y - half + 2.f * half * drop).y);
        for (size_t i = from; i < shapes_.size(); i++) shapes_[i].clip[1] = top;
    } else drawCell(x, y, half, m, c, a);
    const float th = std::max(1.f, std::round(height_ / 1080.f * 2.f * (half < 0.45f ? 0.6f : 1.f)));
    // (laid once every cell is: a corner's rule runs over the next cell)
    shapes_.swap(rules_);
    drawRule(x, y, half, m, (GAP + 0.1f) * 2.f * half, th, lerp(c, hex(poster().paper), 0.62f), a * (1.f - toInk_));
    shapes_.swap(rules_);
}

void SwissWorld::drawBoard(const Game& g) {
    const Poster& V = poster();
    const float br = saturate(bridge_.amount);
    const vec3 bInk = ugl::toSrgb(bridge_.ink);
    const vec3 ink = hex(V.ink), paper = hex(V.paper);
    auto tone = [&](const vec3& c) { return lerp(c, bInk, smoothstepf(0.f, 1.f, br)); };
    auto mask8 = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };
    toInk_ = smoothstepf(0.f, 1.f, br);
    const float plate = 0.98f * (1.f - smoothstepf(0.f, 1.f, br));

    // the paper: the well's panel, the previews' plates, a disc under the gauge
    rectB(-5.45f, -10.45f, 5.45f, 10.f, paper, plate);
    const float side = layout::compact ? 1.6f : 1.9f; // (upright, the columns are nearer the well: clear of its panel; their tops at its own)
    plateB(layout::HOLD_CENTER.x - side, layout::HOLD_CENTER.y - 1.45f, layout::HOLD_CENTER.x + side,
           10.f, 0.3f, paper, plate);
    plateB(layout::nextCenter(0).x - side, layout::nextCenter(2).y - 1.25f, layout::nextCenter(0).x + side,
           10.f, 0.3f, paper, plate);
    plateB(layout::SCORE_ANCHOR.x - side, layout::SCORE_FOOT - 0.4f, layout::SCORE_ANCHOR.x + side, layout::SCORE_ANCHOR.y + 0.75f, 0.3f, paper, plate);
    discB(layout::GAUGE_CENTER.x, layout::GAUGE_CENTER.y, layout::GAUGE_R + 0.45f, paper, plate);
    plateB(layout::GAUGE_CENTER.x - 1.15f, layout::GAUGE_CENTER.y - layout::GAUGE_R - 1.f, layout::GAUGE_CENTER.x + 1.15f, layout::GAUGE_CENTER.y - layout::GAUGE_R - 0.2f, 0.4f, paper, plate);

    // the well's frame: two rules at its sides, the baseline under it
    {
        const float th = std::max(1.f, height_ / 1080.f * 1.5f);
        const vec3 c = tone(ink);
        const vec2 a = px(-5.f, 10.f), b = px(5.f, -10.f);
        const float al = 0.55f * (1.f - 0.6f * br);
        rectPx(std::round(a.x) - 2.f * th, a.y, std::round(a.x) - th, b.y + th, c, al);
        rectPx(std::round(b.x) + th, a.y, std::round(b.x) + 2.f * th, b.y + th, c, al);
        rectPx(std::round(a.x) - 2.f * th, std::round(b.y) + th, std::round(b.x) + 2.f * th, std::round(b.y) + 2.f * th, c, al);
    }

    // the ghost: the piece's outline in its own color, on a light wash of it
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            auto in = [&](int x, int y) {
                for (auto& c : gc)
                    if (c[0] == x && c[1] == y) return true;
                return false;
            };
            const float th = std::max(1.f, std::round(height_ / 1080.f * 2.5f));
            const vec3 c = tone(lerp(pieceColor(p.type, dropLoose()), ink, 0.25f));
            for (auto& cc : gc) {
                if (cc[1] < 0) continue;
                const vec3 w = layout::cellPos((float)cc[0], (float)cc[1]);
                const int m = mask8(cc[0], cc[1], in);
                drawCell(w.x, w.y, 0.5f, m, c, 0.13f);
                drawRule(w.x, w.y, 0.5f, m, GAP, th, c, 1.f);
            }
        }
    }

    // locked pieces
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            auto same = [&](int nx, int ny) {
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) return false;
                if (std::fabs(g.rowOffset(ny) - off) > 0.02f) return false;
                if (ids_[y][x] && ids_[ny][nx]) return ids_[ny][nx] == ids_[y][x];
                return false;
            };
            const vec3 p = layout::cellPos((float)x, y - off);
            drawPiece(p.x, p.y, 0.5f, mask8(x, y, same), c.type, dropAt(x, y), layout::shown(p.y));
        }

    // cleared rows: a flat bar sliding out sideways, clipped at the well's edges
    {
        const vec2 a = px(-5.f, 10.f), b = px(5.f, -10.f);
        const float clip[4] = {std::round(a.x), -1e5f, std::round(b.x), 1e5f};
        for (const Wipe& w : wipes_) {
            if (w.t < w.delay) {
                for (int x = 0; x < Game::W; x++) {
                    if (w.type[x] < 0) continue;
                    const vec3 p = layout::cellPos((float)x, 0.f);
                    drawPiece(p.x, w.y, 0.5f, w.mask[x], w.type[x], w.drop[x], layout::shown(w.y));
                }
                continue;
            }
            const float k = saturate((w.t - w.delay) / WIPE_S);
            const float dx = w.dir * (k * k) * 10.5f;
            for (int x = 0; x < Game::W; x++) {
                if (w.type[x] < 0) continue;
                const vec3 p = layout::cellPos((float)x, 0.f);
                vec2 p0 = px(p.x - 0.5f + dx, w.y + 0.5f - GAP), p1 = px(p.x + 0.5f + dx, w.y - 0.5f + GAP);
                rectPxClip(std::round(p0.x), std::round(p0.y), std::round(p1.x), std::round(p1.y),
                           tone(pieceColor(w.type[x], w.drop[x])), 1.f, clip);
            }
        }
    }

    // the falling piece: exactly a locked piece
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        auto in = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (auto& c : cells) { // (whole above the well too: it spawns there)
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            drawPiece(w.x, w.y, 0.5f, mask8(c[0], c[1], in), p.type, dropLoose(), 1.f);
        }
    }

    // previews: small flat pieces on their plates
    auto preview = [&](int type, vec2 center, float sc, float alpha) {
        if (type < 0) return;
        Piece p{type, 0, 0, 0};
        int cells[4][2];
        g.pieceCells(p, cells);
        float minx = 9, maxx = -9, miny = 9, maxy = -9;
        for (auto& c : cells) {
            minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
            miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
        }
        auto in = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        for (auto& c : cells) {
            const float x = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, y = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            drawPiece(x, y, 0.5f * sc, mask8(c[0], c[1], in), type, dropLoose(), alpha);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
    shapes_.insert(shapes_.end(), rules_.begin(), rules_.end());
    rules_.clear();
    flushShapes();
}

// =====================================================================================================
// The HUD (lettered by the host)
// =====================================================================================================

// The unified HUD's inks: the poster's paper over the dark parts of the scene, its ink over the light ones, the
// roofs' red (or the scene's accent).
HudInk SwissWorld::hudInk(const HudText& h) {
    (void)h;
    const Poster& V = poster();
    HudInk k;
    k.pale = hex(V.paper);
    k.deep = hex(V.ink);
    k.accent = hex(V.accent);
    return k;
}

// The HUD's own lettering (REFALL_HUD=world): Inter, labels small and spaced in capitals, values bold and set tight,
// in the poster's ink and accent.
void SwissWorld::hudLine(const HudText& h, text::Line& out) {
    const Poster& V = poster();
    text::Font* bold = text::font(FONT_BOLD);
    text::Font* reg = text::font(FONT_REG);
    constexpr float CAP = 0.601f; // Inter's cap height (em)
    const float s = height_ / 1080.f, base = h.scale * 12.f;
    const vec3 ink = hex(V.ink), accent = hex(V.accent);
    const float vis = 1.f - smoothstepf(0.3f, 0.8f, bridge_.amount);
    const float alpha = saturate(h.alpha) * vis;
    auto put = [&](text::Font* f, const std::string& t, float cap, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, cap / CAP, c, track * CAP, saturate(a));
        out.dy = dy;
        out.look.halo = hex(V.paper);
        out.look.haloA = 0.6f;
        out.look.haloW = 0.18f;
    };
    switch (h.role) {
    case HUD_WORLD: put(reg, text::upper(h.text), base * 0.5f, 0.08f, ink, saturate(0.35f + h.alpha * 1.4f) * vis, base * 0.1f); break;
    case HUD_SECTION: put(bold, text::upper(h.text), base * 0.55f, 0.06f, accent, saturate(0.4f + h.alpha * 1.5f) * vis, base * 0.05f); break;
    case HUD_TITLE: put(bold, h.text, base * 0.62f, -0.01f, ink, saturate(h.alpha * 1.6f) * vis, base * 0.02f); break;
    case HUD_INFO: put(reg, h.text, base * 0.48f, 0.06f, ink, saturate(alpha * 1.3f) * 0.8f, base * 0.1f); break;
    case HUD_LABEL: put(reg, text::upper(h.text), base * 0.42f, 0.14f, ink, saturate(alpha * 1.3f) * 0.75f, base * 0.12f); break;
    case HUD_VALUE: put(bold, h.text, base * 0.62f, -0.01f, ink, alpha, base * 0.02f); break;
    case HUD_NOTICE: put(bold, h.text, base * 0.55f, 0.02f, accent, alpha); break;
    case HUD_KEY: put(bold, h.text, base * 0.55f, 0.f, ink, alpha); break;
    case HUD_TOAST: put(bold, text::lower(h.text), base * 0.72f, -0.02f, ink, alpha, -base * 0.05f); break;
    case HUD_TOAST_SUB: put(reg, h.text, base * 0.5f, 0.04f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(bold, h.text, base * 0.62f, -0.01f, ink, alpha);
        else put(reg, h.text, base * 0.5f, 0.03f, h.accent ? accent : ink, alpha);
        break;
    default: put(reg, h.text, base * 0.5f, 0.02f, h.accent ? accent : ink, alpha); break;
    }
}

// =====================================================================================================
// Frame
// =====================================================================================================

void SwissWorld::render(const Frame& f, GLuint fbo) {
    if (sceneRescaled()) resize(width_, height_); // (the scene's buffers at its share of the resolution)
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    const Poster& V = poster();
    bare_ = f.bare;
    if (!bare_) {
        syncIds(game); // the world alone: the pieces' ids kept for the whole frame
        const int lines = linesHere(game);
        if (lines < lastLines_) { trainOf(2); balloons_.clear(); } // (a new game: the train as it started)
        lastLines_ = lines;
    }
    // the setup raises the country, far to near: the peaks, the lie of the land, the line and the houses, the firs; the teardown lays it down again
    static const float DOWN[5] = {110.f, 0.9f, 46.f, 42.f, 0.f}, FROM[5] = {0.f, 0.14f, 0.36f, 0.5f, 0.f};
    for (int i = 0; i < 5; i++) {
        const float in = 1.f - smoothstepf(FROM[i], FROM[i] + 0.46f, f.setup), out = smoothstepf(0.5f - FROM[i], 1.f - FROM[i], f.teardown);
        sink_[i] = DOWN[i] * std::max(in * in, out * out);
    }
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.5f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !bare_) {
        if (!game.over()) {
            overT_ = -1.f;
            wipes_.erase(std::remove_if(wipes_.begin(), wipes_.end(), [](const Wipe& w) { return w.delay > 0.f; }), wipes_.end());
        } else overT_ += dt;
    }
    time_ += dt;
    lv_ = approach(lv_, (float)level_, 0.6f, dt);
    // the scene's own clock: still when paused, slowed in slow motion
    const float wdt = f.paused ? 0.f : dt, sdt = wdt * (1.f - 0.8f * smoothstepf(0.f, 1.f, slow_));
    sceneT_ += sdt;
    beat_ = music.hasSong ? music.beat : time_ * 2.0;
    inDrop_ = music.hasSong && music.inDrop && overT_ < 0.f;
    if (wdt > 0.f || worldVP_.m[15] == 0.f) {
        moveTrain(music, overT_ < 0.f, wdt, sdt);
        moveCamera(music, wdt, sdt);
    }
    for (Wipe& w : wipes_) {
        w.t += dt * clearPace_;
        for (float& k : w.drop) k = thrownAt(k);
    }
    wipes_.erase(std::remove_if(wipes_.begin(), wipes_.end(), [](const Wipe& w) { return w.t > w.delay + WIPE_S; }), wipes_.end());

    drawCountry(fbo);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    // ---- The bridge: the world gives way to the bridge's color (the stack turns to its ink in drawBoard).
    if (bridge_.amount > 0.001f) {
        rectPx(0, 0, (float)width_, (float)height_, ugl::toSrgb(bridge_.color), smoothstepf(0.f, 1.f, saturate(bridge_.amount)));
        flushShapes();
    }

    // ---- The game.
    if (!bare_) drawBoard(game);

    // ---- Dim (pause, game over screen) and the startup fade.
    {
        const float d = 0.45f * dimT_;
        if (d > 0.002f) rectPx(0, 0, (float)width_, (float)height_, hex(V.paper), d);
        if (f.fade < 0.999f) rectPx(0, 0, (float)width_, (float)height_, vec3(0.f), 1.f - saturate(f.fade));
        flushShapes();
    }
    if (!f.panels.empty() && !bare_) {
        for (const HudRect& r : f.panels) {
            const vec3 c = r.custom ? r.color : r.accent ? hex(V.accent) : hex(V.paper);
            rectPx(r.x, r.y, r.x + r.w, r.y + r.h, c, std::min(1.f, r.alpha));
        }
        flushShapes();
    }
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_swiss() {
    static const WorldEntry e{
        "SWISS POSTER", "a vintage travel poster that is a real country in depth: a red train in it, each cleared row a coach that joins it; the drop bursts out of a tunnel over the valley and rides along",
        [] { return std::unique_ptr<World>(new SwissWorld()); },
        // Bright and calm: it suits most songs, airy, melodic ones best.
        [](const SongLook& l) { return 0.8f + 0.2f * l.brightness + 0.1f * (1.f - l.dynamics); },
        [] {
            std::vector<std::string> v;
            for (int i = 0; i < POSTER_COUNT; i++) v.push_back(swiss::POSTERS[i].name);
            return v;
        }()};
    return e;
}
