// BAUHAUS: a Bauhaus poster of cut paper, recomposed by the song.
//
// The sheet carries a few forms cut out of thick colored paper, each a card at its own height with its shadow, on
// compositions designed one by one (compositions.hpp): one great form cut by the sheet's edge, one axis every other form keeps to,
// a counterweight across the poster. Five masters, five languages: DESSAU (Schmidt's great circle halved in red and
// black, bars on its tilted axis), KANDINSKY (circles in circles, sheaves of fine lines, an acute wedge), ALBERS
// (squares nested in squares, nothing else), NACHT (the constructivists' wedge and disc on black), MOHOLY (transparent
// planes crossing, their colors mixing).
//
// The game is played on the poster itself: across the band of the well and the HUD's columns its forms go on very pale, cut
// clean where the band begins. The pieces are flat colors, a narrow gutter of paper round each.
//
// The song: every eight bars the forms slide, turn and grow into the next composition, some waiting for
// others; on each bar some move by a notch, on every second beat a dot steps along the bar. A calm part
// keeps the great form and its axis, a verse adds the counterweights, a peak the last fine ones.
//
// The drop is the poster become a stage (Schlemmer, Moholy-Nagy's light-space modulator). Over the bars before it a
// great disc (a square for ALBERS) in the variant's second ground grows out of the great form and covers the sheet as the
// drop falls; the forms lift off it meanwhile, turning over (their other side has the stage's colors), into a set piece
// designed for each variant: they swing and turn on the bars, a lamp circles over them and their shadows sweep the
// ground. The game's band and the pieces do not change. The disc closes again after it, the forms lying down on the next
// composition.
#include "universes/bauhaus/bauhaus.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

#include "layout.hpp"
#include "universes/registry.hpp"
#include "universes/bauhaus/shaders.hpp"

namespace {

const unsigned char FONT_MED[] = {
#include "universes/bauhaus/Outfit-Medium.ttf.inc"
};
const unsigned char FONT_LIGHT[] = {
#include "universes/bauhaus/Outfit-Light.ttf.inc"
};

namespace shaders = bauhaus_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }
constexpr float RAD = PI / 180.f;

#include "universes/bauhaus/compositions.hpp"

// The drop's stage counts as set from there (an unannounced one gets there on a spring, never quite whole).
constexpr float FULL = 0.998f;
// The gutter around a piece (board units, each side), the clear's slide (seconds).
constexpr float GAP = 0.055f;
constexpr float WIPE_S = 0.35f;

float ease(float t) {
    t = saturate(t);
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}

// A 3x3 rotation, column major (as GLSL's mat3).
struct M3 {
    float m[9];
    static M3 of(const float* p) { M3 r; std::memcpy(r.m, p, sizeof(r.m)); return r; }
    vec3 operator*(const vec3& v) const {
        return {m[0] * v.x + m[3] * v.y + m[6] * v.z, m[1] * v.x + m[4] * v.y + m[7] * v.z, m[2] * v.x + m[5] * v.y + m[8] * v.z};
    }
};
M3 mul(const M3& a, const M3& b) {
    M3 r;
    for (int c = 0; c < 3; c++)
        for (int row = 0; row < 3; row++)
            r.m[c * 3 + row] = a.m[row] * b.m[c * 3] + a.m[3 + row] * b.m[c * 3 + 1] + a.m[6 + row] * b.m[c * 3 + 2];
    return r;
}
M3 rotZ(float a) {
    const float c = std::cos(a), s = std::sin(a);
    return {{c, s, 0.f, -s, c, 0.f, 0.f, 0.f, 1.f}};
}
// about a unit axis (Rodrigues)
M3 rotAxis(const vec3& u, float a) {
    const float c = std::cos(a), s = std::sin(a), k = 1.f - c;
    return {{c + u.x * u.x * k, u.y * u.x * k + u.z * s, u.z * u.x * k - u.y * s,
             u.x * u.y * k - u.z * s, c + u.y * u.y * k, u.z * u.y * k + u.x * s,
             u.x * u.z * k + u.y * s, u.y * u.z * k - u.x * s, c + u.z * u.z * k}};
}
// A turn on the beat grid: a step eased into each period, with a steady drift under it so it never stops dead.
// (a trial: 1 the poster recomposed at a stroke on every bar, 2 its forms off the sheet, turning over on the beats; the sheet as it is)
int dropIs() { static const int D = std::getenv("REFALL_BAUHAUS_DROP") ? std::atoi(std::getenv("REFALL_BAUHAUS_DROP")) : 0; return D; }
// Out at a stroke, a little too far, and back.
float strike(float t) { t = saturate(t) - 1.f; return 1.f + 2.3f * t * t * t + 1.3f * t * t; }
float stepTurn(float x) {
    const float f = std::floor(x);
    return 0.6f * (f + ease(x - f)) + 0.4f * x;
}



