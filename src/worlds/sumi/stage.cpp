// SUMI's drops (see stage.hpp).
#include "universes/sumi/stage.hpp"

#include <cmath>
#include <cstddef>
#include <cstdlib>

#include "layout.hpp"
#include "universes/sumi/stageshaders.hpp"

namespace {

using ugl::set1f;
using ugl::set1i;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;
using ugl::U;

constexpr int STRIP = 14; // a mark's pieces along its curve

vec2 v2(float x, float y) { return vec2{x, y}; }
vec2 operator+(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
vec2 operator-(vec2 a, vec2 b) { return {a.x - b.x, a.y - b.y}; }
vec2 operator*(vec2 a, float k) { return {a.x * k, a.y * k}; }
float len(vec2 a) { return std::sqrt(a.x * a.x + a.y * a.y); }
vec2 dir(float a) { return v2(std::cos(a), std::sin(a)); }
float hashf(float x) { const float s = std::sin(x * 12.9898f + 4.1f) * 43758.5453f; return s - std::floor(s); }
float easeOut(float x) { x = 1.f - saturate(x); return 1.f - x * x * x; }
float ease(float x) { x = saturate(x); return x * x * x * (10.f + x * (6.f * x - 15.f)); }

const float LEAD[4] = {2.4f, 1.8f, 2.4f, 2.8f}; // how long before the hit each one starts
constexpr float LEAVE = 1.8f;                   // how long one takes to dry away
constexpr int KOI_FLOATS = 9;                   // a point of the carp's

} // namespace

bool SumiStage::init(GLuint (*compile)(const char*, const char*, const char*)) {
    move_.back = LEAVE;
    glGenVertexArrays(1, &emptyVao_);
    progStroke_ = compile(sumi_shaders::STROKE_VS, sumi_shaders::STROKE_FS, "sumi strokes");
    progFloat_ = compile(sumi_shaders::STAGE_VS, sumi_shaders::FLOAT_FS, "sumi float");
    progCrag_ = compile(sumi_shaders::STAGE_VS, sumi_shaders::CRAG_FS, "sumi crags");
    progKoi_ = compile(sumi_shaders::KOI_VS, sumi_shaders::KOI_FS, "sumi carp");
    glGenVertexArrays(1, &koiVao_);
    glBindVertexArray(koiVao_);
    glGenBuffers(1, &koiVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, koiVbo_);
    for (int i = 0; i < 3; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, i < 2 ? 4 : 1, GL_FLOAT, GL_FALSE, KOI_FLOATS * sizeof(float), (void*)(sizeof(float) * 4 * i));
    }

    std::vector<vec2> strip;
    for (int i = 0; i <= STRIP; i++) {
        strip.push_back(v2((float)i / STRIP, -1.f));
        strip.push_back(v2((float)i / STRIP, 1.f));
    }
    glGenVertexArrays(1, &markVao_);
    glBindVertexArray(markVao_);
    glGenBuffers(1, &stripVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, stripVbo_);
    glBufferData(GL_ARRAY_BUFFER, strip.size() * sizeof(vec2), strip.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glGenBuffers(1, &markVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, markVbo_);
    for (int i = 0; i < 6; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Mark), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glBindVertexArray(0);
    marks_.reserve(1024);
    mesh_.reserve(12000);
    return true;
}

SumiStage::~SumiStage() {
    for (GLuint p : {progStroke_, progFloat_, progCrag_, progKoi_}) glDeleteProgram(p);
    glDeleteVertexArrays(1, &emptyVao_);
    glDeleteVertexArrays(1, &markVao_);
    glDeleteVertexArrays(1, &koiVao_);
    glDeleteBuffers(1, &koiVbo_);
    glDeleteBuffers(1, &stripVbo_);
    glDeleteBuffers(1, &markVbo_);
}

void SumiStage::song(uint64_t seed) {
    draw_ = Rng(seed ^ 0x5D70ull);
    next_ = -1;
}

float SumiStage::hush(const Act& a) {
    static const float DEPTH[DROPS] = {0.55f, 1.f, 0.35f, 1.f};
    return a.on ? DEPTH[a.which] * smoothstepf(0.f, 1.f, a.in * ease(1.f - a.out)) : 0.f;
}

bool SumiStage::holds(const Act& a) { return a.on && (!a.leaving || ease(1.f - a.out) > 0.4f); }

// The next drop's painting comes in; the one before it, if it is still there, goes on leaving beside it.
void SumiStage::begin(const Sheet& s) {
    if (a_.on && old_.on) { a_.leaving = a_.hit = false; return; } // (jumps in the song, three in a row: this one comes back)
    const bool beside = a_.on;
    if (beside) { old_ = std::move(a_); old_.leaving = true; }
    a_ = Act{};
    a_.on = true;
    a_.own = beside;
    a_.which = last_ = next_;
    next_ = -1;
    a_.clock = -LEAD[a_.which];
    a_.rng = Rng(draw_.next());
    if (a_.which == BAMBOO) growBamboo(s);
    a_.head[0] = -0.65f; a_.head[1] = 2.30f; a_.head[2] = -2.35f;
}

void SumiStage::update(const MusicState& m, bool playing, float dt, float slow, const Sheet& s) {
    if (dt <= 0.f) return;
    beat_ = m.beat;
    // (test hook: REFALL_SUMI_DROP=1 the bamboo, 2 suminagashi, 3 the scroll, 4 the carp, keeps to one)
    if (next_ < 0) next_ = nextDrop(draw_, last_, DROPS, "REFALL_SUMI_DROP");
    const bool idle = move_.how == DropMove::AWAY || move_.how == DropMove::BACK;
    if (idle) move_.lead = LEAD[next_];
    move_.move(m.inDrop && playing, m, playing, dt);
    const bool wanted = move_.how != DropMove::AWAY && move_.how != DropMove::BACK;
    // (the next drop so close that the move stays: a new painting all the same)
    if (wanted && (idle || (a_.hit && !move_.on))) begin(s);
    a_.leaving = !wanted;
    a_.hit = a_.hit || move_.on;
    if (old_.on) step(old_, dt, slow, s);
    if (a_.on) step(a_, dt, slow, s);
    // the scroll leaves gently, runs from the hit, slows as the drop ends
    float pace = -1.f;
    for (const Act* a : {&old_, &a_})
        if (a->on && a->which == SCROLL)
            pace = (3.1f * smoothstepf(-1.8f, 0.2f, a->clock) + 3.2f * smoothstepf(-0.2f, 0.2f, a->clock) * std::exp(-std::max(a->clock, 0.f) * 0.9f)) * (0.15f + 0.85f * a->gone);
    pace_ = pace >= 0.f ? pace : approach(pace_, 0.f, 1.5f, dt);
}

void SumiStage::step(Act& a, float dt, float slow, const Sheet& s) {
    const float wdt = dt * lerpf(1.f, 0.35f, slow);
    if (a.leaving) {
        a.out += dt / LEAVE;
        if (a.out >= 1.f) { a.on = false; return; }
        if (a.clock > 0.f) a.clock += wdt; // (called off before its hit: it stays as it is)
    } else {
        a.out = std::max(0.f, a.out - dt / LEAVE);
        // The painting's clock is the time from the hit. One that starts late catches up: to be there on the beat if it
        // is known, else quicker from the hit on.
        if (!move_.on && move_.to >= 0.f) {
            if (-move_.to > a.clock + 0.1f) a.clock += -a.clock * std::min(1.f, dt / std::max(move_.to, 1e-3f));
            else a.clock = std::max(a.clock, -move_.to);
        } else {
            const float behind = std::max(0.f, move_.since - a.clock);
            a.clock += wdt * (1.f + 2.5f * smoothstepf(0.f, 0.8f, behind));
            if (move_.how == DropMove::THERE && a.clock < 0.f && a.clock > -0.1f) a.clock = 0.f;
        }
        a.in = a.own ? std::max(a.in, ease(1.f + a.clock / LEAD[a.which])) : move_.s;
    }
    a.gone = smoothstepf(0.f, 1.f, ease(1.f - a.out));
    if (a.which == SCROLL) a.way += pace_ * wdt;
    if (a.which == CARP) {
        std::swap(a, a_); // (what paints works on a_)
        swim(s, wdt);
        std::swap(a, a_);
    }
}

SumiStage::Mark& SumiStage::mark(int kind, vec2 a, vec2 b, vec2 c, vec2 d, float w, float alpha, float seed) {
    Mark k{{a, b, c, d}, w, (float)kind, seed, alpha, 0.f, 1.f, 0.35f, 0.f, 1.f, 0.6f, kind == DISC ? 0.f : a_.gone, 0.f, w, {}};
    k.len = 0.5f * (len(d - a) + len(b - a) + len(c - b) + len(d - c));
    marks_.push_back(k);
    return marks_.back();
}

void SumiStage::shared(GLuint p, const Sheet& s) {
    glUseProgram(p);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, s.paperTex);
    set1i(p, "uPaper", 0);
    set4f(p, "uView", s.c.x, s.c.y, s.h.x, s.h.y);
    set3f(p, "uPaperCol", s.paper);
    set3f(p, "uAccent", s.accent);
    set3f(p, "uInk", s.ink);
    set3f(p, "uInk2", s.ink2);
    set1f(p, "uPx", s.px);
    set1f(p, "uOnDark", s.onDark);
    set1f(p, "uShow", s.show);
    const float* q = layout::RIGHT_COLUMN;
    set4f(p, "uQuiet", q[0] + (layout::compact ? 0.f : 0.9f), q[2] - (layout::compact ? 0.f : 0.9f), layout::LEFT_COLUMN[1], q[3]);
}

