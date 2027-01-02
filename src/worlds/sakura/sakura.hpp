#pragma once
// SAKURA: a landscape in ink and wash that scrolls by like a painted hand scroll (see sakura.cpp).
#include <memory>
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"

namespace sakura {

struct V2 {
    float x = 0, y = 0;
    V2() = default;
    V2(float a, float b) : x(a), y(b) {}
    V2 operator+(const V2& o) const { return {x + o.x, y + o.y}; }
    V2 operator-(const V2& o) const { return {x - o.x, y - o.y}; }
    V2 operator*(float s) const { return {x * s, y * s}; }
};
inline float len(const V2& v) { return std::hypot(v.x, v.y); }
inline V2 mix(const V2& a, const V2& b, float t) { return a + (b - a) * t; }
inline V2 polar(float a, float r = 1.f) { return {std::cos(a) * r, std::sin(a) * r}; }
using Pts = std::vector<V2>;

struct Dice {
    uint64_t s;
    explicit Dice(uint64_t seed) : s(splitmix64(seed ^ 0x5EEDull)) {}
    float u() { s = splitmix64(s + 0x9E37); return (float)(s >> 40) / 16777216.f; } // 0..1
    float in(float a, float b) { return a + (b - a) * u(); }
    float pm(float a = 1.f) { return in(-a, a); }
    int to(int n) { return std::min(n - 1, (int)(u() * (float)n)); }
};

// What is laid on the paper: three washes (green, earth, blue: they let the paper through and mix), two body colors
// (the blossom's rose, the gates' vermilion), and how much of what was there it hides.
struct Pig {
    float g = 0, e = 0, b = 0, rose = 0, red = 0, cover = 1;
    Pig operator*(float k) const { return {g * k, e * k, b * k, rose * k, red * k, cover}; }
};
inline Pig glaze(float g, float e, float b) { return {g, e, b, 0.f, 0.f, 0.f}; } // a wash over what is there
inline Pig mixed(const Pig& a, const Pig& b, float t) {
    return {lerpf(a.g, b.g, t), lerpf(a.e, b.e, t), lerpf(a.b, b.b, t), lerpf(a.rose, b.rose, t), lerpf(a.red, b.red, t), lerpf(a.cover, b.cover, t)};
}

// A drawing, painted once into two textures: the washes and how far they cover; the ink, the body colors, the whole's
// cover. Its box in units of the board, its own zero on the ground line.
struct Drawing {
    GLuint tex[2] = {0, 0};
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    std::vector<V2> at; // (places on it: where a tree may stand)
};

// The brush and the pen (brush.cpp): triangles gathered for a drawing, then painted into its textures.
class Brush {
public:
    enum Mode { OVER, ATOP, LIFT }; // laid over; only where something lies already; taken off again (to bare paper behind)
    bool init();
    void destroy();
    void begin(float x0, float y0, float x1, float y1, float ppu, uint64_t seed);
    Drawing end();
    void mode(Mode m);
    void fill(const Pts& p, const Pig& c, float edge = 1.f); // a shape (any outline), its edge a little denser
    void strip(const Pts& top, const Pts& bottom, const Pig& a, const Pig& b); // between two lines of as many points
    void blob(const V2& c, float rx, float ry, const Pig& k, float soft = 0.5f, float strength = 1.f, float turn = 0.f);
    void pen(const Pts& p, float w, int taper = 1, float dark = 1.f); // w: pixels at 1080 lines; taper: 0 even, 1 thin at both ends, 2 thinning out
    void line(const Pts& p, float w, const Pig& k, float soft = 1.f, float strength = 1.f); // a stroke of wash
    void ink(const Pts& l, const Pts& r); // solid ink between two lines
    void hatch(const V2& a0, const V2& a1, const V2& dir, int n, float w, float dark, float sag = 0.f); // strokes from along a0-a1, each by `dir`
    void sink(float y0, float y1, float upTo = 1.f); // the drawing dissolving into the mist, from y1 down to y0
    void shift(const V2& o); // what follows is drawn about there
    float thr = 0.f; // (a blossoming's drawing: when what is laid now comes out, 0..1, in the vermilion's place)
    bool bloom = false;
    Dice dice{1};
    float x0_ = 0, y0_ = 0, x1_ = 0, y1_ = 0, ppu_ = 45.f;

private:
    struct Vert { float x, y, u, v, p, q; uint8_t a[4], b[4]; };
    struct Batch { Mode mode; size_t to; };
    std::vector<Vert> v_;
    std::vector<Batch> batches_;
    Mode mode_ = OVER;
    V2 shift_;
    size_t shiftFrom_ = 0;
    GLuint prog_ = 0, vao_ = 0, vbo_ = 0, fbo_ = 0;
    uint64_t seed_ = 1;
    Vert vert(const Pig& k, float ink, float strength, int kind) const;
    void stroke(const Pts& p, float w, int taper, const Vert& t, float soft);
};

Pts curve(const Pts& p, int n = 6);          // a line through the points
Pts ring(const Pts& p, int n = 5);           // the same, shut
float wave(uint64_t seed, float x);          // a smooth noise, -1..1

// The drawings of a run (scenery.cpp).
struct Scenery {
    enum Kind { CLOUD, WISP, FUJI, RANGE, HILL, GROVE, TERRACE, SPIT, HAMLET, GATE, BRIDGE, ROCKS, CHERRYSPIT, BANK, PINE, CHERRY, BAMBOO, REEDS, BUSH, RIPPLE, PADDY, BIRDS, KINDS };
    struct Item { Drawing plain, bloom; }; // (bloom: what spring adds)
    std::vector<Item> of[KINDS];
    float ppu = 0.f;
    uint64_t seed = 0;
    void paint(float ppu, uint64_t seed);
    ~Scenery();
};

} // namespace sakura

