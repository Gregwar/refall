// MANGA: the monsters' flight round the well, and the blade. A cleared row is a stroke across the whole page at its height;
// what it meets is cut there for good: the triangles of the drawing, as it stands that instant, are clipped along the line,
// each part keeps its own, slides a little along the cut, holds, and falls. The inside is black ink, its edge bare paper.
#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "layout.hpp"
#include "universes/manga/manga.hpp"

using namespace manga;

namespace {
constexpr float SWEEP = 0.13f, HOLD = 0.30f, GREAT_U = 0.080f, STEP = 0.55f;
float ease(float t) { t = saturate(t); return t * t * (3.f - 2.f * t); }
float easeOut(float t) { t = saturate(t); return 1.f - (1.f - t) * (1.f - t) * (1.f - t); }
float turnTo180(float a) { while (a > PI) a -= TAU; while (a < -PI) a += TAU; return a; }
} // namespace

// ------------------------------------------------------------------------------------------------- their flight

// Where it goes next: a place beside the well, most of the time one of them near the row about to go, on either side.
void MangaUniverse::aim(Beast& b, int self) {
    const float W = viewH_.x, lo = W > 13.6f ? 14.2f : 6.8f, hi = std::max(lo + 0.6f, W > 13.6f ? W - 2.2f : W - 2.4f);
    const float top = layout::compact ? viewC_.y + viewH_.y - 1.f : 9.6f, foot = layout::compact ? viewC_.y - viewH_.y + 1.f : -9.6f;
    int low[2] = {0, 0}, all[2] = {0, 0};
    for (int i = 0; i < BEASTS; i++) {
        const Beast& o = beasts_[i];
        if (i == self || o.kind < 0 || o.off) continue;
        const int s = o.to.x > 0.f;
        all[s]++;
        if (std::fabs(o.to.y - hotRow_) < 1.9f) low[s]++;
    }
    int s = b.p.x > 0.f;
    if (low[s] > low[1 - s]) s = 1 - s;
    else if (all[s] > all[1 - s] + (roll01() < 0.4f ? 0 : 1)) s = 1 - s;
    const float sg = s ? 1.f : -1.f;
    const bool near = low[s] < (great_.on ? 1 : 2);
    {
        float best = -1.f;
        for (int k = 0; k < 6; k++) {
            const V2 c{sg * lerpf(lo, hi, roll01()), near ? clampf(hotRow_ + 1.8f * roll01() - 0.7f, foot, top) : lerpf(foot + 2.f, top, roll01())};
            float d = 9.f - (near ? 0.f : 0.1f * std::fabs(c.y - b.p.y));
            for (int i = 0; i < BEASTS; i++)
                if (i != self && beasts_[i].kind >= 0) d = std::min(d, len(beasts_[i].to - c));
            if (d > best) { best = d; b.to = c; }
        }
    }
    b.stay = (near ? 5.f : 2.5f) + 3.f * roll01();
}

// A new one, from outside the page (or already there: scatter).
void MangaUniverse::hatchBeast(int i, bool scatter) {
    Beast& b = beasts_[i];
    b = Beast{};
    films_[i].fresh = true;
    int k = 0;
    for (int t = 0; t < 24; t++) {
        k = std::min((int)KINDS - 1, (int)(roll01() * KINDS));
        int same = 0;
        for (const Beast& o : beasts_) same += o.kind == k;
        if (same < (t < 8 || k == WRAITH || k == PEDE ? 1 : 2) && (k != lastKind_ || t > 8)) break;
    }
    lastKind_ = b.kind = k;
    b.seed = roll01();
    b.ph = 20.f * b.seed;
    b.size = (0.62f + 0.40f * roll01()) * (layout::compact ? 0.55f : 1.f);
    b.p = {roll01() < 0.5f ? -1.f : 1.f, 0.f};
    aim(b, i);
    const float s = b.to.x > 0.f ? 1.f : -1.f;
    b.p = scatter ? b.to : V2{s * (viewH_.x + 5.5f), clampf(b.to.y + 5.f * roll01() - 1.f, -10.f, 14.f)};
    b.v = {-s * (scatter ? 1.f : 6.f), 0.f};
    b.head = s > 0.f ? PI : 0.f;
    b.yaw = s > 0.f ? PI - 0.55f : 0.55f;
    for (int j = 0; j < PEDE_N; j++) b.way[j] = b.p + V2{s * 0.42f * j, 0.f};
}