// The paper, made once: a tile of pulp, its relief (clouds of fine tooth, a few thousand curved fibers lying in it) as
// slopes in red and green, its uneven tone in blue. 1024 texels for 22.76 board units (a texel a pixel at 1080p).
std::vector<unsigned char> makePulp() {
    constexpr int N = 1024;
    std::vector<float> h((size_t)N * N, 0.f), tone((size_t)N * N, 0.f);
    Rng r(1919);
    auto octave = [&](std::vector<float>& out, int cells, float amp) {
        std::vector<float> g((size_t)cells * cells);
        for (float& v : g) v = r.range(-1.f, 1.f);
        for (int y = 0; y < N; y++) {
            const float fy = (float)y * cells / N;
            const int y0 = (int)fy, y1 = (y0 + 1) % cells;
            float v = fy - y0;
            v = v * v * (3.f - 2.f * v);
            for (int x = 0; x < N; x++) {
                const float fx = (float)x * cells / N;
                const int x0 = (int)fx, x1 = (x0 + 1) % cells;
                float u = fx - x0;
                u = u * u * (3.f - 2.f * u);
                out[(size_t)y * N + x] += amp * lerpf(lerpf(g[(size_t)y0 * cells + x0], g[(size_t)y0 * cells + x1], u),
                                                      lerpf(g[(size_t)y1 * cells + x0], g[(size_t)y1 * cells + x1], u), v);
            }
        }
    };
    octave(h, 512, 0.34f);
    octave(h, 256, 0.5f);
    octave(h, 96, 0.5f);
    octave(tone, 24, 0.22f);
    octave(tone, 64, 0.16f);
    octave(tone, 1024, 0.22f);
    for (int i = 0; i < 5200; i++) {
        float x = r.range(0.f, (float)N), y = r.range(0.f, (float)N), a = r.range(0.f, TAU);
        const float bend = r.range(-0.05f, 0.05f), len = r.range(14.f, 62.f), amp = r.range(0.25f, 0.8f), t = r.range(-0.35f, 0.3f);
        for (float s = 0.f; s < len; s += 0.7f) {
            const float k = std::sin(PI * s / len);
            const int xi = ((int)x) & (N - 1), yi = ((int)y) & (N - 1);
            const float fx = x - std::floor(x), fy = y - std::floor(y);
            for (int j = 0; j < 4; j++) {
                const size_t at = (size_t)((yi + (j >> 1)) & (N - 1)) * N + ((xi + (j & 1)) & (N - 1));
                const float w = ((j & 1) ? fx : 1.f - fx) * ((j >> 1) ? fy : 1.f - fy) * k;
                h[at] += amp * w;
                tone[at] += t * w;
            }
            x += 0.7f * std::cos(a) + N;
            y += 0.7f * std::sin(a) + N;
            while (x >= N) x -= N;
            while (y >= N) y -= N;
            a += bend;
        }
    }
    std::vector<unsigned char> o((size_t)N * N * 4);
    auto at = [&](int x, int y) { return h[(size_t)(y & (N - 1)) * N + (x & (N - 1))]; };
    auto to8 = [](float v) { return (unsigned char)std::lround(127.5f + 127.5f * std::clamp(v, -1.f, 1.f)); };
    for (int y = 0; y < N; y++)
        for (int x = 0; x < N; x++) {
            unsigned char* p = &o[((size_t)y * N + x) * 4];
            p[0] = to8(0.42f * (at(x + 1, y) - at(x - 1, y)));
            p[1] = to8(0.42f * (at(x, y + 1) - at(x, y - 1)));
            p[2] = to8(tone[(size_t)y * N + x]);
            p[3] = 255;
        }
    return o;
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool BauhausUniverse::init(int width, int height) {
    progShape_ = ugl::program(shaders::SHAPE_VS, shaders::SHAPE_FS, "bauhaus shapes");
    const std::string common = shaders::CARD_COMMON, paper = shaders::PAPER, version = "#version 330 core\n";
    progComp_ = ugl::program(ugl::FULLSCREEN_VS, (version + paper + shaders::COMP_FS).c_str(), "bauhaus composite");
    progCard_ = ugl::program(shaders::CARD_VS, (common + paper + shaders::CARD_FS).c_str(), "bauhaus cards");
    progShadow_ = ugl::program(shaders::SHADOW_VS, (common + shaders::SHADOW_FS).c_str(), "bauhaus shadows");
    progSheet_ = ugl::program(ugl::FULLSCREEN_VS, (common + shaders::SHEET_FS).c_str(), "bauhaus sheet light");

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
    for (int i = 0; i < 5; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Shape), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    // the shadows' quad
    glGenVertexArrays(1, &quadVao_);
    glBindVertexArray(quadVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    // the cards' box: a cube, its faces wound counterclockwise seen from outside
    {
        std::vector<float> v;
        for (int axis = 0; axis < 3; axis++)
            for (int sg = -1; sg <= 1; sg += 2) {
                vec3 n(0.f), u(0.f), w(0.f);
                (axis == 0 ? n.x : axis == 1 ? n.y : n.z) = (float)sg;
                (axis == 0 ? u.y : axis == 1 ? u.z : u.x) = 1.f;
                w = cross(n, u); // u x w = n
                const vec3 P[4] = {n - u - w, n + u - w, n + u + w, n - u + w};
                for (int i : {0, 1, 2, 0, 2, 3}) v.insert(v.end(), {P[i].x, P[i].y, P[i].z});
            }
        glGenVertexArrays(1, &cubeVao_);
        glGenBuffers(1, &cubeVbo_);
        glBindVertexArray(cubeVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cubeVbo_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 0, nullptr);
    }
    glBindVertexArray(0);


    {
        const std::vector<unsigned char> p = makePulp();
        glGenTextures(1, &pulp_);
        glBindTexture(GL_TEXTURE_2D, pulp_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1024, 1024, 0, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}


void BauhausUniverse::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    unitPx_ = height_ / (2.f * hh);
    // the poster's space: the reference camera, near and far set around the sheet for the depth's precision
    const layout::Camera cam3 = layout::camera(width_, height_, 1.f, 0.f, 4.f, 120.f);
    vp3_ = cam3.vp;
    eye_ = cam3.eye;
    camDist_ = cam3.dist;
    posterT_.create(width_, height_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    // the zones on either side of the strip, against the design's (a 16:9 screen: 9.85 wide, 11.84 half high)
    upright_ = viewH_.y > viewH_.x;
    zoneK_ = std::max(0.5f, (upright_ ? viewH_.y : viewH_.x) - STRIP_W) / 9.85f;
    longK_ = (upright_ ? viewH_.x : viewH_.y) / 11.84f;
    sizeK_ = std::clamp(std::min(zoneK_, longK_), 0.62f, 1.3f);
    if (bar_ > -1000) compose(bar_, 0.f, true);
}

BauhausUniverse::~BauhausUniverse() {
    posterT_.destroy();
    for (GLuint p : {progShape_, progComp_, progCard_, progShadow_, progSheet_}) glDeleteProgram(p);
    for (GLuint v : {shapeVao_, cubeVao_, quadVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, shapeVbo_, cubeVbo_}) glDeleteBuffers(1, &b);
    glDeleteTextures(1, &pulp_);
}


// =====================================================================================================
// Song, level
// =====================================================================================================


void BauhausUniverse::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % LOOK_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.42f) v = 3;          // a dark song: the night print
        else if (t.hasSong && t.bassWeight > 0.62f) v = 4;                // heavy: Moholy's black and red planes
        else if (t.hasSong && t.airWeight > 0.6f) v = 1;                  // airy: Kandinsky's circles
        else if (t.hasSong && t.bpm < 96.f && !t.minor) v = 2;            // slow and warm: Albers
        else v = (int)(h * 3) % 3;
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % LOOK_COUNT;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0xBA0BA05ull);
    (void)seconds;
    comp_ = rng_.irange(0, 7);
    bar_ = -1000; // recompose on the next frame
}

void BauhausUniverse::setLevel(int level, float energy, float seconds, float impact) {
    (void)energy;
    (void)impact;
    level = std::clamp(level, 0, 2);
    if (!hasLevel_ || seconds < 0.1f) {
        hasLevel_ = true;
        level_ = level;
        lv_ = lvFrom_ = lvTo_ = (float)level;
        lvT_ = 1.f;
        return;
    }
    level_ = level;
    lvFrom_ = lv_;
    lvTo_ = (float)level;
    lvT_ = 0.f;
    lvDur_ = std::clamp(seconds, 1.f, 5.f);
}


vec2 BauhausUniverse::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

namespace {
// The paper behind the game: the sheet's own; ALBERS's ochre, too near its yellow and its orange pieces, is paler there.
vec3 paperOf(const Look& V) { return lerp(hex(V.sheet), hex(V.strip), V.stageSquare ? 0.38f : 0.f); }
} // namespace

TransitionHints BauhausUniverse::hints() const {
    const Look& V = LOOKS[variant_];
    TransitionHints h;
    h.background = ugl::toLinear(paperOf(V));
    h.ink = ugl::toLinear(hex(V.ink));
    h.accent = ugl::toLinear(hex(V.pal[V.accent]));
    h.light = ugl::luma(paperOf(V)) > 0.4f;
    h.styles = TS_TILES | TS_CURTAIN | TS_REBUILD;
    return h;
}


// =====================================================================================================
// Game events
// =====================================================================================================


// Keeps the pieces' ids in step with the board (a new board, or one changed behind our back, gets fresh ids).
// Each cell's piece, as the game has it (its serial, moving with the cell): a stack replaced at once is never read with the
// pieces of the one before. A cell without one is a piece alone (kept apart from the serials: below 0).
void BauhausUniverse::syncIds(const Game& g) {
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            ids_[y][x] = c.type < 0 ? 0 : c.piece ? c.piece : -(1 + y * Game::W + x);
        }
}

void BauhausUniverse::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock: {
        const int id = -1000 - nextId_++; // (till the frame: syncIds)
        for (const auto& c : ev.cells) {
            if (c.y < 0 || c.y >= Game::H || c.x < 0 || c.x >= Game::W) continue;
            ids_[c.y][c.x] = id;
        }
        break;
    }
    case GameEvent::HardDrop: {
        // a short black bar at the contact, closing toward its middle
        float x0 = 99, x1 = -99, yl = 99;
        for (auto& c : ev.cells) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            x0 = std::min(x0, p.x - 0.5f);
            x1 = std::max(x1, p.x + 0.5f);
            yl = std::min(yl, p.y - 0.5f);
        }
        if (x1 > x0) { lockLine_ = 1.f; lockX0_ = x0; lockX1_ = x1; lockY_ = yl; }
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        // each cleared row closes into discs sliding out to a random side; it leaves no mark on the poster
        for (int y = Game::HIDDEN; y < Game::H; y++) {
            if (!rows[y]) continue;
            Wipe w;
            w.y = layout::cellPos(0.f, (float)y).y;
            for (int x = 0; x < Game::W; x++) { w.type[x] = -1; w.mask[x] = 0; }
            for (auto& c : ev.cells)
                if (c.y == y && c.x >= 0 && c.x < Game::W) w.type[c.x] = std::clamp(c.type, 0, 6);
            w.t = 0.f;
            w.delay = 0.f;
            w.dir = rng_.chance(0.5f) ? 1.f : -1.f;
            wipes_.push_back(w);
        }
        if (ev.count >= 4) {
            quadTurnTo_ += 0.5f * PI; // every big form turns a quarter
            hop_ = 0.f;                 // and every card hops off the sheet as it turns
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
        for (int y = Game::HIDDEN; y < Game::H; y++) {
            Wipe w;
            bool any = false;
            w.y = layout::cellPos(0.f, (float)y).y;
            for (int x = 0; x < Game::W; x++) w.type[x] = -1;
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
                    return id && nx >= 0 && nx < Game::W && ny >= Game::HIDDEN && ny < Game::H && ids_[ny][nx] == id;
                };
                const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
                int m = 0;
                for (int i = 0; i < 8; i++)
                    if (same(x + dx[i], y + dy[i])) m |= 1 << i;
                w.mask[x] = m;
            }
            w.t = 0.f;
            w.delay = 0.5f + 0.07f * (y - Game::HIDDEN);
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


vec2 BauhausUniverse::px(float x, float y) const {
    return {(x - viewC_.x) * unitPx_ + width_ * 0.5f, height_ * 0.5f - (y - viewC_.y) * unitPx_};
}

void BauhausUniverse::shape(Kind kind, float cx, float cy, float hx, float hy, float rot, const vec3& c, float a,
                            float p1, float p2, float p3, const float* clip, float p4) {
    if (a <= 0.002f || hx <= 0.05f || hy <= 0.05f) return;
    Shape s{{cx, cy, hx, hy}, {c.x, c.y, c.z, a}, {(float)kind, rot, p1, p2}, {p3, p4, 0, 0},
            {clip ? clip[0] : -1e5f, clip ? clip[1] : -1e5f, clip ? clip[2] : 1e5f, clip ? clip[3] : 1e5f}};
    shapes_.push_back(s);
}