void SumiStage::drawMarks(const Sheet& s) {
    if (marks_.empty()) return;
    shared(progStroke_, s);
    setMat(progStroke_, "uVP", s.vp);
    set1f(progStroke_, "uPxV", s.px);
    glBindVertexArray(markVao_);
    glBindBuffer(GL_ARRAY_BUFFER, markVbo_);
    glBufferData(GL_ARRAY_BUFFER, marks_.size() * sizeof(Mark), marks_.data(), GL_STREAM_DRAW);
    glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, (STRIP + 1) * 2, (GLsizei)marks_.size());
}

void SumiStage::draw(const Sheet& s) {
    if (!on() || s.show < 0.004f) return;
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    auto paint = [&] {
        marks_.clear();
        switch (a_.which) {
        case BAMBOO: bamboo(s); break;
        case FLOAT: floatInk(s); break;
        case SCROLL: scroll(s); break;
        default: carp(s); break;
        }
        drawMarks(s);
    };
    if (old_.on) {
        std::swap(a_, old_);
        paint();
        std::swap(a_, old_);
    }
    if (a_.on) paint();
}

// ---------------------------------------------------------------- 1: the bamboo in the wind
// Two old culms on one side, one on the other, pale ones behind them in the mist. They grow joint by joint
// over the last beats; on the hit the wind takes them and every leaf opens at once, then it blows in gusts of two bars.

void SumiStage::growBamboo(const Sheet& s) {
    a_.culms.clear();
    const bool tall = s.h.x < 13.f;
    struct Plan { float x, w, lean, bend, alpha, tone; };
    static const Plan WIDE[] = {
        {-19.4f, 0.32f, 0.02f, 1.4f, 0.30f, 0.6f}, {12.2f, 0.26f, 0.03f, 1.5f, 0.26f, 0.6f}, {21.4f, 0.34f, -0.05f, 1.3f, 0.34f, 0.5f},
        {-14.5f, 0.50f, -0.055f, 0.95f, 0.95f, 0.f}, {15.2f, 0.62f, 0.02f, 0.85f, 1.f, 0.f}, {18.6f, 0.40f, -0.02f, 1.15f, 0.9f, 0.f}};
    static const Plan TALL[] = {
        {-0.56f, 0.24f, 0.00f, 1.3f, 0.30f, 0.6f}, {0.54f, 0.24f, 0.01f, 1.3f, 0.30f, 0.6f},
        {-0.99f, 0.36f, 0.01f, 0.6f, 0.92f, 0.f}, {0.98f, 0.42f, -0.01f, 0.6f, 1.f, 0.f}};
    const int n = tall ? 4 : 6;
    for (int i = 0; i < n; i++) {
        Plan p = tall ? TALL[i] : WIDE[i];
        Culm c{tall ? p.x * s.h.x : p.x * std::max(s.h.x / 22.f, 0.75f), p.w, p.lean, p.bend, p.alpha, p.tone, a_.rng.range(0.f, 90.f), a_.rng.range(0.f, 0.25f), {}};
        float h = -a_.rng.range(0.3f, 2.4f), step = 3.1f + 1.6f * p.w;
        while (h < 2.f * s.h.y + 4.f) {
            c.nodes.push_back(h);
            h += step * a_.rng.range(0.92f, 1.1f);
            step *= 1.03f;
        }
        a_.culms.push_back(c);
    }
}