void MangaUniverse::fly(const Frame& f, float dt, float real, bool in) {
    worldDt_ = dt;
    // the row that will likely go next: the fullest of those whose gaps are open from above (several alike: their middle)
    {
        bool roof[Game::W] = {};
        int n = 0, at = 0, alike = 0;
        for (int y = Game::HIDDEN; y < Game::H; y++) {
            int c = 0;
            bool open = true;
            for (int x = 0; x < Game::W; x++) {
                const bool on = f.game.cell(x, y).type >= 0;
                c += on;
                open = open && (on || !roof[x]);
                roof[x] = roof[x] || on;
            }
            if (!c || !open) continue;
            if (c > n) { n = c; at = y; alike = 1; }
            else if (c == n && alike < 4) { at += y; alike++; }
        }
        const float y = n ? layout::cellPos(0.f, (float)at / alike).y : -8.f;
        hotRow_ = approach(hotRow_, y, 1.5f, dt);
    }
    const int want = in || great_.on ? 3 : lvTo_ < 0.5f ? 5 : lvTo_ < 1.5f ? 6 : 7;
    int here = 0;
    for (const Beast& b : beasts_) here += b.kind >= 0;
    const float W = viewH_.x;
    // too many (the great one comes): the largest goes away
    if (here > want) {
        int far = -1;
        for (int i = 0; i < BEASTS; i++) if (beasts_[i].kind >= 0) { if (beasts_[i].off) here--; else if (far < 0 || beasts_[i].size > beasts_[far].size) far = i; }
        if (here > want && far >= 0) { Beast& b = beasts_[far]; b.off = true; b.to = {(b.p.x > 0.f ? 1.f : -1.f) * (W + 9.f), b.p.y + 4.f}; }
    }
    for (int i = 0; i < BEASTS; i++) {
        Beast& b = beasts_[i];
        if (b.kind < 0) {
            b.wait -= dt;
            if (b.wait <= 0.f && here < want && over_ < 0.f && setup_ > 0.45f && teardown_ <= 0.f) { hatchBeast(i, false); here++; }
            continue;
        }
        b.age += dt;
        b.stay -= dt;
        b.flinch = approach(b.flinch, 0.f, 1.6f, dt);
        if (b.off) { b.flinch = 1.f; if (std::fabs(b.p.x) > W + 6.f) { b.kind = -1; b.wait = 0.5f; continue; } }
        else if (b.stay <= 0.f || (b.kind != PEDE && len(b.to - b.p) < 0.8f) || (b.kind == PEDE && len(b.to - b.p) < 4.f)) aim(b, i);
        const float pace = (0.85f + 0.14f * lv_ + 0.9f * b.flinch);
        const bool behind = std::fabs(b.p.x) < (W > 13.6f ? 11.2f : 5.2f), away = b.to.x * b.p.x < 0.f;
        b.ph += dt * pace;
        if (b.kind == PEDE) {
            // it crawls on the air: its head turns, its body goes where the head went
            const V2 d = b.to - b.p;
            const float want2 = std::atan2(d.y, d.x) + 0.55f * std::sin(b.ph * 1.3f + b.seed * 6.f), sp = (behind ? 9.f : 4.6f) * pace;
            b.head += clampf(turnTo180(want2 - b.head), -1.f, 1.f) * std::min(1.f, 1.3f * dt);
            b.v = polar(b.head, sp);
            b.p = b.p + b.v * dt;
            b.way[0] = b.p;
            const float st = 0.36f * b.size;
            for (int j = 1; j < PEDE_N; j++) {
                const V2 e = b.way[j] - b.way[j - 1];
                const float l = len(e);
                if (l > st) b.way[j] = b.way[j - 1] + e * (st / l);
            }
            continue;
        }
        const V2 d = b.to - b.p;
        const float l = std::max(0.01f, len(d));
        const float sp = (behind ? 10.f : away ? 6.f : b.kind == WRAITH || b.kind == MOTH ? 2.2f : 3.6f) * pace * std::min(1.f, 0.35f + l * 0.4f);
        V2 a = d * (sp / l);
        for (int j = 0; j < BEASTS; j++) { // (they keep apart)
            const Beast& o = beasts_[j];
            if (j == i || o.kind < 0) continue;
            const V2 e = b.p - o.p;
            const float q = len(e);
            if (q < 5.6f && q > 0.01f) a = a + e * ((5.6f - q) * 0.75f / q);
        }
        b.v = b.v + (a - b.v) * (1.f - std::exp(-1.5f * dt));
        b.p = b.p + b.v * dt;
        const float bob = b.kind == CROW ? 0.f : 0.35f * std::cos(b.ph * 1.3f + b.seed * 7.f);
        b.p.y += bob * dt;
        if (b.kind == CROW || b.kind == FISH) {
            const float to = b.v.x > 0.4f ? 0.50f : b.v.x < -0.4f ? PI - 0.50f : b.yaw < PI * 0.5f ? 0.50f : PI - 0.50f;
            b.yaw += clampf(to - b.yaw, -4.2f * dt, 4.2f * dt);
            const float fw = std::cos(b.yaw) >= 0.f ? 1.f : -1.f;
            b.roll = approach(b.roll, clampf(b.v.y * 0.085f * fw, -0.5f, 0.5f), 3.f, dt);
            b.glide = approach(b.glide, b.kind == CROW && b.v.y < 1.2f ? smoothstepf(-0.1f, 0.5f, std::sin(b.age * 0.9f + b.seed * 9.f)) : 0.f, 3.f, dt);
        } else {
            b.lean = approach(b.lean, clampf(b.v.x * 0.17f, -1.1f, 1.1f), 2.5f, dt);
            b.roll = approach(b.roll, clampf(-b.v.x * 0.045f, -0.35f, 0.35f) + (b.kind == MOTH ? 0.14f * std::sin(b.ph * 0.8f) : 0.f), 2.5f, dt);
        }
        b.look = 0.13f * std::sin(b.age * 0.8f + b.seed * 20.f);
    }
    // ---- the drop's great serpent: it comes as the page opens, round the well and round again
    const float to = f.music.toDrop;
    if (!great_.on) {
        great_.wait -= dt;
        if ((in || (to >= 0.f && to < 0.7f)) && great_.wait <= 0.f && over_ < 0.f && !layout::compact && W > 13.6f) {
            great_ = {};
            great_.on = true;
            great_.th = -0.55f;
            great_.len = (float)SNAKE_N;
            films_[BEASTS].fresh = true;
        }
    } else {
        if (!in && !great_.leaving && !(to >= 0.f && to < 1.f)) { great_.leaving = true; great_.th1 = great_.th + 0.25f; }
        great_.ph += dt;
        const V2 a = greatAt(great_.th), c = greatAt(great_.th + 0.01f);
        greatStep_ = (great_.leaving ? 13.f : 9.5f) * 0.01f / std::max(0.02f, len(c - a));
        great_.th += dt * greatStep_;
        if (great_.leaving && great_.th > great_.th1 + 2.6f) { great_.on = false; great_.wait = 4.f; }
    }
    // ---- the blade and what it cut, at the song's pace but for the stroke
    for (Slash& s : slashes_) if (s.on) { s.t += real; if (s.t > (s.great ? 1.1f : 0.8f)) s.on = false; }
    rent_ += real;
    for (Part& p : parts_) {
        if (!p.on) continue;
        p.t += lerpf(real, dt, 0.6f);
        if (p.t < p.hold) continue;
        const float d = lerpf(real, dt, 0.6f);
        p.vel.y += 19.f * unit_ * d;
        p.off = p.off + p.vel * d;
        p.ang += p.spin * d * std::min(1.f, (p.t - p.hold) * 2.5f);
        if (p.c.y + p.off.y > height_ + 9.f * unit_) p.on = false;
    }
}