class SakuraWorld : public World {
public:
    ~SakuraWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override { (void)strength; dropOn_ = true; }
    void dropEnd() override { dropOn_ = false; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    HudInk hudInk(const HudText& h) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override { const V2 q = px(p.x, p.y); return {q.x, q.y}; }
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool dropColors() const override { return true; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    using V2 = sakura::V2;
    // ---------------------------------------------------------------- the landscape
    std::shared_ptr<sakura::Scenery> scenery_;
    void paint();
    void landscape(const Frame& f, GLuint fbo);
    void put(const sakura::Drawing& d, float x, float y, float scale, float far, float mirror = 0.f, float bloom = -1.f);
    void sky();
    void leave(const Frame& f); // petals, flakes
    GLuint sceneProg_ = 0, skyProg_ = 0, pageProg_ = 0, quadVao_ = 0, quadVbo_ = 0, grain_ = 0;
    double scroll_ = 0.0;
    uint64_t seed_ = 1;
    int theme(float seconds) const;

    // ---------------------------------------------------------------- over it: the page, the game (one list of triangles)
    enum Kind { RECT, PAPER, LINE, BLOCK, PETAL, FLAKE, GLYPH };
    struct Vert { float x, y, u, v, p[4]; uint8_t c[4]; float kind; };
    std::vector<Vert> verts_;
    GLuint vao_ = 0, vbo_ = 0, atlas_ = 0;
    void quad(const V2* q, const float* uv, const vec3& c, float a, int kind, float p0 = 0, float p1 = 0, float p2 = 0, float p3 = 0);
    void rect(float x0, float y0, float x1, float y1, const vec3& c, float a = 1.f, int kind = RECT);
    void rule(const V2& a, const V2& b, float w, uint64_t seed, float a0, const vec3& c); // (pixels) a line ruled by pen
    void card(float x0, float y0, float x1, float y1, float a, uint64_t seed);            // (board units) a sheet of paper, its thin frame
    void page(const Frame& f);
    void flush();
    vec3 pieceInk(int type, float k) const;
    void cell(float l, float t, float r, float b, int type, float drop, float a, int seed, float wipe = 0.f, int links = 0);
    void cellAt(float x, float y, int type, float drop, float a, int seed, float wipe = 0.f, int links = 0);
    void preview(const Game& g, int type, const vec3& c, float scale, float a);
    void board(const Game& g);
    V2 px(float x, float y) const { return {(x - viewC_.x) * unit_ + width_ * 0.5f, height_ * 0.5f - (y - viewC_.y) * unit_}; }

    // ---------------------------------------------------------------- the words
    struct Glyph { int cp; float u0, v0, u1, v1, w, h, ox, oy; };
    std::vector<Glyph> glyphs_;
    void letters();
    struct Word { const char* text = nullptr; float x = 0, y = 0, size = 1, slant = 0, t = 0, hold = 1; bool upright = true, hurry = false; int rows = 1; float gone = 0; } word_, old_; // (the one before, leaving)
    int lastWord_ = -1, lastSpot_ = -1;
    sakura::Dice dice_{7};
    std::vector<vec4> taken_; // (pixels) where the HUD's letters stand
    void say(int rows);
    void drawWord(Word& w, float dt);

    // ---------------------------------------------------------------- state
    float unit_ = 45.f, s_ = 1.f;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};
    int variant_ = 0;
    enum { PAPER_C, INK_C, SKY0, GREEN0, EARTH0, BLUE0, ROSE0, RED0, SKY1, GREEN1, EARTH1, BLUE1, ROSE1, RED1, WELL_C, LINE_C, ACCENT_C, PIECE, N = PIECE + 7 };
    vec3 cur_[N], tgt_[N];
    vec4 disc_{0, 0, 0, 0}, discTo_{0, 0, 0, 0}; // the sun or the moon: where (board units), how large, how red
    float night_ = 0.f, nightTo_ = 0.f, colorRate_ = -1.f;
    float time_ = 0.f, lv_ = 1.f, lvTo_ = 1.f, lvRate_ = 1.f;
    bool hasLevel_ = false, dropOn_ = false, slowOn_ = false;
    float bloom_ = 0.f, flood_ = 0.f, petals_ = 0.f, windT_ = 0.f, wind_ = 0.3f, fallT_ = 0.f, snowT_ = 0.f;
    float slipW_ = 0.f; // (the caption's paper: its right edge, eased)
    float slow_ = 0.f, dim_ = 0.f, over_ = -1.f, inked_ = 1.f, washed_ = 1.f;
    struct Gone { int x, y, type; float t; int kind; float drop = 0.f; }; // (drop: World::thrownAt)
    std::vector<Gone> gone_;
    Bridge bridge_;
};