void SumiStage::bamboo(const Sheet& s) {
    const float foot = s.c.y - s.h.y - 0.4f, H = 2.f * s.h.y;
    const float hit = a_.clock;
    const bool tall = s.h.x < 13.f;
    const float low = layout::LEFT_COLUMN[1], high = layout::LEFT_COLUMN[3]; // the HUD's columns, foot and top
    // the wind over the sheet: a gust every two bars crossing it, the hit's own dying down over some seconds
    auto wind = [&](float x) {
        const float ph = (float)std::fmod(beat_ / 8.0, 1.0) - x * 0.006f;
        const float g = 0.5f - 0.5f * std::cos(TAU * ph);
        const float blow = 0.32f + 0.5f * g * g + 0.9f * smoothstepf(-0.15f, 0.55f, hit) * std::exp(-std::max(hit, 0.f) * 0.55f);
        return blow * (0.12f + 0.88f * smoothstepf(-0.3f, 0.5f, hit)) * a_.gone;
    };
    // the mist they stand in
    for (int i = 0; i < 3; i++) {
        const float x = (i - 1) * 0.72f * s.h.x + 1.5f * std::sin(hit * 0.11f + i * 2.f);
        mark(WASH, v2(x - 9.f, foot + 1.5f + i), v2(x - 3.f, foot + 3.f), v2(x + 3.f, foot + 1.f), v2(x + 9.f, foot + 2.5f - i * 0.5f),
             3.4f, 0.16f * smoothstepf(-1.6f, 0.3f, hit) * a_.gone, 3.f + i).tone = 0.6f;
    }
    for (size_t ci = 0; ci < a_.culms.size(); ci++) {
        const Culm& c = a_.culms[ci];
        const float W = wind(c.x), far = 1.f - c.alpha;
        const float tremble = 0.05f * std::sin(hit * 2.1f + c.seed) * W;
        auto at = [&](float h) {
            const float k = std::max(h, 0.f) / H;
            const float b = (W * 3.0f + tremble) * c.bend * k * k;
            return v2(c.x + c.lean * h + b, foot + h - 0.10f * b * k);
        };
        // painted from the foot, joint after joint
        const float up = H * 1.15f * smoothstepf(-1.9f + c.late, 0.05f + 0.3f * c.late, hit);
        const float alpha = c.alpha * a_.gone;
        for (size_t i = 0; i + 1 < c.nodes.size(); i++) {
            const float h0 = c.nodes[i], h1 = c.nodes[i + 1];
            if (up < h0) break;
            const float g = 0.10f * c.w;
            const vec2 a = at(h0 + g), d = at(h1 - g);
            Mark& k = mark(CULM, a, at(lerpf(h0, h1, 0.34f)), at(lerpf(h0, h1, 0.66f)), d, c.w * (1.f - 0.25f * h0 / H), alpha, c.seed + i * 3.7f);
            k.dry = 0.42f;
            k.tone = c.tone;
            k.reveal = saturate((up - h0) / (h1 - h0)) * 1.05f;
            k.cover = far < 0.3f ? a_.gone : 0.f;
            if (up < h1) continue;
            // the ring: a dark hooked line laid across the gap
            const vec2 q = at(h1), t = at(h1 + 0.1f) - at(h1 - 0.1f);
            const vec2 n = v2(t.y, -t.x) * (1.f / std::max(len(t), 1e-4f)), al = v2(-n.y, n.x);
            const float w = c.w * 1.12f * (1.f - 0.25f * h1 / H);
            Mark& r = mark(LINE, q - n * w + al * (0.16f * c.w), q - n * (w * 0.5f) - al * (0.07f * c.w), q + n * (w * 0.5f) - al * (0.07f * c.w), q + n * w + al * (0.20f * c.w),
                           0.05f + 0.10f * c.w, alpha, c.seed + i);
            r.taper = 0.35f;
            r.dry = 0.1f;
            r.tone = c.tone;
        }
        // twigs at the joints, a spray of leaves at the end of each: they open on the hit, from the culm outwards
        for (size_t i = 1; i + 1 < c.nodes.size(); i++) {
            const float h = c.nodes[i];
            if (h < (tall ? 0.10f : 0.24f) * H || h > H + 1.f) continue;
            if (tall && foot + h > low - 0.5f && foot + h < high + 3.6f) continue; // (bare beside the HUD's columns)
            for (int sp = 0; sp < 2; sp++) {
                const float id = c.seed + i * 7.3f + sp * 31.f;
                if (!tall && hashf(id) < (far > 0.3f ? 0.45f : 0.12f)) continue;
                const float side = tall && far < 0.3f ? (c.x < 0.f ? 1.f : -1.f) : ((i + sp) & 1) ? 1.f : -1.f; // (upright: into the sheet)
                const float open = easeOut((hit + 0.12f - 0.30f * hashf(id + 1.f)) / 0.7f);
                const float twig = easeOut((hit + 0.75f - 0.35f * hashf(id + 2.f)) / 0.7f);
                if (twig <= 0.f) continue;
                const float flut = 0.10f * W * std::sin(hit * (2.6f + hashf(id + 3.f)) + id);
                const vec2 q = at(h);
                float a = side > 0 ? 0.85f : PI - 0.85f;
                a += (hashf(id + 4.f) - 0.5f) * 0.6f;
                a += (0.05f - a) * std::min(0.45f * W, 0.6f) + flut;
                const float tl = (1.3f + 1.7f * hashf(id + 5.f)) * (0.6f + 0.6f * c.w) * twig;
                const vec2 e = q + dir(a) * tl + v2(0.f, -0.12f * tl);
                Mark& tw = mark(LINE, q, q + dir(a + 0.25f) * (tl * 0.35f), q + dir(a + 0.1f) * (tl * 0.7f), e, 0.045f + 0.03f * c.w, 0.85f * alpha, id);
                tw.tone = c.tone;
                if (open <= 0.f) continue;
                const int leaves = 2 + (int)(hashf(id + 6.f) * 3.99f);
                const float spread = 1.1f + 1.3f * hashf(id + 8.f), droop = side * (0.25f + 0.7f * hashf(id + 9.f));
                for (int l = 0; l < leaves; l++) {
                    const float ld = id + l * 1.7f;
                    // hanging fanwise from the twig's end, streaming with the wind
                    const float fan = ((l + 0.5f) / leaves - 0.5f) * spread;
                    float la = -PI * 0.5f + droop + fan + (hashf(ld) - 0.5f) * 0.45f;
                    const float stream = -0.22f + 0.5f * fan * 0.5f + 0.12f * std::sin(hit * (3.1f + 1.5f * hashf(ld + 2.f)) + ld * 5.f);
                    la += (stream - la) * std::min(0.62f * W, 0.8f);
                    const float ll = (1.3f + 2.5f * hashf(ld + 1.f) * (1.f - 0.25f * std::fabs(fan))) * (0.72f + 0.5f * c.w) * open;
                    const vec2 r = e + (q - e) * (0.22f * hashf(ld + 7.f) * l);
                    const vec2 dl = dir(la), nl = v2(-dl.y, dl.x);
                    const float sag = (hashf(ld + 3.f) - 0.35f) * 0.16f * ll;
                    Mark& lf = mark(LEAF, r, r + dl * (0.33f * ll) + nl * (sag * 0.7f), r + dl * (0.66f * ll) + nl * sag, r + dl * ll - nl * (sag * 0.4f),
                                    (0.12f + 0.062f * ll) * (0.55f + 0.45f * open), alpha * (0.75f + 0.25f * hashf(ld + 4.f)), ld);
                    lf.dry = 0.16f + 0.22f * hashf(ld + 5.f);
                    lf.tone = c.tone;
                }
            }
        }
    }
    // leaves torn off, carried across; one in two in the accent
    for (int i = 0; i < 9; i++) {
        const float every = 5.2f, id = i * 3.1f;
        const float t = hit + 0.1f - i * 0.33f + (i > 3 ? -0.6f : 0.f);
        if (t < 0.f) continue;
        const float k = std::floor(t / every), f = t / every - k, r = id + k * 17.f;
        const float x = -s.h.x - 1.5f + f * (2.f * s.h.x + 5.f);
        const float y = s.c.y + s.h.y * (1.25f * hashf(r) - 0.2f) - f * s.h.y * (0.5f + 0.5f * hashf(r + 1.f)) + 0.7f * std::sin(f * 9.f + r);
        const float a = -0.35f + 0.8f * std::sin(f * 13.f + r * 2.f), l = 0.9f + 0.6f * hashf(r + 2.f);
        const vec2 q = v2(x, y), d = dir(a), n = v2(-d.y, d.x);
        Mark& lf = mark(LEAF, q, q + d * (0.33f * l) + n * (0.12f * l), q + d * (0.66f * l) + n * (0.12f * l), q + d * l, 0.17f, 0.9f * a_.gone * (tall ? smoothstepf(high - 0.5f, high + 1.f, y) + smoothstepf(low + 0.5f, low - 1.f, y) : 1.f), r);
        lf.tone = i % 2 ? 0.f : 2.f;
        lf.dry = 0.12f;
    }
}