// The great one's way: an ellipse round the well, in from the right, out by the top.
manga::V2 MangaUniverse::greatAt(float th) const {
    const float A = std::min(16.6f, viewH_.x - 4.4f), B = 8.3f;
    V2 p{A * std::cos(th) + 1.1f * std::sin(th * 2.3f + 1.f), B * std::sin(th) + 1.0f * std::sin(th * 1.7f) - 0.3f};
    const float a = std::max(0.f, 0.35f - th);
    p = p + V2{13.f * a * std::sqrt(a + 0.2f), -2.f * a};
    if (great_.leaving) { const float b = std::max(0.f, th - great_.th1); p = p * (1.f + 0.9f * b * b); }
    return p;
}

// ------------------------------------------------------------------------------------------------- the blade

void MangaUniverse::clearCut(const std::vector<int>& rows) {
    if (rows.empty()) return;
    goneWay_ = -goneWay_;
    const bool great = rows.size() >= 4;
    size_t k = 0;
    float mid = 0.f;
    for (int r : rows) {
        const float y = layout::cellPos(0.f, (float)r).y;
        mid += y / rows.size();
        while (k < 8 && slashes_[k].on && k + 1 < 8) k++;
        slashes_[k] = {y, 0.f, goneWay_, great, true};
        k = std::min<size_t>(k + 1, 7);
    }
    if (great) { rent_ = 0.f; rentY_ = mid; rentWay_ = goneWay_; }
    // those it passes by start aside
    for (Beast& b : beasts_)
        if (b.kind >= 0) { const float d = b.p.y - mid; if (std::fabs(d) < 7.f) { b.flinch = 1.f; b.v.y += (d > 0.f ? 2.6f : -2.0f); } }
}

