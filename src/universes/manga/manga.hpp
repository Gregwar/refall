#pragma once
// MANGA: panels drawn by pen, toned, colored, that a song turns (see manga.cpp).
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include "ugl.hpp"
#include "universe.hpp"

namespace manga {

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

} // namespace manga

class MangaUniverse : public Universe {
public:
    ~MangaUniverse() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float strength) override { (void)strength; dropOn_ = true; }
    void dropEnd() override { dropOn_ = false; }
    void refresh(float strength) override { (void)strength; fresh_ = true; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    HudInk hudInk(const HudText& h) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override { const V2 q = px(p.x, p.y); return {q.x, q.y}; }
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    using V2 = manga::V2;
    using Pts = std::vector<V2>;

    // ---------------------------------------------------------------- pen, tones, washes (pen.cpp)
    // Everything is laid down once in triangles (pixels) and drawn twice: its colors, then its ink and its tones; the page
    // is put together from both (shaders.hpp), as far as each panel has come.
    enum Kind { FLAT = 0, CLOUD, SKY, SEA, FIELD, GLYPH, GRADE };
    struct Paint {
        int kind = FLAT;
        vec3 c;
        float tone = 0.f, ink = 0.f, a = 1.f;
        float p[4] = {0, 0, 0, 0};
    };
    struct Vert { float x, y, u, v, p[4]; uint8_t a[4], b[4]; };
    std::vector<Vert> verts_;
    int clip_ = 0; // the panel drawn in: its slot + 1, 0 none
    // (pixels) what of the page shows it; what the well hides: anything all outside, or all behind it, is left undrawn
    float cull_[4] = {0, 0, 0, 0}, hide_[4] = {0, 0, -1, 0};
    void cullNone() { cull_[0] = cull_[1] = 0.f; cull_[2] = (float)width_; cull_[3] = (float)height_; }
    bool unseen(const V2* q, int n, float margin) const;
    Pts bufQ_, bufL_, bufR_, bufE_;
    std::vector<int> bufT_, bufI_;
    static constexpr int CLIPS = 12;
    float clipEq_[CLIPS][4][3] = {}, stage_[CLIPS] = {};
    void setClip(int slot, const V2* q); // board units, clockwise from the top left
    Vert vert(const Paint& c) const;
    void tri(const V2& a, const V2& b, const V2& c, const Paint& k); // pixels
    void quad(const V2& a, const V2& b, const V2& c, const V2& d, const Paint& k, const float* uv = nullptr);
    void ears(const Pts& p, std::vector<int>& out);
    static Pts curve(const Pts& p, bool closed, const char* corners = "", int n = 5);
    static Pts limb(const Pts& axis, const std::vector<float>& w);
    // (board units, through at_) a shape in its color and its tone (1: solid black), its outline inked, pen widths at 1080p
    void shape(const V2* p, int n, const vec3& c, float tone, float line);
    void shape(const Pts& p, const vec3& c, float tone = 0.f, float line = 1.6f) { shape(p.data(), (int)p.size(), c, tone, line); }
    void shape(std::initializer_list<V2> p, const vec3& c, float tone = 0.f, float line = 1.6f) { shape(p.begin(), (int)p.size(), c, tone, line); }
    void box(float x0, float y0, float x1, float y1, const vec3& c, float tone = 0.f, float line = 1.6f) { shape({{x0, y1}, {x1, y1}, {x1, y0}, {x0, y0}}, c, tone, line); }
    // taper: 0 even, 1 thin at both ends, 2 thinning out
    void pen(const V2* p, int n, float w, int taper);
    void pen(const Pts& p, float w, int taper = 1) { pen(p.data(), (int)p.size(), w, taper); }
    void pen(std::initializer_list<V2> p, float w, int taper = 1) { pen(p.begin(), (int)p.size(), w, taper); }
    void hatch(const V2& a0, const V2& a1, const V2& b0, const V2& b1, int n, float w = 1.2f, uint64_t seed = 1); // strokes from the edge a to the edge b
    void disc(const V2& c, float r, const vec3& col, float tone = 0.f, float line = 0.f);
    void puff(const V2& c, float r, float h, float seed, float haze, float a = 1.f);
    void grade(float x0, float y0, float x1, float y1, const vec3& c, float t0, float t1, float a0 = 1.f, float a1 = 1.f); // a tone thickening downward
    void sign(const char* utf8, const V2& c, float size, bool vertical, const vec3& col, float ink); // katakana
    void brush(const V2& a, const V2& b, float w, uint64_t seed, float upTo = 1.f); // a frame's edge
    void compose(GLuint fbo);
    void sharp(); // what is on the page now, straight to the screen: the board
    GLuint prog_ = 0, pageProg_ = 0, vao_ = 0, vbo_ = 0, msFbo_ = 0, msColor_[2] = {0, 0}, atlas_ = 0;
    ugl::Lattice lattice_; // (a console)
    ugl::Target wash_, ink_;
    struct Glyph { int cp; float u0, v0, u1, v1, w, h; };
    std::vector<Glyph> glyphs_;
    float cap_ = 1.f;
    // where the pen is: a scene's own units to the page's (board units)
    V2 org_{0, 0};
    float k_ = 1.f;
    V2 X(const V2& p) const { return px(org_.x + p.x * k_, org_.y + p.y * k_); }

    // ---------------------------------------------------------------- the drawings (drawings.cpp)
    vec3 lit(unsigned rgb) const;
    vec3 shd(unsigned rgb) const;
    void sky(float x0, float y0, float x1, float y1, float dusk, float tone);
    void heap(float x, float y, float w, float h, uint64_t seed, float haze);
    void leaves(const V2& c, float r, uint64_t seed, unsigned rgb, float dark); // a clump of foliage
    void house(float x, float y, float w, float h, uint64_t seed, float far);
    void wires(const Pts& from, const Pts& to, float sag);
    void pole(float x, float y0, float y1, float s);
    void girl(const V2& feet, float k, float wind, float umbrella);
    void umbrella(const V2& hand, float ang, float r, float open);
    void bird(const V2& c, float k, float bank, float flap);
    void gulls(float x0, float x1, float y0, float y1, int n, float s);
    enum Scene { HILL, TRAIN, STAIRS, BAY, CROSSING, CAT, ROOF, RAIN, CHIME, STOP, SLOPE, VENDING, POST, SCENES };
    void hill(float gust, float umb, float wide, float late, float evening);
    void train(float W, float H);
    void stairs(float W, float H);
    void bay(float W, float H);
    void crossing(float W, float H);
    void cat(float W, float H);
    void rooftop(float W, float H);
    void rain(float W, float H);
    void chime(float W, float H);
    void stop(float W, float H);
    void slope(float W, float H);
    void vending(float W, float H);
    void post(float W, float H);
    void over(int scene, const V2* q, float a); // what comes out of its frame

    // ---------------------------------------------------------------- the page
    struct Panel { int scene; V2 q[4]; };
    std::vector<Panel> layout(int page) const;
    std::vector<Panel> hudPanels() const;
    void art(const Panel& p, int slot, const V2& slide);
    void turnTo(int page);
    float scoreFoot() const;
    void frame(const V2* q, uint64_t seed, float w, float upTo = 1.f);

    // ---------------------------------------------------------------- the game
    void rect(float x0, float y0, float x1, float y1, const vec3& c, float a = 1.f);
    void piece(const int cells[][2], int n, int type, float dx, float dy, float a, bool seams = true); // (seams: the fine lines between its cells)
    void board(const Game& g);
    void preview(const Game& g, int type, const vec3& c, float scale, float a);
    V2 px(float x, float y) const { return {(x - viewC_.x) * unit_ + width_ * 0.5f, height_ * 0.5f - (y - viewC_.y) * unit_}; }
    V2 px(const V2& p) const { return px(p.x, p.y); }

    // ---------------------------------------------------------------- state
    float unit_ = 45.f, s_ = 1.f;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};
    int variant_ = 0;
    enum { S0 = 0, S1, S2, S3, D0, D1, D2, D3, CLIT, CMID, CSHADE, SUN, AMB, SHD, G0, G1, W0, W1, PAPER, INK, TONE, PENCIL, RED, PIECE, N = PIECE + 7 };
    vec3 cur_[N], tgt_[N];
    float colorRate_ = -1.f;
    float duo_ = 0.f, duoTo_ = 0.f; // printed in two inks only: how much
    vec3 K(int i) const { return cur_[i]; }
    float time_ = 0.f, lv_ = 1.f, lvTo_ = 1.f, lvRate_ = 1.f;
    bool low_ = false; // (GRAPHICS > EFFECTS low: fewer, plainer puffs in the clouds)
    bool hasLevel_ = false, dropOn_ = false, slowOn_ = false, bare_ = false;
    int page_ = 1, last_ = -1;     // the page, the one leaving
    bool fresh_ = false;           // a new section begins
    int peak_ = -1;                // in a chorus or not, as the page was last turned
    float turn_ = 1.f, age_ = 0.f; // 0..1 the turn; the page's age
    float capW_ = 0.f;             // the section's caption: its right edge (board units), eased
    float inkT_[8] = {}, lastT_[8] = {};
    float open_ = 0.f, openT_ = 0.f, late_ = 0.f, evening_ = 0.f, wave_ = 0.f, wind_ = 0.3f, windT_ = 0.f, gust_ = 0.f, gustV_ = 0.f, umb_ = 0.f, trainX_ = 0.f, chimeA_ = 0.f, chimeV_ = 0.f;
    float lamp_[2] = {0.f, 0.f};
    long step_ = -1;
    double beat_ = 0.0;
    float slow_ = 0.f, dim_ = 0.f, over_ = -1.f, setup_ = 1.f, teardown_ = 0.f;
    struct Gone { int x, y, type; float t; int kind; };
    std::vector<Gone> gone_;
    Bridge bridge_;
};

