// VANILLA: the game itself, plain. The small well of OPTIONS > HANDLING ("TRY IT", MenuLook::tryWell), at full size.
//
// A quiet ground; a well a shade off it in a thin rounded frame, a very faint grid in it. Every cell is a rounded square of
// its own, flat, in its piece's color; those laid are a little dimmer than the piece falling, which has its ghost in thin
// rounded outlines, cell by cell. HOLD and NEXT are the same squares, smaller, on the bare ground. A cell is the same whoever
// laid it: a stack met on entry looks as one built here.
//
// What happens: a piece laid goes from its own color to its dimmer one; a row cleared thins into a line, which closes on its
// middle and is gone (rows cleared together into lines side by side); a game over thins the stack into its lines, from the
// top down, and leaves them there.
//
// The drop is in the ground alone, drawn anew at each hit among seven (drops.hpp), one alone or a quiet one under another.
// The first of them, GRADIENT: one large, smooth gradient of the palette's own hues comes up out of it on the hit,
// at once (until then the ground stays plain, for the host's glow round the well that announces it), and goes back after the
// section. Three wide lights turn slowly round the well,
// mixed into each other, a little push every two beats, a breath over two bars. The colors are deep on a dark ground, pale
// on a light one, for the letters over them; dithered. The well stays as it is. The rest of the time the same gradient is
// there at a tenth, still.
//
// Test hook: REFALL_VANILLA_DROP=NAME plays that one (GRADIENT, STEPS, DISCS...; or its number), or two laid one over the
// other (PLEATS+DISCS).
//
// Two programs, two draws. Layout contract: a flat view at the reference camera's scale on the board's plane.
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

#include "layout.hpp"
#include "ugl.hpp"
#include "world.hpp"
#include "worlds/registry.hpp"
#include "worlds/vanilla/drops.hpp"

