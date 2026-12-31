// PRISM: a black, empty room, a stack of clear glass, and the light that comes out of it.
//
// The light is one thing, the silk (silk.hpp): a veil of luminous color that flows out of the stack's low rows on both
// sides, under the HUD's columns and up beside them, folding slowly over itself: none from an empty well, more with the
// blocks on each side, in part in their colors. Each variant is its own play of colors
// (CRYSTAL the whole spectrum, ROSE QUARTZ from rose to gold, AURORA from green to violet, TUNGSTEN from red to amber,
// MOONLIGHT from blue to silver). The pieces are clear glass in seven pure colors, each one form: a bright crisp edge, a
// fine bevel, a light that wanders inside; they read in the dark whatever the silk does. The well is three hairlines.
//
// Staging: a break draws the folds out, the verse deepens them, a chorus lays a second veil over the first; every two beats
// a slight swell. The falling piece never moves the light. A cleared row comes apart into its cubes, that turn a quarter
// one after the other like panes of glass, catch the light and go, thin as a hair: from side to side for one row, each row
// the other way for two or three, from the middle out for four, whose slivers join into threads of light; the silk barely
// breathes. At a game over the stack turns away the same, row by row from the top. Slow motion cools and slows the light.
//
// The drop (dispersion.hpp): over the seconds before it (MusicState::toDrop) the silk turns white where it is; the hit parts it
// into seven sheets of pure color, struck wide open again every two beats, and the glass shows their light; at its end they
// close and the silk's own colors come back. The setup lets the silk flow in, the teardown draws it out.
//
// Layout contract: a flat view at the reference camera's scale on the board plane.
#include "worlds/prism/prism.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "layout.hpp"
#include "worlds/prism/shaders.hpp"
#include "worlds/registry.hpp"

using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;

namespace {

// Tenor Sans, SIL Open Font License, see OFL-TenorSans.txt.
const unsigned char FONT[] = {
#include "worlds/prism/TenorSans-Regular.ttf.inc"
};

// A variant is a tint of the light, its seven glasses (I O T S Z J L) pure colors near one another's from one to the next.
struct LookDef { const char* name; unsigned light, text, accent, tint[7], play[7]; }; // (play: its colors across the light)
const LookDef LOOKS[] = {
    {"CRYSTAL", 0xffffff, 0xe6e8ee, 0xe8ecf4, {0x18c8ff, 0xffc818, 0xa050ff, 0x28dc64, 0xff3048, 0x3060ff, 0xff7a18},
     {0xff1430, 0xff6a00, 0xffd000, 0x20f060, 0x00c8ff, 0x3048ff, 0xb020ff}},
    {"TUNGSTEN", 0xffcf98, 0xf0e2d0, 0xffbe6a, {0x20d0e0, 0xffc010, 0xb850ff, 0x68d838, 0xff3830, 0x4868ff, 0xff7810},
     {0xff1408, 0xff2c00, 0xff5000, 0xff7a00, 0xffa010, 0xffc040, 0xff3020}},
    {"MOONLIGHT", 0xb4ceff, 0xdbe4f4, 0xa9c6ff, {0x20c4ff, 0xffd440, 0x9450ff, 0x20dca0, 0xff3868, 0x2c5cff, 0xff8438},
     {0x1020ff, 0x1848ff, 0x1880ff, 0x40b0ff, 0x80c4ff, 0xb4d8ff, 0x4858ff}},
    {"ROSE QUARTZ", 0xffbcd2, 0xf2e4ec, 0xffb3cd, {0x30ccf4, 0xffc230, 0xd04cff, 0x58dc58, 0xff2c58, 0x6058ff, 0xff7630},
     {0xff1090, 0xff2494, 0xff448c, 0xff6078, 0xff8c50, 0xffc040, 0xff50c8}},
    {"AURORA", 0xaaffd8, 0xdcf0ea, 0x8fffd0, {0x18d0f8, 0xf8d420, 0x9c54ff, 0x18e070, 0xff3850, 0x3468ff, 0xff8020},
     {0x10ff70, 0x00f0a0, 0x00d8d8, 0x10a0ff, 0x4060ff, 0x8038ff, 0xc828ff}},
};
constexpr int ROWS = 8;       // the rows the silk takes its light from
constexpr float FULL = 16.f;  // so many blocks in a half of the well give all of it
constexpr float TINT = 0.80f; // how much of its color is theirs
constexpr int COUNT = (int)(sizeof(LOOKS) / sizeof(LOOKS[0]));

vec3 lin(unsigned v) { return ugl::toLinear(vec3(((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f)); }

constexpr float BOTTOM = -10.f; // the well's

} // namespace

bool PrismWorld::init(int width, int height) {
    using namespace prism_shaders;
    progAir_ = ugl::program(ugl::FULLSCREEN_VS, AIR_FS, "prism air");
    progCell_ = ugl::program(CELL_VS, CELL_FS, "prism glass");
    progOut_ = ugl::program(ugl::FULLSCREEN_VS, OUT_FS, "prism out");
    progPanel_ = ugl::program(prism_shaders::PANEL_VS, prism_shaders::PANEL_FS, "prism panel");
    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quad_); glGenBuffers(1, &inst_); glGenBuffers(1, &panelVbo_);
    glGenVertexArrays(1, &cellVao_); glGenVertexArrays(1, &panelVao_);
    glBindVertexArray(cellVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, inst_);
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Inst), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindVertexArray(0);
    for (auto& r : lockT_) for (float& t : r) t = -9.f;
    silk_.init();
    drop_.init();
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void PrismWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f);
    viewH_ = {hh * width_ / height_, hh};
    viewC_ = {cam.target.x, cam.target.y};
    px_ = 2.f * hh / height_;
    scene_.destroy();
    scene_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    silk_.resize(width_, height_);
    drop_.resize(width_, height_);
}

