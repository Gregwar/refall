// CELESTIAL OCEAN: a night ocean under space. A dark swell goes back to a horizon under deep, starry skies, and one world
// hangs over it, a moon or a planet seen by its lit edge: its glitter on the water is nearly all the light there is.
//
// The sea is a sheet of points laid out in perspective, moved by trains of waves of different lengths, ways and speeds
// (each point goes round, so the crests are narrow and the troughs long); finer ripples ride on it in the fragment
// shader, longer ones farther off, and what is too fine to be drawn becomes roughness. The water mirrors the sky
// (Fresnel) and carries the light of the lit world; the side away from it has only the stars'.
//
// The scenery follows the music alone, never the cleared rows: nearly flat in a calm, a real swell in a chorus. Its two
// drops (drops.cpp), one drawn at random for each, are one move of this same scene, made ready ahead of the hit: MIRROR,
// the sea gone still and full of stars; MOONRISE, the world come behind the well, as wide as the view.
// Slow motion slows the water and lays it nearly flat under brighter stars; before a song the sea rises and the world
// lights up, after it they go.
//
// Four places: MIDNIGHT (a thin moon on a blue night), RED GIANT (the edge of a huge planet over a wine-dark sea), ICE MOON
// (a great pale moon low on the left, teal water), FIRST LIGHT (violet to pink, a small crescent).
#include "worlds/skyocean/skyocean.hpp"

#include <algorithm>
#include <cmath>

#include "layout.hpp"
#include "worlds/registry.hpp"
#include "worlds/skyocean/shaders.hpp"