// ---------------------------------------------------------------- 2: suminagashi

// where the current (the shader's, but its finest grain) has carried what is seen at p
static vec2 carried(vec2 p, float k, float t) {
    float f = 0.135f, a = 3.1f;
    for (int i = 0; i < 4; i++) {
        p = p + v2(std::sin(p.y * f + t * 0.10f + i * 1.9f), std::cos(p.x * f * 1.13f - t * 0.09f + i * 2.7f)) * (a * k);
        f *= 1.75f;
        a *= 0.52f;
    }
    return p;
}

constexpr float CLOSE = 7.f; // how long one takes to close again

void SumiStage::floatInk(const Sheet& s) {
    const bool tall = s.h.x < 13.f;
    const float t = std::max(a_.clock + 2.f, 0.f), comb = 0.30f + 0.95f * (1.f - std::exp(-t * 0.11f));
    if (a_.inks.empty()) {
        // under the board: the rings that open round it; then one on each side, on the hit
        a_.inks.push_back({v2(0.f, -1.f), -1.5f, tall ? 330.f : 175.f, 12.f, 3.f, -1.f, -1.f});
        a_.inks.push_back({carried(tall ? v2(4.f, 15.5f) : v2(16.4f, 3.2f), comb, t), -0.12f, 30.f, 3.2f, 11.f, 2.f, -1.f});
        a_.inks.push_back({carried(tall ? v2(-5.f, -14.5f) : v2(-16.6f, -4.6f), comb, t), -0.02f, 26.f, 2.8f, 23.f, -1.f, -1.f});
    }
    // a new drop every two beats; past a dozen every bar, and the oldest (never the one under the board) closes again, its
    // rings thinning into clear water, the others coming back over it: a long drop goes on without end
    const int bar = (int)std::floor(beat_ / 2.0 + 0.02);
    const bool full = a_.let >= 11;
    if (!a_.leaving && a_.clock > 0.5f && bar != a_.bar && (!full || (bar & 1) == 0) && a_.inks.size() < 20) {
        if (full)
            for (size_t i = 1; i < a_.inks.size(); i++)
                if (a_.inks[i].out < 0.f) { a_.inks[i].out = a_.clock; break; }
        // (near the last ones, in turn on each side: rings in rings, pushed open)
        static const vec2 WIDE[6] = {{-17.4f, -2.2f}, {15.4f, 5.4f}, {-15.6f, -7.2f}, {18.4f, 0.6f}, {-18.6f, 5.6f}, {15.6f, -6.6f}};
        const int k = a_.let++;
        vec2 q = WIDE[k % 6];
        if (tall) q = v2(q.y * 0.9f, (q.x > 0.f ? 1.f : -1.f) * (15.f + 0.25f * q.y));
        q = q + v2(a_.rng.range(-0.6f, 0.6f), a_.rng.range(-0.6f, 0.6f));
        const float r = a_.rng.range(2.6f, 3.6f);
        a_.inks.push_back({carried(q, comb, t), a_.clock, r * r, a_.rng.range(1.3f, 2.4f), a_.rng.range(0.f, 90.f), k % 3 == 1 ? (float)a_.rng.irange(1, 3) : -1.f, -1.f});
    }
    if (!a_.leaving) a_.bar = bar;
    for (size_t i = 0; i < a_.inks.size();) {
        if (a_.inks[i].out >= 0.f && a_.clock - a_.inks[i].out > CLOSE) a_.inks.erase(a_.inks.begin() + i);
        else i++;
    }
    float drop[20 * 4], ring[20 * 4];
    int n = 0;
    for (const Ink& k : a_.inks) {
        const float t = a_.clock - k.t0;
        if (t <= 0.f) continue;
        // it spreads at once, then goes on slowly
        float r2 = k.r2 * (0.80f * (1.f - std::exp(-t * 2.6f)) + 0.20f * std::min(t / 8.f, 1.6f));
        if (n == 0) // (the one under the board: it barely shows round it, then opens on the hit)
            r2 = k.r2 * (0.36f * smoothstepf(0.f, 1.5f, t) + 0.44f * (1.f - std::exp(-std::max(a_.clock + 0.1f, 0.f) * 2.6f)) + 0.20f * std::min(t / 8.f, 1.6f));
        const float shut = k.out < 0.f ? 0.f : (a_.clock - k.out) / CLOSE;
        r2 *= 1.f - ease(shut);
        const float d[4] = {k.at.x, k.at.y, r2, k.seed}, r[4] = {k.a0, a_.gone * (1.f - smoothstepf(0.f, 0.45f, shut)), k.red, 0.f};
        std::copy(d, d + 4, drop + n * 4);
        std::copy(r, r + 4, ring + n * 4);
        n++;
    }
    if (!n) return;
    shared(progFloat_, s);
    set1i(progFloat_, "uCount", n);
    glUniform4fv(U(progFloat_, "uDrop"), n, drop);
    glUniform4fv(U(progFloat_, "uRing"), n, ring);
    set4f(progFloat_, "uFlow", comb, t, 0.f, 0.f);
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

// ---------------------------------------------------------------- 4: the carp
// One white and accent, one black, a smaller one white and ink, after each other round the board in the emptied sheet: their shadows glide in under
// the paper; on the hit they are painted from head to tail, and swim on, their wakes drawn behind them.

namespace {
// Their round: an oval about the board, the sheet's size.
struct Round {
    float A, B, L, up; // up: how much higher it passes over the columns' heads
    vec2 C;
    explicit Round(const SumiStage::Sheet& s) {
        const bool tall = s.h.x < 13.f;
        A = tall ? s.h.x - 3.4f : std::min(15.9f, s.h.x - 4.2f);
        B = tall ? s.h.y - 4.6f : s.h.y - 3.1f;
        L = tall ? 7.6f : 9.8f;
        C = s.c;
        up = tall ? 0.f : 1.25f; // (upright it dives behind them, there is no other way)
    }
    vec2 at(float th) const {
        const float c = std::cos(th), y = std::sin(th);
        return C + v2(A * c * (1.f + 0.03f * std::sin(3.f * th + 1.f)), B * y + up * std::max(y, 0.f) * y * (1.f + 4.f * c * c));
    }
    // the angle after a way swum from th: walked by small steps
    float walk(float th, float way) const {
        const int n = std::max(1, (int)std::ceil(std::fabs(way) / 0.6f));
        for (int i = 0; i < n; i++) {
            th += way / n * 0.01f / std::max(len(at(th + 0.005f) - at(th - 0.005f)), 1e-4f);
        }
        return th;
    }
};

// 1 behind the HUD's columns (the shaders' column(), without the corners)
float column(vec2 p) {
    const float x = std::fabs(p.x), *q = layout::RIGHT_COLUMN, in = layout::compact ? 0.f : 0.9f;
    return smoothstepf(q[0] + in - 0.6f, q[0] + in + 0.6f, x) * smoothstepf(q[2] - in + 1.f, q[2] - in - 0.8f, x)
         * smoothstepf(layout::LEFT_COLUMN[1] - 1.2f, layout::LEFT_COLUMN[1] + 0.6f, p.y) * smoothstepf(q[3] + 1.f, q[3] - 0.4f, p.y);
}
} // namespace

// They glide in slowly, dart on the hit, then go their round, quicker where the board hides them.
void SumiStage::swim(const Sheet& s, float dt) {
    const Round R(s);
    a_.breath += dt;
    for (float& th : a_.head) {
        const float hid = smoothstepf(9.5f, 4.f, std::fabs(R.at(th - 0.2f).x - s.c.x));
        const float v = (2.0f + 0.9f * smoothstepf(-0.4f, 0.f, a_.clock) + 4.5f * smoothstepf(-0.15f, 0.1f, a_.clock) * std::exp(-std::max(a_.clock, 0.f) * 1.4f)) * (1.f + 0.9f * hid);
        th = R.walk(th, v * dt);
        if (th > TAU) th -= TAU;
    }
}

void SumiStage::carp(const Sheet& s) {
    const Round R(s);
    const float L = R.L;
    auto at = [&](float th) { return R.at(th); };
    auto walk = [&](float th, float way) { return R.walk(th, way); };
    const float shadow = smoothstepf(-2.2f, -0.5f, a_.clock), paint = smoothstepf(-0.45f, 0.30f, a_.clock);
    const float stroke = (float)std::fmod(beat_ / 4.0, 1.0) * TAU; // a beat of the tail each bar
    constexpr int N = 90, FISH = 3;
    std::vector<float>& vtx = mesh_;
    vtx.clear();
    float tailAt[FISH];
    for (int pass = 0; pass < 2; pass++)
        for (int f = 0; f < FISH; f++) {
            const float ph = stroke + f * 2.3f, size = f == 2 ? 0.82f : 1.f;
            vec2 spine[N + 1];
            float th = walk(a_.head[f], 0.14f * L * size);
            const float step = 1.52f * L * size / N;
            for (int i = 0; i <= N; i++) {
                const float u = -0.14f + 1.52f * i / N;
                const vec2 a = at(th), b = at(th + 0.01f);
                vec2 t = b - a;
                t = t * (1.f / len(t));
                const float sway = (0.006f + 0.085f * std::max(u, 0.f) * std::max(u, 0.f)) * std::sin(ph - 4.6f * u) + 0.012f * std::sin(ph + 0.6f) * (1.f - std::max(u, 0.f));
                spine[i] = a + v2(-t.y, t.x) * (sway * L * size);
                th = walk(th, -step);
            }
            tailAt[f] = th;
            // Behind the HUD's columns it dives: its ink pales all along it, slowly from head to tail, no edge in it.
            float over[N + 1], pale[N + 1];
            for (int i = 0; i <= N; i++) over[i] = column(spine[i]);
            for (int i = 0; i <= N; i++) {
                float sum = 0.f, all = 0.f;
                for (int j = std::max(0, i - 36); j <= std::min(N, i + 36); j += 3) {
                    const float k = 0.5f + 0.5f * std::cos(PI * (j - i) / 37.f);
                    sum += k * over[j];
                    all += k;
                }
                pale[i] = 1.f - 0.62f * sum / all;
            }
            const float w = 0.34f * L * size;
            const vec2 off = pass ? v2(0.f, 0.f) : v2(0.55f, -0.75f);
            const float fish[4] = {pass ? 1.f + f : 0.f, 3.f + f * 11.f, std::sin(ph - 1.2f), pass ? (a_.gone < 1.f ? 2.f + a_.gone : paint * 1.25f) : shadow * std::min(1.f, 2.f * a_.gone)};
            const float painted = fish[3];
            for (int i = 0; i <= N; i++) {
                const vec2 a = spine[std::max(i - 1, 0)], b = spine[std::min(i + 1, N)];
                vec2 t = (a - b) * (1.f / std::max(len(a - b), 1e-4f));
                const vec2 n = v2(-t.y, t.x);
                const float u = -0.14f + 1.52f * i / N;
                for (int k = 0; k < 2; k++) {
                    const float v = k ? w : -w;
                    const vec2 p = spine[i] + off + n * v;
                    const float d[KOI_FLOATS] = {p.x, p.y, u, v / (L * size), fish[0], fish[1], fish[2], painted, pale[i]};
                    // (the strips joined by empty triangles)
                    if (i == 0 && k == 0 && !vtx.empty()) { vtx.insert(vtx.end(), vtx.end() - KOI_FLOATS, vtx.end()); vtx.insert(vtx.end(), d, d + KOI_FLOATS); }
                    vtx.insert(vtx.end(), d, d + KOI_FLOATS);
                }
            }
        }
    // their wakes: two lines drawn out behind each, and a ring left at the hit
    if (paint > 0.f)
        for (int f = 0; f < FISH; f++)
            for (int side = -1; side <= 1; side += 2) {
                vec2 q[4];
                float th = walk(tailAt[f], 0.55f * L);
                const float reach = L * (0.5f + 0.5f * smoothstepf(0.f, 2.f, a_.clock));
                for (int i = 0; i < 4; i++) {
                    const vec2 a = at(th), b = at(th + 0.01f);
                    const vec2 t = (b - a) * (1.f / len(b - a));
                    q[i] = a + v2(-t.y, t.x) * (side * (0.10f + 0.085f * i) * L + 0.35f * std::sin(a_.breath * 0.9f + i * 1.4f + f));
                    th = walk(th, -reach * 0.42f);
                }
                Mark& k = mark(LINE, q[0], q[1], q[2], q[3], 0.085f, 0.42f * paint * a_.gone, 5.f + f * 9.f + side);
                k.dry = 0.55f;
                k.taper = 0.9f;
                k.tone = 0.5f;
            }
    shared(progKoi_, s);
    setMat(progKoi_, "uVP", s.vp);
    set1f(progKoi_, "uLen", L);
    glBindVertexArray(koiVao_);
    glBindBuffer(GL_ARRAY_BUFFER, koiVbo_);
    glBufferData(GL_ARRAY_BUFFER, vtx.size() * sizeof(float), vtx.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, (GLsizei)(vtx.size() / KOI_FLOATS));
}

// ---------------------------------------------------------------- 3: the scroll
// The calm landscape starts to travel, a handscroll drawn along sideways: its own ranges go by each at its pace, crags
// are painted just ahead of the eye, and in the foreground a pine on its rock, a boat, a bridge; cranes fly along.

void SumiStage::pine(vec2 at, float k, float seed) {
    const float a = a_.gone;
    // the rock it holds to: broad strokes of the brush's side, a line round their heads
    Mark& base = mark(WASH, at + v2(-4.6f, -1.0f) * k, at + v2(-1.6f, 0.1f) * k, at + v2(1.6f, 0.0f) * k, at + v2(4.6f, -1.4f) * k, 1.7f * k, 0.34f * a, seed);
    base.tone = 0.3f;
    static const float CUT[7][5] = {{-3.0f, 0.15f, -4.3f, -2.6f, 0.62f}, {-1.9f, 0.75f, -2.9f, -2.8f, 0.80f}, {-0.5f, 1.15f, -1.2f, -2.8f, 0.85f}, {0.9f, 0.85f, 0.7f, -2.8f, 0.80f},
                                    {2.1f, 0.15f, 2.5f, -2.8f, 0.72f}, {3.2f, -0.6f, 4.1f, -2.8f, 0.55f}, {0.1f, 0.2f, -0.2f, -2.8f, 0.55f}};
    for (int i = 0; i < 7; i++) {
        const vec2 p = v2(CUT[i][0], CUT[i][1]), q = v2(CUT[i][2], CUT[i][3]), d = q - p;
        Mark& c = mark(LINE, at + p * k, at + (p + d * 0.3f + v2(0.18f, 0.f)) * k, at + (p + d * 0.65f + v2(0.12f, 0.f)) * k, at + q * k, CUT[i][4] * k, (0.42f + 0.40f * hashf(seed + i)) * a, seed + i * 3.f);
        c.dry = 0.72f;
        c.taper = 0.25f;
    }
    mark(LINE, at + v2(-4.4f, -1.9f) * k, at + v2(-3.3f, 0.6f) * k, at + v2(-2.2f, 0.7f) * k, at + v2(-1.1f, 1.25f) * k, 0.10f * k, 0.95f * a, seed + 50.f).dry = 0.4f;
    mark(LINE, at + v2(-1.0f, 1.3f) * k, at + v2(0.6f, 1.9f) * k, at + v2(1.7f, 0.9f) * k, at + v2(4.5f, -2.0f) * k, 0.12f * k, 0.95f * a, seed + 51.f).dry = 0.45f;
    // the trunk, leaning out over the void, then its limbs
    const vec2 r = at + v2(-0.6f, 0.9f) * k, e = at + v2(-3.6f, 7.2f) * k;
    const vec2 c1 = at + v2(1.9f, 3.0f) * k, c2 = at + v2(-3.0f, 4.4f) * k;
    Mark& t = mark(LINE, r, c1, c2, e, 0.36f * k, a, seed + 7.f);
    t.dry = 0.42f;
    t.taper = 0.72f;
    auto on = [&](float u) {
        const float q = 1.f - u;
        return r * (q * q * q) + c1 * (3.f * q * q * u) + c2 * (3.f * q * u * u) + e * (u * u * u);
    };
    // flat tiers of needles: fans of short strokes over a thin wash
    static const float LIMB[6][3] = {{0.42f, 3.6f, 0.9f}, {0.55f, -3.4f, -0.1f}, {0.66f, 2.7f, 0.8f}, {0.80f, -2.6f, 0.2f}, {0.90f, 1.7f, 0.9f}, {1.f, -0.6f, 0.7f}};
    const float sway = 0.10f * std::sin(a_.clock * 1.3f + seed);
    for (int i = 0; i < 6; i++) {
        const vec2 b = on(LIMB[i][0]), p = b + v2(LIMB[i][1] + sway, LIMB[i][2]) * k;
        Mark& l = mark(LINE, b, b + v2(LIMB[i][1] * 0.3f, LIMB[i][2] * 0.1f - 0.25f) * k, b + v2(LIMB[i][1] * 0.7f, LIMB[i][2] * 0.6f - 0.2f) * k, p, 0.10f * k, 0.95f * a, seed + 20.f + i);
        l.taper = 0.6f;
        const float half = (1.55f - 0.13f * i) * k;
        Mark& w = mark(WASH, p + v2(-half * 1.25f, 0.10f * k), p + v2(-half * 0.4f, 0.55f * k), p + v2(half * 0.4f, 0.55f * k), p + v2(half * 1.25f, 0.10f * k), 0.60f * k, 0.30f * a, seed + 40.f + i);
        w.tone = 0.3f;
        for (int f = 0; f < 5; f++) {
            const vec2 q = p + v2((f - 2) * half * 0.42f, (0.16f - 0.05f * (f - 2) * (f - 2)) * k);
            for (int j = 0; j < 7; j++) {
                const float an = PI * (0.10f + 0.80f * j / 6.f) + (hashf(seed + i * 31.f + f * 7.f + j) - 0.5f) * 0.25f, ln = (0.62f + 0.28f * hashf(seed + i + f * 3.f + j * 5.f)) * k;
                const vec2 d = dir(an) * ln;
                Mark& n = mark(LINE, q, q + d * 0.33f, q + d * 0.66f, q + d, 0.030f * k, 0.9f * a, seed + j);
                n.taper = 0.8f;
                n.dry = 0.1f;
            }
        }
    }
}

void SumiStage::boat(vec2 at, float k, float seed) {
    const float a = a_.gone, bob = 0.10f * std::sin(a_.clock * 1.1f + seed);
    at = at + v2(0.f, bob);
    // the sail: battens across a sheet of the accent
    const vec2 m0 = at + v2(0.3f, 0.3f) * k, m1 = at + v2(0.45f, 5.2f) * k;
    Mark& sl = mark(CULM, at + v2(1.15f, 0.95f) * k, at + v2(1.35f, 2.2f) * k, at + v2(1.25f, 3.5f) * k, at + v2(0.95f, 4.9f) * k, 1.02f * k, 0.86f * a, seed);
    sl.tone = 2.f;
    sl.dry = 0.25f;
    sl.w1 = 0.52f * k;
    for (int i = 0; i < 5; i++) {
        const float y = 0.98f + i * 0.97f, w = 1.05f - 0.12f * i;
        mark(LINE, at + v2(1.2f - w, y) * k, at + v2(0.9f, y + 0.10f) * k, at + v2(1.4f, y + 0.12f) * k, at + v2(1.2f + w, y + 0.02f) * k, 0.045f * k, 0.85f * a, seed + i).taper = 0.2f;
    }
    mark(LINE, m0, m0 + (m1 - m0) * 0.33f, m0 + (m1 - m0) * 0.66f, m1, 0.055f * k, a, seed + 9.f).taper = 0.4f;
    // the hull, one loaded stroke, its rail over it
    Mark& h = mark(LINE, at + v2(-2.7f, 0.75f) * k, at + v2(-1.7f, -0.35f) * k, at + v2(1.9f, -0.45f) * k, at + v2(3.0f, 0.65f) * k, 0.26f * k, a, seed + 3.f);
    h.taper = 0.45f;
    h.dry = 0.25f;
    mark(LINE, at + v2(-2.9f, 0.95f) * k, at + v2(-1.5f, 0.15f) * k, at + v2(1.7f, 0.10f) * k, at + v2(3.2f, 0.85f) * k, 0.05f * k, a, seed + 4.f).taper = 0.3f;
    // the man at the stern: a hat, a dab for his coat, the oar
    mark(LEAF, at + v2(-1.75f, 1.55f) * k, at + v2(-1.95f, 1.1f) * k, at + v2(-1.85f, 0.7f) * k, at + v2(-1.6f, 0.2f) * k, 0.24f * k, 0.95f * a, seed + 5.f);
    mark(LEAF, at + v2(-2.25f, 1.52f) * k, at + v2(-1.9f, 1.95f) * k, at + v2(-1.6f, 1.95f) * k, at + v2(-1.2f, 1.50f) * k, 0.11f * k, a, seed + 6.f).dry = 0.f;
    mark(LINE, at + v2(-1.6f, 1.15f) * k, at + v2(-2.3f, 0.7f) * k, at + v2(-3.1f, 0.1f) * k, at + v2(-3.9f, -0.75f) * k, 0.045f * k, a, seed + 8.f).taper = 0.2f;
    // the water under it
    for (int i = 0; i < 5; i++) {
        const float x = (hashf(seed + i * 3.f) - 0.5f) * 4.f, y = -0.75f - 0.33f * i, w = 2.6f - 0.3f * i;
        Mark& l = mark(LINE, at + v2(x - w, y) * k, at + v2(x - w * 0.3f, y + 0.12f) * k, at + v2(x + w * 0.3f, y - 0.12f) * k, at + v2(x + w, y) * k, 0.055f * k, 0.42f * a, seed + 30.f + i);
        l.dry = 0.55f;
        l.tone = 0.6f;
    }
}

void SumiStage::bridge(vec2 at, float k, float seed, float walked) {
    const float a = a_.gone;
    auto arch = [&](float x) { return 1.9f * (1.f - x * x / 30.f); }; // the deck over the water
    for (int e = 0; e < 2; e++) {
        const float dy = e ? 0.62f : 0.f;
        Mark& d = mark(LINE, at + v2(-5.6f, arch(5.6f) + dy) * k, at + v2(-2.2f, 1.9f + 0.75f + dy) * k, at + v2(2.2f, 1.9f + 0.75f + dy) * k, at + v2(5.6f, arch(5.6f) + dy) * k, (e ? 0.05f : 0.17f) * k, a, seed + e);
        d.taper = 0.15f;
        d.dry = e ? 0.1f : 0.4f;
    }
    for (int i = -4; i <= 4; i++) { // the rail's posts, the piles
        const float x = i * 1.22f, u = x / 5.6f, y = arch(5.6f) + 0.56f + (1.9f + 0.75f - arch(5.6f)) * 0.75f * (1.f - u * u) - 0.56f;
        mark(LINE, at + v2(x, y) * k, at + v2(x, y + 0.25f) * k, at + v2(x, y + 0.5f) * k, at + v2(x + 0.02f, y + 0.80f) * k, 0.045f * k, a, seed + i).taper = 0.1f;
        if (i % 2 == 0) {
            Mark& p = mark(LINE, at + v2(x, y - 0.1f) * k, at + v2(x + 0.05f, y - 0.9f) * k, at + v2(x - 0.03f, y - 1.6f) * k, at + v2(x + 0.02f, -1.1f) * k, 0.085f * k, 0.9f * a, seed + 9.f + i);
            p.dry = 0.45f;
            p.taper = 0.2f;
        }
    }
    // someone crossing, under an umbrella of the accent
    const float x = std::clamp(-2.6f + 0.35f * walked, -5.f, 5.f), u = x / 5.6f, y = arch(5.6f) + (2.65f - arch(5.6f)) * 0.75f * (1.f - u * u) + 0.1f + 0.03f * std::sin(a_.clock * 5.f);
    mark(LEAF, at + v2(x, y + 1.45f) * k, at + v2(x - 0.28f, y + 0.95f) * k, at + v2(x - 0.18f, y + 0.4f) * k, at + v2(x + 0.05f, y) * k, 0.24f * k, a, seed + 40.f).dry = 0.1f;
    Mark& um = mark(LEAF, at + v2(x - 0.95f, y + 1.55f) * k, at + v2(x - 0.4f, y + 2.35f) * k, at + v2(x + 0.35f, y + 2.35f) * k, at + v2(x + 0.95f, y + 1.45f) * k, 0.30f * k, a, seed + 41.f);
    um.tone = 2.f;
    um.dry = 0.05f;
    for (int i = 0; i < 6; i++) {
        const float wx = (hashf(seed + i * 3.f) - 0.5f) * 8.f, wy = -1.1f - 0.28f * i, w = 1.8f + 1.4f * hashf(seed + i);
        Mark& l = mark(LINE, at + v2(wx - w, wy) * k, at + v2(wx - w * 0.3f, wy + 0.1f) * k, at + v2(wx + w * 0.3f, wy - 0.1f) * k, at + v2(wx + w, wy) * k, 0.05f * k, 0.38f * a, seed + 60.f + i);
        l.dry = 0.55f;
        l.tone = 0.6f;
    }
}

// A crane in flight, three quarters on: the neck and the legs drawn out, each wing a plane turning about the shoulder,
// white with a line round its feathers, black along its trailing edge. `beat`: the wings' (radians).
void SumiStage::crane(vec2 at, float k, float beat, float alpha) {
    const float lift = std::sin(beat);
    at = at + v2(0.f, -0.10f * lift * k);
    auto wing = [&](float z) { // z: 1 the near one, -1 the far one
        const float in_ = 0.30f + 0.62f * lift, out = in_ - 0.42f * std::cos(beat) + 0.10f; // the arm's angle, the hand's lagging
        const float dim = z < 0.f ? 0.62f : 1.f;
        // a point of the wing, by its span (0 .. 1) and its chord (backward), to the sheet
        auto P = [&](float a, float b) {
            const float i = std::min(a, 0.5f), o = std::max(a - 0.5f, 0.f);
            const float y = i * std::sin(in_) + o * std::sin(out), d = (i * std::cos(in_) + o * std::cos(out)) * z;
            return at + v2(0.16f - b * 0.86f + d * 0.52f, 0.06f + y * 0.97f - d * 0.26f - b * 0.05f) * (1.42f * k);
        };
        auto feather = [&](int kind, float a0, float b0, float a1, float b1, float w, float al, float seed) -> Mark& {
            const float da = a1 - a0, db = b1 - b0;
            return mark(kind, P(a0, b0), P(a0 + da * 0.33f + 0.02f, b0 + db * 0.30f), P(a0 + da * 0.68f + 0.02f, b0 + db * 0.64f), P(a1, b1), w * k, al * alpha * dim, seed);
        };
        for (int i = 0; i < 9; i++) { // the secondaries, black, long over the tail
            const float u = i / 8.f;
            feather(LEAF, 0.05f + 0.47f * u, 0.06f, 0.02f + 0.60f * u, 0.50f - 0.10f * u, 0.058f, 0.96f, i * 3.f).dry = 0.14f;
        }
        for (int i = 0; i < 7; i++) { // the primaries, white, spread at the wing's end
            const float u = i / 6.f;
            Mark& f = feather(CLAW, 0.50f + 0.05f * u, 0.05f - 0.03f * u, 0.76f + 0.34f * std::pow(u, 0.8f), 0.47f - 0.36f * u * u, 0.050f, 0.72f, 40.f + i);
            f.cover = alpha;
        }
        for (int i = 0; i < 2; i++) { // the coverts over their roots
            Mark& c = mark(CLAW, P(i ? 0.30f : -0.04f, 0.10f), P(i ? 0.42f : 0.12f, 0.06f), P(i ? 0.55f : 0.28f, 0.05f), P(i ? 0.74f : 0.46f, 0.06f), (i ? 0.115f : 0.15f) * k, 0.45f * alpha * dim, 5.f + i);
            c.cover = alpha;
        }
        Mark& e = mark(LINE, P(-0.02f, 0.f), P(0.25f, -0.045f), P(0.52f, -0.04f), P(1.02f, 0.06f), 0.021f * k, 0.95f * alpha * dim, 5.f);
        e.taper = 0.5f;
        e.dry = 0.12f;
    };
    wing(-1.f);
    for (int i = 0; i < 2; i++) // the legs
        mark(LINE, at + v2(-0.40f, -0.03f) * k, at + v2(-0.65f, -0.06f - 0.02f * i) * k, at + v2(-0.9f, -0.07f - 0.04f * i) * k, at + v2(-1.22f, -0.05f - 0.05f * i) * k, 0.018f * k, alpha * 0.9f, 2.f + i).taper = 0.3f;
    Mark& b = mark(CLAW, at + v2(0.46f, 0.06f) * k, at + v2(0.20f, -0.05f) * k, at + v2(-0.2f, -0.06f) * k, at + v2(-0.66f, 0.f) * k, 0.145f * k, 0.8f * alpha, 3.f);
    b.cover = alpha;
    Mark& n = mark(LINE, at + v2(0.36f, 0.05f) * k, at + v2(0.62f, 0.00f) * k, at + v2(0.80f, 0.16f) * k, at + v2(1.08f, 0.13f) * k, 0.042f * k, alpha, 4.f);
    n.taper = 0.35f;
    n.dry = 0.05f;
    mark(LINE, at + v2(1.08f, 0.135f) * k, at + v2(1.15f, 0.135f) * k, at + v2(1.22f, 0.125f) * k, at + v2(1.32f, 0.105f) * k, 0.020f * k, alpha, 6.f).taper = 0.8f;
    mark(DISC, at + v2(1.045f, 0.168f) * k, at + v2(1.07f, 0.168f) * k, at + v2(1.09f, 0.168f) * k, at + v2(1.125f, 0.168f) * k, 0.040f * k, alpha, 7.f).tone = 2.f;
    wing(1.f);
}

void SumiStage::scroll(const Sheet& s) {
    const bool tall = s.h.x < 13.f;
    const float base = s.c.y - s.h.y, k = tall ? 0.8f : 1.f;
    const float painted = smoothstepf(-1.7f, 0.25f, a_.clock);
    shared(progCrag_, s);
    set4f(progCrag_, "uTravel", a_.way * 0.22f + 6.f, a_.way * 0.50f + 3.f, painted, a_.gone);
    set3f(progCrag_, "uGround", vec3(base + (tall ? 9.f : 6.8f), base + (tall ? 5.f : 3.2f), tall ? 0.9f : 1.f));
    glBindVertexArray(emptyVao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    // the foreground: one thing after another, from the right
    const float gap = tall ? 17.f : 21.f, from = -(tall ? 0.30f : 0.44f) * s.h.x;
    const float in_ = smoothstepf(-1.4f, 0.1f, a_.clock);
    for (int i = std::max(0, (int)std::ceil((a_.way * 0.92f - from - s.h.x - 9.f) / gap));; i++) {
        const float x = from + i * gap - a_.way * 0.92f;
        if (x > s.h.x + 9.f) break;
        const float keep = a_.gone;
        a_.gone *= in_;
        if (i % 3 == 0) boat(v2(x, base + 3.4f), 0.95f * k, i * 7.f);
        else if (i % 3 == 1) pine(v2(x, base + 2.2f), 1.05f * k, i * 7.f);
        else bridge(v2(x, base + 2.7f), 0.95f * k, i * 7.f, a_.clock - (i / 3) * (3.f * gap / 0.92f) / 3.1f); // (each has its own walker, on it as it goes by)
        a_.gone = keep;
    }
    // the cranes: they fly along with the eye, a wing's beat each bar
    const float fly = smoothstepf(-0.6f, 0.4f, a_.clock) * a_.gone;
    if (fly > 0.f)
        for (int i = 0; i < 5; i++) {
            static const vec2 AT[5] = {{0.72f, 0.60f}, {0.57f, 0.78f}, {0.86f, 0.80f}, {-0.70f, 0.52f}, {-0.86f, 0.70f}};
            if (tall && i == 3) continue;
            const float drift = 0.45f * a_.clock - 1.8f * std::exp(-std::max(a_.clock, 0.f) * 1.1f);
            // (out by the right in a long drop, back by the left)
            const float span = 2.f * s.h.x + 8.f, x = AT[i].x * s.h.x + drift * (0.8f + 0.1f * i) + 0.5f * span;
            vec2 q = v2(s.c.x + x - span * std::floor(x / span) - 0.5f * span, s.c.y + AT[i].y * s.h.y * (tall ? 1.1f : 1.f) + 0.35f * std::sin(a_.clock * 0.7f + i * 1.9f));
            crane(q, (i == 0 ? 2.2f : 1.7f - 0.10f * i) * k, (float)std::fmod(beat_ / 4.0, 1.0) * TAU + i * 0.9f, fly * (i < 3 ? 1.f : 0.8f));
        }
}