void BauhausUniverse::rectPx(float x0, float y0, float x1, float y1, const vec3& c, float a, const float* clip) {
    if (x1 <= x0 || y1 <= y0) return;
    shape(K_BOX, 0.5f * (x0 + x1), 0.5f * (y0 + y1), 0.5f * (x1 - x0), 0.5f * (y1 - y0), 0.f, c, a, 0.f, 0.f, 0.f, clip);
}

void BauhausUniverse::flushShapes() {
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
// The poster
// =====================================================================================================

namespace {
vec3 colorOf(const Look& V, int c) { return hex(c == INK ? V.ink : c == PAPER ? V.strip : V.pal[c]); }
bool isRound(FormKind k) { return k == DISC || k == RING; }
// how far a form's outline goes from its center
float reachOf(FormKind k, float s, float s2) { return k == BOX || k == TRI ? std::hypot(s, s2) : s; }
} // namespace

// A place designed on the 16:9 sheet, on this one: the zones stretched to the screen's, the forms' sizes kept in
// proportion. On a screen held upright the strip lies across: the design's right is above it, its left below. `flip`: the
// composition upside down.
BauhausUniverse::Form BauhausUniverse::place(float x, float y, float s, float s2, float rotDeg, bool flip) const {
    Form f;
    if (flip) { y = -y; rotDeg = 180.f - rotDeg; }
    f.x = std::fabs(x) <= STRIP_W ? x : std::copysign(STRIP_W + (std::fabs(x) - STRIP_W) * zoneK_, x);
    f.y = y * longK_;
    f.s = s * sizeK_;
    f.s2 = s2 * sizeK_;
    if (upright_) {
        std::swap(f.x, f.y);
        rotDeg = -90.f - rotDeg;
    }
    f.rot = rotDeg * RAD;
    f.on = true;
    return f;
}

// Where a form goes when the composition leaves it out: under the strip, on its side (a line that crosses the poster
// draws itself in).
BauhausUniverse::Form BauhausUniverse::parked(int slot, const Form& at) const {
    Form f = at;
    f.on = false;
    const FormKind k = LOOKS[variant_].slot[slot].kind;
    const float r = reachOf(k, f.s, f.s2);
    float& across = upright_ ? f.y : f.x;
    if (r > STRIP_W) { f.s = 0.f; return f; }
    across = std::copysign(std::max(0.f, STRIP_W - r - 0.8f), across);
    return f;
}

// The composition of this bar: one of the variant's four, or one of them upside down; the next every eight bars.
// Its forms leave one after the other; on the bars between, some turn by a notch or slide a little.
void BauhausUniverse::compose(long bar, float dur, bool instant, bool jump) {
    const Look& V = LOOKS[variant_];
    const int period = 8;
    const long era = (long)std::floor((double)bar / period) * period + period;
    const bool first = bar_ <= -1000, next = !first && (jump || era != era_), moves = first || next || level_ != shownLevel_;
    era_ = era;
    const float* wait = V.comp[comp_ & 3].wait; // (the composition it leaves)
    if (next) comp_ = (comp_ + 5) % 8; // (the four in turn, one the right way up, the next upside down)
    static const char* test = std::getenv("REFALL_BAUHAUS_COMP"); // testing: 0..7 holds one
    if (test) comp_ = std::clamp(std::atoi(test), 0, 7);
    bar_ = bar;
    shownLevel_ = level_;
    const Comp& C = V.comp[comp_ & 3];
    const bool flip = comp_ >= 4;
    const int k = (int)(((bar % period) + period) % period);
    bool used[SLOTS] = {};
    const float big = dur * (next && !jump ? 1.9f : 1.f);
    for (const Put& p : C.p) {
        if (p.s <= 0.f || used[p.slot]) continue;
        if (p.lvl > level_) continue;
        used[p.slot] = true;
        float x = p.x, y = p.y;
        if (!moves && el_[p.slot].t < 1.f) continue; // (its notch waits for the next bar)
        const FormKind kind = V.slot[p.slot].kind;
        const float a = (p.rot + (kind == TRI || kind == HALF ? 90.f : 0.f)) * RAD, along = p.beat ? 0.f : (k & 1) ? p.slide : 0.f;
        x += along * std::cos(a);
        y += along * std::sin(a);
        Form f = place(x, y, p.s, p.s2, p.rot - p.turn * k, flip);
        f.col = colorOf(V, p.col);
        if (V.slot[p.slot].kind == RING || (V.slot[p.slot].kind == BOX && p.s2 < 0.2f)) f.s2 = std::max(f.s2, 1.1f / unitPx_);
        setTarget(p.slot, f, big, next && !jump ? wait[p.slot] * big : 0.f, instant);
        if (jump) el_[p.slot].snap = true;
    }
    for (int i = 0; i < SLOTS; i++)
        if (!used[i] && el_[i].to.on) setTarget(i, parked(i, el_[i].to), big, next && !jump ? wait[i] * big : 0.f, instant);
        else if (!used[i] && instant) el_[i] = Element{};
    if (next && !instant && !jump) crossings();
}

// The forms that go from one side of the sheet to the other: how much of the way they are wholly under the strip, the
// layers of one form alike.
void BauhausUniverse::crossings() {
    const Look& V = LOOKS[variant_];
    auto across = [&](const Form& f) { return upright_ ? f.y : f.x; };
    auto reach = [&](int i) {
        const FormKind k = V.slot[i].kind;
        return std::max(reachOf(k, el_[i].from.s, el_[i].from.s2), reachOf(k, el_[i].to.s, el_[i].to.s2)) + 1.f;
    };
    auto crosses = [&](int i) {
        const Element& e = el_[i];
        return e.t < 1.f && e.from.on && e.to.on && across(e.from) * across(e.to) < 0.f && std::fabs(across(e.from)) > STRIP_W &&
               std::fabs(across(e.to)) > STRIP_W && reach(i) < STRIP_W;
    };
    auto near = [](const Form& a, const Form& b) { return std::hypot(a.x - b.x, a.y - b.y) < 3.5f; };
    for (int i = 0; i < SLOTS; i++) {
        if (!crosses(i)) continue;
        float r = 0.f;
        for (int j = 0; j < SLOTS; j++)
            if (crosses(j) && near(el_[i].from, el_[j].from) && near(el_[i].to, el_[j].to)) r = std::max(r, reach(j));
        el_[i].hide = std::max(0.f, STRIP_W - r);
    }
}

void BauhausUniverse::setTarget(int slot, const Form& target, float dur, float wait, bool instant) {
    Element& e = el_[slot];
    const FormKind kind = LOOKS[variant_].slot[slot].kind;
    Form to = target;
    if (instant) { e.cur = e.from = e.to = to; e.t = 1.f; return; }
    if (!e.cur.on && !e.to.on && to.on) { // it comes out from under the strip
        e.cur = parked(slot, to);
        e.cur.on = true;
    }
    // the short way round to an angle that looks the same
    const float turn = isRound(kind) ? 0.f : kind == BOX ? (std::fabs(to.s - to.s2) < 1e-3f ? 0.5f * PI : PI) : TAU;
    if (turn > 0.f) to.rot = e.cur.rot + std::remainder(to.rot - e.cur.rot, turn);
    else to.rot = e.cur.rot;
    const Form& o = e.to;
    if (o.on == to.on && std::fabs(o.x - to.x) + std::fabs(o.y - to.y) + std::fabs(o.s - to.s) + std::fabs(o.s2 - to.s2) +
        std::fabs(o.rot - to.rot) < 1e-3f && length(o.col - to.col) < 1e-3f) return;
    e.from = e.cur;
    e.to = to;
    e.t = 0.f;
    e.dur = std::max(0.05f, dur);
    e.wait = wait;
    e.hide = 0.f;
    e.snap = false;
}

bool BauhausUniverse::settled() const {
    for (const Element& e : el_)
        if (e.t < 1.f) return false;
    return true;
}

void BauhausUniverse::updateElements(float dt) {
    for (Element& e : el_) {
        if (e.t >= 1.f) { e.cur = e.to; continue; }
        if (e.wait > 0.f) { e.wait -= dt; continue; }
        e.t = std::min(1.f, e.t + dt / e.dur);
        const float s = e.snap ? strike(e.t) : ease(e.t);
        const Form &a = e.from, &b = e.to;
        e.cur.x = lerpf(a.x, b.x, s); e.cur.y = lerpf(a.y, b.y, s); e.cur.s = std::max(0.f, lerpf(a.s, b.s, s)); e.cur.s2 = std::max(0.f, lerpf(a.s2, b.s2, s));
        if (e.hide > 0.f) {
            const float from = upright_ ? a.y : a.x, to = upright_ ? b.y : b.x;
            const float out = std::fabs(from) - e.hide, u = s * (out + std::fabs(to) - e.hide);
            (upright_ ? e.cur.y : e.cur.x) = std::copysign(1.f, from) * (u < out ? std::fabs(from) - u : -(e.hide + u - out));
        }
        e.cur.rot = lerpf(a.rot, b.rot, s); e.cur.col = lerp(a.col, b.col, saturate(s));
        e.cur.on = e.t < 1.f || b.on;
    }
}

// Every form's card: on the sheet at its height (lifted a little while it moves), or on its way to its part in the drop's
// set piece, turning over as it rises. A form the composition leaves out joins the stage from under the strip.
void BauhausUniverse::buildCards() {
    const Look& V = LOOKS[variant_];
    cards_.clear();
    const float D = camDist_, S = move_.s;
    // the stage's ground, growing out of the great form
    if (S > 0.0005f && !dropIs()) {
        if (stageAt_ < 0.002f || S > FULL) { // from where the great form is, or goes (set once: while nothing of it shows)
            const Form& g = el_[0].to;
            stageX_ = g.on ? g.x : 0.f;
            stageY_ = g.on ? g.y : 0.f;
        }
        const float gx = stageX_, gy = stageY_;
        const float far = (std::hypot(viewH_.x + std::fabs(gx - viewC_.x), viewH_.y + std::fabs(gy - viewC_.y)) + 0.6f);
        const float need = V.stageSquare ? std::max(viewH_.x + std::fabs(gx - viewC_.x), viewH_.y + std::fabs(gy - viewC_.y)) + 0.6f : far;
        Card k{};
        k.kind = V.stageSquare ? K_BOX : K_DISC;
        k.hx = k.hy = need * S;
        k.p3 = 4.f;
        k.front = k.back = hex(V.stage);
        k.a = 1.f;
        k.seed = -1.f;
        k.c = vec3(gx, gy, 0.03f);
        const M3 R = rotZ(0.f);
        std::memcpy(k.R, R.m, sizeof(k.R));
        cards_.push_back(k);
    }
    // a form on the move is picked up off the sheet and laid down again, with all that lies on it; one that changes color
    // between two compositions turns over on its way, about its own axis
    float lift[SLOTS] = {};
    bool turns[SLOTS] = {};
    for (int i = 0; i < SLOTS; i++) {
        const Element& e = el_[i];
        const FormKind kind = V.slot[i].kind;
        turns[i] = e.t < 1.f && e.cur.on && e.snap && e.cur.s < 20.f ? !V.clear : e.t < 1.f && e.cur.on && e.cur.s < 20.f && !V.clear && !V.stageSquare && !isRound(kind) && length(e.from.col - e.to.col) > 0.01f;
        if (e.t < 1.f && e.wait <= 0.f) lift[i] = 0.35f * std::sin(PI * e.t) * (e.cur.s > 20.f ? 0.4f : 1.f);
        if (e.snap && e.t < 1.f && e.cur.s < 20.f) lift[i] = 2.6f * std::sin(PI * e.t);
        else if (turns[i]) lift[i] += 0.6f * (kind == BOX ? e.cur.s2 : e.cur.s) * std::sin(PI * ease(e.t));
    }
    int up[SLOTS]; // the slots from the lowest up
    for (int i = 0; i < SLOTS; i++) up[i] = i;
    std::stable_sort(up, up + SLOTS, [&](int a, int b) { return V.slot[a].h < V.slot[b].h; });
    for (int n = 1; n < SLOTS; n++)
        for (int m = 0; m < n; m++) {
            const int i = up[n], j = up[m];
            const Form &a = el_[i].cur, &b = el_[j].cur;
            if (lift[j] <= lift[i] || !a.on || !b.on || V.slot[j].h >= V.slot[i].h) continue;
            // how far they lie one over the other (a bar across the whole sheet: by its line)
            const float ra = reachOf(V.slot[i].kind, a.s, a.s2), rb = reachOf(V.slot[j].kind, b.s, b.s2);
            auto off = [](const Form& bar, const Form& f) { return std::fabs((f.y - bar.y) * std::cos(bar.rot) - (f.x - bar.x) * std::sin(bar.rot)); };
            const bool la = a.s > 20.f, lb = b.s > 20.f;
            const float over = la && lb ? 1.5f : la ? a.s2 + rb - off(a, b) : lb ? b.s2 + ra - off(b, a) : ra + rb - std::hypot(a.x - b.x, a.y - b.y);
            lift[i] = std::max(lift[i], lift[j] * smoothstepf(0.f, 1.5f, over));
        }
    stageAt_ = S;
    for (int i = 0; i < SLOTS; i++) {
        const SlotDef& def = V.slot[i];
        Form f = el_[i].cur;
        const Act& act = V.act[i];
        const bool acts = act.s > 0.f && S > 0.0005f;
        if (!f.on && !acts) continue;
        // its own pace in the approach
        auto r = [&](int n) { return (float)(splitmix64(seed_ * 0x9E3779B97F4A7C15ull + (uint64_t)(i * 16 + n)) >> 40) * (1.f / 16777216.f); };
        const float late = 0.16f * r(0), L = S <= 0.f ? 0.f : S >= 1.f ? 1.f : smoothstepf(late, late + 0.84f, S);
        if (acts && !f.on) {
            const Form to = place(act.x, act.y, act.s, act.s2, act.roll, false);
            f = parked(i, to);
            f.col = colorOf(V, act.back);
        }
        if (dropIs() == 2 && S > 0.0005f) // (its own color, kept whatever the composition under it)
            for (int n = 3; n >= 0; n--)
                for (const Put& q : V.comp[n].p) if (q.s > 0.f && q.slot == i) f.col = lerp(f.col, colorOf(V, q.col), S > FULL ? 1.f : L);
        if (def.kind == DISC) f.s2 = f.s;
        float x = f.x, y = f.y, z = def.h, s = f.s, s2 = f.s2, rot = f.rot + quadTurn_ * (def.kind == BOX && f.s > 8.f ? 0.f : 1.f);
        z += lift[i];
        vec3 front = f.col, back = f.col;
        M3 lie = rotZ(0.f);
        bool hidden = false; // its first color changes once it faces away from us
        if (turns[i]) {
            const Element& e = el_[i];
            const float k = e.snap ? smoothstepf(0.f, 0.8f, e.t) : ease(e.t);
            front = e.from.col;
            back = e.to.col;
            lie = rotAxis(def.kind == BOX ? vec3(1.f, 0.f, 0.f) : vec3(0.f, 1.f, 0.f), PI * k);
        }
        if (dropIs() == 1 && s < 20.f && !isRound(def.kind)) rot += swing_ * (x < 0.f ? 1.f : -1.f);
        M3 R = mul(rotZ(rot), lie);
        if (S > 0.0005f) {
            if (act.s <= 0.f) { // not in the set piece: it slides away under the strip
                const Form p = parked(i, f);
                x = lerpf(x, p.x, L); y = lerpf(y, p.y, L); s = lerpf(s, p.s, L);
                if (L >= 1.f) continue;
            } else {
                const Form p = place(act.x, act.y, act.s, act.s2, act.roll, false);
                x = lerpf(x, p.x, L); y = lerpf(y, p.y, L); s = lerpf(s, p.s, L);
                s2 = lerpf(s2, def.kind == DISC ? p.s : p.s2, L);
                const float period = act.s > 20.f ? PI : isRound(def.kind) ? 1e-3f : TAU;
                const float rr = isRound(def.kind) ? 0.f : rot + std::remainder(p.rot - rot, period) * L;
                const double t = dropBeat_;
                // (half a turn every `period` beats, resting a little on the bars)
                const float phase = act.x * 0.5f + act.y * 0.0f; // (the layers of one form swing as one)
                const float ph = act.spin ? act.mid * RAD + PI * stepTurn((float)(t / act.period)) :
                                            (act.mid + act.reach * std::sin((float)(t / act.period) * TAU + phase)) * RAD;
                const float t2 = (float)t * 0.5f + (r(5) < 0.5f ? 0.5f : 0.f), lean = act.mid * 0.5f * RAD;
                const float ph2 = lean + PI * (std::floor(t2) + strike((t2 - std::floor(t2)) * 2.6f));
                const bool rod = def.kind == BOX && act.s2 < 0.3f && act.reach == 0.f;
                const float over = rod ? 0.f : PI; // turned over on the way up
                // (its whole turns counted when it is still or fully there, so that it passes its edge on the way)
                if (rod) whole_[i] = 0.f;
                else if (S > FULL || S < 0.002f) whole_[i] = TAU * std::floor((over + (dropIs() == 2 ? ph2 : ph) - 0.7f * PI) / TAU);
                const float a = L * (over + (dropIs() == 2 && !rod ? ph2 : ph) - whole_[i]);
                float ax = act.axis * RAD;
                if (upright_) ax = -0.5f * PI - ax;
                R = mul(rotAxis(vec3(std::cos(ax), std::sin(ax), 0.f), a), mul(rotZ(rr), lie));
                z = lerpf(z, act.z + (rod ? 0.f : 0.3f * std::sin((float)(t * PI / 8.0) + phase)), L);
                // the sides change color while they face away
                if (a > PI || S > FULL) front = colorOf(V, act.front);
                else if (a > 0.25f * PI) hidden = !rod && !V.clear;
                if (!turns[i] || L > 0.2f) back = colorOf(V, act.back);
                if (dropIs() == 2) { front = back = f.col; hidden = false; }
                else if (rod || V.clear) front = back = lerp(f.col, colorOf(V, act.back), L);
            }
        }
        if (s <= 0.02f) continue;
        if (hop_ < 1.f) {
            z += 0.7f * std::sin(PI * hop_) * (0.6f + 0.4f * r(8));
            const float p = r(9) * PI;
            R = mul(rotAxis(vec3(std::cos(p), std::sin(p), 0.f), 0.5f * std::sin(TAU * hop_) * (r(10) - 0.5f)), R);
        }
        float alpha = 1.f;
        // the setup: each card is laid onto the sheet in turn, coming down tilted from above it; the teardown: they are
        // lifted off it in turn, tilting away
        {
            const float in = ease((setup_ - 0.04f - 0.4f * r(11)) / 0.26f), out = ease((teardown_ - 0.3f - 0.42f * r(11)) / 0.26f);
            const float off = (1.f - in) + out;
            if (off > 0.f) {
                const float p = r(12) * TAU;
                R = mul(rotAxis(vec3(std::cos(p), std::sin(p), 0.f), (r(13) < 0.5f ? -0.7f : 0.7f) * off), R);
                z += off * (5.f + 4.f * r(14));
                alpha = smoothstepf(0.f, 0.45f, in) * (1.f - smoothstepf(0.4f, 1.f, out));
            }
        }
        // risen toward the eye it keeps its place and its size on screen
        const float sc = (D - z) / D;
        Card k{};
        const float grow = (def.kind == DISC && s < 1.f ? 1.f + 0.25f * kickShown_ : 1.f) * (s < 20.f ? 1.f + 0.11f * punch_ : 1.f); // the dots swell with the kicks
        k.hx = s * sc * grow;
        k.hy = (def.kind == BOX || def.kind == TRI ? s2 : s) * sc * grow;
        k.kind = def.kind == BOX ? K_BOX : def.kind == TRI ? K_TRI : K_DISC;
        k.p3 = def.kind == HALF ? 0.5f * PI : def.kind == QUARTER ? 0.25f * PI : 4.f;
        if (def.kind == RING) k.p1 = std::max(0.f, k.hx - s2 * sc * (1.f + 0.4f * kickShown_));
        k.front = front;
        k.back = back;
        k.a = alpha;
        k.seed = (float)(i + 1);
        k.lift = L;
        k.c = vec3(viewC_.x + (x - viewC_.x) * sc, viewC_.y + (y - viewC_.y) * sc, z);
        std::memcpy(k.R, R.m, sizeof(k.R));
        if (hidden && dot(vec3(R.m[6], R.m[7], R.m[8]), eye_ - k.c) < 0.f) k.front = colorOf(V, act.front);
        cards_.push_back(k);
    }
    // drawn from the lowest up: each one's shadow falls on the sheet and on the cards under it
    std::stable_sort(cards_.begin(), cards_.end(), [](const Card& a, const Card& b) { return a.c.z < b.c.z; });
}

void BauhausUniverse::setLight(GLuint p) {
    set3f(p, "uLight", lamp_);
    set3f(p, "uSpotDir", spotDir_);
    set4f(p, "uLit", lit_[0], lit_[1], lit_[2], lit_[3]);
}

// The cards that throw a shadow in the drop (the ground's own disc is not one of them).
void BauhausUniverse::setOccluders(GLuint p) {
    float C[16 * 4], R[16 * 9], H[16 * 4], K[16 * 4], T[16 * 4];
    const bool clear = LOOKS[variant_].clear;
    int n = 0;
    for (const Card& k : cards_) {
        if (k.seed < 0.f || n >= 16) continue;
        const float c[4] = {k.c.x, k.c.y, k.c.z, 0.f}, h[4] = {k.hx, k.hy, std::hypot(k.hx, k.kind == K_DISC ? 0.f : k.hy), k.a}, d[4] = {(float)k.kind, k.p1, k.p2, k.p3};
        const vec3 t = clear ? lerp(k.back, vec3(1.f), 0.35f) : vec3(0.34f, 0.3f, 0.36f);
        const float tt[4] = {t.x, t.y, t.z, clear ? 1.f : 0.f};
        std::memcpy(T + n * 4, tt, sizeof(tt));
        std::memcpy(C + n * 4, c, sizeof(c));
        std::memcpy(H + n * 4, h, sizeof(h));
        std::memcpy(K + n * 4, d, sizeof(d));
        std::memcpy(R + n * 9, k.R, sizeof(k.R));
        n++;
    }
    set1i(p, "uOn", n);
    set1f(p, "uLr", lightR_);
    if (!n) return;
    glUniform4fv(ugl::U(p, "uOC"), n, C);
    glUniformMatrix3fv(ugl::U(p, "uOR"), n, GL_FALSE, R);
    glUniform4fv(ugl::U(p, "uOH"), n, H);
    glUniform4fv(ugl::U(p, "uOK"), n, K);
    glUniform4fv(ugl::U(p, "uOT"), n, T);
}

// The poster (into posterT_, its alpha the forms): each card from the lowest up, its shadow multiplying what lies under it
// (on a plane just under the card), then the card itself, ray-cast in its box. Lifted off the sheet, the cards throw their
// shadows from the lamp instead (shadowAt), on the ground and on one another.
void BauhausUniverse::drawPoster() {
    const Look& V = LOOKS[variant_];
    const bool dark = ugl::luma(hex(V.sheet)) < 0.4f;
    const vec3 shade = dark ? vec3(0.4f, 0.4f, 0.42f) : vec3(0.42f, 0.4f, 0.47f);
    const float grain = 1.f - saturate(bridge_.amount), pad = 2.5f / unitPx_;
    const float stage = smoothstepf(0.f, 0.5f, move_.s);
    auto cardUniforms = [&](GLuint p, const Card& k, float th) {
        set3f(p, "uC", k.c);
        glUniformMatrix3fv(ugl::U(p, "uR"), 1, GL_FALSE, k.R);
        set3f(p, "uHalf", vec3(k.hx, k.hy, th));
        set4f(p, "uKind", (float)k.kind, k.p1, k.p2, k.p3);
    };
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, pulp_);
    glUseProgram(progShadow_);
    setLight(progShadow_);
    ugl::setMat(progShadow_, "uVP", vp3_);
    set1f(progShadow_, "uLr", lightR_);
    set3f(progShadow_, "uShade", shade);
    glUseProgram(progCard_);
    setLight(progCard_);
    ugl::setMat(progCard_, "uVP", vp3_);
    set3f(progCard_, "uEye", eye_);
    set1f(progCard_, "uPad", pad);
    set1f(progCard_, "uTex", grain);
    set1i(progCard_, "uPulp", 0);
    if (stage > 0.f) setOccluders(progCard_);

    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glCullFace(GL_FRONT);
    int occ = 0;
    auto light = [&] { // the ground under the lamp: its pool, the shadows
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ZERO, GL_ONE);
        glUseProgram(progSheet_);
        setLight(progSheet_);
        setOccluders(progSheet_);
        set2f(progSheet_, "uRes", (float)width_, (float)height_);
        set2f(progSheet_, "uViewC", viewC_.x, viewC_.y);
        set1f(progSheet_, "uUnitPx", unitPx_);
        set1f(progSheet_, "uCross", stage);
        const float l[8] = {lines_[0].x, lines_[0].y, lines_[0].z, lines_[0].w, lines_[1].x, lines_[1].y, lines_[1].z, lines_[1].w};
        glUniform4fv(ugl::U(progSheet_, "uLines"), 2, l);
        ugl::drawFullscreen();
        glEnable(GL_DEPTH_TEST);
    };
    if (dropIs() && stage > 0.f) light();
    for (const Card& k : cards_) {
        const bool ground = k.seed < 0.f;
        const float th = ground ? 0.02f : 0.02f + 0.05f * k.lift;
        if (!ground || k.hx < 60.f) {
            // where its shadow falls: its box's corners seen from the light on the plane under it
            const M3 R = M3::of(k.R);
            vec3 pts[8];
            float zmin = 1e9f, zmax = -1e9f;
            for (int i = 0; i < 8; i++) {
                const vec3 l((i & 1) ? k.hx : -k.hx, (i & 2) ? k.hy : -k.hy, (i & 4) ? th : -th);
                pts[i] = k.c + R * l;
                zmin = std::min(zmin, pts[i].z);
                zmax = std::max(zmax, pts[i].z);
            }
            const float flat = ground ? 1.f : 1.f - stage;
            const float zq = std::clamp(zmin - 0.012f, 0.0005f, 0.6f);
            if (zmax < lamp_.z - 0.3f && flat > 0.01f) {
                float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
                for (const vec3& p : pts) {
                    const float s = (zq - lamp_.z) / (p.z - lamp_.z);
                    const vec3 q = lamp_ + (p - lamp_) * s;
                    x0 = std::min({x0, q.x, p.x}); x1 = std::max({x1, q.x, p.x});
                    y0 = std::min({y0, q.y, p.y}); y1 = std::max({y1, q.y, p.y});
                }
                const float gap = std::max(0.f, k.c.z - zq);
                const float m = 0.15f + std::min(gap, 2.f) * 0.8f + lightR_ * gap / std::max(0.5f, length(lamp_ - k.c));
                glDepthMask(GL_FALSE);
                glDisable(GL_CULL_FACE);
                glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ZERO, GL_ONE);
                glUseProgram(progShadow_);
                cardUniforms(progShadow_, k, th);
                set4f(progShadow_, "uRect", x0 - m, y0 - m, x1 + m, y1 + m);
                set1f(progShadow_, "uZq", zq);
                const float a = k.a * flat * (V.clear && !ground ? 0.12f : 1.f);
                set2f(progShadow_, "uStrength", 0.62f * a, 0.36f * a);
                glBindVertexArray(quadVao_);
                glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
            }
        }
        const bool clear = V.clear && !ground;
        glDepthMask(clear ? GL_FALSE : GL_TRUE);
        glEnable(GL_CULL_FACE);
        if (ground) glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); // (the ground is no form: the alpha is kept)
        else if (clear) glBlendFuncSeparate(GL_DST_COLOR, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        else glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(progCard_);
        cardUniforms(progCard_, k, th);
        const vec3 gel = lerp(k.front, vec3(1.f), 0.14f); // (over the sheet it keeps its color, the sheet not all white)
        const vec3 cf = clear ? gel * std::min(1.12f, 1.f / std::max({gel.x, gel.y, gel.z, 0.01f})) : k.front, cb = clear ? cf : k.back;
        set4f(progCard_, "uCol", cf.x, cf.y, cf.z, k.a);
        set3f(progCard_, "uBack", cb);
        set3f(progCard_, "uEdge", dark ? lerp(k.back, vec3(0.8f), 0.25f) : lerp(k.back, vec3(1.f), 0.45f));
        set1f(progCard_, "uSeed", k.seed);
        set1f(progCard_, "uCross", ground ? 0.f : stage * (V.clear ? 0.4f : 1.f));
        set1i(progCard_, "uSelf", ground ? -1 : occ);
        if (!ground) occ++;
        glBindVertexArray(cubeVao_);
        glDrawArrays(GL_TRIANGLES, 0, 36);
        if (ground) { light(); glEnable(GL_CULL_FACE); }
    }
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}