// The heights (pixels) of the blades that have just reached the height's x (pixels) this frame.
int MangaUniverse::cutLines(float* y, float x) const {
    int n = 0;
    for (const Slash& s : slashes_) {
        if (!s.on || n >= 5 || s.t > 0.30f) continue;
        const float u = saturate(x / width_), at = SWEEP * (s.way > 0 ? u : 1.f - u);
        if (s.t >= at) y[n++] = px(0.f, s.y).y;
    }
    std::sort(y, y + n);
    return n;
}

void MangaUniverse::slice(size_t from, const float* y, int n, const V2& vel, int way) {
    for (int b = 0; b <= n; b++) shards_[b].clear();
    std::vector<vec4>& spans = spans_;
    spans.clear(); // x0, x1, line
    for (size_t i = from; i + 2 < verts_.size(); i += 3) {
        const Vert* t = &verts_[i];
        const float y0 = std::min({t[0].y, t[1].y, t[2].y}), y1 = std::max({t[0].y, t[1].y, t[2].y});
        const bool rim = t[0].b[3] == FLAT && t[0].p[3] == 1.f, line = t[0].b[1] > 0;
        for (int b = 0; b <= n; b++) {
            const float top = b ? y[b - 1] : -1e9f, foot = b < n ? y[b] : 1e9f;
            if (y1 <= top || y0 >= foot) continue;
            if (y0 >= top && y1 <= foot) { shards_[b].insert(shards_[b].end(), t, t + 3); continue; }
            Vert p[8], q[8];
            int m = 3;
            for (int j = 0; j < 3; j++) p[j] = t[j];
            for (int e = 0; e < 2; e++) { // against the line above it, then under it
                const float at = e ? foot : top, sg = e ? -1.f : 1.f;
                int k = 0;
                for (int j = 0; j < m; j++) {
                    const Vert &c = p[j], &d = p[(j + 1) % m];
                    const float dc = (c.y - at) * sg, dd = (d.y - at) * sg;
                    if (dc >= 0.f) q[k++] = c;
                    if ((dc >= 0.f) != (dd >= 0.f)) {
                        const float u = dc / (dc - dd);
                        Vert v = c;
                        v.x = lerpf(c.x, d.x, u); v.y = at; v.u = lerpf(c.u, d.u, u); v.v = lerpf(c.v, d.v, u);
                        q[k++] = v;
                    }
                }
                m = k;
                for (int j = 0; j < m; j++) p[j] = q[j];
                if (e && !rim && !line && m > 2) {
                    float x0 = 1e9f, x1 = -1e9f;
                    for (int j = 0; j < m; j++) if (std::fabs(p[j].y - foot) < 0.01f) { x0 = std::min(x0, p[j].x); x1 = std::max(x1, p[j].x); }
                    if (x1 > x0 + 0.2f) spans.push_back({x0, x1, (float)b, 0.f});
                }
            }
            for (int j = 1; j + 1 < m; j++) { shards_[b].push_back(p[0]); shards_[b].push_back(p[j]); shards_[b].push_back(p[j + 1]); }
        }
    }
    verts_.resize(from);
    std::sort(spans.begin(), spans.end(), [](const vec4& a, const vec4& b) { return a.z != b.z ? a.z < b.z : a.x < b.x; });
    size_t w = 0;
    for (size_t i = 0; i < spans.size(); i++) {
        if (w && spans[w - 1].z == spans[i].z && spans[i].x <= spans[w - 1].y + 2.f * s_) spans[w - 1].y = std::max(spans[w - 1].y, spans[i].y);
        else spans[w++] = spans[i];
    }
    spans.resize(w);
    for (int b = 0; b <= n; b++) {
        if (shards_[b].size() < 6) continue;
        Part* p = nullptr;
        for (Part& q : parts_) if (!q.on) { p = &q; break; }
        if (!p) { p = &parts_[0]; for (Part& q : parts_) if (q.t > p->t) p = &q; }
        p->v.assign(shards_[b].begin(), shards_[b].end());
        p->face.clear();
        V2 c;
        float x0 = 1e9f, x1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
        for (const Vert& v : p->v) { x0 = std::min(x0, v.x); x1 = std::max(x1, v.x); y0 = std::min(y0, v.y); y1 = std::max(y1, v.y); }
        c = {(x0 + x1) * 0.5f, (y0 + y1) * 0.5f};
        for (Vert& v : p->v) { v.x -= c.x; v.y -= c.y; }
        for (const vec4& s : spans) {
            if (s.y - s.x < 4.f * s_ || p->face.size() >= 24) continue;
            if ((int)s.z == b) p->face.push_back({s.x - c.x, s.y - c.x, y[b] - c.y, 0.f});
            if ((int)s.z == b - 1) p->face.push_back({s.x - c.x, s.y - c.x, y[b - 1] - c.y, 1.f});
        }
        const float up = n ? 1.f - 2.f * b / (float)n : 0.f; // 1 the uppermost .. -1 the lowest
        p->c = c;
        p->tall = y1 - y0;
        p->off = {0.f, 0.f};
        p->t = 0.f;
        p->ang = 0.f;
        p->hold = HOLD + 0.09f * (up * 0.5f + 0.5f);
        p->slide = up * way * 0.34f * unit_;
        p->vel = V2{vel.x * unit_ * 0.25f + up * way * 1.5f * unit_, (up > 0.f ? -1.6f : 0.6f) * unit_};
        p->spin = way * (up * 0.75f + 0.25f * (roll01() - 0.5f));
        p->on = true;
    }
}

