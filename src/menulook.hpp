#pragma once
// How the menu looks (Menu: its state, its keys): a flat galaxy under a soft light. One deep violet ground, a few stars,
// the game's planet and plain words; the camera leaves the planet for each screen. The Voyage is the galaxy's arm:
// every level a little planet on it, the camera close to the one chosen, or back far enough to hold them all (`wide`).
// It only draws, from a View of the menu filled each frame, and moves with the menu's music.
//   menulook.cpp   the view, the words, the screens but the Voyage's
//   menuspace.cpp  the planets, the stars, the galaxy (OpenGL)
//   menulogo.cpp   the game's logo: the planet, its four pieces
//   menunebula.cpp the flat nebula behind them
//   menuvoyage.cpp the Voyage's screen
#include <string>
#include <unordered_map>
#include <vector>

#include "menu.hpp"
#include "menubeat.hpp"

class MenuLook {
public:
    explicit MenuLook(Menu& menu);
    ~MenuLook();
    void frame(int w, int h);
    void cut() { cut_ = true; } // (the next frame at its place, no travel to it)
    // ---- the whole voyage at once: opened by up / down (or the bumpers, Page Up / Down), or for a moment as one comes in
    // (any key ends it: `opening`); up / down there go WIDE_STEP levels at a time
    static constexpr int WIDE_STEP = 10;
    bool wide() const { return wide_; }
    bool opening() const { return hold_ > 0.f; }
    void setWide(bool on) { wide_ = on; hold_ = 0.f; }
    // A level's planet anywhere (the debrief's path, the title card's; pixels, the frame w x h; `later`: seconds added to the
    // menu's own time, by which it turns;
    // `last` false: others follow at once, flush() then sends them out together). `lit`: 0 in grey, not beaten yet, to 1 in its
    // colours; `next` 0 .. 1: the light round the one to beat.
    void levelPlanet(int w, int h, int level, const std::string& world, float x, float y, float r, float lit, float alpha,
                     float next = 0.f, float later = 0.f, bool last = true);
    void flush();
    void levelFaces(int levels); // the first levels' faces made now, and all their planets are drawn with
    static Col levelColor(const std::string& world) { return palette(worldCol(worldName(world))); } // its planet's

private:
    using F = Painter::Font;
    static constexpr F LIGHT = F::JOSEFIN_LIGHT, REG = F::JOSEFIN, BOLD = F::JOSEFIN_BOLD;
    Menu& m;
    Painter& p;

    // ---- the menu as it stands
    struct Level {
        std::string world, song, artist;
        bool cleared = false, next = false;
        int best = 0;
        float speed = 1.f; // how fast it falls on the difficulty chosen, as the card before its song says it (carddiff.hpp)
        float heat = 0.f; // that speed's place among its difficulty's, 0 .. 1: its colour
        Col col; // its world's
    };
    struct Row { std::string label, what, value; bool off = false; }; // (what it is, under its name)
    struct Card { std::string name; int percent = 0, songs = 0; bool add = false; };
    struct Slot { std::string name, points, played; bool empty = true, inUse = false; int percent = 0; };
    struct View {
        Menu::Screen screen = Menu::TITLE;
        Menu::Screen from = Menu::TITLE; // the place left for this one
        float t = 0, dt = 0;
        bool first = true, portrait = false;
        float intro = 99.f, enter = 99.f; // (since the game opened; since the menu came back from a run)
        bool pad = false;                 // the gamepad used last (its buttons' names)
        int title = 0;
        std::vector<std::string> titles;
        // the voyage open: its levels on the difficulty chosen
        std::string voyage;
        std::vector<Level> levels;
        int level = 0, next = 0, cleared = 0, diff = 0;
        int bestRun = 0;
        float press = 9.f;     // since OK was pressed on a level
        float levelAge = 99.f; // since this one was chosen (what replaces what fades in)
        // the voyages, free play's playlists; what is typed, said
        std::vector<Card> voyages, playlists;
        int voyageSel = 0, step = 0;
        bool shuffle = false, onShuffle = false, typing = false, msgBad = false, playlistLocked = false;
        std::string text, msg, hintKey, hint;
        int freeMode = 0, freeDiff = 0, freeRow = 0, playlist = 0, freeLevel = 0, hyperFrom = 99;
        bool freeShown[Menu::FREE_ROWS] = {};
        int64_t record[FREE_MODE_COUNT] = {}; // (hundredths of a second; 0: none)
        struct WorldItem { std::string name; Col col; int face = 0; bool on = true; };
        std::vector<WorldItem> worlds; // free play's worlds
        std::string worldsState;   // "ALL 61", "12 OF 61", the one on alone
        int world = 0, worldsOn = 0;
        bool diffIn = false;      // the difficulty's frame entered
        bool worldIn = false;     // in the world chosen, at its switch (-1) or a variant
        int variantAt = -1;
        std::vector<std::pair<std::string, bool>> variants; // the chosen world's, whether each is on
        bool anyVariant = false;  // (NONSTOP: any of them)
        bool oneWorld = false;    // (NONSTOP: one to choose)
        float worldAge = 99.f, worldsNo = 0; // (since this one was chosen; the word when the last one stays on)
        // OPTIONS, GAMEPAD, GRAPHICS: rows (kept while the camera leaves them); a note or a question in their place
        std::string rowsTitle;
        std::vector<Row> rows;
        int row = 0;
        float rowsAge = 99.f;
        std::vector<std::string> note;
        std::vector<Slot> slots;
        int slot = 0;
        bool confirm = false, yes = false;
        std::string slotNote;
    } v;
    void fill(int w, int h);
    std::vector<Row> rowsOf(Menu::Screen s) const;
    Menu::Screen rowsScreen_ = Menu::OPTIONS;
    float lastT_ = -1.f;
    int lastLevel_ = -1;
    // the music: each band 0 .. 1, everything (a slow sway without music)
    float band[MenuBeat::BANDS] = {}, loud = 0;

