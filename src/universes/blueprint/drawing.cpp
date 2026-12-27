// BLUEPRINT's machines on the sheet, one at a time, drawn on both sides of the well as a drafting office would: its
// elevation and its section on the left, laid out on one axis, the machine itself on the right, turning up out of its
// plan. The pen lays the construction first, traces the contours part by part, washes and hatches them, then
// dimensions; the machine runs, slowly, in its true ratios; a new section of the song, another machine. In a DROP that
// very drawing leaves the margin, whichever machine it is, and opens round the well, one drop exploded, the next cut by
// a section plane; a long one goes from one to the other every eight bars.
#include <algorithm>
#include <cmath>

#include <cstdlib>

#include "layout.hpp"
#include "universes/blueprint/blueprint.hpp"

using namespace blueprint;
using ugl::set1f;
using ugl::set1i;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

namespace {
constexpr float DEG = PI / 180.f;
vec3 lin(unsigned v) { return ugl::toLinear({((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}); }

// A sheet (sRGB): its blue, its well's ground, its inks, the deeper blue of its drop, the seven parts (I O T S Z J L),
// the machines' metals in colour.
struct Sheet {
    const char* name;
    unsigned paper, paper2, well, line, cons, dim, accent, ink;
    unsigned deep, deep2, deepWell;
    unsigned piece[7]; // I O T S Z J L
    unsigned metal[METALS]; // steel brass copper dark red blue
};
const Sheet SHEETS[4] = {
    // Prussian blue brushed on rag paper, the lines the paper's own white
    {"CYANOTYPE", 0x15467c, 0x0c3160, 0x0e3668, 0xf4f1e6, 0x7fa9cf, 0xd9e4ea, 0xffcf5a, 0xf4f1e6, 0x08213f, 0x061830, 0x071c36,
     {0x35d3f2, 0xffd23c, 0xd088f8, 0x5fd95a, 0xff7466, 0x82a8ff, 0xffa030}, {0x8fbfe8, 0xf0b440, 0xe07f4a, 0x3f6f9d, 0xe8574a, 0x3e8fe0}},
    // slate blue-green linen film, ivory and coral
    {"SLATE", 0x22607c, 0x194a62, 0x184a62, 0xeef6e8, 0x7db3b0, 0xcfe6dc, 0xff9468, 0xeef6e8, 0x0a2a3a, 0x071f2c, 0x082432,
     {0x5fe3e0, 0xffd955, 0xea9ef2, 0x92e650, 0xff8276, 0x98b8ff, 0xffb050}, {0xa9c9c6, 0xe9c063, 0xf08a5c, 0x3d7f88, 0xf06a5c, 0x46a5b8}},
    // midnight, a CAD screen: each part on its layer
    {"CAD", 0x0c1a4a, 0x081236, 0x091439, 0x8fe9ff, 0x3f62b8, 0x7fb6ff, 0xffc233, 0xdff2ff, 0x050b24, 0x04081a, 0x040920,
     {0x22d8f5, 0xffe03a, 0xd45cf5, 0x44e07a, 0xff5a68, 0x6488ff, 0xff9026}, {0x86b4ff, 0xffc64d, 0xff7f50, 0x3856b8, 0xff4f7a, 0x2fc4e8}},
    // bright ultramarine, an ammonia print, pure white and yellow
    {"DIAZO", 0x2f49d8, 0x2137b4, 0x17288f, 0xffffff, 0xa0b2ff, 0xdde4ff, 0xffe64a, 0xffffff, 0x111c6c, 0x0c1452, 0x0d1658,
     {0x42e6ff, 0xffe135, 0xff98f4, 0x62ec6c, 0xff786c, 0xc6d2ff, 0xffa636}, {0xb4c4ff, 0xffd35a, 0xff8c66, 0x4a63e0, 0xff5f86, 0x59b4ff}},
};

mat4 turnOf(float a, float b, float c, float s) { return scale(s) * rotX(a) * rotY(b) * rotZ(c); }
float ease(float t) { t = saturate(t); return t * t * t * (t * (t * 6.f - 15.f) + 10.f); }
std::vector<vec2> ringPts(vec2 c, float r, int n) {
    std::vector<vec2> p;
    for (int i = 0; i <= n; i++) p.push_back({c.x + r * std::cos(TAU * i / n), c.y + r * std::sin(TAU * i / n)});
    return p;
}
} // namespace

const char* BlueprintUniverse::sheetName(int v) { return SHEETS[v & 3].name; }

BlueprintUniverse::Palette BlueprintUniverse::sheetPalette(int v, bool drop) {
    const Sheet& s = SHEETS[v & 3];
    Palette p;
    p.paper = lin(drop ? s.deep : s.paper);
    p.paper2 = lin(drop ? s.deep2 : s.paper2);
    p.well = lin(drop ? s.deepWell : s.well);
    p.line = lin(s.line); p.cons = lin(s.cons); p.dim = lin(s.dim); p.accent = lin(s.accent); p.ink = lin(s.ink);
    for (int i = 0; i < 7; i++) p.piece[i] = lin(s.piece[i]);
    p.outline = lerp(p.line, vec3(1.f), 0.6f);
    return p;
}

// A new song: the first of its drops' two ways drawn from it, another machine
void BlueprintUniverse::newSong() {
    draw_ = Rng(seed_ ^ 0xB1DEull);
    opening_ = nextDrop(draw_, -1, 2, "REFALL_BLUEPRINT_DROP");
    opened_ = false;
    wantNew_ = true;
}

// ---- Views

BlueprintUniverse::Aim BlueprintUniverse::mixAim(const Aim& a, const Aim& b, float t) {
    Aim o;
    const float *p = &a.a, *q = &b.a;
    float* r = &o.a;
    for (int i = 0; i < (int)(sizeof(Aim) / sizeof(float)); i++) r[i] = lerpf(p[i], q[i], t);
    o.size = std::exp(lerpf(std::log(a.size), std::log(b.size), t));
    return o;
}

View BlueprintUniverse::viewOf(const Aim& a) {
    View v;
    v.turn = turnOf(a.a, a.b, a.c, a.size);
    v.center = {a.x, a.y};
    v.k = a.k;
    v.apart = a.apart;
    v.zNear = 70.f; v.zFar = -70.f;
    return v;
}

// ---- The drop: where a machine stands round the well, taken apart or in section

BlueprintUniverse::Aim BlueprintUniverse::openAim(int subject, int how, float bars) {
    const float sway = std::sin(bars * TAU / 16.f), turn = 0.8f * bars; // (a slow life of the view's own)
    Aim t;
    t.k = 1.f / 60.f;
    if (how == EXPLODED) // along its axis, across the sheet
        switch (subject) {
        case CLOCK: t.a = 0.16f; t.b = (44.f + 3.f * sway) * DEG; t.size = 3.1f; t.y = 0.4f; t.x = -5.f; t.apart = 4.4f; break;
        case RADIAL: t.a = -0.34f; t.b = 0.5f + 0.12f * sway; t.size = 6.6f; t.apart = 1.05f; break;
        case GEARBOX: t.a = 0.32f; t.b = (56.f + turn) * DEG; t.size = 6.4f; t.apart = 1.6f; break;
        case TURBINE: t.a = 0.26f; t.b = (66.f + 5.f * sway) * DEG; t.size = 5.8f; t.apart = 1.05f; break;
        default: t.a = 0.12f; t.b = (90.f + 4.f * sway) * DEG; t.c = 0.25f * bars; t.size = 6.4f; t.apart = 1.f; break;
        }
    else
        switch (subject) {
        case CLOCK: t.a = -0.12f; t.b = 0.1f * sway; t.c = PI / 2; t.size = 5.4f; t.x = 0.5f; t.y = 0.2f; break;
        case RADIAL: t.a = -0.08f; t.b = 0.16f * sway; t.size = 10.4f; break;
        case GEARBOX: t.a = -0.2f; t.b = 0.3f + 0.08f * sway; t.size = 11.4f; break;
        case TURBINE: t.a = 0.06f; t.b = 90.f * DEG - 0.1f * sway; t.size = 10.f; t.k = 1.f / 90.f; break;
        default: t.a = 0.08f; t.b = 90.f * DEG - 0.06f * sway; t.c = 0.25f * bars; t.size = 9.f; break;
        }
    return t;
}

// `bars` after the hit (0: as it hits). Eight of them one way, on the bar lines: open at once, a breath half way, shut
// again; it turns to the other way while it is shut, and opens there on the next bar.
BlueprintUniverse::Opened BlueprintUniverse::openedAs(int subject, int first, float bars) {
    const float held = 0.6f; // how far apart it already is as it is about to burst: its parts beside the well, not behind
    const int eights = (int)std::floor(std::max(bars, 0.f) / 8.f);
    const float u = std::max(bars, 0.f) - 8.f * eights;
    const int how = (first + eights) & 1;
    auto quick = [](float x) { return 1.f - std::pow(1.f - saturate(x), 4.f); };
    const float in = quick(u / 0.75f), shut = smoothstepf(6.1f, 7.2f, u), other = smoothstepf(6.9f, 8.f, u);
    Opened o;
    o.aim = mixAim(openAim(subject, how, bars), openAim(subject, 1 - how, bars), ease(how == EXPLODED ? (u - 5.8f) / 1.8f : (u - 6.4f) / 1.6f));
    float apart;
    if (how == EXPLODED) {
        const float breath = u < 4.f ? smoothstepf(3.f, 4.f, u) : 1.f - quick((u - 4.f) / 0.75f);
        apart = lerpf(held, 1.f, in) - 0.4f * breath;
        apart *= 1.f - shut;
        o.cut = subject == TURBINE ? 1.f - shut : 0.f; // (its casings stay open on what they hold)
    } else {
        const float breath = u > 1.f ? 0.5f - 0.5f * std::cos((u - 1.f) * TAU / 4.f) : 0.f;
        apart = held * other;
        o.cut = in * (1.f - 0.3f * breath) * (1.f - shut) + (subject == TURBINE ? other : 0.f);
    }
    o.aim.apart = openAim(subject, EXPLODED, bars).apart * apart;
    return o;
}

// The section plane, `in` 0 (in front of the whole machine) .. 1 (in its middle): across the axis, or along it, facing
// the eye.
vec4 BlueprintUniverse::cutPlane(int subject, const Aim& a, float in) {
    // (across: it comes in aslant, the flat faces it takes off going bit by bit)
    const float slant = 0.32f * (1.f - in), sn = std::sin(slant), cs = std::cos(slant);
    switch (subject) {
    case CLOCK: return {0, sn, cs, lerpf(2.2f, -0.075f, in)};
    case RADIAL: return {sn, 0, cs, lerpf(1.8f, 0.045f, in)};
    case GEARBOX: return {sn, 0, cs, lerpf(0.85f, 0.f, in)};
    default: break;
    }
    const mat4 r = turnOf(a.a, a.b, a.c, 1.f);
    vec3 e(r.at(2, 0), r.at(2, 1), 0.f);
    const float n = length(e);
    e = n > 0.05f ? e / n : vec3(0, -1, 0);
    return {e.x, e.y, 0, lerpf(subject == TURBINE ? 1.42f : 1.06f, 0.f, in)};
}

void BlueprintUniverse::stageMachine(const Frame& f, bool isDrop, float dt) {
    const MusicState& m = f.music;
    const bool playing = overT_ < 0.f;
    // ---- the drop's move
    move_.lead = 2.9f;
    move_.back = 2.6f;
    if (!f.paused) move_.move(isDrop, m, playing, std::max(dt, 1e-4f));
    if (opening_ < 0) newSong();
    const float s = move_.s;
    const bool away = move_.how == DropMove::AWAY;

    // ---- its clocks
    if (!f.paused) {
        double d = dt * 0.5;
        if (m.hasSong) {
            const double b = m.beat / 4.0;
            d = barsSeen_ > -0.5 ? b - barsSeen_ : 0.0;
            if (d < 0.0 || d > 0.25) d = 0.0; // a seek
            barsSeen_ = b;
        }
        const float slow = subject_ == CLOCK ? 1.f : 0.5f;
        pace_ = approach(pace_, !away && move_.how != DropMove::BACK ? 1.f : slow, 1.1f, dt);
        machine_ += d * pace_ * (overT_ >= 0.f ? std::max(0.f, 1.f - overT_ / 3.f) : 1.f);
        if ((isDrop || move_.how == DropMove::COMING) && m.hasSong) { // on the beat: its bars the song's
            double off = m.beat / 4.0 - machine_;
            off -= std::round(off);
            machine_ += off * (1.0 - std::exp(-1.6 * dt));
        }
        orbit_ += (float)d * lerpf(1.f, 0.35f, slow_);
        // (from the hit; as the drop ends, it stays as it is rather than shut for the other way)
        const float before = dropBars_;
        dropBars_ = isDrop || move_.how == DropMove::BACK ? dropBars_ + (float)d : 0.f;
        const float shutting = std::floor(before / 8.f) * 8.f + 6.1f;
        if (!isDrop && before < shutting) dropBars_ = std::min(dropBars_, shutting);
        held_ += dt;
    }

    // ---- the drawing: lifted off for the next, or the pen on it
    if (!f.paused && playing) {
        const bool known = m.hasSong && m.toDrop >= 0.f;
        const bool coming = known && m.toDrop < 24.f;
        // a new section (never one so young, nor within a drop's reach)
        bool change = subject_ < 0 || (wantNew_ && held_ > 13.f && away && !isDrop && !(coming && m.toDrop < 9.f));
        if (coming && away && subject_ == STAIR && held_ > 5.f && m.toDrop > 6.5f && m.toDrop < 17.f) change = true; // (the machines open better)
        if (level_ == 0 && subject_ >= 0 && subject_ != STAIR) change = false;
        if (change && !lift_) { lift_ = true; lift01_ = subject_ < 0 ? 1.f : 0.f; wantNew_ = false; }
        if (held_ > 13.f && away) wantNew_ = false;
        if (lift_) {
            lift01_ = std::min(1.f, lift01_ + dt / 1.1f);
            if (lift01_ >= 1.f) {
                // (test hook: REFALL_BLUEPRINT_MACHINE=1..5 keeps to one)
                static const char* only = std::getenv("REFALL_BLUEPRINT_MACHINE");
                int next = (int)(draw_.next() % SUBJECTS);
                while (next == subject_ || (coming && next == STAIR)) next = (next + 1) % SUBJECTS;
                if (only) next = std::clamp(std::atoi(only) - 1, 0, SUBJECTS - 1);
                subject_ = next;
                drafting_.prepare(subject_);
                lift_ = false;
                lift01_ = 0.f;
                drawn_ = 0.f;
                turn01_ = 0.f;
                held_ = 0.f;
            }
        } else {
            // (in time for the drop, whatever the section)
            float secs = level_ == 0 ? 16.f : level_ == 1 ? 9.f : 6.5f;
            if (coming) secs = std::min(secs, std::max(1.5f, (m.toDrop - 1.2f) / std::max(0.05f, 1.f - drawn_)));
            if (!away) secs = std::min(secs, 2.2f);
            drawn_ = std::min(1.f, drawn_ + dt / secs * smoothstepf(0.35f, 0.95f, f.setup));
        }
        // once it is drawn, its plan turns up into the machine
        turn01_ = std::min(1.f, turn01_ + dt / 5.f * smoothstepf(0.22f, 0.5f, drawn_));
    }
    if (subject_ < 0) return;
    ink_ = approach(ink_, level_ == 0 ? 0.62f : 1.f, 0.9f, dt);
    apart_ = approach(apart_, level_ >= 2 ? 1.f : 0.f, 0.5f, dt);
    if (isDrop) opened_ = true;
    else if (away && opened_) { // the drop is over: the next one opens the other way
        opened_ = false;
        opening_ = nextDrop(draw_, opening_, 2, "REFALL_BLUEPRINT_DROP");
        wantNew_ = true;
    }

    // ---- inks
    const Sheet& sh = SHEETS[variant_ & 3];
    inks_.line = pal_.line; inks_.hidden = pal_.cons; inks_.accent = pal_.accent; inks_.paper = pal_.paper;
    for (int i = 0; i < METALS; i++) inks_.metal[i] = lin(sh.metal[i]);
    inks_.light = {-0.45f, 0.65f, 0.62f};

    // ---- where its views stand
    views_.clear();
    const float hw = viewH_.x, x0 = 11.7f, x1 = hw - 0.75f, W = x1 - x0;
    const bool room = W > 3.5f;
    const float k = std::clamp(W / 9.6f, 0.3f, 1.12f), xR = (x0 + x1) * 0.5f, xL = -xR;
    const float rise = ease(turn01_), sway = std::sin(orbit_ * TAU / 24.f);
    const float ink = ink_ * (1.f - ease(lift01_));
    std::vector<Aim> left;
    Aim right;
    switch (subject_) {
    case CLOCK:
        left.push_back({0, 0, 0, 2.36f * k, xL, 0.65f, 0, 0});
        right = {0.42f * rise, -0.66f * rise + 0.16f * sway * rise, 0, 2.28f * k, xR, 0.75f, 0, 0.4f * rise};
        break;
    case RADIAL:
        left.push_back({0, 0, 0, 2.62f * k, xL, 5.1f, 0, 0});
        left.push_back({0, PI / 2, 0, 2.3f * k, xL - 0.6f * k, -4.55f, 0, 0});
        right = {-58.f * DEG * rise, 0, 0.35f * sway * rise + 0.25f * rise, 2.55f * k, xR, 0.9f, 0, 0.62f * rise * lerpf(0.55f, 1.f, apart_)};
        break;
    case GEARBOX:
        left.push_back({0, 0, 0, 3.1f * k, xL, 5.15f, 0, 0});
        left.push_back({0, PI / 2, 0, 3.1f * k, xL + 0.3f, -4.35f, 0, 0});
        right = {-60.f * DEG * rise, 0, 0.4f * rise + 0.3f * sway * rise, 2.85f * k, xR, 0.6f, 0, 1.1f * rise * lerpf(0.75f, 1.f, apart_)};
        break;
    case TURBINE:
        left.push_back({0, 0, 0, 3.35f * k, xL, 5.05f, 0, 0});
        left.push_back({0, PI / 2, 0, 2.36f * k, xL, -4.3f, 0, 0});
        right = {-64.f * DEG * rise, 0, 0.5f * rise + 0.25f * sway * rise, 3.0f * k, xR, 0.5f, 0, 0.42f * rise * lerpf(0.6f, 1.f, apart_)};
        break;
    default:
        left.push_back({0, 0, orbit_ * TAU / 16.f, 4.15f * k, xL, 5.0f, 0, 0});
        left.push_back({-PI / 2, 0, 0, 1.95f * k, xL, -4.75f, 0, 0});
        right = {-66.f * DEG * rise, 0, orbit_ * TAU / 16.f, 3.75f * k, xR, 0.0f, 0, 0};
        break;
    }
    // ---- the drop: the drawing on the right goes to its place there, the others with it, lifted on their way
    Opened to = openedAs(subject_, opening_, dropBars_);
    if (subject_ == STAIR) { to.aim.c += right.c; to.cut = 0.f; } // (it keeps turning; cut, it would fall to pieces)
    const float gone = smoothstepf(0.f, 0.55f, s), share = s > 0.f ? 0.3f : 0.f;
    if (room) for (size_t i = 0; i < left.size(); i++) {
        View v = viewOf(mixAim(left[i], to.aim, s));
        v.drawn = drawn_;
        v.ink = v.wash = ink * (1.f - gone);
        v.hidden = i == 0 && subject_ != RADIAL ? 0.25f : 0.f;
        v.weight = 0.92f;
        if (share > 0.f) { v.d0 = 0.15f * i; v.d1 = 0.15f * i + 0.14f; }
        // the engine's elevation is a section across its cylinders; the second view, one along the axis
        if (subject_ == RADIAL && i == 0) { v.cutting = true; v.cut = {0, 0, 1, 0.045f}; }
        if (i == 1 && subject_ != STAIR) { v.cutting = true; v.cut = {-1, 0, 0, 0.002f}; }
        if (v.ink > 0.004f) views_.push_back(v);
    }
    const Aim a = mixAim(right, to.aim, s);
    View v = viewOf(a);
    v.d0 = share;
    v.drawn = drawn_;
    v.wash = room ? ink : ink * s;
    v.ink = v.wash * lerpf(1.f, 0.95f, s);
    v.color = smoothstepf(0.12f, 1.f, s);
    v.weight = lerpf(1.f, 1.12f, s);
    v.glow = s * s * smoothstepf(0.f, 0.25f, dropBars_); // (its light from the hit on)
    // (the turbofan's casings are open on the sheet already)
    const float cut = lerpf(subject_ == TURBINE ? rise : 0.f, to.cut, smoothstepf(0.f, 1.f, s));
    if (cut > 0.0005f) {
        v.cutting = true;
        v.cut = cutPlane(subject_, a, cut);
        v.cutInk = s;
    }
    views_.push_back(v);
}

// The construction: axes through the views and from one to the other, the circles everything is set out on, the
// overall dimension.
void BlueprintUniverse::annotate(float alpha) {
    if (subject_ < 0 || views_.empty()) return;
    const Machine& m = drafting_.machine(subject_);
    const float s = move_.s, gone = 1.f - smoothstepf(0.f, 0.4f, s);
    const float a = alpha * gone * ink_ * (1.f - ease(lift01_)) * (1.f - over_ * 0.6f);
    if (a <= 0.004f || views_.size() < 2) return;
    const float t = drawn_;
    auto V = [](float x, float y) { return vec2{x, y}; };
    auto put = [&](std::vector<vec2> p, Weight w, Pattern pt, Role r, float al, float t0, float t1) {
        Stroke k;
        k.pts = std::move(p); k.w = w; k.pat = pt; k.role = r; k.alpha = al;
        emit(k, ease((t - t0) / (t1 - t0)), a);
    };
    const View& v0 = views_[0];
    const float size0 = length(vec3(v0.turn.at(0, 0), v0.turn.at(1, 0), v0.turn.at(2, 0)));
    const vec2 c0 = v0.center;
    const bool two = views_.size() > 2;
    const float R0 = m.radius * size0;
    // the circles, bright while they serve, then left faint under the drawing
    const float after = lerpf(1.f, 0.42f, smoothstepf(0.35f, 0.7f, t));
    int i = 0;
    for (const vec2& c : m.circles) {
        put(ringPts(c0, c.x * size0, 96), W_THIN, c.y > 0.5f ? P_CENTER : P_SOLID, R_CONS, 0.9f * after, 0.02f + 0.03f * i, 0.24f + 0.03f * i);
        i++;
    }
    for (const vec4& c : m.rounds) {
        const vec2 p{c0.x + c.x * size0, c0.y + c.y * size0};
        put(ringPts(p, c.z * size0, 72), W_THIN, P_CENTER, R_CONS, 0.9f * after, 0.02f + 0.03f * i, 0.24f + 0.03f * i);
        const float e = c.z * size0 + 0.35f;
        put({V(p.x - e, p.y), V(p.x + e, p.y)}, W_THIN, P_CENTER, R_CONS, 0.8f * after, 0.f, 0.16f);
        i++;
    }
    if (m.rounds.empty()) {
        put({V(c0.x - R0 - 0.45f, c0.y), V(c0.x + R0 + 0.45f, c0.y)}, W_THIN, P_CENTER, R_CONS, 0.9f, 0.f, 0.14f);
        put({V(c0.x, c0.y + R0 + 0.45f), V(c0.x, c0.y - R0 - 0.45f)}, W_THIN, P_CENTER, R_CONS, 0.9f, 0.f, 0.14f);
    }
    if (two) {
        const View& v1 = views_[1];
        const vec2 c1 = v1.center;
        const float size1 = length(vec3(v1.turn.at(0, 0), v1.turn.at(1, 0), v1.turn.at(2, 0)));
        if (subject_ == STAIR) {
            const float y0 = c1.y + m.z0 * size1, y1 = c1.y + m.z1 * size1;
            put({V(c1.x, y1 + 0.3f), V(c1.x, y0 - 0.3f)}, W_THIN, P_CENTER, R_CONS, 0.9f, 0.02f, 0.18f);
        } else {
            const float x0 = c1.x + m.z0 * size1 - 0.4f, x1 = c1.x + m.z1 * size1 + 0.4f;
            put({V(x0, c1.y), V(x1, c1.y)}, W_THIN, P_CENTER, R_CONS, 0.9f, 0.02f, 0.18f);
        }
    }
    // the overall dimension of the elevation, last
    const float dt = saturate((t - 0.84f) / 0.16f);
    if (dt > 0.f && m.rounds.empty()) {
        std::vector<Stroke> d;
        const float y = c0.y - R0 - 0.62f, r = m.radius * size0;
        dimH(c0.x - r, c0.x + r, y, c0.y - 0.3f, c0.y - 0.3f, dt, 0.75f * a, R_DIM, d);
        for (const Stroke& k : d) emit(k, 1.f, 1.f);
        const char* mm[SUBJECTS] = {"820", "1240", "386", "2150", "2400"};
        labels_.push_back({mm[subject_], V(c0.x, y + 0.42f), 0.42f * pxPerUnit_, 0.9f * a * dt, R_DIM, false, true});
    }
}

void BlueprintUniverse::penLayer(const std::vector<LineInst>& lines) {
    if (lines.empty()) return;
    GLint back = 0;
    glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &back);
    lineT_.bind();
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT);
    glEnable(GL_BLEND);
    glBlendEquation(GL_MAX);
    glUseProgram(progLine_);
    setMat(progLine_, "uVP", vp_);
    set1f(progLine_, "uPxPerUnit", pxPerUnit_);
    glBindVertexArray(lineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, lineVbo_);
    glBufferData(GL_ARRAY_BUFFER, lines.size() * sizeof(LineInst), lines.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)lines.size());
    glBlendEquation(GL_FUNC_ADD);
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)back);
    glViewport(0, 0, width_, height_);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progLayer_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, lineT_.tex);
    set1i(progLayer_, "uLayer", 0);
    ugl::drawFullscreen();
}