PrismWorld::~PrismWorld() {
    silk_.destroy();
    drop_.destroy();
    scene_.destroy();
    for (GLuint p : {progAir_, progCell_, progOut_, progPanel_}) glDeleteProgram(p);
    for (GLuint v : {cellVao_, panelVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quad_, inst_, panelVbo_}) glDeleteBuffers(1, &b);
}

// ==================================================================================================== song, HUD

void PrismWorld::setSong(const SongLook& t, float seconds) {
    if (t.variant >= 0) variant_ = t.variant % COUNT;
    else {
        // the key's hue picks the light; night songs (minor and dark) lean to moonlight or the aurora
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        static const int BY_HUE[6] = {0, 3, 1, 4, 2, 0};
        int v = BY_HUE[std::min(5, (int)(h * 6.f))];
        if (t.hasSong && t.minor && t.brightness < 0.42f && (t.seed % 3) != 0) v = (t.seed & 1) ? 2 : 4;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % COUNT;
        variant_ = v;
    }
    if (seconds <= 0.f) set_ = false;
}

void PrismWorld::setLevel(int level, float, float seconds, float) {
    level_ = std::clamp(level, 0, 2);
    if (level_ < 2) inDrop_ = false;
    if (!hasLevel_ || seconds < 0.1f) lv_ = (float)level_;
    hasLevel_ = true;
}

TransitionHints PrismWorld::hints() const {
    const LookDef& d = LOOKS[variant_];
    TransitionHints h;
    h.background = vec3(0.f);
    h.ink = lin(d.text) * 0.8f;
    h.accent = lin(d.light);
    h.light = false;
    h.styles = TS_INK | TS_LUMA | TS_REBUILD;
    return h;
}