    // ---- the plane drawn in: the frame in units, 1080 high (landscape; at least 1920 across) or 1080 across (portrait),
    // U pixels each; units (x, y) at the pixels ox + x k, oy + y k
    float U = 1, VW = 1920, VH = 1080, TOP = 0, BOT = 1080;
    float LEFT = 0; // (pixels, at the left of x = 0: a phone held flat, the pad's cross there; the sky goes on under it)
    float across() const { return LEFT + VW * U; } // the whole picture's width, pixels
    float ox = 0, oy = 0, k = 1;
    void screenPlane() { ox = LEFT; oy = 0.f; k = U; }
    float X(float x) const { return ox + x * k; }
    float Y(float y) const { return oy + y * k; }
    void rect(float x, float y, float w, float h, Col c, float r = 0.f) { p.rrect(X(x), Y(y), w * k, h * k, r * k, c, 1.f); }
    // a frame round what goes together, gold as it is the chosen one (`on` 0 to 1)
    void card(float x, float y, float w, float h, float on, float a = 1.f) {
        rect(x, y, w, h, tone(0xffffff, a * (0.04f + 0.05f * on)), 26);
        p.rrectLine(X(x), Y(y), w * k, h * k, 26 * k, (3.f + 2.f * on) * k, mixc(tone(0xffffff, 0.22f * a), tone(0xffcf6b, a), on), 1.f);
    }
    void disc(float x, float y, float r, Col c) { p.circle(X(x), Y(y), r * k, c, 1.f); }
    void line(float x0, float y0, float x1, float y1, float w, Col c) { p.line(X(x0), Y(y0), X(x1), Y(y1), w * k, c); }
    float fade_ = 1.f;
    void fade(float a) { fade_ = a; p.setFade(a); } // (the planets' too)

    // ---- words (sharp at any size: the large ones from their own glyphs)
    float text(F f, const std::string& s, float x, float y, float size, Col c, int align = -1, float track = 0.f);
    float width(F f, const std::string& s, float size, float track = 0.f) { return p.width(f, s, 100.f, track) * sized(size) / 100.f; }
    // ---- on a touch screen (Menu::setTouch): small words no smaller than they read there, rows a finger apart, targets
    // where the keys' names were, an arrow back; `live_` while the screen drawn is the one there (its targets count)
    static constexpr float SMALLEST = 12.f, FINGER = 45.f; // CSS pixels
    bool cut_ = false;
    bool touch() const { return m.touch_ > 0.f; }
    float sized(float size) const { return touch() ? std::max(size, SMALLEST * m.touch_ / U) : size; }
    float apart(float step) const { return touch() ? std::max(step, FINGER * m.touch_ / U) : step; } // from a row to the next
    // (held flat, the pad's right hand stands over the menu, 180 pixels of it at most: index.php, placePad)
    float hand() const { return touch() && !v.portrait ? 190.f * m.touch_ / U : 0.f; }
    bool live_ = false;
    void hit(float x, float y, float w, float h, Menu::What what, int i = 0) {
        if (live_ && touch()) m.targets_.push_back({X(x), Y(y), X(x + w), Y(y + h), what, i});
    }
    float button(float x, float y, const std::string& s, bool main, Menu::What what, float size = 40, float pad = 46, int i = 0); // y: its middle; its width
    void back(float x, float y);
    // a page's title and the arrow back: upright under fingers on one line, the arrow first; `y0`: where the page hangs from (pageTop)
    float pageTop(float upright, float wide) const { return !v.portrait ? wide : touch() ? TOP + 94 : TOP + upright; }
    float heading(const std::string& s, float x, float y0, Col c, float size = 84.f); // the title's width
    std::string fit(F f, std::string s, float size, float track, float w);                // cut to a width
    std::string dots(F f, const std::string& s, float size, float track, float w);        // the same, with dots
    float fitText(F f, const std::string& s, float x, float y, float size, float w, Col c, float track, float least = 0.75f); // smaller to fit, then cut
    float cap(float x, float y, float h, const std::string& s, float a = 1.f); // a key's cap; its width
    float say(float x, float y, float h, const std::string& key, const std::string& what, float a = 1.f); // keys, what they do; its width
    void said(float x, float y, float w, int align = -1); // the message, else the hint and its key
    // a row's value, next to its name in another colour: right after it, or in a column just after the longest name of the list
    static constexpr float VALUE_GAP = 0.9f; // (in ems)
    void value(const std::string& s, float x, float y, float size, float on, bool off = false, F f = F::JOSEFIN);
    void optionIcon(int i, float x, float y, float size, Col c); // OPTIONS' rows: a drawing in lines, its box's corner at (x, y)
    size_t warm_ = 0;