// The machine: its faces, its lines; in a drop, the well's ground over it.
void BlueprintUniverse::drawMachine(float alpha, bool bare) {
    if (subject_ < 0 || views_.empty() || alpha <= 0.004f) return;
    std::vector<View> v = views_;
    for (View& w : v) { w.ink *= alpha; w.wash *= alpha; }
    const float s = move_.s;
    drafting_.faces(subject_, v, machine_, inks_, viewC_, viewH_, sceneT_.fbo, gfx::effectsLow() ? 0.f : smoothstepf(0.3f, 1.f, s));
    lineT_.bind();
    glClearColor(0.f, 0.f, 0.f, 0.f);
    glClear(GL_COLOR_BUFFER_BIT);
    drafting_.lines(subject_, v, machine_, inks_, viewC_, viewH_, std::max(1.15f, 1.75f * height_ / 1080.f));
    sceneT_.bind();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progLayer_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, lineT_.tex);
    set1i(progLayer_, "uLayer", 0);
    ugl::drawFullscreen();
    if (s > 0.001f && !bare) {
        glUseProgram(progPanel_);
        set4f(progPanel_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
        set3f(progPanel_, "uGround", pal_.paper);
        set3f(progPanel_, "uWellC", pal_.well);
        set1f(progPanel_, "uPx", pxPerUnit_);
        set1f(progPanel_, "uWell", 0.94f * smoothstepf(0.f, 0.3f, s));
        set1f(progPanel_, "uCols", 0.93f * smoothstepf(0.f, 0.4f, s));
        const float bx = viewC_.x + viewH_.x - 0.3f, by = viewC_.y - viewH_.y + 0.3f;
        set4f(progPanel_, "uBlock", bx - 7.4f, by, bx, by + 2.55f);
        ugl::drawFullscreen();
    }
}