namespace {

// Josefin Sans Light (the capitals) and Cormorant Garamond Italic (the song, the notices).
const unsigned char FONT_SANS[] = {
#include "worlds/skyocean/JosefinSans-Light.ttf.inc"
};
const unsigned char FONT_ITAL[] = {
#include "worlds/skyocean/CormorantGaramond-Italic.ttf.inc"
};

namespace shaders = skyocean_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

vec3 lin(unsigned v) { return ugl::toLinear({((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}); }

constexpr float CLEAR_T = 0.4f; // a cleared row's cells are gone in this long (real time)

// A place (colors in sRGB).
struct Place {
    const char* name;
    unsigned veil, ink, accent; // behind the well, the HUD's two inks
    unsigned piece[7];          // I O T S Z J L
    unsigned colors[7];         // space near the sea and far from it, its nebula; the water's shade, body and light; the world's light
    float x, y, r;              // the world: its center (a share of the view's half width, board units), its radius
    vec3 sun;                   // from it to its sun, mostly behind it
    float air;                  // 0 none .. 1 a thick one
};
const Place PLACES[] = {
    {"MIDNIGHT", 0x03050f, 0xffffff, 0xcfe0ff,
     {0x35c4ee, 0xffcc3c, 0xb274f4, 0x4ecb70, 0xf5505e, 0x4c7cf8, 0xff8c34},
     {0x0c1c66, 0x02030e, 0x3a34c0, 0x030a40, 0x1838f0, 0x9cc4ff, 0xf0f6ff},
     0.79f, 5.4f, 3.4f, {0.62f, -0.50f, -0.95f}, 0.10f},
    {"RED GIANT", 0x0d0305, 0xffffff, 0xffdcb0,
     {0x3cc8ee, 0xffce40, 0xb880f6, 0x56cc6c, 0xf6525a, 0x5280f6, 0xff9038},
     {0x52101c, 0x080206, 0xa82440, 0x2c0410, 0xa8183c, 0xffc070, 0xfff0d4},
     1.32f, 4.6f, 13.6f, {-0.86f, 0.34f, -1.65f}, 1.0f},
    {"ICE MOON", 0x010c12, 0xffffff, 0xd8fff8,
     {0x44d0f2, 0xffd244, 0xba80f6, 0x74da54, 0xf4565e, 0x5082f4, 0xff923a},
     {0x064a58, 0x010a14, 0x0c8c94, 0x03344c, 0x0c86a0, 0xe4fff8, 0xffffff},
     -0.92f, 2.4f, 5.6f, {0.80f, 0.46f, -1.15f}, 0.35f},
    {"FIRST LIGHT", 0x0b0418, 0xffffff, 0xffdcec,
     {0x3cc8ee, 0xffcc42, 0xba86fa, 0x54cc78, 0xf65466, 0x5a80fa, 0xff903c},
     {0xd84c80, 0x100630, 0x8034d0, 0x34084c, 0xc42c94, 0xffb0d0, 0xffeef4},
     0.76f, 6.4f, 1.6f, {-0.50f, -0.72f, -0.60f}, 0.05f},
};
constexpr int PLACE_COUNT = 4;

GLuint compile(const char* vs, const std::string& fs, const char* name) {
    std::string f(fs);
    f.insert(f.find('\n') + 1, std::string(shaders::HASH_GLSL) + ugl::LATTICE_GLSL + shaders::NOISE_GLSL);
    const GLuint p = ugl::program(vs, f.c_str(), name);
    ugl::Lattice::use(p);
    return p;
}

// a cell's neighbors that are of its own shape, as bits (the cell shader's mask)
template <typename F> int maskOf(int x, int y, F same) {
    const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
    int m = 0;
    for (int i = 0; i < 8; i++)
        if (same(x + dx[i], y + dy[i])) m |= 1 << i;
    return m;
}

} // namespace

bool SkyOceanWorld::init(int width, int height) {
    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    lattice_.make(shaders::HASH_GLSL, "hash");
    progSky_ = compile(ugl::FULLSCREEN_VS, std::string(shaders::SCENE_HEAD) + shaders::SPACE_GLSL + shaders::SKY_FS, "ocean sky");
    progSea_ = compile(shaders::SEA_VS, std::string(shaders::SCENE_HEAD) + shaders::SPACE_GLSL + shaders::SEA_FS, "ocean water");
    progVeil_ = compile(ugl::FULLSCREEN_VS, shaders::VEIL_FS, "ocean veil");
    progCell_ = compile(shaders::CELL_VS, shaders::CELL_FS, "ocean blocks");
    progShape_ = compile(shaders::SHAPE_VS, shaders::SHAPE_FS, "ocean shape");
    progPost_ = compile(ugl::FULLSCREEN_VS, shaders::POST_FS, "ocean post");
    makeSea();
    glGenVertexArrays(1, &cellVao_);
    glGenBuffers(1, &cellVbo_);
    glBindVertexArray(cellVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(CellInst), (void*)(size_t)(16 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 24, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 24, (void*)8);
    glBindVertexArray(0);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

// The sea's sheet: across (-1 .. 1) and away (0 .. 1), laid out by the vertex shader.
void SkyOceanWorld::makeSea() {
    const bool low = gfx::effectsLow();
    const int U = low ? 220 : 320, V = low ? 180 : 300;
    std::vector<float> v;
    std::vector<uint32_t> ix;
    for (int j = 0; j <= V; j++)
        for (int i = 0; i <= U; i++) {
            v.push_back(i * 2.f / U - 1.f);
            v.push_back(j / (float)V);
            if (i == U || j == V) continue;
            const uint32_t a = j * (U + 1) + i;
            ix.insert(ix.end(), {a, a + 1, a + U + 2, a, a + U + 2, a + U + 1});
        }
    seaCount_ = (int)ix.size();
    glGenVertexArrays(1, &seaVao_);
    glGenBuffers(1, &seaVbo_);
    glGenBuffers(1, &seaEbo_);
    glBindVertexArray(seaVao_);
    glBindBuffer(GL_ARRAY_BUFFER, seaVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, seaEbo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * sizeof(uint32_t), ix.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, nullptr);
    glBindVertexArray(0);
}

void SkyOceanWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * width_ / height_;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    pxPerUnit_ = height_ / (2.f * hh);
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    ms_.create(width_, height_, 4, GL_RGBA16F);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

SkyOceanWorld::~SkyOceanWorld() {
    ms_.destroy();
    sceneT_.destroy();
    lattice_.destroy();
    for (GLuint p : {progSky_, progSea_, progVeil_, progCell_, progShape_, progPost_}) glDeleteProgram(p);
    for (GLuint v : {seaVao_, cellVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, seaVbo_, seaEbo_, cellVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level, events
// =====================================================================================================

void SkyOceanWorld::setSong(const SongLook& t, float seconds) {
    const int n = PLACE_COUNT;
    int v;
    if (t.variant >= 0) v = t.variant % n;
    else {
        // the key's place on the circle, moved on by the mode
        float h = std::fmod(t.hue / TAU + (t.minor ? 0.f : 0.37f), 1.f);
        if (h < 0) h += 1.f;
        v = std::min(n - 1, (int)(h * n));
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % std::max(1, n - 1))) % n;
    }
    variant_ = v;
    draw_ = Rng((t.seed ? t.seed : 1) ^ 0xCE1E57ull);
    if (drop_.how == DropMove::AWAY) which_ = -1; // (one still going back keeps its own way)
    if (seconds <= 0.f) colorsSet_ = false;
}

void SkyOceanWorld::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy; (void)impact;
    level = std::clamp(level, 0, 2);
    if (!hasLevel_ || seconds < 0.1f) {
        hasLevel_ = true;
        lv_ = lvFrom_ = lvTo_ = (float)level;
        lvT_ = 1.f;
        return;
    }
    const bool rising = level > lvTo_;
    lvFrom_ = lv_;
    lvTo_ = (float)level;
    lvT_ = 0.f;
    lvDur_ = std::clamp(seconds, rising ? 1.2f : 2.5f, 6.f);
}

vec2 SkyOceanWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints SkyOceanWorld::hints() const {
    TransitionHints h;
    h.background = lin(PLACES[variant_].veil);
    h.light = false;
    h.ink = lin(PLACES[variant_].ink);
    h.accent = lin(PLACES[variant_].accent);
    h.styles = TS_INK | TS_LUMA | TS_RIPPLE;
    return h;
}

// The stack met rather than built: its pieces found from the cells' serials.
void SkyOceanWorld::syncTags(const Game& g) {
    bool ok = true;
    for (int y = 0; y < Game::H && ok; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (tags_[y][x].id != 0)) { ok = false; break; }
    if (ok) return;
    for (auto& r : tags_)
        for (Tag& t : r) t = Tag{};
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (g.cell(x, y).type < 0 || tags_[y][x].id) continue;
            const int id = nextId_++;
            int st[8][2], sp = 0, got[4][2], n = 0;
            st[sp][0] = x; st[sp++][1] = y;
            tags_[y][x].id = id;
            while (sp > 0 && n < 4) {
                sp--;
                const int cx = st[sp][0], cy = st[sp][1];
                got[n][0] = cx; got[n++][1] = cy;
                const int dd[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& e : dd) {
                    const int nx = cx + e[0], ny = cy + e[1];
                    if (nx < 0 || ny < 0 || nx >= Game::W || ny >= Game::H || tags_[ny][nx].id) continue;
                    if (!g.samePiece(nx, ny, x, y) || sp >= 8 || n + sp >= 4) continue;
                    tags_[ny][nx].id = id;
                    st[sp][0] = nx; st[sp++][1] = ny;
                }
            }
            int mx = 99, my = -99;
            for (int i = 0; i < n; i++) { mx = std::min(mx, got[i][0]); my = std::max(my, got[i][1]); }
            for (int i = 0; i < n; i++) {
                Tag& t = tags_[got[i][1]][got[i][0]];
                t.px = (int8_t)(got[i][0] - mx);
                t.py = (int8_t)(my - got[i][1]);
            }
        }
}

void SkyOceanWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    auto in = [](int x, int y) { return x >= 0 && x < Game::W && y >= 0 && y < Game::H; };
    if (ev.type == GameEvent::Lock) {
        const int id = nextId_++;
        int mx = 99, my = -99;
        for (auto& c : ev.cells) { mx = std::min(mx, c.x); my = std::max(my, c.y); }
        for (auto& c : ev.cells)
            if (in(c.x, c.y)) tags_[c.y][c.x] = Tag{id, (int8_t)(c.x - mx), (int8_t)(my - c.y)};
    } else if (ev.type == GameEvent::Clear) {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        for (auto& c : ev.cells) {
            if (c.y < 0 || !in(c.x, c.y)) continue;
            const Tag t = tags_[c.y][c.x];
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            const int m = maskOf(c.x, c.y, [&](int x, int y) { return in(x, y) && rows[y] && t.id && tags_[y][x].id == t.id; });
            const int type = std::clamp(c.type, 0, 6);
            fading_.push_back({p.x, p.y, type, m, 0.f, t, dropAt(c.x, c.y)});
        }
        int dst = Game::H - 1;
        Tag nb[Game::H][Game::W] = {};
        for (int y = Game::H - 1; y >= 0; y--) {
            if (rows[y]) continue;
            for (int x = 0; x < Game::W; x++) nb[dst][x] = tags_[y][x];
            dst--;
        }
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) tags_[y][x] = nb[y][x];
    } else if (ev.type == GameEvent::TopOut) {
        overT_ = 0.f;
        overCells_.clear();
        for (auto& c : ev.cells) {
            if (c.y < 0 || !in(c.x, c.y)) continue;
            const Tag t = tags_[c.y][c.x];
            const int m = maskOf(c.x, c.y, [&](int x, int y) { return in(x, y) && t.id && tags_[y][x].id == t.id; });
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            overCells_.push_back({p.x, p.y, std::clamp(c.type, 0, 6), m, (float)c.y, t, dropAt(c.x, c.y)});
        }
    }
}

// =====================================================================================================
// Pieces
// =====================================================================================================

void SkyOceanWorld::cell(float x, float y, float half, int mask, int type, float drop, float alpha, int mode, float erase, float drain, Tag t) {
    if (alpha <= 0.003f) return;
    const vec3 c = blockColor(piece_[std::clamp(type, 0, 6)], type, drop);
    const float s = std::sin(t.id * 12.9898f + type * 4.1f) * 43758.55f;
    cells_.push_back({{x, y, half, (float)mask}, {c.x, c.y, c.z, alpha}, {(float)mode, erase, s - std::floor(s), drain},
                      {(float)t.px, (float)t.py, (float)type, 0.f}});
}

void SkyOceanWorld::buildBoard(const Game& g) {
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            const Tag t = tags_[y][x];
            const int m = maskOf(x, y, [&](int nx, int ny) {
                return nx >= 0 && nx < Game::W && ny >= 0 && ny < Game::H && std::fabs(g.rowOffset(ny) - off) < 0.02f &&
                       t.id && tags_[ny][nx].id == t.id;
            });
            const vec3 p = layout::cellPos((float)x, y - off);
            cell(p.x, p.y, 0.5f, m, c.type, dropAt(x, y), layout::shownLit(p.y), 0, 0.f, 0.f, t);
        }
    // game over: the stack's color drains from the top down
    if (overT_ >= 0.f)
        for (const Fading& o : overCells_) {
            const float row = (o.t - Game::HIDDEN) / (float)(Game::H - Game::HIDDEN);
            cell(o.x, o.y, 0.5f, o.mask, o.type, o.drop, (1.f - 0.5f * smoothstepf(0.7f, 1.f, over_)) * layout::shownLit(o.y), 0, 0.f,
                 smoothstepf(row * 0.6f, row * 0.6f + 0.3f, over_), o.tag);
        }
    for (Fading& f : fading_) cell(f.x, f.y, 0.5f, f.mask, f.type, f.drop = thrownAt(f.drop), 1.f, 0, saturate(f.t / CLEAR_T) + 1e-3f, 0.f, f.tag);
    auto piece = [&](const int (*cs)[2], auto at, float half, int type, float alpha, int mode, int id) {
        int mx = 99, my = -99;
        for (int i = 0; i < 4; i++) { mx = std::min(mx, cs[i][0]); my = std::max(my, cs[i][1]); }
        for (int i = 0; i < 4; i++) {
            const int m = maskOf(cs[i][0], cs[i][1], [&](int x, int y) {
                for (int k = 0; k < 4; k++)
                    if (cs[k][0] == x && cs[k][1] == y) return true;
                return false;
            });
            const vec2 p = at(cs[i][0], cs[i][1]);
            if (p.y > 11.2f) continue;
            cell(p.x, p.y, half, m, type, dropLoose(), alpha, mode, 0.f, 0.f, Tag{id, (int8_t)(cs[i][0] - mx), (int8_t)(my - cs[i][1])});
        }
    };
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cs[4][2];
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            g.pieceCells(gp, cs);
            piece(cs, [](int x, int y) { const vec3 w = layout::cellPos((float)x, (float)y); return vec2{w.x, w.y}; }, 0.5f, p.type,
                  0.6f, 1, nextId_);
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        g.pieceCells(p, cs);
        piece(cs, [&](int x, int y) { const vec3 w = layout::cellPos(x + dx, y + dy); return vec2{w.x, w.y}; }, 0.5f, p.type, 1.f, 0,
              nextId_);
    }
    auto preview = [&](int type, vec2 c, float sc, float alpha) {
        if (type < 0) return;
        int cs[4][2];
        g.pieceCells(Piece{type, 0, 0, 0}, cs);
        float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (auto& q : cs) {
            x0 = std::min(x0, (float)q[0]); x1 = std::max(x1, (float)q[0]);
            y0 = std::min(y0, (float)q[1]); y1 = std::max(y1, (float)q[1]);
        }
        piece(cs, [&](int x, int y) { return vec2{c.x + (x - (x0 + x1) * 0.5f) * sc, c.y - (y - (y0 + y1) * 0.5f) * sc}; }, 0.5f * sc,
              type, alpha, 0, type + 1);
    };
    preview(g.holdType(), {layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        preview(g.next(i), {c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

void SkyOceanWorld::drawPanels(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    std::vector<float> v;
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? ugl::toLinear(r.color) : r.accent ? accentC_ : veilC_;
        const float a = std::min(1.f, r.alpha), x1 = r.x + r.w, y1 = r.y + r.h;
        const float q[6][2] = {{r.x, r.y}, {x1, r.y}, {x1, y1}, {r.x, r.y}, {x1, y1}, {r.x, y1}};
        for (auto& p : q) v.insert(v.end(), {p[0], p[1], c.x, c.y, c.z, a});
    }
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 6));
}

// =====================================================================================================
// The HUD: Josefin Sans Light capitals, Cormorant italics for the song and the notices
// =====================================================================================================

void SkyOceanWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* sans = text::font(FONT_SANS);
    text::Font* ital = text::font(FONT_ITAL);
    const float b = smoothstepf(0.3f, 0.95f, bridge_.amount), dim = 1.f - dim_ * 0.5f;
    auto tone = [&](const vec3& c) { return ugl::toSrgb(c * dim); };
    const vec3 ink = tone(lerp(inkC_, bridge_.ink, b)), accent = tone(lerp(accentC_, bridge_.ink, b));
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    bool full = false;
    switch (h.role) {
    case HUD_SECTION: put(sans, h.text, base * 0.9f, base * 0.55f, ink, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(ital, h.text, base * 1.5f, base * 0.02f, ink, h.alpha * 1.3f, -base * 0.25f); break;
    case HUD_WORLD: put(sans, h.text, base, base * 0.3f, ink, 0.35f + h.alpha * 1.6f); break;
    case HUD_LABEL: put(sans, h.text, base * 0.74f, base * 0.45f, accent, alpha); break;
    case HUD_VALUE: put(sans, h.text, base * 1.12f, base * 0.1f, ink, alpha); break;
    case HUD_NOTICE: put(ital, h.text, base * 1.4f, base * 0.02f, accent, alpha); break;
    case HUD_TOAST: put(sans, h.text, base * 1.25f, base * 0.55f, ink, alpha, -base * 0.15f); full = true; break;
    case HUD_TOAST_SUB: put(ital, h.text, base * 1.25f, base * 0.02f, accent, alpha * 0.9f); full = true; break;
    case HUD_DIALOG: put(sans, h.text, base * 1.f, base * 0.18f, h.accent ? accent : ink, alpha); full = true; break;
    default: put(sans, h.text, base * 0.8f, base * 0.14f, h.accent ? accent : ink, alpha); break;
    }
    text::Lettering& l = lettering_[full ? 1 : 0];
    l.glsl = shaders::LETTER_GLSL;
    l.p0 = vec4(tone(lerp(veilC_, bridge_.color, b)), full ? 0.8f : 0.55f);
    l.p1 = vec4(0.4f * (1.f - b), 0.02f * dim, 0.f, 0.f);
    out.lettering = &l;
    out.alpha = saturate(fade_);
}

// =====================================================================================================
// Frame
// =====================================================================================================

void SkyOceanWorld::stage(const Frame& f, float dt, float wdt) {
    const MusicState& music = f.music;
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    mid_ = smoothstepf(0.2f, 1.f, lv_);
    peak_ = smoothstepf(1.1f, 2.f, lv_);
    beat_ = music.hasSong ? music.beat : beat_ + dt * 2.0;
    float b = 0.f;
    for (int k = 0; k < NUM_BANDS / 4; k++) b += music.bandsFast[k];
    bass_ = approach(bass_, b / (NUM_BANDS / 4), 9.f, dt);

    inDrop_ = music.inDrop && overT_ < 0.f;
    stepDrop(music, dt, wdt);

    const float high = (0.62f + 0.38f * mid_ + 0.75f * peak_ + 0.25f * bass_ * peak_) * (1.f - 0.6f * slow_);
    sea_ = approach(sea_, high, 0.8f, dt);
    clock_ += wdt * (0.85f + 0.15f * peak_);
    turnV_ = approach(turnV_, 0.004f + 0.003f * mid_ + 0.006f * peak_ + scene_.spin, 2.5f, wdt);
    sailV_ = approach(sailV_, scene_.sail, 3.f, wdt);
    travel_ = std::fmod(travel_ + sailV_ * wdt, 4096.f);
    // (about a pole that may move: what is there stays there)
    const float t0 = turn_;
    turn_ = std::fmod(turn_ + turnV_ * wdt, TAU);
    const vec2 o = scene_.pole;
    shift_.x += (std::cos(t0) - std::cos(turn_)) * o.x + (std::sin(t0) - std::sin(turn_)) * o.y;
    shift_.y += (std::sin(turn_) - std::sin(t0)) * o.x + (std::cos(t0) - std::cos(turn_)) * o.y;
}

// The place, and where the eye stands over its sea.
void SkyOceanWorld::setPlace(GLuint p) const {
    const Place& pl = PLACES[variant_];
    float c[21];
    for (int i = 0; i < 7; i++) {
        const vec3 v = lin(pl.colors[i]);
        c[i * 3] = v.x; c[i * 3 + 1] = v.y; c[i * 3 + 2] = v.z;
    }
    glUniform3fv(ugl::U(p, "uA"), 7, c);
    // (on a narrow screen the world is over the well, on the title's other side, whole if it is a small one)
    const bool narrow = viewH_.x < 15.f;
    const float r = pl.r * (0.6f + 0.4f * std::min(1.f, viewH_.x / 21.2f)) * (narrow && pl.r < 8.f ? 0.8f : 1.f);
    float x = pl.x * viewH_.x, y = pl.y;
    if (narrow) {
        y = viewH_.y - 3.6f;
        x = pl.r < 8.f ? viewH_.x - r - 0.9f : viewH_.x + r * 0.74f;
    }
    const OceanScene& s = scene_;
    set4f(p, "uWorld", lerpf(x, s.world[0], s.worldK), lerpf(y, s.world[1], s.worldK), lerpf(r, s.world[2], s.worldK), pl.air);
    set3f(p, "uSunward", normalize(lerp(normalize(pl.sun), s.sun, s.sunK)));
    set4f(p, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set1f(p, "uHorizon", s.horizon);
    set1f(p, "uFocal", 20.f);
    set1f(p, "uEyeY", s.eye);
    set1f(p, "uMirror", s.mirror);
    set1f(p, "uArch", s.arch);
    set1f(p, "uRelief", s.relief);
    set3f(p, "uTurn", {turn_, shift_.x, shift_.y});
    set1f(p, "uTime", time_);
    set1f(p, "uPx", 1.f / pxPerUnit_);
    set1f(p, "uColumn", layout::COL_X);
    set1f(p, "uIn", smoothstepf(0.f, 1.f, setup_) * (1.f - smoothstepf(0.f, 0.95f, down_)) * (1.f - 0.25f * smoothstepf(0.f, 1.f, over_)));
    set1f(p, "uSlowed", slow_);
}

void SkyOceanWorld::drawScene() {
    ms_.bind();
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(progSky_);
    setPlace(progSky_);
    ugl::drawFullscreen();
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LESS);
    glUseProgram(progSea_);
    setPlace(progSea_);
    set1f(progSea_, "uDetail", gfx::effectsLow() ? 0.f : 1.f);
    set1f(progSea_, "uClock", clock_);
    set1f(progSea_, "uSea", sea_ * scene_.sea);
    set1f(progSea_, "uWind", scene_.wind);
    set1f(progSea_, "uPath", scene_.path);
    set1f(progSea_, "uTide", scene_.tide);
    set1f(progSea_, "uTravel", travel_);
    glUniform4fv(ugl::U(progSea_, "uRing"), 4, &rings_[0].x);
    glBindVertexArray(seaVao_);
    glDrawElements(GL_TRIANGLES, seaCount_, GL_UNSIGNED_INT, nullptr);
    glDisable(GL_DEPTH_TEST);
    ms_.resolve(sceneT_);
    sceneT_.bind();
}

void SkyOceanWorld::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const float dt = f.dt;
    if (!f.bare) syncTags(game); // (a break's blank board keeps the stack's)
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dim_ = approach(dim_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !f.bare) {
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    over_ = approach(over_, overT_ >= 0.f ? saturate(overT_ / 3.f) : 0.f, overT_ >= 0.f ? 10.f : 0.8f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += wdt;
    setup_ = f.setup;
    down_ = f.teardown;
    fade_ = f.fade;
    stage(f, f.paused ? 0.f : dt, wdt);
    for (Fading& x : fading_) x.t += dt * clearPace_;
    fading_.erase(std::remove_if(fading_.begin(), fading_.end(), [](const Fading& x) { return x.t > CLEAR_T; }), fading_.end());
    {
        // the game's colors, easing to a new song's
        const Place& l = PLACES[variant_];
        const float k = colorsSet_ ? 1.f - std::exp(-dt) : 1.f;
        colorsSet_ = true;
        for (int i = 0; i < 7; i++) piece_[i] = lerp(piece_[i], lin(l.piece[i]), k);
        veilC_ = lerp(veilC_, lin(l.veil), k);
        railC_ = vec3(1.f);
        inkC_ = lerp(inkC_, lin(l.ink), k);
        accentC_ = lerp(accentC_, lin(l.accent), k);
    }
    const float bridge = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    lattice_.bind();
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    drawScene();

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progVeil_);
    if (bridge > 0.f) {
        // the world gone into the bridge's color
        set4f(progVeil_, "uView", 0.f, 0.f, 1.f, 1.f);
        set3f(progVeil_, "uVeil", bridge_.color);
        set2f(progVeil_, "uA", smoothstepf(0.f, 0.75f, bridge), 0.f);
        ugl::drawFullscreen();
    }
    if (!f.bare) {
        set4f(progVeil_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
        set3f(progVeil_, "uVeil", lerp(veilC_, bridge_.color, bridge));
        set3f(progVeil_, "uRail", lerp(railC_, bridge_.ink * 0.4f, bridge));
        set2f(progVeil_, "uA", 0.965f, 0.20f);
        set1f(progVeil_, "uPx", pxPerUnit_);
        ugl::drawFullscreen();
    }
    // ---- Pieces, previews (none in a break).
    cells_.clear();
    if (!f.bare) buildBoard(game);
    if (!cells_.empty()) {
        glUseProgram(progCell_);
        setMat(progCell_, "uVP", vp_);
        set1f(progCell_, "uTime", time_);
        set1f(progCell_, "uBridge", smoothstepf(0.2f, 0.9f, bridge));
        set3f(progCell_, "uBridgeInk", bridge_.ink);
        glBindVertexArray(cellVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellInst), cells_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
    }
    drawPanels(f.panels);
    glDisable(GL_BLEND);

    // ---- Post.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progPost_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progPost_, "uScene", 0);
    set1f(progPost_, "uFade", saturate(f.fade));
    set1f(progPost_, "uDim", dim_);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_skyocean() {
    static const WorldEntry e{
        "CELESTIAL OCEAN", "a dark ocean under space, lit by the moon or the planet that hangs over it, its swell following the song",
        [] { return std::unique_ptr<World>(new SkyOceanWorld()); },
        // Fits most songs; the airy, spacious ones a little better.
        [](const SongLook& l) { return 0.85f + 0.25f * (1.f - l.density) + 0.15f * l.airWeight; },
        {PLACES[0].name, PLACES[1].name, PLACES[2].name, PLACES[3].name},
        false,
        // former names (a sea of clouds by night), to the place of the nearest color
        {{"MOONLIGHT", 0}, {"DAWN", 3}, {"AURORA", 2}, {"AMETHYST", 3}}};
    return e;
}