void MangaUniverse::drawPart(Part& p) {
    // (the two halves slide along the cut, hold there, then come apart)
    const float sl = p.slide * (0.72f * easeOut((p.t - 0.05f) / 0.10f) + 0.28f * saturate(p.t / std::max(0.01f, p.hold)));
    const float open = saturate((p.t - p.hold) * 3.f), c = std::cos(p.ang), s = std::sin(p.ang);
    const V2 at = p.c + p.off + V2{sl, 0.f};
    auto T = [&](float x, float y) { return V2{at.x + x * c - y * s, at.y + x * s + y * c}; };
    const size_t n = verts_.size();
    verts_.insert(verts_.end(), p.v.begin(), p.v.end());
    for (size_t i = n; i < verts_.size(); i++) { const V2 q = T(verts_[i].x, verts_[i].y); verts_[i].x = q.x; verts_[i].y = q.y; }
    Paint blk, pap;
    blk.c = shd(0x1a1722);
    blk.tone = 1.f;
    pap.c = K(PAPER);
    for (const vec4& f : p.face) {
        const float m = (f.x + f.y) * 0.5f, r = (f.y - f.x) * 0.5f, h = std::min({0.19f * r, 0.34f * unit_, 0.20f * p.tall}) * (0.12f + 0.88f * open), e = 1.7f * s_;
        // the ink that runs up out of it as it falls, in threads
        if (f.w > 0.5f && open > 0.f && r > 5.f * s_) {
            const int k = std::clamp((int)(r / (5.f * s_)), 2, 9);
            const float L = std::min(p.vel.y * 0.16f, 5.5f * unit_) * open;
            for (int i = 0; i < k; i++) {
                const float u = (i + 0.5f) / k * 2.f - 1.f, q = (float)(splitmix64(i * 31 + (uint64_t)(r * 7.f)) >> 40) / 16777216.f;
                const V2 a = T(m + u * r * 0.86f, f.z);
                const float l = L * (0.35f + 0.65f * q), w = (1.2f + 2.6f * q) * s_ * (1.f - 0.6f * saturate((p.t - p.hold) * 0.8f));
                V2 l0, r0;
                for (int j = 0; j <= 7; j++) {
                    const float v = j / 7.f, x = a.x + 0.22f * unit_ * v * std::sin(p.t * 13.f + v * 5.f + i * 2.f) - p.vel.x * 0.10f * v, y = a.y - l * v, wd = w * (1.f - v);
                    const V2 A{x - wd, y}, B{x + wd, y};
                    if (j) quad(l0, A, B, r0, blk);
                    l0 = A;
                    r0 = B;
                }
            }
        }
        for (int pass = 0; pass < 2; pass++) {
            const float a = r + (pass ? -e * 0.4f : e * 0.6f), b = h + (pass ? 0.f : e);
            V2 l0 = T(m - a, f.z), r0 = l0;
            for (int j = 1; j <= 14; j++) {
                const float g = PI * (1.f - j / 14.f), x = std::cos(g) * a, y = std::sin(g) * b;
                const V2 A = T(m + x, f.z - y), B = T(m + x, f.z + y);
                quad(l0, A, B, r0, pass ? blk : pap);
                l0 = A;
                r0 = B;
            }
        }
    }
}