// =====================================================================================================
// The board
// =====================================================================================================


vec3 BauhausUniverse::pieceColor(int type) const {
    const Look& V = LOOKS[variant_];
    vec3 c = hex(V.piece[std::clamp(type, 0, 6)]);
    // on the photogram's dark ground the darkest piece turns pale
    if (slow_ > 0.001f && ugl::luma(c) < 0.2f) c = lerp(c, vec3(0.78f, 0.77f, 0.74f), smoothstepf(0.f, 1.f, slow_));
    return c;
}

// One cell of a piece: a square of its paper, inset by the gutter on the sides it does not share with its piece, its
// outline the piece's; bounds snapped to pixels so the cells of a piece meet without
// a seam. mask bits: 1 left, 2 right, 4 below, 8 above, 16 below-left, 32 below-right, 64 above-left, 128 above-right.
// round > 0 turns a lone cell toward a disc.
void BauhausUniverse::drawCell(float x, float y, float half, int m, const vec3& c, float a, float round, const float* clip) {
    vec2 p0 = px(x - half, y + half), p1 = px(x + half, y - half);
    p0 = vec2{std::round(p0.x), std::round(p0.y)};
    p1 = vec2{std::round(p1.x), std::round(p1.y)};
    const float g = std::max(1.f, std::round(GAP * half * 2.f * unitPx_));
    if (round > 0.f) {
        const float h = 0.5f * (p1.x - p0.x) - g;
        shape(K_BOX, 0.5f * (p0.x + p1.x), 0.5f * (p0.y + p1.y), h, h, 0.f, c, a, round * h, 0.f, 0.f, clip);
        return;
    }
    shape(K_CELL, 0.5f * (p0.x + p1.x), 0.5f * (p0.y + p1.y), 0.5f * (p1.x - p0.x), 0.5f * (p1.y - p0.y), 0.f, c, a, (float)m, g, 0.f, clip);
}

