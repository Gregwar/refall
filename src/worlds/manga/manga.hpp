#pragma once
// MANGA: panels drawn by pen, toned, colored, that a song turns (see manga.cpp).
#include <initializer_list>
#include <memory>
#include <string>
#include <vector>

#include "ugl.hpp"
#include "world.hpp"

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

class MangaWorld : public World {
public:
    ~MangaWorld() override;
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
    bool dropColors() const override { return true; }
    vec3 pieceInk(int type, float k) const; // a piece's color (sRGB); k: how far it has changed for the drop's
    bool hostText() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

private:
    using V2 = manga::V2;
    using Pts = std::vector<V2>;

    // ---------------------------------------------------------------- pen, tones, washes (pen.cpp)
    // Everything is laid down once in triangles (pixels) and drawn twice: its colors, then its ink and its tones; the page
    // is put together from both (shaders.hpp), as far as each panel has come.
    enum Kind { FLAT = 0, CLOUD, SKY, SEA, FIELD, GLYPH, GRADE, BLOCK };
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
    static constexpr int CLIPS = 13, OPEN = 12; // (the last two: the monsters', clean paper's)
    float clipEq_[CLIPS][4][3] = {}, stage_[CLIPS] = {};
    void setClip(int slot, const V2* q); // board units, clockwise from the top left
    Vert vert(const Paint& c) const;
    void tri(const V2& a, const V2& b, const V2& c, const Paint& k); // pixels
    // (the same for many of one paint, its vertex made once)
    static float taper(int kind, int i, int n); // a stroke's width along it (pen())
    void lay(const V2& a, const V2& b, const V2& c, const Vert& t) {
        const size_t n = verts_.size();
        verts_.insert(verts_.end(), 3, t);
        Vert* v = &verts_[n];
        v[0].x = a.x; v[0].y = a.y; v[1].x = b.x; v[1].y = b.y; v[2].x = c.x; v[2].y = c.y;
    }
    void lay(const V2& a, const V2& b, const V2& c, const V2& d, const Vert& t) {
        const size_t n = verts_.size();
        verts_.insert(verts_.end(), 6, t);
        Vert* v = &verts_[n];
        v[0].x = v[3].x = a.x; v[0].y = v[3].y = a.y; v[1].x = b.x; v[1].y = b.y; v[2].x = v[4].x = c.x; v[2].y = v[4].y = c.y; v[5].x = d.x; v[5].y = d.y;
    }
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
    void outline(const Pts& px, float line); // (pixels) a shut line, heavier on the side away from the light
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
    float rc_ = 1.f, rs_ = 0.f; // (a monster's roll)
    V2 X(const V2& p) const { return px(org_.x + (p.x * rc_ - p.y * rs_) * k_, org_.y + (p.x * rs_ + p.y * rc_) * k_); }

    // ---------------------------------------------------------------- the drawings (drawings.cpp)
    vec3 lit(unsigned rgb) const;
    vec3 shd(unsigned rgb) const;
    void sky(float x0, float y0, float x1, float y1, float dusk, float tone);
    void heap(float x, float y, float w, float h, uint64_t seed, float haze);
    void leaves(const V2& c, float r, uint64_t seed, unsigned rgb, float dark); // a clump of foliage
    void house(float x, float y, float w, float h, uint64_t seed, float far);
    void wires(const Pts& from, const Pts& to, float sag);
    void pole(float x, float y0, float y1, float s);
    void girl(const V2& feet, float k, float wind, float drawn);
    void sword(const V2& hand, float ang, float out);
    void bird(const V2& c, float k, float bank, float flap);
    void gulls(float x0, float x1, float y0, float y1, int n, float s);
    enum Scene { HILL, TRAIN, STAIRS, BAY, CROSSING, CAT, ROOF, RAIN, CHIME, STOP, SLOPE, VENDING, POST, SCENES };
    void hill(float gust, float drawn, float wide, float late, float evening);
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

    // ---------------------------------------------------------------- the monsters: drawn (beasts.cpp)
    enum Kind2 { CROW, MOTH, WRAITH, FISH, PEDE, KINDS };
    enum Sten { CROW_SKULL, CROW_JAW, CROW_EYE, MOTH_FORE, MOTH_FIELD, MOTH_HIND, MOTH_IRIS, MOTH_HEAD, STAG_SKULL, STAG_EYE, STAG_NOSE, FISH_SKULL, FISH_JAW, FISH_EYE, FISH_GILL, FLAME, PEDE_HEAD, PEDE_FANG, GREAT_SKULL, GREAT_JAW, GREAT_EYE, GREAT_HOLE, GREAT_CHEEK, STENS };
    struct Stencil { Pts p; std::vector<int> t; } stencils_[STENS];
    struct Pose { float t = 0, yaw = 0, seed = 0, glide = 0, lean = 0, look = 0; };
    static constexpr int PEDE_N = 24, BEASTS = 8, SNAKE_N = 96;
    struct Beast {
        int kind = -1;                // -1 none: its place waits
        V2 p, v, to;                  // board units: where it is, its speed, where it goes
        float size = 1.f, yaw = 0.f, roll = 0.f, ph = 0.f, seed = 0.f, glide = 0.f, lean = 0.f, look = 0.f;
        float wait = 0.f, age = 0.f, stay = 0.f, head = 0.f, flinch = 0.f;
        bool off = false;             // it goes away
        V2 way[PEDE_N];
    };
    bool rim_ = false;                // drawing the rim of paper round it
    float lineK_ = 1.f;               // its lines' weight
    Pts bandL_, bandR_, longL_, longR_, plate_;
    void makeStencils();
    template <class F> void stencil(Sten id, F at, const vec3& c, float tone, float line);
    void band(const Pts& l, const Pts& r, const vec3& c, float tone, float line);
    void spine(const Pts& axis, std::initializer_list<float> w, const vec3& c, float tone, float line);
    void scratch(const V2* p, int n, float w, int taper, const vec3& c);
    void crow(const Pose& o);
    void moth(const Pose& o);
    void wraith(const Pose& o);
    void fish(const Pose& o);
    void pede(const V2* way, int n, float u, float t);
    void serpent(const V2* way, int n, int i0, int i1, int full, float u, float t, float out);
    void draw(const Beast& b);

