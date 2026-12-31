#pragma once
// BLUEPRINT: a technical drawing whose parts are the pieces (see blueprint.cpp).
#include <string>
#include <vector>

#include "dropmove.hpp"
#include "ugl.hpp"
#include "world.hpp"
#include "worlds/blueprint/drafting.hpp"

class BlueprintWorld : public World {
public:
    ~BlueprintWorld() override;
    bool init(int width, int height) override;
    void resize(int width, int height) override;
    void setSong(const SongLook& look, float seconds) override;
    void setLevel(int level, float energy, float seconds, float impact) override;
    void drop(float) override { dropMode_ = true; }
    void dropEnd() override { dropMode_ = false; }
    void refresh(float strength) override;
    void onEvent(const GameEvent& ev, const Game& game) override;
    void setBonus(bool on) override { slowOn_ = on; }
    void render(const Frame& f, GLuint fbo) override;
    vec2 project(const vec3& p) const override;
    TransitionHints hints() const override;
    int variant() const override { return variant_; }
    bool bridgeable() const override { return true; }
    void setBridge(const Bridge& b) override { bridge_ = b; }
    bool hostText() const override { return true; }
    bool dropColors() const override { return true; }
    void hudLine(const HudText& h, text::Line& out) override;

    // A sheet's colors (linear RGB).
    struct Palette {
        vec3 paper, paper2, well, line, cons, dim, accent, ink;
        vec3 piece[7];
        vec3 outline; // the parts'
    };
    static constexpr int VARIANTS = 3; // the three sheets (drawing.cpp)
    static Palette sheetPalette(int v, bool drop);
    static const char* sheetName(int v);

private:
    // ---- Pen strokes: polylines in board units, drawn progressively.
    enum Weight { W_THIN, W_MED, W_THICK };
    enum Pattern { P_SOLID, P_HIDDEN, P_CENTER, P_DOT, P_BUTT };  // P_BUTT: solid, square-cut ends
    enum Role { R_LINE, R_CONS, R_DIM, R_ACCENT };
    struct Stroke {
        std::vector<vec2> pts;
        Weight w = W_MED;
        Pattern pat = P_SOLID;
        Role role = R_LINE;
        float alpha = 1.f;
    };
    struct LineInst { float a[4], b[4], c[4]; };
    std::vector<LineInst> lines_;
    void emit(const Stroke& s, float reveal, float alpha, float scale = 1.f);
    float strokeLen(const Stroke& s) const;
    void emitAll(const std::vector<Stroke>& ss, float reveal, float alpha);
    vec3 roleColor(Role r) const;
    float weightPx(Weight w) const;

    // ---- Dimensions: the last placed piece, the stack's height, the well's width.
    // The last part's dimension: drawn in over 0.4 s, held, then faded out quickly; anything landing above the
    // part or a clear lifts it at once (life jumps it to the start of its fade).
    static constexpr float DIM_HOLD = 1.5f, DIM_FADE = 0.3f;  // seconds (from the lock)
    struct Dim { float x0, x1, y; float t; float life; bool alive; int value; };
    Dim pieceDim_{};
    float stackShown_ = 0.f;     // the stack's dimensioned height (rows), gliding
    int stackRows_ = 0;
    float stackDimT_ = 0.f;      // time since the height changed
    void dimH(float x0, float x1, float y, float yRef0, float yRef1, float reveal, float alpha, Role role, std::vector<Stroke>& out) const;
    void dimV(float y0, float y1, float x, float xRef, float reveal, float alpha, Role role, std::vector<Stroke>& out) const;
    void arrow(vec2 tip, vec2 dir, Role role, float alpha, std::vector<Stroke>& out) const;
    struct Label { std::string text; vec2 pos; float size; float alpha; Role role; bool vertical; bool center; };
    std::vector<Label> labels_;

    // ---- The sheet: border, zones, title block, revisions.
    int rev_ = 0;                // revisions (clears)
    float revT_ = 9.f;           // time since the last revision
    float cloudT_ = 9.f;         // a quad's revision cloud
    void buildSheet(std::vector<Stroke>& out, float lvA, bool bare);
    float sheetInk_ = 1.f; // the title block's lettering and marks (the setup letters it, the teardown fades it)
    std::string dwgNo_ = "BP-0000";

    // ---- Pieces.
    int ids_[22][10] = {};
    int nextId_ = 1;
    void syncIds(const Game& g);
    struct CellInst { float a[4], b[4], c[4], d[4]; };
    std::vector<CellInst> cells_;
    // (drop: how far it has changed for the drop's color)
    void cell(float x, float y, float half, int mask, int type, float drop, float alpha, int kind, float hatchA,
              float erase, const vec3& line, float front);
    void buildBoard(const Game& g);
    // The ghost: a hidden line around the part's outline only, dashed run by run (pen-line instances, butt-ended
    // segments in the line color, drawn in their own MAX layer under the pieces).
    std::vector<LineInst> ghost_;
    void buildGhost(const int (&cells)[4][2], const vec3& color, float alpha);
    float cellLineW() const;  // the parts' outline width (pixels)
    struct Fading { float x, y; int type, mask; float t, drop; };  // a cleared cell being rubbed out
    std::vector<Fading> fading_;
    // a part just locked: a hard drop draws its hatching up from the impact; a soft landing only darkens the falling
    // part's lighter hatching to the locked one's (no redrawing)
    struct LockFx { int id; float minY, maxY, t; bool dropped; };
    std::vector<LockFx> lockFx_;