    // ---- what moves
    std::unordered_map<int, float> eased_;
    float ease(int id, float target, float rate = 12.f); // a value easing to its target (`id` its own); the first time it is there at once
    static Col lighten(Col c, float a) { return mixc(c, tone(0xffffff, c.a), a); }
    static float ss(float a, float b, float x) { return smoothstepf(a, b, x); }
    struct Spring {
        float x = 0, vel = 0;
        bool set = false;
        void to(float target, float omega, float dt);
    };
    // the camera's travel over a plane: a point of it (x, y on screen, units) and its scale; it zooms about the one point
    // that stays put, with a soft start and a soft end
    struct Pose { float x = 0, y = 0, s = 1; };
    struct Travel {
        Pose from, to, now;
        float t = 1;
        bool set = false;
        void go(Pose target, float seconds, float dt);
    } cam_;
    float wasW_ = 0, wasH_ = 0; // (the frame last drawn)
    // (the options' pages are one place, as the camera goes)
    static Menu::Screen placeOf(Menu::Screen s) { return s == Menu::GAMEPAD || s == Menu::GRAPHICS || s == Menu::EXPERIENCE || s == Menu::MENU || s == Menu::HANDLING ? Menu::OPTIONS : s; }
    float there(Menu::Screen s) const; // how far the camera is at a place
    float near_(Menu::Screen s) const; // how much its words show on the way (the ones left first, then the ones reached)
    Pose rest(Menu::Screen s) const;   // where the logo's planet is on a screen
    // the plane in which a page laid out for the camera at `at` shows, the camera being at `now`
    void pagePlane(const Pose& now, const Pose& at) { k = U * now.s / at.s; ox = LEFT + U * now.x - at.x * k; oy = U * now.y - at.y * k; }

    // ---- the screens
    void draw();
    void title(float a);
    void freePlay(float a);
    void worldsPage(float a);
    // words sliding sideways in a frame `w` wide at x: near its sides, where there are more (`more` 0 .. 1: left, right),
    // their letters go one after the other
    static float sideways(float at, float w, const float more[2]);
    void letters(const std::string& s, float x, float at, float y, float size, float track, Col c, float w, const float more[2]);
    int lastWorld_ = -1;
    int worldsWere_ = -1;    // how many were on
    float wave_ = 99.f;      // seconds since many changed at once (ALL, ALONE): it goes out from the one chosen
    void slots(float a);
    void voyages(float a);
    void options(float a);
    void handling(float a, float y0); // (menuhandling.cpp)
    void tryWell(float x, float y, float cell);
    void typed(float x, float y, float w, float size, const char* what); // the line typed

    // ---- colours: eight that go together on the ground, and cream; a world's nearest among them
    static Col worldCol(const std::string& name);
    static Col palette(Col c);
    static bool plain(Col c) { return c.r > 0.99f && c.g > 0.99f && c.b > 0.99f; } // (white, out of the palette: VANILLA's, a bare sphere)
    static Col worldOf(Col c, int which); // a planet's two colours for one of them
    static std::string worldName(const std::string& spec); // as it is said (spec: its id, a variant after it)