    // ---------------------------------------------------------------- the monsters: their flight, the blade (blade.cpp)
    Beast beasts_[BEASTS];
    uint64_t dice_ = 77;
    float roll01() { dice_ = splitmix64(dice_ + 0x9E37); return (float)(dice_ >> 40) / 16777216.f; }
    float hotRow_ = -8.f;             // the height the next row will likely be cleared at
    int lastKind_ = -1;
    // Their drawing is worked out some fifteen times a second and kept, two poses each on the GPU, the picture going from one
    // to the next: every line of them drawn again each frame was more than the rest of the page.
    static constexpr float POSE_S = 1.f / 15.f;
    struct Film {
        std::vector<Vert> v[2];
        GLuint vao[2] = {0, 0}, vbo[2] = {0, 0}; // (vao i: from the pose i to the other)
        vec4 box[2];                             // (pixels) each pose's extent, its rim and lines left out
        int cur = 0;
        float t = 0.f, th = 0.f;
        bool fresh = true;
    } films_[BEASTS + 1];
    struct Shown { int film; float mix; };
    std::vector<Shown> shown_;        // to draw after the page's own triangles up to mark_
    size_t mark_ = 0;
    float worldDt_ = 0.f;
    template <class F> float pose(Film& f, F drawIt); // keeps it up to date; how far it is between its two poses
    void still(const Film& f, float mix);             // its triangles as they show now, laid down
    vec4 extent(const Film& f, float mix) const;
    void attribs(GLuint vbo, GLuint next);
    // what a cut leaves: a part, as it was drawn that instant, and the cut's face
    struct Part {
        std::vector<Vert> v;
        std::vector<vec4> face;       // (pixels from its middle) x0, x1, y, 1 its top 0 its foot
        V2 c, off, vel;               // pixels
        float t = 0.f, ang = 0.f, spin = 0.f, tall = 0.f, hold = 0.f, slide = 0.f;
        bool on = false;
    };
    static constexpr int PARTS = 40;
    Part parts_[PARTS];
    struct Slash { float y = 0.f, t = 9.f; int way = 1; bool great = false, on = false; };
    Slash slashes_[8];
    float rent_ = 9.f, rentY_ = 0.f;  // the page itself cut by a quad: since when, where
    int rentWay_ = 1;
    vec4 solid_[5];                   // (pixels) what of the page is not cut: the game's panels, the captions
    int solids_ = 0;
    std::vector<Vert> shards_[6];
    std::vector<vec4> spans_;
    // the drop's great one
    struct { bool on = false, leaving = false; float th = 0.f, th1 = 0.f, len = 0.f, ph = 0.f, wait = 0.f; } great_;
    float greatStep_ = 0.f; // its angle a second
    V2 way_[SNAKE_N];
    V2 greatAt(float th) const;
    void hatchBeast(int i, bool scatter);
    void aim(Beast& b, int self);
    void fly(const Frame& f, float dt, float real, bool in);
    void monsters();
    int cutLines(float* y, float xPx) const; // the blades that have just come by there
    void slice(size_t from, const float* y, int n, const V2& vel, int way); // the triangles from `from` on, into parts
    void drawPart(Part& p);
    void slash(bool well);            // the strokes: over the page, over the well
    void clearCut(const std::vector<int>& rows);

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
    void piece(const int cells[][2], int n, int type, float dx, float dy, float a, float drop, const Game* touch = nullptr);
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
    float open_ = 0.f, openT_ = 0.f, late_ = 0.f, evening_ = 0.f, wave_ = 0.f, wind_ = 0.3f, windT_ = 0.f, gust_ = 0.f, gustV_ = 0.f, sword_ = 0.f, trainX_ = 0.f, chimeA_ = 0.f, chimeV_ = 0.f;
    float lamp_[2] = {0.f, 0.f};
    long step_ = -1;
    double beat_ = 0.0;
    float slow_ = 0.f, dim_ = 0.f, over_ = -1.f, setup_ = 1.f, teardown_ = 0.f;
    struct Gone { int x, y, type; float t; int kind; float drop = 0.f; }; // (drop: how much of the drop's color it has, World::thrownAt)
    std::vector<Gone> gone_;
    int goneWay_ = 1;
    Bridge bridge_;
};