    // ---- Text: the world's lettering (dimensions, the title block); the HUD's is the host's (hudLine).
    struct Glyph { float x0, y0, x1, y1, ox, oy, w, h, adv; };
    struct Font {
        bool ok = false;
        GLuint tex = 0;
        float px = 64.f, scaleTT = 1.f, capH = 40.f;
        Glyph g[96];
        void* info = nullptr;
    };
    Font font_;
    void buildFont(Font& f, const unsigned char* ttf);
    float textWidth(const std::string& s, float size, float track) const;
    // Quads for a line of text from its top-left (pixels), with a slant and an optional quarter turn (reading up).
    void textQuads(const std::string& s, float x, float y, float size, float track, std::vector<float>& out,
                   float slant = 0.f, bool vertical = false) const;
    void drawText(const std::vector<float>& quads, const vec3& ink, float alpha, float halo = 0.85f);
    float fade_ = 1.f; // the frame's fade in, the HUD's own (it was lettered under the post's fade and dim)
    void drawHud(const std::vector<HudRect>& panels);
    void drawLabels();

    // ---- GL.
    GLuint progPaper_ = 0, progLine_ = 0, progLayer_ = 0, progCell_ = 0, progShape_ = 0, progText_ = 0, progPanel_ = 0, progPost_ = 0;
    GLuint quadVbo_ = 0, lineVao_ = 0, lineVbo_ = 0, cellVao_ = 0, cellVbo_ = 0, shapeVao_ = 0, shapeVbo_ = 0,
           textVao_ = 0, textVbo_ = 0;
    ugl::Target sceneT_, lineT_;
    mat4 vp_;
    vec2 viewC_{0, 0}, viewH_{22, 12.4f};
    float pxPerUnit_ = 20.f;

    // ---- Song, variant.
    int variant_ = 0;
    bool palSet_ = false;
    Palette pal_{}, basePal_{};
    uint64_t seed_ = 1;

    // ---- The machine on the sheet (drawing.cpp): how far the pen is, the drop's move, how it opens.
    // A view's place and turn, in numbers that can be eased from one to another
    struct Aim { float a = 0, b = 0, c = 0, size = 1, x = 0, y = 0, k = 0, apart = 0; };
    static Aim mixAim(const Aim& a, const Aim& b, float t);
    static blueprint::View viewOf(const Aim& a);
    // A drop's two ways to open the machine
    enum Opening { EXPLODED, SECTION };
    struct Opened { Aim aim; float cut = 0.f; };  // where it stands, and how far its section plane has gone in
    static Opened openedAs(int subject, int first, float bars);
    static Aim openAim(int subject, int how, float bars);
    static vec4 cutPlane(int subject, const Aim& a, float in);
    blueprint::Drafting drafting_;
    std::vector<blueprint::View> views_;
    blueprint::Inks inks_;
    int subject_ = -1;                    // the machine
    int opening_ = -1;                    // how the coming drop (or the one in play) opens it first
    bool opened_ = false;                 // a drop has: the next one takes the other way
    float drawn_ = 0.f, held_ = 0.f;      // the pen's way through it; seconds since it was begun
    bool lift_ = false, wantNew_ = false; // the drawing being lifted off for the next one; asked for
    float lift01_ = 0.f;
    float turn01_ = 0.f, apart_ = 0.f;    // its plan turned up into the machine; a chorus takes it further apart
    float ink_ = 1.f;                     // fainter in a break
    double machine_ = 0.0, barsSeen_ = -1.0; // its own clock, in bars; the song's bar last seen
    float pace_ = 0.5f, orbit_ = 0.f;     // how fast it runs; the slow turn of its view
    float dropBars_ = 0.f;                // bars since the hit
    DropMove move_;
    Rng draw_{1};
    int level_ = 1;
    bool dropMode_ = false;
    void newSong();
    void stageMachine(const Frame& f, bool isDrop, float dt);
    void annotate(float alpha);
    void drawMachine(float alpha, bool bare);
    void penLayer(const std::vector<LineInst>& lines);  // those lines over the scene (gathered with MAX)

    bool slowOn_ = false;
    float slow_ = 0.f;
    float overT_ = -1.f, over_ = 0.f;
    float dimT_ = 0.f;
    float time_ = 0.f;
    Bridge bridge_;
};