// Tenor Sans, widely tracked, pale on the black.
void PrismWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* f = text::font(FONT);
    const float b = saturate(bridge_.amount), base = h.scale * 12.f, a = saturate(h.alpha);
    const vec3 ink = ugl::toSrgb(lerp(ink_, bridge_.ink, b)), acc = ugl::toSrgb(lerp(accent_, bridge_.ink, b));
    float size = 0.82f, track = 0.05f, k = a;
    vec3 c = h.accent ? acc : ink;
    switch (h.role) {
    case HUD_TITLE: size = 1.05f; track = 0.02f; break;
    case HUD_INFO: size = 0.78f; track = 0.1f; k = a * 0.65f; break;
    case HUD_SECTION: size = 0.95f; track = 0.4f; c = acc; k = saturate(0.2f + h.alpha * 1.9f); break;
    case HUD_WORLD: size = 0.9f; track = 0.33f; k = saturate(0.35f + h.alpha * 1.6f); break;
    case HUD_LABEL: size = 0.66f; track = 0.5f; k = a * 0.55f; break;
    case HUD_VALUE: size = 1.05f; track = 0.04f; break;
    case HUD_NOTICE: size = 1.f; track = 0.12f; c = acc; break;
    case HUD_TOAST: size = 1.25f; track = 0.24f; c = acc; break;
    default: break;
    }
    out.add(h.text, f, base * size, c, track, k);
}

// ==================================================================================================== the pieces

// each cell of the stack in its piece (what is left of it): its neighbours, its place in it
void PrismWorld::look(const Game& g) {
    bool done[Game::H][Game::W] = {};
    static const int DX[8] = {1, -1, 0, 0, 1, -1, 1, -1}, DY[8] = {0, 0, -1, 1, -1, -1, 1, 1};
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (done[y][x] || g.cell(x, y).type < 0) continue;
            std::vector<std::pair<int, int>> part{{x, y}};
            done[y][x] = true;
            int x0 = x, x1 = x, y0 = y, y1 = y;
            for (size_t i = 0; i < part.size(); i++)
                for (int k = 0; k < 4; k++) {
                    const int a = part[i].first + DX[k], b = part[i].second + DY[k];
                    if (a < 0 || b < 0 || a >= Game::W || b >= Game::H || done[b][a] || !g.samePiece(part[i].first, part[i].second, a, b)) continue;
                    done[b][a] = true;
                    part.push_back({a, b});
                    x0 = std::min(x0, a); x1 = std::max(x1, a); y0 = std::min(y0, b); y1 = std::max(y1, b);
                }
            for (auto& c : part) {
                Seen& s = seen_[c.second][c.first];
                s.mask = 0;
                for (int k = 0; k < 8; k++)
                    for (auto& o : part)
                        if (o.first == c.first + DX[k] && o.second == c.second + DY[k]) s.mask |= 1 << k;
                s.in = {c.first - (x0 + x1) * 0.5f, (y0 + y1) * 0.5f - c.second};
                s.half = {(x1 - x0 + 1) * 0.5f, (y1 - y0 + 1) * 0.5f};
            }
        }
}

void PrismWorld::put(vec2 at, float size, int type, float drop, float alpha, float kind, const Seen& s, float glint, float gone) {
    if (type < 0 || alpha < 0.003f) return;
    const vec3 c = tint_[type];
    cells_.push_back({{at.x, at.y, size, alpha}, {c.x, c.y, c.z, kind}, {s.in.x, s.in.y, s.half.x, s.half.y}, {(float)s.mask, glint, gone, drop > 0.f ? 1.f + type + 0.9f * drop : 0.f}});
}