// A pose now and then, the picture going from the one before to it: what shows is a pose's time behind.
template <class F> float MangaUniverse::pose(Film& f, F drawIt) {
    f.t += worldDt_;
    if (f.t >= POSE_S || f.fresh) {
        f.t = f.fresh ? POSE_S * 0.618f * (float)((&f - films_) * 5 % 8) / 8.f : // (each its turn)
              std::min(f.t - POSE_S, POSE_S * 0.99f);
        f.cur ^= 1;
        std::vector<Vert>& v = f.v[f.cur];
        verts_.swap(v);
        verts_.clear();
        drawIt();
        verts_.swap(v);
        vec4& b = f.box[f.cur];
        b = vec4(1e9f, 1e9f, -1e9f, -1e9f);
        for (const Vert& q : v)
            if (q.b[1] == 0 && q.p[3] != 1.f) { b.x = std::min(b.x, q.x); b.y = std::min(b.y, q.y); b.z = std::max(b.z, q.x); b.w = std::max(b.w, q.y); }
        auto up = [&](int i) { glBindBuffer(GL_ARRAY_BUFFER, f.vbo[i]); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vert), v.data(), GL_STREAM_DRAW); };
        up(f.cur);
        if (f.fresh || f.v[f.cur ^ 1].size() != v.size()) { f.v[f.cur ^ 1].assign(v.begin(), v.end()); f.box[f.cur ^ 1] = b; up(f.cur ^ 1); }
        f.fresh = false;
    }
    return clampf(f.t / POSE_S, 0.f, 1.f);
}

vec4 MangaUniverse::extent(const Film& f, float m) const {
    const vec4 &a = f.box[f.cur ^ 1], &b = f.box[f.cur];
    return vec4(lerpf(a.x, b.x, m), lerpf(a.y, b.y, m), lerpf(a.z, b.z, m), lerpf(a.w, b.w, m));
}

void MangaUniverse::still(const Film& f, float m) {
    const std::vector<Vert> &a = f.v[f.cur ^ 1], &b = f.v[f.cur];
    const size_t n = verts_.size();
    verts_.insert(verts_.end(), b.begin(), b.end());
    for (size_t i = 0; i < b.size(); i++) { verts_[n + i].x = lerpf(a[i].x, b[i].x, m); verts_[n + i].y = lerpf(a[i].y, b[i].y, m); }
}