namespace {

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// A palette: the ground, the well, what the frame, the grid and the letters are drawn in, an accent, the pieces
// (I O T S Z J L), the gradient's three hues.
struct VariantDef {
    const char* name;
    bool light;
    unsigned ground, well, ink, accent;
    unsigned pieces[7];
    unsigned hues[3];
};
const VariantDef VARIANTS[] = {
    {"MIDNIGHT", false, 0x05040d, 0x0a0818, 0xffffff, 0xffcf6b, // (the menu's own colors)
     {0x45c4ff, 0xffcb47, 0xa27bff, 0x7ed957, 0xff5c5c, 0x3798ee, 0xff9142},
     {0x35208c, 0x0c4a86, 0x6c1c5c}},
    {"DAYLIGHT", true, 0xf6f5fb, 0xffffff, 0x241a56, 0xb86200, // (the light menu's)
     {0x2fb4ee, 0xf2b01e, 0x8f68ee, 0x4fb84a, 0xee4f4f, 0x2f6fd8, 0xf57f2c},
     {0xc9bdfa, 0xa9dcf8, 0xf9c3de}},
    {"EMBER", false, 0x0d0605, 0x170b09, 0xfff1e4, 0xffb35c,
     {0x6fc6cf, 0xffc94d, 0xc77fb0, 0xa9c25a, 0xf2553f, 0x5b86c9, 0xff9550},
     {0x7e2413, 0x74480c, 0x561840}},
    {"LAGOON", false, 0x030b0e, 0x061518, 0xecfbfa, 0xffd27a,
     {0x4fd8e8, 0xf7d65c, 0xb592f2, 0x5fdc8d, 0xff7468, 0x4a8df0, 0xffa65c},
     {0x085c5a, 0x123f86, 0x14693a}},
    {"BLUSH", true, 0xfbf3f1, 0xfffdfc, 0x4a1f35, 0xb8433a,
     {0x45aebf, 0xeeb038, 0xa568c4, 0x6fae52, 0xe5484d, 0x4a72c4, 0xf0854a},
     {0xfac4b4, 0xf6bfd9, 0xfadd9f}},
    {"SLATE", false, 0x1a1f27, 0x12161c, 0xe9edf2, 0xe6bd84, // (a blue grey, dusty)
     {0x97d9ea, 0xf0de99, 0xa285c7, 0x81bd8a, 0xcd5f62, 0x4a73aa, 0xf09742},
     {0x34465e, 0x2f5458, 0x4a4060}},
    {"PAPER", true, 0xeceae5, 0xf7f6f2, 0x23211f, 0xa8402c, // (newsprint and its inks)
     {0x5fb0c8, 0xd6a82c, 0x7d5188, 0x5a9a74, 0xc23a2e, 0x26426c, 0xd86f18},
     {0xd9cdb8, 0xc3d0d3, 0xe0c0b2}},
    {"FROST", true, 0xe6eff6, 0xf6fafd, 0x12304a, 0xb04a5e, // (a pale blue, cold deep pieces)
     {0x3db5ea, 0xe0b02e, 0x7250ba, 0x25a58a, 0xc5395f, 0x18448c, 0xe07e58},
     {0xb4d3ee, 0xb9e2e2, 0xcfc8f0}},
    {"PLUM", false, 0x1d0f1f, 0x150a18, 0xfdeef4, 0xffc27d, // (aubergine)
     {0x7bdaee, 0xf9d779, 0xa554aa, 0x67be8f, 0xe04f65, 0x6174dd, 0xf39151},
     {0x5e2450, 0x3f2a72, 0x7a2f3e}},
    {"FERN", false, 0x10170f, 0x0b110b, 0xf3f3e2, 0xe9c46a, // (a dark olive, earths)
     {0x9ad6d6, 0xefe088, 0xb07fb4, 0x62b478, 0xc9513b, 0x527fa0, 0xe79032},
     {0x1f4a2a, 0x3b5022, 0x14444e}},
    {"SAGE", true, 0xe3eae0, 0xf5f8f2, 0x1e3a2c, 0x9a5a10, // (a light grey green)
     {0x46b2c6, 0xcfb030, 0x8a5a9c, 0x429163, 0xb93a30, 0x25507f, 0xdf7834},
     {0xbfdcc0, 0xdfe0ae, 0xb5d9d8}},
    {"COBALT", false, 0x10246e, 0x0b1a55, 0xf6f7ff, 0xffd84f, // (a full blue, a poster's colors)
     {0x62dcf5, 0xfee252, 0xc08af0, 0x66d58a, 0xf45058, 0x3f79d1, 0xfc9417},
     {0x1f49c0, 0x5a2fae, 0x0c6fae}},
    {"ONYX", false, 0x000000, 0x0a0a0a, 0xffffff, 0xf0e442, // (black; the most apart for every eye)
     {0x6ecbf8, 0xf8e95a, 0xd681c4, 0x32ae7d, 0xdb551d, 0x0670b6, 0xf2ab35},
     {0x06405e, 0x47204f, 0x0b4a3c}},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

struct Palette {
    vec3 ground, well, ink, accent, piece[7], hue[3];
};
Palette paletteOf(int v) {
    const VariantDef& d = VARIANTS[v];
    Palette p{hex(d.ground), hex(d.well), hex(d.ink), hex(d.accent), {}, {}};
    for (int i = 0; i < 7; i++) p.piece[i] = hex(d.pieces[i]);
    for (int i = 0; i < 3; i++) p.hue[i] = hex(d.hues[i]);
    return p;
}
Palette lerp(const Palette& a, const Palette& b, float t) {
    Palette p{lerp(a.ground, b.ground, t), lerp(a.well, b.well, t), lerp(a.ink, b.ink, t), lerp(a.accent, b.accent, t), {}, {}};
    for (int i = 0; i < 7; i++) p.piece[i] = lerp(a.piece[i], b.piece[i], t);
    for (int i = 0; i < 3; i++) p.hue[i] = lerp(a.hue[i], b.hue[i], t);
    return p;
}

float ease(float t) { return smoothstepf(0.f, 1.f, t); }

// In cells, as in the menu's well (its cells are 33 wide).
constexpr float INSET = 1.5f / 33.f, ROUND = 0.18f, PAD = 12.f / 33.f, FRAME = 3.f / 33.f, FRAME_ROUND = 18.f / 33.f;
constexpr float GHOST_INSET = 2.f / 33.f, GHOST_ROUND = 0.16f, GHOST_LINE = 2.f / 33.f;
constexpr float LAID = 0.85f, LAND_S = 0.3f;     // how much of its color a laid cell keeps, how long it takes
constexpr float THIN_S = 0.16f, CLOSE_S = 0.13f; // a cleared row: into a line, the line closing (the stack falls at 0.3 s)
constexpr float RISE_S = 0.16f, BACK_S = 3.f;    // the gradient: up on the hit, back after the drop
constexpr float REST = 0.1f;                     // how much of the gradient there is out of a drop

const char* VS = R"(#version 330 core
layout(location = 0) in vec4 aBox;   // pixels, top-left origin
layout(location = 1) in vec4 aColor;
layout(location = 2) in vec2 aMore;  // its corners' radius, its line's width (0: filled)
uniform vec2 uRes;
out vec2 vP;
flat out vec4 vBox, vColor;
flat out vec2 vMore;
void main() {
    vec2 p = mix(aBox.xy - 1.0, aBox.zw + 1.0, vec2(float(gl_VertexID & 1), float(gl_VertexID >> 1)));
    vP = p; vBox = aBox; vColor = aColor; vMore = aMore;
    gl_Position = vec4(p.x / uRes.x * 2.0 - 1.0, 1.0 - p.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
const char* FS = R"(#version 330 core
in vec2 vP;
flat in vec4 vBox, vColor;
flat in vec2 vMore;
out vec4 frag;
void main() {
    vec2 h = 0.5 * (vBox.zw - vBox.xy), q = abs(vP - vBox.xy - h) - h + vMore.x;
    float d = vMore.x - length(max(q, 0.0)) - min(max(q.x, q.y), 0.0); // (how far inside)
    float a = vColor.a * (clamp(d + 0.5, 0.0, 1.0) - (vMore.y > 0.0 ? clamp(d - vMore.y + 0.5, 0.0, 1.0) : 0.0));
    frag = vec4(vColor.rgb * a, a);
}
)";

// The ground: three wide lights mixed by how near each is, over the plain color.
const char* GROUND_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec3 uGround, uHue[3];
uniform vec3 uAt[3];  // each one's place (from the middle, in half heights), its width
uniform float uAspect, uMuch;
void main() {
    vec2 p = (vUv * 2.0 - 1.0) * vec2(uAspect, 1.0);
    vec3 c = vec3(0.0);
    float all = 0.0;
    for (int i = 0; i < 3; i++) {
        vec2 d = p - uAt[i].xy;
        float w = exp(-dot(d, d) / (uAt[i].z * uAt[i].z));
        c += uHue[i] * w;
        all += w;
    }
    // (where none is near: the plain ground)
    c = mix(uGround, c / max(all, 1e-4), uMuch * (1.0 - exp(-2.4 * all)));
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))) - 0.5; // (no banding)
    frag = vec4(c + n / 255.0, 1.0);
}
)";

} // namespace