    // ---- discs, drawn together: flush() sends them out, the painter's shapes then go over them (pixels)
    // STAR a plain one; BALL a moon, lit; PLANET a little planet with its own face, drawn from its
    // seed, `ringed` or not, `turn` how far it has turned, `lit` and `next` as levelPlanet's
    enum Kind { STAR, BALL, PLANET };
    struct Body { float x, y, r, kind, seed, lit, ringed, turn, alpha, c1[3], c2[3], tilt, next; };
    std::vector<Body> bodies_;
    void body(const Body& b);
    // what a level's planet has round it, by its number: a ring (its half-length and how much it leans, in the planet's radius)
    // or a moon (its way's half-length, its radius); such a planet is a little smaller (`size`)
    struct PlanetBody {
        static constexpr float RING = 1.62f, RING_LEAN = 0.36f, MOON_WAY = 1.36f, MOON = 0.20f;
        bool ringed = false, mooned = false;
        float tilt = 0.f, size = 1.f;
        static PlanetBody of(int level);
    };
    void planet(int level, Col own, float x, float y, float r, float lit, float alpha, float next = 0.f);
    static int faceSeed(int level); // (its last three bits: which kind of face)
    void face(int level);           // its face worked out, once
    static constexpr int FACE_W = 384;
    std::vector<int> faces_;        // the level each layer holds the face of
    int facesFor_ = 0;              // how many levels it is made for at least
    GLuint faceP_ = 0, facesTex_ = 0, facesFbo_ = 0;
    void shadow(float x, float y, float r, float a); // a soft one, on the ground
    void logo(float cx, float cy, float s, float opening); // the game's logo (menulogo.cpp)
    void makeLogo();
    void stars();
    struct Arm { vec2 c; float r, squash, at, tight, heart; }; // the galaxy: its heart, the chosen level's distance and angle, how fast it winds in
    void galaxy(const Arm& a, float farFrom, float farTo, float slide, float show);
    void make(); // (the programs, once)
    bool pale_ = true; // (the planets drawn on the menu's own ground)
    GLuint logoP_ = 0;
    GLuint bodyP_ = 0, galaxyP_ = 0, vao_ = 0, quad_ = 0, inst_ = 0;
    struct Star { float x, y; };
    std::vector<Star> stars_;
    void nebula(); // the flat nebula over the ground (menunebula.cpp)
    void nebulaField();
    GLuint nebulaP_ = 0, nebulaTex_ = 0;
    int nebulaUp_ = -1; // (the fields' texture: for a wide frame or an upright one)

    // ---- the voyage (menuvoyage.cpp)
    bool wide_ = false;
    float hold_ = 0.f;                   // (seconds left of the opening)
    float wideT_ = 0.f, wideE_ = 0.f;    // how far back the camera is, 0 .. 1; the same eased
    float turns_ = 0.f;                  // whole turns, so that it takes the short way
    std::string seen_;                   // the voyage, the difficulty and the levels cleared as last opened
    Menu::Screen was_ = Menu::TITLE;
    float drawnAt_ = -9.f;
    Spring go_;                          // the cursor as it goes, in levels
    float drift_ = 0.f;                  // how far the stars have slid with the cursor
    struct Lit { float lit = 0, next = 0; }; // a planet's colours come, the light of the one to beat
    std::vector<Lit> lit_;
    std::string litOf_;
    int litDiff_ = -1;
    float quick_ = 0.f; // (seconds left of a change of difficulty)
    int diffWas_ = -1;
    float diffT_ = 9.f;
    struct At { float x, y, s; };
    struct Measure { // an arm's lengths, by how far round it they are (radians from its start)
        static constexpr float STEP = 0.02f;
        float squash = 0, at = 0, tight = 0, thin = 0, from = 0;
        std::vector<float> len;
        void of(const Arm& a, float thin, float from, float to);
        float length(float round) const;
        float round(float length) const;
    } closeM_, wideM_;
    float closeStep_ = 0.f, wideStep_ = 0.f;
    void measure();
    struct Seat { // a level's planet this frame
        float x = 0, y = 0, r = 0, circle = 0, chosen = 0, deep = 0;
        bool comes = false; // (its colours are coming)
        PlanetBody body;
        float reach(float x, float y) const;
    };
    std::vector<Seat> seats_;
    void seat(float here);
    int n() const { return (int)v.levels.size(); }
    Arm close() const;
    Arm whole() const;
    float planetSize() const { return v.portrait ? 38.f : 45.f; }
    float go() const;
    At place(float d) const; // a level `d` from the one chosen
    float past(float d) const;
    Pose seen(const Pose& q);
    void widen();
    float unlit(int level) const;
    void light();
    void behind();
    void way(float on);
    void planets(float on, float here);
    void marks(float on);
    float marksAt() const;
    float figure() const;
    void words(float x, float y, float w);
    void top(float a);
    void hints(float x, float y, float a);
    void voyage(float a);
};