// All of them, the far ones first, over the page's drawings and under the clean paper of the game's panels.
void MangaUniverse::monsters() {
    clip_ = OPEN;
    for (int e = 0; e < 4; e++) { clipEq_[OPEN - 1][e][0] = clipEq_[OPEN - 1][e][1] = 0.f; clipEq_[OPEN - 1][e][2] = 9.f; }
    stage_[OPEN - 1] = std::min(setup_ < 1.f ? saturate((setup_ - 0.4f) * 1.8f) : 1.f, 1.f - ease((teardown_ - 0.1f) / 0.6f));
    static const char* sheet = std::getenv("REFALL_MANGA_SHEET"); // (test hook: a monster's poses on bare paper, 0 to 4; 5 the great one)
    if (sheet) {
        const int k = std::atoi(sheet);
        cullNone();
        hide_[2] = -1.f;
        Paint c;
        c.c = lerp(K(PAPER), K(D1), 0.35f);
        quad({0, 0}, {(float)width_, 0}, {(float)width_, (float)height_}, {0, (float)height_}, c);
        if (k < KINDS)
            for (int i = 0; i < 4; i++) {
                Beast b;
                b.kind = k; b.size = i < 3 ? 1.45f : 0.7f; b.seed = 0.3f + 0.2f * i; b.ph = 2.f + 0.41f * i; b.yaw = i == 1 ? PI - 0.5f : 0.5f; b.lean = 0.5f * (i - 1);
                b.p = {-13.f + 11.5f * i, i % 2 ? 2.f : 0.f};
                for (int j = 0; j < PEDE_N; j++) b.way[j] = V2{b.p.x + 3.f, 0.f} + V2{-0.30f * b.size * j, 2.4f * std::sin(j * 0.32f + i)};
                draw(b);
            }
        else {
            for (int i = 0; i < SNAKE_N; i++) way_[i] = greatAt(2.2f - 0.033f * i);
            for (int pass = 0; pass < 2; pass++) { rim_ = pass == 0; org_ = {0, 0}; k_ = 1.f; serpent(way_, SNAKE_N, 0, SNAKE_N - 1, SNAKE_N, GREAT_U * 1.6f, 1.f, -1.f); }
            rim_ = false;
        }
        clip_ = 0;
        return;
    }
    shown_.clear();
    float y[8];
    int order[BEASTS];
    for (int i = 0; i < BEASTS; i++) order[i] = i;
    std::sort(order, order + BEASTS, [&](int a, int b) { return beasts_[a].size < beasts_[b].size; });
    mark_ = verts_.size();
    const float hid[4] = {hide_[0], hide_[1], hide_[2], hide_[3]}, in = 0.18f * unit_;
    // (drawn whole even where it does not show: a cut may bring it out)
    cull_[0] = cull_[1] = -1e6f;
    cull_[2] = cull_[3] = 1e6f;
    hide_[2] = -1e6f;
    for (int i : order) {
        Beast& b = beasts_[i];
        if (b.kind < 0) continue;
        Film& f = films_[i];
        const float mix = pose(f, [&] { draw(b); });
        const int n = cutLines(y, clampf(px(b.p).x, 0.f, (float)width_));
        if (n > 0) {
            const vec4 e = extent(f, mix);
            int m = 0;
            for (int k = 0; k < n; k++) if (y[k] > e.y + in && y[k] < e.w - in) y[m++] = y[k];
            if (m && e.z > 0.f && e.x < width_ && !(hid[2] > 0.f && e.x > hid[0] && e.z < hid[2] && e.w < hid[3])) {
                const size_t from = verts_.size();
                still(f, mix);
                slice(from, y, m, b.v, goneWay_);
                b.kind = -1;
                b.wait = 1.6f + 2.2f * roll01();
                continue;
            }
        }
        shown_.push_back({i, mix});
    }
    // the great one, before the others
    if (great_.on) {
        Film& f = films_[BEASTS];
        auto lay = [&](float th) {
            way_[0] = greatAt(th);
            for (int i = 1; i < SNAKE_N; i++) {
                const V2 a = greatAt(th - 0.012f);
                th -= 0.012f * STEP / std::max(0.02f, len(a - greatAt(th)));
                way_[i] = greatAt(th);
            }
        };
        auto body = [&](int i0, int i1) {
            for (int pass = 0; pass < 2; pass++) { rim_ = pass == 0; org_ = {0, 0}; k_ = 1.f; serpent(way_, SNAKE_N, i0, i1, SNAKE_N, GREAT_U, great_.ph, -1.f); }
            rim_ = false;
        };
        auto whole = [&] { lay(great_.th); body(0, (int)great_.len - 1); };
        const int n = great_.wait <= 0.f ? cutLines(y, width_ * 0.5f) : 0;
        great_.wait -= worldDt_;
        if (n > 0) {
            // (where it shows, a little behind where it is; it stays there an instant)
            if (!f.fresh) great_.th -= greatStep_ * (POSE_S - f.t);
            lay(great_.th);
            const bool quadCut = n >= 4;
            int at[16], m = 0;
            const int L = (int)great_.len;
            for (int i = 1; i < L && m < 14; i++)
                for (int k = 0; k < n; k++) {
                    const float a = px(way_[i - 1]).y - y[k], b = px(way_[i]).y - y[k];
                    if ((a < 0.f) != (b < 0.f) && (!m || i - at[m - 1] > 3)) { at[m++] = i; break; }
                }
            // it loses its length from the cut on, its head last; a quad takes it all
            const int least = quadCut || L < SNAKE_N / 2 ? 0 : (int)(0.30f * SNAKE_N);
            int first = 0;
            while (first < m && at[first] < least) first++;
            if (first < m) {
                for (int j = first; j < m; j++) {
                    const size_t from = verts_.size();
                    body(at[j], j + 1 < m ? at[j + 1] : L - 1);
                    slice(from, y, n, V2{0.f, 0.f}, goneWay_);
                }
                if (least == 0) { const size_t from = verts_.size(); body(0, at[first]); slice(from, y, n, V2{0.f, 0.f}, goneWay_); great_.on = false; great_.wait = 5.f; }
                else great_.len = (float)at[first];
            }
            f.fresh = true;
            if (great_.on) great_.wait = 0.4f; // (once a stroke)
        }
        if (great_.on) { const float mix = pose(f, whole); shown_.push_back({BEASTS, mix}); }
    }
    for (int e = 0; e < 4; e++) hide_[e] = hid[e];
    cullNone();
    for (Part& p : parts_) if (p.on) drawPart(p);
    org_ = {0, 0};
    k_ = 1.f;
    clip_ = 0;
}