void PrismWorld::pieces(const Game& g) {
    cells_.clear();
    look(g);
    // a whole piece: on the board (off: its glide), or a preview (off: its middle)
    auto whole = [&](const int (&q)[4][2], int type, vec2 off, float size, float alpha, float kind, bool board) {
        int x0 = 99, x1 = -99, y0 = 99, y1 = -99;
        for (auto& c : q) { x0 = std::min(x0, c[0]); x1 = std::max(x1, c[0]); y0 = std::min(y0, c[1]); y1 = std::max(y1, c[1]); }
        static const int DX[8] = {1, -1, 0, 0, 1, -1, 1, -1}, DY[8] = {0, 0, -1, 1, -1, -1, 1, 1};
        for (auto& c : q) {
            if (board && c[1] < 0) continue;
            Seen s;
            for (int k = 0; k < 8; k++) for (auto& o : q) if (o[0] == c[0] + DX[k] && o[1] == c[1] + DY[k]) s.mask |= 1 << k;
            s.in = {c[0] - (x0 + x1) * 0.5f, (y0 + y1) * 0.5f - c[1]};
            s.half = {(x1 - x0 + 1) * 0.5f, (y1 - y0 + 1) * 0.5f};
            vec2 at{off.x + s.in.x * size, off.y + s.in.y * size};
            if (board) { const vec3 w = layout::cellPos(c[0] + off.x, c[1] + off.y); at = {w.x, w.y}; }
            put(at, size, type, dropLoose(), alpha, kind, s, 0.f, 0.f);
        }
    };
    int q[4][2];
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        Piece gh = p;
        gh.y = g.ghostY();
        if (gh.y > p.y) { g.pieceCells(gh, q); whole(q, p.type, {0, 0}, 1.f, 1.f, 1.f, true); }
    }
    // (the cleared cubes under the rest: the rows come down over them)
    for (const Gone& o : gone_) {
        const float k = o.t / o.life;
        put(o.at, 1.f, o.type, o.drop, layout::shown(o.at.y), 0.f, o.s, k > 0.f ? o.four : 0.f, k);
    }
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            const float age = time_ - lockT_[y][x];
            const float drop = dropAt(x, y);
            put({p.x, p.y}, 1.f, c.type, drop, layout::shown(p.y), 0.f, seen_[y][x], age < 0.25f ? 0.16f * (1.f - age / 0.25f) * (1.f - 0.8f * drop) : 0.f, 0.f); // (in the drop its color holds as it lands)
        }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        g.pieceCells(p, q);
        whole(q, p.type, {g.pieceVisualX() - p.x, g.pieceVisualY() - p.y}, 1.f, 1.f, 0.f, true);
    }
    auto preview = [&](int type, const vec3& at, float size, float alpha) {
        if (type < 0) return;
        g.pieceCells(Piece{type, 0, 0, 0}, q);
        whole(q, type, {at.x, at.y}, size, alpha, 0.f, false);
    };
    preview(g.holdType(), layout::HOLD_CENTER, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) preview(g.next(i), layout::nextCenter(i), layout::previewScale(i), 1.f);
}

// Where the silk leaves the stack: its low rows, so that it passes under the HUD's columns.
void PrismWorld::stack(const Game& g, float dt) {
    int rows = 0;
    for (int y = Game::H - 1; y >= 0 && rows < 4; y--) {
        bool any = false;
        for (int x = 0; x < Game::W; x++) any = any || g.cell(x, y).type >= 0;
        if (!any) break;
        rows++;
    }
    const float h = (float)std::max(1, rows), k = first_ ? 1.f : 1.f - std::exp(-dt * 1.5f);
    foot_ += (BOTTOM + 0.35f + h * 0.28f - foot_) * k;
    tall_ += (0.35f + h * 0.2f - tall_) * k;
    // the light comes out of the blocks: none from an empty well, a thread from the first piece, all of it from a stack of
    // a few rows; on each side its own half's, in part in the color of its outermost blocks, from the foot up
    int top = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) if (g.cell(x, y).type >= 0) top = std::max(top, Game::H - y);
    const float kc = first_ ? 1.f : 1.f - std::exp(-dt * 0.9f);
    for (int s = 0; s < 2; s++) {
        float n = 0.f;
        vec3 row[ROWS];
        float has[ROWS] = {};
        for (int r = 0; r < std::min(top, ROWS); r++)
            for (int i = 0, seen = 0; i < Game::W / 2; i++) {
                const int x = s ? i : Game::W - 1 - i, type = g.cell(x, Game::H - 1 - r).type;
                if (type < 0) continue;
                n += 1.f;
                if (seen++ < 2) { const float w = seen == 1 ? 1.f : 0.15f; row[r] = row[r] + blockColor(tint_[type], type, dropAt(x, Game::H - 1 - r)) * w; has[r] += w; }
            }
        const float a = std::pow(saturate(n / FULL), 0.65f);
        gives_[s] += (a - gives_[s]) * (first_ ? 1.f : 1.f - std::exp(-dt * 1.8f));
        if (n <= 0.f) continue; // (fading, it keeps its color)
        const int high = std::max(1, std::min(top, ROWS));
        for (int i = 0; i < 7; i++) {
            const float at = i / 6.f * (high - 1);
            vec3 c;
            float w = 0.f;
            for (int r = 0; r < high; r++) { const float q = std::exp(-(r - at) * (r - at) * 2.5f) + 0.0005f; c = c + row[r] * q; w += has[r] * q; }
            vec3& to = glass_[s * 7 + i];
            const vec3 want = c * (1.f / std::max(w, 1e-4f));
            to = own_[s] <= 0.f ? want : lerp(to, want, kc);
        }
        own_[s] = 1.f;
    }
}