void BauhausUniverse::drawBoard(const Game& g) {
    const float br = saturate(bridge_.amount);
    const vec3 bInk = ugl::toSrgb(bridge_.ink);
    const float bk = smoothstepf(0.f, 1.f, br);
    auto tone = [&](const vec3& c) { return lerp(c, bInk, bk); };
    auto mask8 = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };

    // the well: a fine frame of ink, open at the top, a heavier baseline
    {
        const float th = std::max(1.f, std::round(height_ / 1080.f * 2.f));
        const vec3 c = tone(ink_);
        const vec2 a = px(-5.f, 10.f), b = px(5.f, -10.f);
        const float al = 0.7f * (1.f - 0.6f * br);
        const float L = std::round(a.x), R = std::round(b.x), B = std::round(b.y);
        rectPx(L - 2.f * th, a.y, L - th, B + th, c, al);
        rectPx(R + th, a.y, R + 2.f * th, B + th, c, al);
        rectPx(L - 2.f * th, B + th, R + 2.f * th, B + 4.f * th, c, al);
    }

    // the ghost: the piece's cells as fine outlined squares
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
            const float th = std::max(1.f, std::round(height_ / 1080.f * 2.f));
            const vec3 c = tone(lerp(ground_, ink_, 0.5f));
            for (auto& cc : gc) {
                if (cc[1] < Game::HIDDEN) continue;
                const vec3 w = layout::cellPos((float)cc[0], (float)cc[1]);
                const vec2 p0 = px(w.x - 0.5f + GAP, w.y + 0.5f - GAP), p1 = px(w.x + 0.5f - GAP, w.y - 0.5f + GAP);
                const float L = std::round(p0.x), T = std::round(p0.y), R = std::round(p1.x), B = std::round(p1.y);
                if (!in(cc[0] - 1, cc[1])) rectPx(L, T, L + th, B, c, 1.f);
                if (!in(cc[0] + 1, cc[1])) rectPx(R - th, T, R, B, c, 1.f);
                if (!in(cc[0], cc[1] - 1)) rectPx(L, T, R, T + th, c, 1.f);
                if (!in(cc[0], cc[1] + 1)) rectPx(L, B - th, R, B, c, 1.f);
            }
        }
    }

    // locked pieces
    for (int y = Game::HIDDEN; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            auto same = [&](int nx, int ny) {
                if (nx < 0 || nx >= Game::W || ny < Game::HIDDEN || ny >= Game::H) return false;
                if (std::fabs(g.rowOffset(ny) - off) > 0.02f) return false;
                if (ids_[y][x] && ids_[ny][nx]) return ids_[ny][nx] == ids_[y][x];
                return false;
            };
            const vec3 p = layout::cellPos((float)x, y - off);
            drawCell(p.x, p.y, 0.5f, mask8(x, y, same), tone(pieceColor(c.type)), 1.f);
        }

    // cleared rows: the cells round into discs and slide out sideways, clipped at the well's edges
    {
        const vec2 a = px(-5.f, 10.f), b = px(5.f, -10.f);
        const float clip[4] = {std::round(a.x), -1e5f, std::round(b.x), 1e5f};
        for (const Wipe& w : wipes_) {
            if (w.t < w.delay) {
                for (int x = 0; x < Game::W; x++) {
                    if (w.type[x] < 0) continue;
                    const vec3 p = layout::cellPos((float)x, 0.f);
                    drawCell(p.x, w.y, 0.5f, w.mask[x], tone(pieceColor(w.type[x])), 1.f);
                }
                continue;
            }
            const float k = saturate((w.t - w.delay) / WIPE_S);
            const float dx = w.dir * (k * k) * 10.5f;
            const float round = smoothstepf(0.f, 0.45f, k);
            for (int x = 0; x < Game::W; x++) {
                if (w.type[x] < 0) continue;
                const vec3 p = layout::cellPos((float)x, 0.f);
                drawCell(p.x + dx, w.y, 0.5f - 0.08f * round, 0, tone(pieceColor(w.type[x])), 1.f, round, clip);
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
        // whole from the moment it spawns: the well is open at the top, so cells still in the hidden rows show above it
            for (auto& c : cells) {
                if (c[1] < 0) continue;
                const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
                drawCell(w.x, w.y, 0.5f, mask8(c[0], c[1], in), tone(pieceColor(p.type)), 1.f);
            }
    }

    // the hard drop's bar at the contact
    if (lockLine_ > 0.f) {
        const float k = 1.f - lockLine_;
        const float cx = 0.5f * (lockX0_ + lockX1_), hw = (0.5f * (lockX1_ - lockX0_) + 0.3f) * (1.f - ease(k));
        const float th = std::max(1.f, height_ / 1080.f * 3.f);
        const vec2 a = px(cx - hw, lockY_), b = px(cx + hw, lockY_);
        rectPx(a.x, a.y + th * 0.5f, b.x, a.y + 1.5f * th, tone(ink_), 0.9f);
    }

    // previews: small flat pieces in the HUD columns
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
        for (const auto& c : cells) {
            const float x = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, y = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            drawCell(x, y, 0.5f * sc, mask8(c[0], c[1], in), tone(pieceColor(type)), alpha);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
    flushShapes();
}


// =====================================================================================================
// The HUD
// =====================================================================================================


namespace {
// Outfit's cap heights (em): the HUD's sizes are cap heights.
constexpr float CAP_MED = 0.556f, CAP_LIGHT = 0.546f;
// A label's or the section's small form before it: its size (cap height of the line) and its drop from the anchor.
float hudCap(const HudText& h) { return h.scale * 12.f * (h.role == HUD_SECTION ? 0.6f : 0.46f); }
} // namespace

// The panels and the small forms before the section (a disc in the signature color) and each label (a square, a
// disc, a triangle in the primaries), placed by the lines as the host letters them (hudLine).
void BauhausUniverse::drawHud(const Frame& f) {
    const Look& V = LOOKS[variant_];
    const vec3 ground = ground_, accent = hex(V.pal[V.accent]);
    const float vis = 1.f - smoothstepf(0.3f, 0.8f, bridge_.amount);

    if (!f.panels.empty() && !bare_) {
        for (const HudRect& r : f.panels) {
            const vec3 c = r.custom ? r.color : r.accent ? accent : ground;
            rectPx(r.x, r.y, r.x + r.w, r.y + r.h, c, std::min(1.f, r.alpha));
        }
        flushShapes();
    }

    int labelIdx = 0;
    for (size_t i = 0; f.hudBoxes && i < f.hud.size() && i < f.hudBoxes->size(); i++) {
        const HudText& h = f.hud[i];
        if (h.alpha <= 0.01f || h.text.empty()) continue;
        const vec4& box = (*f.hudBoxes)[i]; // its left end, its cap line
        const float cap = hudCap(h), alpha = saturate(h.alpha) * vis;
        if (h.role == HUD_SECTION) {
            const float a = saturate(0.4f + h.alpha * 1.5f) * vis;
            shape(K_DISC, box.x - cap * 0.75f, box.y + cap * 0.62f, cap * 0.32f, cap * 0.32f, 0.f, accent, a, 0.f, 0.f, 4.f);
        } else if (h.role == HUD_LABEL) {
            // a square, a disc, a triangle in turn
            const float a = saturate(alpha * 1.3f) * 0.85f;
            const int k = labelIdx++ % 3;
            const vec3 fc = hex(V.pal[k]);
            const float bx = box.x - cap * 0.95f, by = box.y + cap * 0.55f, r = cap * 0.36f;
            if (k == 0) shape(K_BOX, bx, by, r, r, 0.f, fc, a);
            else if (k == 1) shape(K_DISC, bx, by, r * 1.1f, r * 1.1f, 0.f, fc, a, 0.f, 0.f, 4.f);
            else shape(K_TRI, bx, by, r * 1.15f, r, 0.f, fc, a, 0.f);
        }
    }
    flushShapes();
}

// Outfit on the paper, lowercase in the Bauhaus manner: labels light and spaced, values medium, the section in the
// signature color; plain ink, no effect (print on paper). The sizes are cap heights, the spacing in caps.
void BauhausUniverse::hudLine(const HudText& h, text::Line& out) {
    const Look& V = LOOKS[variant_];
    text::Font* med = text::font(FONT_MED);
    text::Font* light = text::font(FONT_LIGHT);
    const float s = height_ / 1080.f, base = h.scale * 12.f;
    const vec3 ink = ink_, accent = hex(V.pal[V.accent]);
    const float vis = 1.f - smoothstepf(0.3f, 0.8f, bridge_.amount);
    const float alpha = saturate(h.alpha) * vis;
    // a run: its cap height in pixels and its spacing in caps, its cap line moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float cap, float track, const vec3& c, float a, float dy = 0.f) {
        const float capEm = f == med ? CAP_MED : CAP_LIGHT;
        out.add(t, f, cap / capEm, c, track * capEm, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_UNIVERSE: put(light, text::lower(h.text), base * 0.55f, 0.06f, ink, saturate(0.35f + h.alpha * 1.4f) * vis, base * 0.1f); break;
    case HUD_SECTION: put(med, text::lower(h.text), hudCap(h), 0.04f, accent, saturate(0.4f + h.alpha * 1.5f) * vis, base * 0.05f); break;
    case HUD_TITLE: put(med, text::lower(h.text), base * 0.62f, 0.f, ink, saturate(h.alpha * 1.6f) * vis, base * 0.02f); break;
    case HUD_INFO: put(light, text::lower(h.text), base * 0.5f, 0.05f, ink, saturate(alpha * 1.3f) * 0.85f, base * 0.1f); break;
    case HUD_LABEL: put(light, text::lower(h.text), hudCap(h), 0.16f, ink, saturate(alpha * 1.3f) * 0.85f, base * 0.12f); break;
    case HUD_VALUE: put(med, h.text, base * 0.64f, 0.f, ink, alpha, base * 0.02f); break;
    case HUD_NOTICE: put(med, text::lower(h.text), base * 0.55f, 0.02f, accent, alpha); break;
    case HUD_KEY: put(med, h.text, base * 0.55f, 0.f, ink, alpha); break;
    case HUD_TOAST: put(med, text::lower(h.text), base * 0.74f, 0.f, ink, alpha, -base * 0.05f); break;
    case HUD_TOAST_SUB: put(light, h.text, base * 0.5f, 0.04f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(med, text::lower(h.text), base * 0.62f, 0.f, ink, alpha);
        else put(light, h.text, base * 0.5f, 0.03f, h.accent ? accent : ink, alpha);
        break;
    default: put(light, h.text, base * 0.5f, 0.02f, h.accent ? accent : ink, alpha); break;
    }
}


// The accent of the lines out on the poster follows its ground in a drop.
HudInk BauhausUniverse::hudInk(const HudText& h) {
    const Look& V = LOOKS[variant_];
    HudInk o = Universe::hudInk(h);
    const vec2 a = px(-STRIP_W, -STRIP_W), b = px(STRIP_W, STRIP_W);
    const bool out = upright_ ? h.y < b.y || h.y > a.y : (h.x >= 0.f && h.x < a.x);
    if (out) o.accent = lerp(o.accent, hex(V.stageAccent), smoothstepf(0.5f, 0.9f, move_.s));
    return o;
}

// =====================================================================================================
// Frame
// =====================================================================================================

void BauhausUniverse::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    const Look& V = LOOKS[variant_];
    bare_ = f.bare;
    setup_ = f.setup;
    teardown_ = f.teardown;
    if (!bare_) syncIds(game); // the world alone: the pieces' ids kept for the whole frame
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.5f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !bare_) {
        if (!game.over()) {
            overT_ = -1.f;
            wipes_.erase(std::remove_if(wipes_.begin(), wipes_.end(), [](const Wipe& w) { return w.delay > 0.f; }), wipes_.end());
        } else overT_ += dt;
    }
    time_ += dt;
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const double beat = music.hasSong ? music.beat : time_ * 2.0;

    // ---- The paper and the ink: slow motion turns the sheet into a photogram (a dark ground, pale forms).
    {
        const float sn = smoothstepf(0.f, 1.f, slow_);
        ground_ = lerp(paperOf(V), vec3(0.075f, 0.075f, 0.08f), sn);
        ink_ = lerp(hex(V.ink), vec3(0.9f, 0.89f, 0.86f), sn);
    }

    // ---- The drop: the stage set ahead, there on the hit.
    if (!f.paused && dt > 0.f) {
        const bool drop = overT_ < 0.f && teardown_ <= 0.f && (music.hasSong ? music.inDrop : dropMode_);
        MusicState heard = music; // (off at the hit, at a stroke: nothing ahead of it)
        if (dropIs()) { heard.toDrop = -1.f; move_.spring = 13.f; move_.back = 1.4f; }
        const bool strikes = drop && !struck_;
        struck_ = drop;
        hit_ = hit_ || strikes;
        const bool started = move_.move(drop && dropIs() != 1, heard, overT_ < 0.f && teardown_ <= 0.f, dt);
        if (started) dropBeat_ = 0.0;
        if (move_.s > 0.f) dropBeat_ += std::clamp(beat - lastBeat_, 0.0, 0.5) * (double)lerpf(1.f, 0.4f, slow_);
    }

    // ---- The bar grid: the composition's changes, the dots stepping every two beats.
    {
        const long bar = (long)std::floor(beat / 4.0), step = (long)std::floor(beat / 2.0);
        const float barS = 4.f * 60.f / (music.hasSong ? std::max(40.f, music.bpm) : 120.f);
        const float dur = std::clamp(barS * 0.8f, 1.2f, 2.4f);
        if (bar_ <= -1000) compose(bar, 0.f, true);
        else if (dropIs() == 1 && struck_) { if (hit_ || bar != bar_) compose(bar, std::min(0.62f, 0.34f * barS), false, true); }
        else if (move_.s > FULL) { // unseen under the stage: it will fold back onto another composition
            if (bar != bar_) compose(bar, 0.f, true);
        } else if (move_.s <= 0.f && overT_ < 0.f && !f.paused) {
            // a change (of composition, of level) waits for the forms to be down; a bar's notch comes with the bar
            const bool change = level_ != shownLevel_ || (long)std::floor((double)bar / 8) * 8 + 8 != era_;
            if (change ? settled() : bar != bar_) compose(bar, dur, false);
        }
        if (step != step_) {
            step_ = step;
            if (level_ >= 1 && !f.paused && overT_ < 0.f)
                for (const Put& p : V.comp[comp_ & 3].p) {
                    if (!p.beat || p.s <= 0.f || p.lvl > level_ || !el_[p.slot].to.on || el_[p.slot].t < 1.f) continue;
                    // along the nearest bar's axis, there and back over four steps
                    float ang = 0.f;
                    for (const Put& q : V.comp[comp_ & 3].p)
                        if (q.s > 20.f) { ang = q.rot * RAD; break; }
                    const int k = (int)(((step % 4) + 4) % 4);
                    const float d = p.slide * (k == 0 ? 0.f : k == 2 ? 2.f : 1.f);
                    Form t = place(p.x - std::copysign(d, p.x) * std::cos(ang) * -1.f, p.y + std::copysign(d, p.x) * std::sin(ang), p.s, p.s2, p.rot, comp_ >= 4);
                    t.col = el_[p.slot].to.col;
                    setTarget(p.slot, t, std::min(0.9f, barS * 0.45f), 0.f, false);
                }
        }
    }
    hit_ = false;
    { // the drop's beats: every form swells on each, and swings the other way
        const float on = dropIs() && struck_ ? 1.f : 0.f, since = (float)(beat - std::floor(beat));
        punch_ = on * std::exp(-since * 4.5f);
        const float to = on * (((long)std::floor(beat) & 1) ? 0.17f : -0.17f);
        swing_ = approach(swing_, to, 15.f, dt);
    }
    lastBeat_ = beat;
    updateElements(dt);
    {
        quadTurn_ = approach(quadTurn_, quadTurnTo_, 3.f, dt);
        const float kick = std::max(music.kick, kickIn_), wp = smoothstepf(1.2f, 2.f, lv_);
        kickIn_ = approach(kickIn_, 0.f, 6.f, dt);
        kickShown_ = std::max(kickShown_ * std::exp(-dt * 6.f), kick * wp);
        hop_ = std::min(1.f, hop_ + dt / 0.8f);
    }
    // ---- The light: a far sun from the upper left (swaying slowly); over the drop's stage a lamp, a turn every eight
    // bars, low enough that the shadows stretch and sweep the ground.
    {
        const float Ld = move_.s, az = 2.25f + 0.12f * std::sin(time_ * 0.05f);
        const vec3 sunDir = normalize(vec3(std::cos(az), std::sin(az), 1.0f));
        const vec3 C(viewC_.x, viewC_.y, 0.f), sun = C + sunDir * 160.f;
        const float th = 2.25f - (float)(dropBeat_ * TAU / 32.0);
        const vec3 spot = C + vec3(11.f * std::cos(th), 11.f * std::sin(th), 27.f);
        lamp_ = lerp(sun, spot, Ld);
        lightR_ = lerpf(50.f, 1.3f, smoothstepf(0.f, 0.6f, Ld));
        spotDir_ = normalize(C - spot);
        const float amb = 0.5f, dif = 0.6f;
        lit_[0] = lerpf(amb, 0.62f, Ld);
        lit_[1] = lerpf(dif, 0.52f, Ld);
        lit_[2] = amb + dif * sunDir.z;
        lit_[3] = Ld * 0.35f;
    }
    lockLine_ = std::max(0.f, lockLine_ - dt / 0.28f);
    for (Wipe& w : wipes_) w.t += dt;
    wipes_.erase(std::remove_if(wipes_.begin(), wipes_.end(), [](const Wipe& w) { return w.t > w.delay + WIPE_S; }), wipes_.end());

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    // ---- Where the corner lines are (the last ones seen).
    for (int k = 0; k < 2; k++) {
        vec4 b{1e5f, 1e5f, -1e5f, -1e5f};
        for (size_t i = 0; f.hudBoxes && i < f.hud.size() && i < f.hudBoxes->size(); i++) {
            const HudText& h = f.hud[i];
            const vec4& r = (*f.hudBoxes)[i];
            if (h.text.empty() || (h.role != HUD_TITLE && h.role != HUD_INFO && h.role != HUD_SECTION && h.role != HUD_UNIVERSE)) continue;
            if ((r.y > 0.5f * height_) != (k == 1)) continue;
            const float cx = viewC_.x - 0.5f * width_ / unitPx_, cy = viewC_.y - 0.5f * height_ / unitPx_;
            b = vec4{std::min(b.x, cx + r.x / unitPx_), std::min(b.y, cy + (height_ - r.w) / unitPx_),
                     std::max(b.z, cx + r.z / unitPx_), std::max(b.w, cy + (height_ - r.y) / unitPx_)};
        }
        if (b.z > b.x) lines_[k] = b;
    }

    // ---- The poster.
    buildCards();
    posterT_.bind();
    const vec3 sheet = hex(V.sheet);
    glClearColor(sheet.x, sheet.y, sheet.z, 0.f);
    glClearDepth(1.0);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    drawPoster();

    // ---- On screen: its paper, the game's band.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glDisable(GL_BLEND);
    glUseProgram(progComp_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, pulp_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, posterT_.tex);
    set1i(progComp_, "uPoster", 0);
    set1i(progComp_, "uPulp", 1);
    set2f(progComp_, "uRes", (float)width_, (float)height_);
    set3f(progComp_, "uGround", ground_);
    set1f(progComp_, "uSheetL", lerpf(ugl::luma(sheet), ugl::luma(hex(V.stage)), smoothstepf(0.5f, 1.f, move_.s)));
    set1f(progComp_, "uSlow", smoothstepf(0.f, 1.f, slow_));
    set2f(progComp_, "uViewC", viewC_.x, viewC_.y);
    set1f(progComp_, "uUnitPx", unitPx_);
    set1f(progComp_, "uGrain", 1.f - saturate(bridge_.amount));
    // a long title (or the universe's name on a narrow screen) running on over the band: its corner cut out for it
    if (!bare_) {
        float want[2] = {-STRIP_W, -STRIP_W};
        const float x0 = px(-STRIP_W, 0.f).x, pad = 0.35f;
        for (size_t i = 0; f.hudBoxes && !upright_ && i < f.hud.size() && i < f.hudBoxes->size(); i++) {
            const HudText& h = f.hud[i];
            const vec4& b = (*f.hudBoxes)[i];
            if (h.text.empty() || (h.role != HUD_TITLE && h.role != HUD_INFO && h.role != HUD_SECTION && h.role != HUD_UNIVERSE)) continue;
            if (b.x > x0 || b.z < x0 - pad * unitPx_) continue;
            const float right = std::min(-5.4f, viewC_.x + (b.z - width_ * 0.5f) / unitPx_ + pad);
            const float top = viewC_.y + (height_ * 0.5f - b.y) / unitPx_ + pad, foot = viewC_.y + (height_ * 0.5f - b.w) / unitPx_ - pad;
            const int at = top > 0.f ? 0 : 1;
            if (right > want[at]) { want[at] = right; notch_[at * 2 + 1] = at ? top : foot; }
        }
        for (int i = 0; i < 2; i++) notch_[i * 2] = time_ < 0.2f ? want[i] : approach(notch_[i * 2], want[i], 4.f, dt);
    }
    glUseProgram(progComp_);
    set4f(progComp_, "uNotch", notch_[0], notch_[1], notch_[2], notch_[3]);
    set3f(progComp_, "uStrip", vec3(STRIP_W, upright_ ? 0.f : 1.f, bare_ ? 0.f : 1.f));
    ugl::drawFullscreen();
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
        if (d > 0.002f) rectPx(0, 0, (float)width_, (float)height_, ground_, d);
        if (f.fade < 0.999f) rectPx(0, 0, (float)width_, (float)height_, vec3(0.f), 1.f - saturate(f.fade));
        flushShapes();
    }
    drawHud(f);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// Registry
// =====================================================================================================

const UniverseEntry& universe_bauhaus() {
    static const UniverseEntry e{
        "BAUHAUS", "a Bauhaus poster: great discs, squares, wedges and bars cut out of thick colored paper, moving from one composition to the next; on the drop the sheet becomes a stage, the forms swinging over their sweeping shadows",
        [] { return std::unique_ptr<Universe>(new BauhausUniverse()); },
        // Graphic and clean, it suits most songs, rhythmic and bright ones best.
        [](const SongLook& l) { return 0.8f + 0.2f * l.density + 0.1f * l.brightness; },
        [] {
            std::vector<std::string> v;
            for (const Look& x : LOOKS) v.push_back(x.name);
            return v;
        }()};
    return e;
}