// The strokes themselves: a blade of white light edged with ink, tapering, then the thread it leaves. Beside the well at
// its full width, over the well inside the row alone and no longer than the row stands.
void MangaUniverse::slash(bool well) {
    const bool night = ugl::luma(K(PAPER)) < 0.4f;
    const vec3 dark = night ? vec3(0.02f, 0.03f, 0.07f) : K(INK), light = night ? vec3(0.93f, 0.96f, 1.f) : vec3(1.f);
    const float W = viewH_.x + 1.5f;
    int index = 0;
    for (const Slash& s : slashes_) {
        if (!s.on) continue;
        const int me = index++;
        const float y = s.y, cy = px(0.f, y).y, u = unit_;
        const float hd = easeOut(s.t / SWEEP) * 1.06f, tl = s.great ? ease((s.t - 0.16f) / 0.30f) : ease((s.t - 0.06f) / 0.17f);
        const float fat = (s.great ? 0.46f : 0.40f) * u;
        auto X0 = [&](float k) { return s.way > 0 ? -W + 2.f * W * k : W - 2.f * W * k; };
        auto strip = [&](float k0, float k1, const vec3& c, float a, auto half, float off) {
            const int n = 60;
            for (int i = 0; i < n; i++) {
                const float a0 = lerpf(k0, k1, i / (float)n), a1 = lerpf(k0, k1, (i + 1) / (float)n);
                float x0 = X0(a0), x1 = X0(a1);
                const float h0 = half(a0), h1 = half(a1);
                if (x0 > x1) std::swap(x0, x1);
                const bool sw = s.way < 0;
                if (well) { x0 = std::max(x0, -5.f); x1 = std::min(x1, 5.f); if (x0 >= x1) continue; }
                else if (x0 >= -5.f && x1 <= 5.f) continue;
                Paint k;
                k.c = c;
                k.a = a;
                const float A = px(x0, 0.f).x, B = px(x1, 0.f).x, p0 = sw ? h1 : h0, p1 = sw ? h0 : h1, m = cy + off;
                if (std::max(p0, p1) < 0.1f) continue;
                quad({A, m - p0}, {B, m - p1}, {B, m + p1}, {A, m + p0}, k);
            }
        };
        if (tl < 1.f && !(well && s.t > 0.22f)) {
            auto body = [&](float g) { return [=, this](float k) {
                const float v = saturate((k - tl) / std::max(0.02f, hd - tl)), x = std::fabs(X0(k)), col = lerpf(0.36f, 1.f, smoothstepf(6.f, 15.f, x));
                const float t = std::pow(std::max(0.f, std::sin(PI * std::pow(v, 2.1f))), 1.15f); // (a long tail, a full head)
                return fat * col * t + g * s_ * smoothstepf(0.f, 0.10f, v) * smoothstepf(1.f, 0.97f, v);
            }; };
            strip(tl, std::min(1.f, hd), dark, 1.f, body(3.2f), 0.6f * s_);
            strip(tl, std::min(1.f, hd), light, 1.f, body(0.f), 0.f);
            if (!well) // lines of speed along it, beside the panels only
                for (int j = 0; j < (s.great ? 7 : 5); j++) {
                    const uint64_t q = splitmix64((uint64_t)(me * 17 + j + (int)(y * 3.f) + 400));
                    const float a = (float)(q >> 40) / 16777216.f, b = (float)((q >> 16) & 4095) / 4095.f, side = j % 2 ? 1.f : -1.f;
                    const float k0 = lerpf(tl, hd, 0.15f + 0.5f * a), k1 = std::min(1.f, k0 + 0.10f + 0.16f * b), off = side * (0.42f + 0.75f * b) * u;
                    if (s.great && me % 2) continue;
                    strip(k0, k1, j % 3 == 1 ? light : dark, 0.9f, [&](float k) { const float e = std::fabs(X0(k)) < 11.3f ? 0.f : 1.f; return e * 1.7f * s_ * std::sin(PI * saturate((k - k0) / (k1 - k0))); }, off);
                }
        }
        // the thread it leaves
        const float last = s.great ? 0.95f : 0.62f, a = (1.f - smoothstepf(0.25f, last, s.t)) * smoothstepf(0.02f, 0.10f, s.t);
        if (!well && a > 0.f) {
            const float e = std::min(1.f, hd);
            strip(0.f, e, dark, 0.75f * a, [&](float) { return 1.5f * s_; }, 0.9f * s_);
            strip(0.f, e, light, a, [&](float) { return 1.0f * s_; }, -0.4f * s_);
        }
    }
}