class VanillaWorld : public World {
public:
    ~VanillaWorld() override {
        glDeleteProgram(prog_);
        glDeleteProgram(ground_);
        glDeleteVertexArrays(1, &vao_);
        glDeleteBuffers(1, &vbo_);
    }
    bool init(int width, int height) override {
        prog_ = ugl::program(VS, FS, "vanilla cells");
        ground_ = ugl::program(ugl::FULLSCREEN_VS, GROUND_FS, "vanilla ground");
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        const int size[3] = {4, 4, 2};
        for (GLuint i = 0; i < 3; i++) {
            glEnableVertexAttribArray(i);
            glVertexAttribPointer(i, size[i], GL_FLOAT, GL_FALSE, sizeof(Shape), (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(i, 1);
        }
        glBindVertexArray(0);
        shapes_.reserve(400);
        const char* const asked = std::getenv("REFALL_VANILLA_DROP");
        const std::string what = asked ? asked : "RANDOM";
        const std::vector<int> v = vanilla::Drops::parse(what);
        random_ = what == "RANDOM";
        for (size_t i = 0; i < v.size() && i < 2; i++) layer_[i] = v[i];
        gradient_ = !random_ && (v.empty() || what.find("GRADIENT") != std::string::npos);
        others_ = (random_ || !v.empty()) && drops_.init();
        if (random_ && !others_) gradient_ = true;
        resize(width, height);
        return prog_ && ground_ && glGetError() == GL_NO_ERROR;
    }
    void resize(int width, int height) override {
        width_ = std::max(1, width);
        height_ = std::max(1, height);
        const layout::Camera cam = layout::camera(width_, height_);
        const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * (float)width_ / (float)height_;
        mid_ = {cam.target.x, cam.target.y};
        vp_ = mat4::ortho(mid_.x - hw, mid_.x + hw, mid_.y - hh, mid_.y + hh, -1.f, 1.f);
        unit_ = (float)height_ / (2.f * hh);
    }
    vec2 project(const vec3& p) const override { return layout::project(vp_, p, width_, height_); }

    void setSong(const SongLook& t, float seconds) override {
        int v = 0;
        if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
        else if (t.hasSong) { // (the first one most often; a light one for the bright songs)
            const bool light = t.brightness > (t.minor ? 0.72f : 0.55f);
            int of[VARIANT_COUNT + 1], n = 0;
            if (!light) of[n++] = 0;
            for (int i = 0; i < VARIANT_COUNT; i++) if (VARIANTS[i].light == light) of[n++] = i;
            const int k = (int)((t.seed >> 9) % (uint64_t)n);
            v = of[k];
            for (int i = 1; v == t.avoidVariant; i++) v = of[(k + i) % n];
        } else { // (no song yet: a run's first world, which 40 LINES, GARBAGE and NONSTOP then keep: any of them)
            v = (int)((t.seed >> 9) % VARIANT_COUNT);
            if (v == t.avoidVariant) v = (v + 1) % VARIANT_COUNT;
        }
        draw_ = Rng(t.seed ^ 0xd20b);
        from_ = now_;
        to_ = paletteOf(v);
        variant_ = v;
        turn_ = seconds > 0.f && made_ ? 0.f : 1.f;
        if (turn_ >= 1.f) now_ = to_;
        made_ = true;
    }
    void setLevel(int, float, float, float) override {}
    void setBonus(bool) override {}
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    TransitionHints hints() const override {
        const VariantDef& d = VARIANTS[variant_];
        TransitionHints h;
        h.background = ugl::toLinear(hex(d.ground));
        h.ink = ugl::toLinear(lerp(hex(d.ground), hex(d.ink), 0.85f));
        h.accent = ugl::toLinear(hex(d.accent));
        h.light = d.light;
        h.styles = TS_REBUILD | TS_LUMA;
        return h;
    }
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override {
        World::hudLine(h, out);
        for (auto& s : out.spans) s.ink = h.accent ? now_.accent : now_.ink;
        out.look.halo = now_.ground;
    }
    HudInk hudInk(const HudText&) override {
        const bool light = VARIANTS[variant_].light;
        HudInk k;
        k.pale = light ? vec3(0.96f) : now_.ink;
        k.deep = light ? now_.ink : vec3(0.08f);
        k.accent = now_.accent;
        return k;
    }
    void rehearseDrop(int k) override { rehearsed_ = k; }
    void onEvent(const GameEvent& ev, const Game& game) override;
    void render(const Frame& f, GLuint fbo) override;

private:
    struct Shape { float box[4], color[4], more[2]; };
    std::vector<Shape> shapes_;
    GLuint prog_ = 0, ground_ = 0, vao_ = 0, vbo_ = 0;
    mat4 vp_;
    vec2 mid_;          // the view's middle, in cells
    float unit_ = 45.f; // a cell, in pixels

    float X(float x) const { return (x - mid_.x) * unit_ + (float)width_ * 0.5f; }
    float Y(float y) const { return (float)height_ * 0.5f - (y - mid_.y) * unit_; }
    float px(float cells) const { return std::max(1.f, std::round(cells * unit_)); }
    void rect(float x0, float y0, float x1, float y1, const vec3& c, float a, float round = 0.f, float lineW = 0.f) {
        if (a > 0.002f && x1 > x0 && y1 > y0) shapes_.push_back({{x0, y0, x1, y1}, {c.x, c.y, c.z, a}, {std::min(round, 0.5f * std::min(x1 - x0, y1 - y0)), lineW}});
    }
    void cell(float x, float y, float size, const vec3& c, float a, bool still = true);
    void turning(float x, float y, float size, const vec3& own, const vec3& drop, float k, float a, bool still = true);
    void drawGround(const Frame& f, float dt);
    void drawLots();
    void drawDrop(const Frame& f, float dt, bool on, float beats, float way, float much);
    void flush();
    // A piece's color (sRGB); k: how far it has changed for the drop's.
    vec3 pieceColor(int type, float k) const {
        const vec3& own = now_.piece[std::clamp(type, 0, 6)];
        return k > 0.f ? ugl::toSrgb(blockColor(ugl::toLinear(own), type, k)) : own;
    }
    vec3 inked(const vec3& c) const { return lerp(c, ugl::toSrgb(bridge_.ink), ease(saturate(bridge_.amount))); }

    // The palette, going to the next song's.
    Palette from_, to_, now_;
    int variant_ = 0;
    float turn_ = 1.f;
    bool made_ = false;

    struct Row { float y, to; int type[Game::W]; float t; bool stays; float drop[Game::W]; }; // (drop: how much of the drop's color)
    std::vector<Row> rows_;

    float drop_ = 0.f; // how far the gradient is up
    double beat_ = 0.0;
    float way_ = 0.f; // how far the lights have turned, in beats
    // The other drops (see the test hook).
    vanilla::Drops drops_;
    bool others_ = false, random_ = false, gradient_ = true;
    int layer_[2] = {-1, -1}; // what plays, one over the other (-1: none)
    vanilla::DropTime time_;
    bool playing_ = false, wasOn_ = false;
    Rng draw_{1};
    int rehearsed_ = -1;

    float dim_ = 0.f;
    Bridge bridge_;
};

// A cell, its middle at (x, y), `size` wide (cells). still: its edges on whole pixels.
// A square on its way from its own color to the drop's (k: how far), or back: the new one grows out of its middle.
void VanillaWorld::turning(float x, float y, float size, const vec3& own, const vec3& drop, float k, float a, bool still) {
    if (k <= 0.f || k >= 1.f) { cell(x, y, size, k > 0.f ? drop : own, a, still); return; }
    const bool back = dropBlocks_->back;
    cell(x, y, size, back ? drop : own, a, still);
    cell(x, y, size * (back ? 1.f - k : k), back ? own : drop, a, false);
}

void VanillaWorld::cell(float x, float y, float size, const vec3& c, float a, bool still) {
    const float h = 0.5f * size, in = still ? px(INSET * size) : INSET * size * unit_;
    float b[4] = {X(x - h), Y(y + h), X(x + h), Y(y - h)};
    if (still) for (float& v : b) v = std::round(v);
    rect(b[0] + in, b[1] + in, b[2] - in, b[3] - in, c, a, ROUND * size * unit_);
}

void VanillaWorld::flush() {
    if (shapes_.empty()) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(prog_);
    ugl::set2f(prog_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(shapes_.size() * sizeof(Shape)), shapes_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)shapes_.size());
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    shapes_.clear();
}

void VanillaWorld::onEvent(const GameEvent& ev, const Game&) {
    const bool over = ev.type == GameEvent::TopOut;
    if (ev.type != GameEvent::Clear && !over) return;
    Row r[Game::H] = {};
    bool any[Game::H] = {};
    for (Row& q : r) std::fill(std::begin(q.type), std::end(q.type), -1);
    for (const auto& c : ev.cells)
        if (c.x >= 0 && c.x < Game::W && c.y >= 0 && c.y < Game::H) { r[c.y].type[c.x] = std::clamp(c.type, 0, 6); r[c.y].drop[c.x] = dropAt(c.x, c.y); any[c.y] = true; }
    for (int y = 0; y < Game::H; y++) {
        if (!any[y]) continue;
        r[y].y = r[y].to = layout::cellPos(0.f, (float)y).y;
        r[y].stays = over;
        r[y].t = over ? -0.35f - 0.045f * (float)(y - Game::HIDDEN) : 0.f;
        if (!over) { // (rows touching each other: into lines side by side, in their middle)
            int a = y, b = y;
            while (a > 0 && any[a - 1]) a--;
            while (b + 1 < Game::H && any[b + 1]) b++;
            r[y].to = layout::cellPos(0.f, 0.5f * (float)(a + b)).y + (0.5f * (float)(a + b) - (float)y) * 0.13f;
        }
        rows_.push_back(r[y]);
    }
}

void VanillaWorld::drawGround(const Frame& f, float dt) {
    const MusicState& m = f.music;
    const bool on = m.hasSong && m.inDrop && !f.game.over();
    if (others_ && random_ && on && !wasOn_) drawLots();
    drop_ = std::clamp(drop_ + (on && gradient_ ? dt / RISE_S : -dt / BACK_S), 0.f, 1.f);
    const float s = ease(drop_);
    // the lights turn with the beats: a push every two of them, eased, never stopping
    const auto pushed = [](double b) {
        const double n = std::floor(b * 0.5), k = b * 0.5 - n;
        return 2.0 * (n + 0.45 * k + 0.55 * (double)ease((float)k * 1.25f));
    };
    double step = pushed(m.beat) - pushed(beat_);
    if (step < 0.0 || step > 3.0) step = 0.0; // (a jump in the song)
    const float beats = m.beat > beat_ && m.beat < beat_ + 4.0 ? (float)(m.beat - beat_) : 0.f;
    beat_ = m.beat;
    way_ = std::fmod(way_ + s * (float)step, 480.f);
    const float breath = 0.5f - 0.5f * std::cos((float)std::fmod(m.beat, 8.0) / 8.f * TAU);
    const float aspect = (float)width_ / (float)height_, ax = std::max(aspect, 0.75f), ay = std::max(1.f, 0.9f / aspect);

    // (a turn every 24 beats, a third of it from each other, each wavering on its way: both sides always have some)
    const float FROM[3] = {0.45f, 0.11f, 0.78f}, WAVE[3] = {32.f, 24.f, 19.2f};
    float at[9];
    for (int i = 0; i < 3; i++) {
        const float t = (FROM[i] + way_ / 24.f + 0.035f * std::sin(way_ / WAVE[i] * TAU)) * TAU;
        at[3 * i] = 0.74f * ax * std::cos(t);
        at[3 * i + 1] = 0.62f * ay * std::sin(t);
        at[3 * i + 2] = std::max(ax, ay) * (0.56f + 0.09f * s * (i == 1 ? 1.f - breath : breath));
    }
    const float br = ease(saturate(bridge_.amount));
    vec3 hue[3];
    for (int i = 0; i < 3; i++) hue[i] = now_.hue[i];
    glUseProgram(ground_);
    ugl::set3f(ground_, "uGround", lerp(now_.ground, ugl::toSrgb(bridge_.color), br));
    glUniform3fv(ugl::U(ground_, "uHue"), 3, &hue[0].x);
    glUniform3fv(ugl::U(ground_, "uAt"), 3, at);
    ugl::set1f(ground_, "uAspect", aspect);
    const float much = (1.f - br) * ease(f.setup) * (1.f - ease(f.teardown));
    ugl::set1f(ground_, "uMuch", lerpf(REST, 0.92f, s) * much);
    ugl::drawFullscreen();
    if (others_) drawDrop(f, dt, on, beats, 0.5f * (float)step, much);
    wasOn_ = on;
}

// What plays next: one alone (this gradient or any other), or two times in five a quiet one (it, PLEATS...) with the few big
// things of another over it. Never one of the last drop's again.
void VanillaWorld::drawLots() {
    if (rehearsed_ >= 0) { // (all of them seen while the world loads, two at a time)
        const int n = vanilla::Drops::count();
        gradient_ = true;
        layer_[0] = 2 * rehearsed_ % n;
        layer_[1] = (2 * rehearsed_ + 1) % n;
        return;
    }
    const bool wasGradient = gradient_;
    const int was[2] = {layer_[0], layer_[1]}, n = vanilla::Drops::count();
    const auto again = [&](int i) { return i < 0 ? wasGradient : i == was[0] || i == was[1]; };
    const auto one = [&](vanilla::Drops::Kind kind, bool any) { // (-1: the gradient)
        for (;;) {
            const int i = draw_.irange(kind == vanilla::Drops::OVER ? 0 : -1, n - 1);
            if (!again(i) && (any || i < 0 || vanilla::Drops::kind(i) == kind)) return i;
        }
    };
    const bool two = draw_.chance(0.4f);
    const int first = one(vanilla::Drops::UNDER, !two);
    gradient_ = first < 0;
    layer_[0] = first;
    layer_[1] = two ? one(vanilla::Drops::OVER, false) : -1;
}

// The drop's flat things over the ground: they come on the hit, go on by the beats, and leave by themselves after it.
void VanillaWorld::drawDrop(const Frame& f, float dt, bool on, float beats, float way, float much) {
    if (on && !playing_) { playing_ = true; time_ = {}; }
    if (!playing_) return;
    time_.beats += beats;
    time_.way += way;
    time_.gone = std::clamp(time_.gone + (on ? -dt / RISE_S : dt / BACK_S), 0.f, 1.f);
    if (time_.gone >= 1.f) { playing_ = false; return; }
    vanilla::DropLook l;
    l.ground = now_.ground;
    l.wide = (float)width_ / unit_;
    l.high = (float)height_ / unit_;
    l.x0 = mid_.x - 0.5f * l.wide;
    l.y0 = mid_.y - 0.5f * l.high;
    l.well = {5.f + PAD, 10.f + PAD};
    l.round = FRAME_ROUND;
    l.px = 1.f / unit_;
    for (int k = 0; k < 2; k++) {
        if (layer_[k] < 0) continue;
        // (over another, lighter in weight, and a little nearer the letters' color, or it is lost where the hues are the same)
        const bool over = k || gradient_;
        l.much = much * (over ? 0.8f : 1.f);
        for (int i = 0; i < 3; i++) l.hue[i] = over ? lerp(now_.hue[i], now_.ink, 0.08f) : now_.hue[i];
        drops_.draw(layer_[k], time_, l);
    }
}

void VanillaWorld::render(const Frame& f, GLuint fbo) {
    const Game& g = f.game;
    const float dt = f.dt, still = f.paused ? 0.f : dt;
    if (turn_ < 1.f) {
        turn_ = std::min(1.f, turn_ + dt / 1.6f);
        now_ = lerp(from_, to_, ease(turn_));
    }
    dim_ = approach(dim_, f.paused ? 1.f : f.dim ? 0.35f : 0.f, 4.f, dt);

    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    drawGround(f, still);

    const float br = ease(saturate(bridge_.amount));
    const vec3 well = lerp(now_.well, ugl::toSrgb(bridge_.color), br), ink = inked(now_.ink);
    if (!f.bare) {
        // ---- the well: its frame, its grid
        const float x0 = std::round(X(-5.f)), x1 = std::round(X(5.f)), y0 = std::round(Y(10.f)), y1 = std::round(Y(-10.f));
        const float pad = px(PAD), th = px(FRAME), one = std::max(1.f, std::round(unit_ / 45.f));
        rect(x0 - pad, y0 - pad, x1 + pad, y1 + pad, well, 1.f, FRAME_ROUND * unit_);
        rect(x0 - pad - 0.5f * th, y0 - pad - 0.5f * th, x1 + pad + 0.5f * th, y1 + pad + 0.5f * th, lerp(well, ink, 0.26f), 1.f, FRAME_ROUND * unit_ + 0.5f * th, th);
        for (int i = 1; i < Game::W; i++) { const float x = std::round(X((float)i - 5.f)); rect(x, y0, x + one, y1, ink, 0.05f); }
        for (int i = 1; i < Game::H - Game::HIDDEN; i++) { const float y = std::round(Y(10.f - (float)i)); rect(x0, y, x1, y + one, ink, 0.05f); }

        // ---- the ghost
        int cells[4][2];
        if (g.hasPiece() && !g.over()) {
            Piece p = g.piece();
            p.y = g.ghostY();
            if (p.y > g.piece().y) {
                g.pieceCells(p, cells);
                const float in = px(GHOST_INSET), w = std::max(1.f, GHOST_LINE * unit_);
                for (const auto& c : cells) {
                    if (c[1] < 0) continue;
                    const vec3 q = layout::cellPos((float)c[0], (float)c[1]);
                    rect(std::round(X(q.x - 0.5f)) + in, std::round(Y(q.y + 0.5f)) + in, std::round(X(q.x + 0.5f)) - in, std::round(Y(q.y - 0.5f)) - in,
                         inked(pieceColor(p.type, dropLoose())), 0.6f, GHOST_ROUND * unit_, w);
                }
            }
        }
        // ---- the stack: a little of the well in it, a piece just laid still in its own color (in a drop, always its own)
        const auto laid = [&](int type, float drop) { return inked(lerp(now_.well, pieceColor(type, drop), lerpf(LAID, 1.f, drop))); };
        for (int y = 0; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) {
                const Cell& c = g.cell(x, y);
                if (c.type < 0) continue;
                const float off = g.rowOffset(y), k = 1.f - (1.f - c.flash) * Game::LOCK_FX_SECONDS / LAND_S;
                const vec3 p = layout::cellPos((float)x, (float)y - off);
                const float drop = dropAt(x, y);
                vec3 col = laid(c.type, drop);
                if (c.flash > 0.f && k > 0.f) col = lerp(col, inked(lerp(pieceColor(c.type, drop), vec3(1.f), (c.dropped ? 0.3f : 0.12f) * (1.f - drop))), ease(k));
                if (drop > 0.f && drop < 1.f) turning(p.x, p.y, 1.f, laid(c.type, 0.f), laid(c.type, 1.f), drop, layout::shown(p.y), off == 0.f);
                else cell(p.x, p.y, 1.f, col, layout::shown(p.y), off == 0.f);
            }
        // ---- the rows cleared: into a line, the line closing
        if (!g.over()) rows_.erase(std::remove_if(rows_.begin(), rows_.end(), [](const Row& r) { return r.stays || r.t > THIN_S + CLOSE_S; }), rows_.end());
        for (Row& r : rows_) {
            const float k = ease(r.t / (r.stays ? 0.5f : THIN_S)), close = r.stays ? 1.f : 1.f - ease((r.t - THIN_S) / CLOSE_S);
            const float in = px(INSET), h = lerpf(unit_ - 2.f * in, std::max(2.f, 0.07f * unit_), k), ym = Y(lerpf(r.y, r.to, k));
            for (int x = 0; x < Game::W; x++) {
                if (r.type[x] < 0) continue;
                r.drop[x] = thrownAt(r.drop[x]);
                const float a = layout::shown(r.y);
                if (r.t <= 0.f) cell((float)x - 4.5f, r.y, 1.f, laid(r.type[x], r.drop[x]), a);
                else rect(X(((float)x - 5.f) * close) + in * close, ym - 0.5f * h, X(((float)x - 4.f) * close) - in * close, ym + 0.5f * h, laid(r.type[x], r.drop[x]), a, ROUND * unit_);
            }
            r.t += still * clearPace_;
        }
        // ---- the falling piece (over the frame's top as it comes in), the one held, the next ones
        if (g.hasPiece() && !g.over()) {
            const Piece& p = g.piece();
            g.pieceCells(p, cells);
            const float dx = g.pieceVisualX() - (float)p.x, dy = g.pieceVisualY() - (float)p.y;
            const bool rests = std::fabs(dx) < 0.01f && std::fabs(dy) < 0.01f;
            for (const auto& c : cells) {
                const vec3 q = layout::cellPos((float)c[0] + dx, (float)c[1] + dy);
                turning(q.x, q.y, 1.f, inked(pieceColor(p.type, 0.f)), inked(pieceColor(p.type, 1.f)), dropLoose(), 1.f, rests);
            }
        }
        const auto preview = [&](int type, const vec3& at, float size, float a) {
            if (type < 0) return;
            g.pieceCells(Piece{type, 0, 0, 0}, cells);
            int l = 9, r = -9, t = 9, b = -9;
            for (const auto& c : cells) { l = std::min(l, c[0]); r = std::max(r, c[0]); t = std::min(t, c[1]); b = std::max(b, c[1]); }
            for (const auto& c : cells)
                turning(at.x + ((float)c[0] - 0.5f * (float)(l + r)) * size, at.y - ((float)c[1] - 0.5f * (float)(t + b)) * size, size, inked(pieceColor(type, 0.f)),
                        inked(pieceColor(type, 1.f)), dropLoose(), a);
        };
        preview(g.holdType(), layout::HOLD_CENTER, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
        for (int i = 0; i < 3; i++) preview(g.next(i), layout::nextCenter(i), layout::previewScale(i), 1.f);
    }

    // ---- a pause, a game over's screen; the start's black; the host's panels
    const float W = (float)width_, H = (float)height_;
    if (dim_ > 0.004f) rect(-2.f, -2.f, W + 2.f, H + 2.f, lerp(now_.ground, ugl::toSrgb(bridge_.color), br), 0.5f * dim_);
    if (!f.bare)
        for (const HudRect& r : f.panels) rect(r.x, r.y, r.x + r.w, r.y + r.h, r.custom ? r.color : r.accent ? now_.accent : now_.ground, std::min(1.f, r.alpha));
    if (f.fade < 0.999f) rect(-2.f, -2.f, W + 2.f, H + 2.f, vec3(0.f), 1.f - saturate(f.fade));
    flush();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_vanilla() {
    static const WorldEntry e{
        "VANILLA", "the game itself, plain: rounded squares in a dark, quiet well; a drop brings a slow gradient up in the ground",
        [] { return std::unique_ptr<World>(new VanillaWorld()); },
        [](const SongLook&) { return 0.9f; }, // (it suits any song)
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }(),
        false, {}, true};
    return e;
}