void PrismWorld::onEvent(const GameEvent& ev, const Game&) {
    auto gone = [&](const GameEvent::CellInfo& c, float delay, float life, float four) {
        if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) return;
        const vec3 w = layout::cellPos((float)c.x, (float)c.y);
        gone_.push_back({{w.x, w.y}, c.type, seen_[c.y][c.x], 0.f, delay, life, four, dropAt(c.x, c.y)});
    };
    switch (ev.type) {
    case GameEvent::Lock:
        for (auto& c : ev.cells) if (c.x >= 0 && c.y >= 0 && c.x < Game::W && c.y < Game::H) lockT_[c.y][c.x] = time_;
        break;
    case GameEvent::Clear: {
        bool cleared[Game::H] = {};
        int lo = Game::H, hi = 0;
        for (auto& c : ev.cells) if (c.y >= 0 && c.y < Game::H) { cleared[c.y] = true; lo = std::min(lo, c.y); hi = std::max(hi, c.y); }
        const int n = std::max(1, ev.count);
        for (auto& c : ev.cells) {
            const int row = hi - c.y; // (from the lowest)
            const float mid = std::fabs(c.x - 4.5f) - 0.5f;
            // one row: from one side to the other; more: each the other way; four: all from the middle out
            const float along = n >= 4 ? mid * 1.9f + row * 0.5f : row % 2 ? 9.f - c.x : (float)c.x;
            gone(c, 0.013f * along, n >= 4 ? 0.38f : 0.29f, n >= 4 ? 1.f : 0.f);
        }
        left_ = vec3(layout::cellPos(0.f, (float)hi).y - 0.5f, layout::cellPos(0.f, (float)lo).y + 0.5f, n >= 4 ? 1.5f : 0.10f * n);
        flare_ = std::max(flare_, 0.05f * n);
        float t[Game::H][Game::W];
        for (auto& r : t) for (float& v : r) v = -9.f;
        int d = Game::H - 1;
        for (int y = Game::H - 1; y >= 0; y--) {
            if (cleared[y]) continue;
            for (int x = 0; x < Game::W; x++) t[d][x] = lockT_[y][x];
            d--;
        }
        std::memcpy(lockT_, t, sizeof(t));
        break;
    }
    case GameEvent::TopOut:
        for (auto& c : ev.cells) gone(c, 0.05f + 0.06f * (c.y - Game::HIDDEN) + 0.013f * c.x, 0.34f, 0.f);
        break;
    default: break;
    }
}

// ==================================================================================================== the frame

void PrismWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    {
        const LookDef& d = LOOKS[variant_];
        const float k = set_ ? 1.f - std::exp(-dt * 1.2f) : 1.f;
        set_ = true;
        white_ = lerp(white_, lin(d.light), k);
        ink_ = lerp(ink_, lin(d.text), k);
        accent_ = lerp(accent_, lin(d.accent), k);
        for (int i = 0; i < 7; i++) tint_[i] = lerp(tint_[i], lin(d.tint[i]), k);
        for (int i = 0; i < 7; i++) play_[i] = lerp(play_[i], lin(d.play[i]), k);
    }
    const float bridge = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.5f, dt);
    dim_ = approach(dim_, f.paused ? 1.f : f.dim ? 0.5f : 0.f, 3.f, dt);
    const float spb = 60.f / std::clamp(music.hasSong ? music.bpm : 120.f, 60.f, 200.f);
    if (!f.paused) {
        time_ += dt;
        world_ += dt * lerpf(1.f, 0.35f, slow_);
        lv_ = approach(lv_, (float)level_, 1.1f, dt);
        flare_ = approach(flare_, 0.f, 1.1f, dt);
        left_.z = std::max(0.f, left_.z * std::exp(-dt * 6.5f) - dt * 0.12f);
        for (Gone& o : gone_) { o.drop = thrownAt(o.drop); if (o.delay > 0.f) o.delay -= dt * clearPace_; else o.t += dt * clearPace_; }
        gone_.erase(std::remove_if(gone_.begin(), gone_.end(), [](const Gone& o) { return o.t > o.life; }), gone_.end());
        drop_.update(music.hasSong ? music.inDrop : inDrop_, music.hasSong ? music.beat : (double)time_ * 2.0, spb, dt, music.hasSong ? music.toDrop : -1.f);
    }
    const float mid = smoothstepf(0.f, 1.f, lv_), peak = smoothstepf(1.f, 2.f, lv_);
    const float setup = saturate(f.setup), down = saturate(f.teardown);
    if (!f.bare || first_) stack(game, dt);
    first_ = false;
    const vec3 light = lerp(white_, vec3(0.62f, 0.76f, 1.f), 0.6f * slow_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    // (the columns' width past the well, their feet: the score on the left, a combo's notice on the right)
    const vec4 silkClear = layout::compact ? vec4(8.f, -6.9f, -6.0f, -0.30f) : vec4(layout::RIGHT_COLUMN[2] - 5.f, -6.4f, -5.9f, 0.05f);
    const float silkFree = layout::compact ? -3.f : 0.75f * silkClear.x;
    {
        prism_silk::State s;
        s.c = viewC_; s.h = viewH_; s.t = world_; s.mid = mid; s.peak = peak; s.flare = flare_;
        s.open = (1.f - smoothstepf(0.06f, 0.7f, drop_.pre)) * smoothstepf(0.1f, 0.95f, setup) * (1.f - smoothstepf(0.05f, 0.9f, down)); // (in the drop, its sheets instead)
        s.beat = music.hasSong ? music.beat : (double)time_ * 2.0;
        s.foot = foot_; s.tall = tall_;
        s.clear = silkClear;
        s.free = silkFree;
        s.way = layout::compact ? -2.2f : 1.f;
        if (layout::compact) s.open *= 0.7f; // (it falls behind the section's name there)
        vec3 colors[14];
        for (int i = 0; i < 14; i++) {
            // (one stop in two is the blocks', the others the variant's: both stay pure; what greys in between is made pure)
            vec3 c = lerp(play_[i % 7], glass_[i], (i % 7 % 2 ? TINT : 0.12f) * own_[i / 7]);
            const float hi = std::max(c.x, std::max(c.y, c.z)), lo = std::min(c.x, std::min(c.y, c.z)), off = 0.8f * lo;
            colors[i] = (c - vec3(off)) * (hi / std::max(hi - off, 1e-4f));
        }
        s.side[0] = gives_[0]; s.side[1] = gives_[1];
        silk_.draw(s, colors);
    }

    // ---- the drop's light
    prism_drop::View lv;
    lv.c = viewC_; lv.h = viewH_; lv.veil = vec4(-5.08f, BOTTOM, 5.08f, 10.f);
    lv.clear = silkClear; lv.free = silkFree; lv.way = layout::compact ? -1.35f : 0.42f; // (upright, it falls under the well as the silk does)
    lv.foot = foot_; lv.tall = tall_; lv.side[0] = gives_[0]; lv.side[1] = gives_[1]; lv.white = white_;
    drop_.make(lv, play_);

    // ---- the room, the silk in it, the well
    scene_.bind();
    glUseProgram(progAir_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, silk_.texture());
    set1i(progAir_, "uSilk", 0);
    set3f(progAir_, "uSilkK", lerp(vec3(1.7f, 0.7f, 0.22f), vec3(1.35f, 0.7f, 0.22f), slow_));
    set4f(progAir_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(progAir_, "uPx", px_);
    set1f(progAir_, "uTime", world_);
    set1f(progAir_, "uDust", gfx::effectsLow() ? 0.f : 1.f);
    set4f(progAir_, "uLeft", left_.x, left_.y, f.bare ? 0.f : left_.z, 0.f);
    set3f(progAir_, "uLeftC", lerp(white_, play_[4], 0.65f));
    set4f(progAir_, "uWell", 0.f, 5.06f, BOTTOM - 0.05f, 10.f);
    const vec3 hair = lerp(ink_, light, 0.5f);
    set4f(progAir_, "uHair", hair.x, hair.y, hair.z, f.bare ? 0.f : 0.10f);
    set4f(progAir_, "uBridge", bridge_.color.x, bridge_.color.y, bridge_.color.z, bridge);
    ugl::drawFullscreen();

    if (!f.bare) drop_.draw(scene_, lv, (1.f - bridge) * (1.f - 0.4f * dim_));

    if (!f.bare) {
        pieces(game);
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(progCell_);
        set4f(progCell_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
        set1f(progCell_, "uPx", px_);
        vec3 to[7];
        for (int i = 0; i < 7; i++) to[i] = blockColor(tint_[i], i, 1.f);
        glUniform3fv(ugl::U(progCell_, "uDrop"), 7, &to[0].x);
        set4f(progCell_, "uPlain", bridge_.ink.x, bridge_.ink.y, bridge_.ink.z, bridge);
        set2f(progCell_, "uInner", 0.55f + 0.25f * peak + 0.5f * flare_, world_);
        set3f(progCell_, "uThrough", vec3(drop_.shows() ? 0.55f * drop_.k : 0.f, 1.f / width_, 1.f / height_));
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, drop_.texture());
        set1i(progCell_, "uLight", 0);
        glBindVertexArray(cellVao_);
        glBindBuffer(GL_ARRAY_BUFFER, inst_);
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(Inst), cells_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
        glDisable(GL_BLEND);
    }

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progOut_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene_.tex);
    set1i(progOut_, "uScene", 0);
    const float mul = (1.f - 0.5f * dim_) * saturate(f.fade);
    set1f(progOut_, "uMul", mul);
    ugl::drawFullscreen();

    if (!f.bare && !f.panels.empty()) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(progPanel_);
        set2f(progPanel_, "uRes", (float)width_, (float)height_);
        glBindVertexArray(panelVao_);
        glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
        for (const HudRect& r : f.panels) {
            const float q[12] = {r.x, r.y, r.x + r.w, r.y, r.x + r.w, r.y + r.h, r.x, r.y, r.x + r.w, r.y + r.h, r.x, r.y + r.h};
            glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STREAM_DRAW);
            const vec3 c = r.custom ? r.color : r.accent ? ugl::toSrgb(accent_ * mul) : ugl::toSrgb(lerp(vec3(0.f), bridge_.color, bridge));
            const float a = saturate(r.accent ? r.alpha * 0.35f : r.alpha * 0.9f);
            set4f(progPanel_, "uColor", c.x * a, c.y * a, c.z * a, a);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        glDisable(GL_BLEND);
    }
}

// ==================================================================================================== registry

const WorldEntry& world_prism() {
    static const WorldEntry e{
        "PRISM", "a stack of clear glass in the dark, a silken veil of colored light flowing out of it", [] { return std::unique_ptr<World>(new PrismWorld()); },
        // Songs with air and contrast suit it best (the light in the dark, its colors parting on the drop).
        [](const SongLook& l) { return 0.65f + 0.25f * l.airWeight + 0.2f * (1.f - l.brightness) + 0.2f * l.dynamics; },
        [] {
            std::vector<std::string> v;
            for (const LookDef& x : LOOKS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
