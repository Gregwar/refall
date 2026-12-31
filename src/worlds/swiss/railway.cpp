// SWISS POSTER's train and the camera that watches it: see swiss.hpp.
#include "worlds/swiss/swiss.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "layout.hpp"

using swiss::Track;
using swiss::landscape;

namespace {

constexpr float LEAD = 9.f;       // the engine is this far ahead of the camera riding with it
constexpr float V_DROP = 13.5f;   // along the line in a drop, units a second
constexpr float CHASE_D0 = -24.f; // the camera's table starts this far before a stretch
constexpr float FULL = 0.84f;     // the camera is with the train by this share of the way to the drop

float ease(float t) {
    t = saturate(t);
    return t * t * t * (t * (t * 6.f - 15.f) + 10.f);
}
vec3 sideOf(const vec3& f) { return normalize(cross(f, vec3(0, 1, 0))); }

} // namespace

// =====================================================================================================
// The camera
// =====================================================================================================

// With the train: in the tunnels just behind the engine, beside the coaches; outside it swings away over the valley, and goes round the spiral hill
// while the train winds up it. A table along the line, smoothed, so nothing ever turns sharply.
void SwissWorld::layChase() {
    const Track& t = landscape().track;
    struct Key { float d; vec3 eye, look; };
    const vec3 C = landscape().hill;
    const float h0 = t.helix0, h1 = t.helix1, L0 = t.len[0], L1 = t.len[1];
    const bool tall = layout::compact; // (a phone upright: nearer over the train, which runs out from under the well)
    std::vector<Key> keys[2];
    // from the gorge: out to the south of the viaduct and along with the train, the hill ahead
    for (float d = 8.f; d < h0 - 12.f; d += 12.f) {
        vec3 f, g;
        const float w = smoothstepf(8.f, 34.f, d), up = smoothstepf(40.f, 92.f, d);
        const vec3 e = t.on(0, d - lerpf(9.f, 12.f + 3.f * up, w), &f), l = t.on(0, d + 15.f, &g);
        if (tall) {
            const vec3 e2 = t.on(0, d - lerpf(9.f, 19.f, w), &f), l2 = t.on(0, d + 12.f);
            keys[0].push_back({d, e2 - sideOf(f) * lerpf(2.f, 6.f + 2.f * up, w) + vec3(0, lerpf(2.8f, 8.5f + 4.f * up, w), 0), l2 + vec3(0, lerpf(1.7f, 5.f, w), 0)});
            continue;
        }
        keys[0].push_back({d, e - sideOf(f) * lerpf(2.f, 13.f + 9.f * up, w) + vec3(0, lerpf(2.6f, 4.4f + 9.f * up, w), 0), l + vec3(0, lerpf(1.7f, 2.6f, w), 0)});
    }
    for (int k = 1; k <= 6; k++) { // round the hill: it stands to the left of the well, the valley to its right
        const float q = k / 6.f, a = lerpf(1.3f, -0.95f, q), R = lerpf(50.f, 54.f, q), o = tall ? 3.f : lerpf(4.f, 17.f, std::min(1.f, q * 2.f));
        keys[0].push_back({lerpf(h0, h1, q), {C.x + std::sin(a) * R, lerpf(30.f, 37.f, q), C.z + std::cos(a) * R}, {C.x + std::cos(a) * o, (tall ? lerpf(24.f, 30.f, q) : lerpf(17.f, 21.f, q)), C.z - std::sin(a) * o}});
    }
    keys[0].push_back({h1 + 26.f, {-64.f, 41.f, 6.f}, {-10.f, 25.f, -36.f}});
    keys[0].push_back({h1 + 52.f, {-42.f, 42.f, -20.f}, {12.f, 27.f, -46.f}});
    keys[0].push_back({h1 + 78.f, {-14.f, 41.f, -40.f}, {34.f, 29.f, -56.f}});
    keys[0].push_back({L0 - 22.f, {14.f, 39.f, -50.f}, {52.f, 32.f, -66.f}});
    keys[0].push_back({L0 + 6.f, {44.f, 36.5f, -58.f}, {70.f, 33.f, -64.f}});
    // by the lake: over the water, the shore and the village ahead
    keys[1] = {
        {8.f, {-80.f, 6.5f, 17.f}, {-50.f, 5.f, 12.f}},
        {30.f, {-66.f, 8.f, 28.f}, {-32.f, 7.f, 6.f}},
        {70.f, {-34.f, 8.5f, 34.f}, {2.f, 8.f, 2.f}},
        {105.f, {-2.f, 9.f, 33.f}, {30.f, 8.f, -4.f}},
        {L1 - 20.f, {32.f, 8.5f, 24.f}, {60.f, 6.f, 0.f}},
        {L1 + 4.f, {52.f, 6.5f, 13.f}, {70.f, 5.f, 7.f}},
    };
    if (tall) {
        keys[1].clear();
        for (float d = 8.f; d < L1 - 6.f; d += 14.f) {
            vec3 f;
            const float w = smoothstepf(8.f, 36.f, d) * (1.f - smoothstepf(L1 - 30.f, L1 - 4.f, d));
            const vec3 e = t.on(1, d - lerpf(9.f, 18.f, w), &f), l = t.on(1, d + 12.f);
            keys[1].push_back({d, e + sideOf(f) * lerpf(1.6f, 6.f, w) + vec3(0, lerpf(2.4f, 7.5f, w), 0), l + vec3(0, lerpf(1.7f, 5.f, w), 0)});
        }
    }
    for (int k = 0; k < 2; k++) {
        const float L = t.len[k];
        const int n = (int)((L - 2.f * CHASE_D0) / Track::STEP) + 1;
        std::vector<Pose> q(n);
        const std::vector<Key>& K = keys[k];
        for (int i = 0; i < n; i++) {
            const float d = CHASE_D0 + i * Track::STEP; // (the engine's place)
            // beside the coaches; the side changes under the hill, on the way up from the lake
            vec3 fe, fl;
            const vec3 e = t.on(k, d - LEAD, &fe), l = t.on(k, d + 9.f, &fl);
            const float m = d - LEAD;
            const float lat = k == 0 ? (m < 30.f ? -1.25f * smoothstepf(-Track::OUT, -2.f, m) : 1.25f) : 1.25f * (1.f - smoothstepf(L + 1.f, L + Track::IN, m));
            Pose r;
            r.eye = e + sideOf(fe) * lat + vec3(0, 2.25f, 0);
            r.look = l + sideOf(fl) * (lat * 0.4f) + vec3(0, 1.7f, 0);
            r.fov = tall ? 66.f : 52.f;
            // the keys, along the engine's way
            int j = 0;
            while (j + 2 < (int)K.size() && K[j + 1].d < d) j++;
            const float x = clampf((d - K[j].d) / (K[j + 1].d - K[j].d), 0.f, 1.f);
            auto cr = [&](vec3 Key::*w) {
                const vec3 b = K[j].*w, c = K[j + 1].*w, a = j ? K[j - 1].*w : b, dd = j + 2 < (int)K.size() ? K[j + 2].*w : c;
                const float hb = K[j + 1].d - K[j].d, ha = j ? K[j].d - K[j - 1].d : hb, hc = j + 2 < (int)K.size() ? K[j + 2].d - K[j + 1].d : hb;
                const vec3 mb = (c - a) * (hb / (ha + hb)), mc = (dd - b) * (hb / (hb + hc));
                const float x2 = x * x, x3 = x2 * x;
                return b * (2 * x3 - 3 * x2 + 1) + mb * (x3 - 2 * x2 + x) + c * (3 * x2 - 2 * x3) + mc * (x3 - x2);
            };
            const vec3 ke = cr(&Key::eye), kl = cr(&Key::look);
            const float w = smoothstepf(LEAD, LEAD + 20.f, d) * (1.f - smoothstepf(L - 16.f, L + 6.f, d));
            q[i].eye = lerp(r.eye, ke, w);
            q[i].look = lerp(r.look, kl, w);
            q[i].fov = lerpf(r.fov, tall ? 60.f : 44.f, w);
        }
        // smoothed: along the straight ways under the hill it stays as it is
        for (int round = 0; round < 3; round++) {
            const std::vector<Pose> o = q;
            for (int i = 0; i < n; i++) {
                const int w = std::min({11, i, n - 1 - i});
                Pose s{vec3(0.f), vec3(0.f), 0.f};
                for (int j = -w; j <= w; j++) { s.eye += o[i + j].eye; s.look += o[i + j].look; s.fov += o[i + j].fov; }
                const float g = 1.f / (2 * w + 1);
                q[i] = {s.eye * g, s.look * g, s.fov * g};
            }
        }
        if (std::getenv("REFALL_SWISS_LOG")) {
            float worst = 0.f, fast = 0.f, atW = 0.f, atF = 0.f;
            for (int i = 1; i < n; i++) {
                const float dg = std::acos(std::min(1.f, dot(normalize(q[i].look - q[i].eye), normalize(q[i - 1].look - q[i - 1].eye)))) * 57.3f * V_DROP / Track::STEP;
                const float sp = length(q[i].eye - q[i - 1].eye) * V_DROP / Track::STEP;
                if (dg > worst) { worst = dg; atW = CHASE_D0 + i * Track::STEP; }
                if (sp > fast) { fast = sp; atF = CHASE_D0 + i * Track::STEP; }
            }
            std::fprintf(stderr, "[swiss] stretch %d: %.0f long, the camera turns at most %.0f deg/s (at %.0f), goes at most %.0f/s (at %.0f); spiral %.0f..%.0f\n", k, L, worst, atW, fast, atF, h0, h1);
        }
        chase_[k] = std::move(q);
    }
}

SwissWorld::Pose SwissWorld::chaseAt(float s) const {
    const Track& t = landscape().track;
    // (the stretch the camera itself is on, or under the hill the one whose tunnel it is in)
    const Track::At a = t.at(s - LEAD);
    float d = t.wrap(s - LEAD);
    d = a.side == 0 ? (d > t.len[0] + Track::IN + 1.f ? d - t.total : d) : d - (t.len[0] + Track::IN + Track::OUT);
    const std::vector<Pose>& q = chase_[a.side];
    const float x = clampf((d + LEAD - CHASE_D0) / Track::STEP, 0.f, q.size() - 1.001f);
    const int i = (int)x;
    const float f = x - i;
    return {lerp(q[i].eye, q[i + 1].eye, f), lerp(q[i].look, q[i + 1].look, f), lerpf(q[i].fov, q[i + 1].fov, f)};
}

// The composed views: posters, from over the lake and its shores. A phone held upright has its own (the well fills its
// width: the peaks over it, the train under it).
void SwissWorld::composeViews() {
    if (layout::compact)
        views_ = {
            {{12.f, 24.f, 92.f}, {28.f, 24.5f, -20.f}, 44.f},
            {{-36.f, 25.f, 84.f}, {-44.f, 24.5f, -18.f}, 45.f},
            {{37.f, 22.f, 74.f}, {46.f, 22.f, -14.f}, 46.f},
        };
    else
        views_ = {
            {{-3.f, 21.f, 88.f}, {-1.f, 17.f, -20.f}, 38.f},
            {{-14.f, 27.f, 52.f}, {-23.f, 19.f, -20.f}, 40.f},   // the spiral hill
            {{18.f, 19.f, 50.f}, {26.f, 16.f, -20.f}, 40.f},     // the shore under the viaduct
            {{60.f, 30.f, 70.f}, {10.f, 16.f, -14.f}, 38.f},     // the gorge, from the east
            {{-96.f, 24.f, 64.f}, {-36.f, 15.f, -12.f}, 38.f},   // the lake, from the west
            {{2.f, 37.f, 4.f}, {12.f, 33.f, -70.f}, 42.f},       // the high shelf
        };
    if (view_ >= (int)views_.size()) view_ = 0;
    from_ = pose_ = views_[view_];
    viewMove_ = 1.f;
}

// How much of the train a view shows, some seconds from now: clear of the well and its plates, not behind a hill.
float SwissWorld::shows(int view) const {
    const Track& t = landscape().track;
    const Pose& p = views_[view];
    const mat4 vp = viewOf(p);
    float sum = 0.f;
    int n = 0;
    for (const float ahead : {5.f, 14.f}) {
        const float s = s_ + v_ * ahead;
        for (int i = -1; i < std::min(20, (int)coaches_.size()); i += 2, n++) {
            const Track::At a = t.at(s - (i < 0 ? 0.f : place(i)));
            vec2 b;
            if (a.out < 1.f || !inWorld(vp, a.pos, b)) continue;
            const float ax = std::fabs(b.x);
            if (layout::compact ? ax < 5.5f && std::fabs(b.y) < 10.5f : ax < 6.f || (ax < 11.f && b.y > -6.f)) continue;
            if (!landscape().hides(p.eye, a.pos + vec3(0, 1.f, 0))) sum += 1.f;
        }
    }
    return sum / std::max(1, n);
}

void SwissWorld::nextView(int to) {
    if (to == view_) return;
    from_ = pose_;
    view_ = to;
    viewMove_ = 0.f;
    viewT_ = 0.f;
}

mat4 SwissWorld::viewOf(const Pose& p) const {
    return mat4::perspective(p.fov * PI / 180.f, (float)width_ / height_, 0.4f, 620.f) * mat4::lookAt(p.eye, p.look, vec3(0, 1, 0));
}

void SwissWorld::moveCamera(const MusicState& m, float dt, float sdt) {
    (void)m;
    // the composed view: it stays, then goes slowly to another
    viewT_ += sdt;
    if (ride_ < 0.001f && viewT_ > (level_ == 0 ? 34.f : 26.f) && dm_.how == DropMove::AWAY && !(dm_.to >= 0.f && dm_.to < 18.f)) {
        // another: the one that will show the train best, not too far, now and then another first
        int best = view_;
        float q = -1.f;
        for (int i = 0; i < (int)views_.size(); i++) {
            if (i == view_) continue;
            const float w = shows(i) - 0.003f * length(views_[i].eye - pose_.eye) + 0.25f * rng_.uniform();
            if (w > q) { q = w; best = i; }
        }
        nextView(best);
    }
    viewMove_ = std::min(1.f, viewMove_ + sdt / std::max(9.f, length(views_[view_].eye - from_.eye) / 7.f));
    const float k = ease(viewMove_);
    const Pose& to = views_[view_];
    pose_ = {lerp(from_.eye, to.eye, k), lerp(from_.look, to.look, k), lerpf(from_.fov, to.fov, k)};
    // (never quite still)
    pose_.eye += vec3(1.3f * std::sin(sceneT_ * 0.071f), 0.5f * std::sin(sceneT_ * 0.093f + 1.f), 0.f);

    // with the train, for a drop
    const Track& t = landscape().track;
    if (inDrop_ || dm_.how == DropMove::COMING) {
        rideBack_ = -1.f;
        ride_ = std::max(ride_, ease(dm_.s / FULL));
    } else if (ride_ > 0.f) {
        if (rideBack_ < 0.f && (t.at(s_ - LEAD).out > 6.f || ride_ < 0.98f)) {
            rideBack_ = 0.f;
            rideFrom_ = ride_;
            // to a composed view near where it is, that shows the train
            const Pose c = chaseAt(s_);
            int best = 0;
            float bq = -1e9f;
            for (int i = 0; i < (int)views_.size(); i++) {
                const float turn = dot(normalize(views_[i].look - views_[i].eye), normalize(c.look - c.eye));
                const float q = 1.2f * shows(i) - 0.012f * length(views_[i].eye - c.eye) + 0.5f * turn;
                if (q > bq) { bq = q; best = i; }
            }
            view_ = best;
            from_ = pose_ = views_[best];
            viewMove_ = 1.f;
            viewT_ = 0.f;
        }
        if (rideBack_ >= 0.f) {
            rideBack_ += dt;
            ride_ = rideFrom_ * (1.f - ease(rideBack_ / 5.5f));
            if (rideBack_ >= 5.5f) { ride_ = 0.f; rideBack_ = -1.f; }
        }
    }
    shown_ = pose_;
    if (ride_ > 0.f) {
        const Pose c = chaseAt(s_);
        const float w = ride_;
        shown_.eye = lerp(pose_.eye, c.eye, w);
        const vec3 a = normalize(pose_.look - pose_.eye), b = normalize(c.look - c.eye);
        shown_.look = shown_.eye + normalize(lerp(a, b, w)) * 40.f;
        shown_.fov = lerpf(pose_.fov, c.fov, w);
    }
    // Test hook: REFALL_SWISS_EYE=x,y,z,x,y,z,fov holds the camera there; REFALL_SWISS_S=s the engine, REFALL_SWISS_RIDE=1 the camera with it.
    static const char* held = std::getenv("REFALL_SWISS_EYE");
    if (held) std::sscanf(held, "%f,%f,%f,%f,%f,%f,%f", &shown_.eye.x, &shown_.eye.y, &shown_.eye.z, &shown_.look.x, &shown_.look.y, &shown_.look.z, &shown_.fov);
    static const char* ride = std::getenv("REFALL_SWISS_RIDE");
    if (ride) shown_ = chaseAt(s_);

    worldVP_ = viewOf(shown_);
}

bool SwissWorld::inWorld(const mat4& vp, const vec3& p, vec2& board) const {
    const vec4 c = vp * vec4(p, 1.f);
    if (c.w < 0.5f) return false;
    board = {c.x / c.w * viewH_.x, c.y / c.w * viewH_.y + viewC_.y};
    return std::fabs(c.x) < c.w * 0.96f && std::fabs(c.y) < c.w * 0.92f;
}

// =====================================================================================================
// The train
// =====================================================================================================

namespace {
float paintOf(const int* t) { float v = 0.f, k = 1.f; for (int i = 0; i < 5; i++, k *= 8.f) v += k * (float)t[i]; return v; }
} // namespace

void SwissWorld::trainOf(int n) {
    coaches_.clear();
    const int red[5] = {7, 7, 7, 7, 7};
    for (int i = 0; i < n; i++) {
        Coach c;
        c.a = c.b = paintOf(red);
        c.off = place(i);
        coaches_.push_back(c);
    }
    // Test hook: REFALL_SWISS_COACHES=N more, as after N rows
    static const int more = std::getenv("REFALL_SWISS_COACHES") ? std::atoi(std::getenv("REFALL_SWISS_COACHES")) : 0;
    Rng r(9);
    for (int i = 0; i < more; i++) {
        int row[10];
        for (int x = 0; x < 10;) for (int t = r.irange(0, 6), k = r.irange(1, 4); k > 0 && x < 10; k--) row[x++] = t;
        Coach c;
        c.a = paintOf(row);
        c.b = paintOf(row + 5);
        c.off = place((int)coaches_.size());
        coaches_.push_back(c);
    }
}

// Where in the train a new coach is best seen joining it: in view, clear of the well and its plates, not behind a hill, near.
int SwissWorld::bestPlace(float& side) const {
    const Track& t = landscape().track;
    int best = (int)coaches_.size();
    float score = -1e9f;
    side = 0.f;
    for (int i = 0; i <= (int)coaches_.size(); i++) {
        const Track::At a = t.at(s_ - place(i) + v_ * JOIN_S);
        vec2 b;
        float q = -0.002f * i;
        const bool in = inWorld(worldVP_, a.pos + vec3(0, 1.f, 0), b);
        const float ax = std::fabs(b.x), well = layout::compact ? 5.5f : 6.4f;
        if (a.out < 1.f) q -= 60.f;
        if (!in) q -= 40.f;
        else {
            const float far = length(a.pos - shown_.eye);
            q -= 0.03f * far + 2.f * std::max(0.f, 15.f - far); // (not in the camera's face)
            if (!layout::compact) q -= 0.5f * std::fabs(ax - 15.f);
            if (ax < well && std::fabs(b.y) < 10.8f) q -= 30.f;
            else if (!layout::compact && ax < 11.f && b.y > -3.8f) q -= 6.f;
            if (a.out > 1.f && landscape().hides(shown_.eye, a.pos + vec3(0, 1.f, 0))) q -= 25.f;
        }
        if (q > score) { score = q; best = i; side = in ? (b.x < 0.f ? -1.f : 1.f) : 0.f; }
    }
    return best;
}

// The rows of a clear leave for the train: each a coach painted as it was. A quad sends a balloon up too, in their colors.
bool SwissWorld::joinTrain(const GameEvent& ev) {
    int type[Game::H][Game::W];
    bool row[Game::H] = {};
    for (auto& r : type) for (int& c : r) c = 7;
    for (const auto& c : ev.cells)
        if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) { type[c.y][c.x] = std::clamp(c.type, 0, 6); row[c.y] = true; }
    float side = 1.f;
    int at = bestPlace(side), n = 0;
    if (side == 0.f) side = rng_.chance(0.5f) ? 1.f : -1.f;
    int first[2] = {7, 7};
    for (int y = Game::H - 1; y >= 0; y--) {
        if (!row[y]) continue;
        Coach c;
        c.a = paintOf(type[y]);
        c.b = paintOf(type[y] + 5);
        c.join = -0.13f * n;
        c.side = side;
        c.drop = dropAt(0, y);
        c.y = layout::cellPos(0.f, (float)y).y;
        c.off = place(at);
        if (n < 2) first[n] = y;
        if ((int)coaches_.size() < 150) coaches_.insert(coaches_.begin() + std::min(at, (int)coaches_.size()), c);
        n++;
    }
    if (ev.count >= 4 && first[1] < Game::H) {
        static const vec3 SKY[] = {{38.f, 25.f, 14.f}, {-40.f, 38.f, 16.f}, {62.f, 40.f, -6.f}, {-66.f, 30.f, 10.f}, {30.f, 44.f, -30.f}, {-20.f, 44.f, -34.f}, {52.f, 32.f, 26.f}, {-52.f, 46.f, -20.f}};
        const int N = (int)(sizeof(SKY) / sizeof(SKY[0]));
        // (the free place best seen, on the side of the rows)
        int bestK = balloonAt_ % N;
        float bq = -1e9f;
        for (int k = 0; k < N; k++) {
            vec2 b;
            const bool in = inWorld(worldVP_, SKY[k], b);
            float q = in ? 0.f : -50.f;
            if (std::fabs(b.x) < 12.f) q -= 20.f;
            if (b.x * side > 0.f) q += 5.f;
            q -= 0.05f * length(SKY[k] - shown_.eye);
            for (const Balloon& o : balloons_) if (length(o.at - SKY[k]) < 4.f) q -= 100.f;
            if (q > bq) { bq = q; bestK = k; }
        }
        Balloon b;
        b.a = paintOf(type[first[0]]);
        b.b = paintOf(type[first[1]]);
        b.at = SKY[bestK] + vec3(rng_.range(-1.f, 1.f), rng_.range(-1.f, 1.f), rng_.range(-1.f, 1.f));
        b.t = -0.4f;
        b.drop = dropAt(0, first[0]);
        if (balloons_.size() >= (size_t)N) balloons_.erase(balloons_.begin());
        balloons_.push_back(b);
        balloonAt_++;
    }
    return side > 0.f;
}

void SwissWorld::moveTrain(const MusicState& music, bool playing, float dt, float sdt) {
    // Test hook: REFALL_SWISS_BLIND=1, no drop announced
    static const bool blind = std::getenv("REFALL_SWISS_BLIND") != nullptr;
    MusicState m = music;
    if (blind) m.toDrop = -1.f;
    const Track& t = landscape().track;
    dm_.lead = 6.8f;
    dm_.spring = 2.4f; // (the way down to the train is long)
    dm_.move(inDrop_, m, playing, dt);
    const float calm = 4.4f + 0.8f * lv_, to = m.hasSong && playing && !inDrop_ ? m.toDrop : -1.f;
    // Due at the mouth over the gorge as the drop falls (the camera in the mouth on the beat): how far it still has to go, with `to`
    // seconds left: at the drop's speed for the last ones, at an easy pace before.
    auto left = [&](float T) {
        const float A = 3.2f, B = 7.4f;
        if (T <= A) return V_DROP * T;
        float d = V_DROP * A;
        const float x = std::min(T, B) - A;
        d += V_DROP * x + (calm - V_DROP) * x * x / (2.f * (B - A));
        return d + calm * std::max(0.f, T - B);
    };
    auto wrapD = [&](float d) { return d - t.total * std::floor(d / t.total + 0.5f); };
    if (hop_ >= 0.f) {
        const bool before = hop_ < 0.45f;
        hop_ += dt;
        if (before && hop_ >= 0.45f && to >= 0.f) s_ = t.wrap(LEAD - left(to));
        if (hop_ > 1.f) hop_ = -1.f;
    }
    if (!placed_ && sdt > 0.f && (m.hasSong || time_ > 1.f)) { // coming in: where the view shows it, in time for the drop at an easy pace
        placed_ = true;
        float q = -1e9f, at = s_;
        for (float x = 0.f; x < t.total; x += 6.f) {
            s_ = x;
            v_ = calm;
            float w = shows(view_);
            if (to > 9.f && to < 160.f) {
                float need = 1e9f; // (how far from the easy pace it would run)
                for (int lap = -1; lap <= 1; lap++) need = std::min(need, std::fabs(wrapD(LEAD - left(to) - x) + lap * t.total) / (to - 7.4f));
                w -= 0.3f * need;
            }
            if (w > q) { q = w; at = x; }
        }
        s_ = at;
    }
    if (!(to >= 0.f && to < 7.4f)) due_ = false;
    if (to >= 0.f && to < 160.f && sdt > 0.f) {
        const float due = LEAD - left(to), err = wrapD(due - s_); // (ahead of us: positive)
        if (to < 7.4f) {
            if (std::fabs(err - (due_ ? late_ : err)) > 14.f) due_ = false; // (a seek)
            if (!due_ && hop_ < 0.f && std::fabs(err) > 14.f) hop_ = 0.f; // (too far to be there: a drop come early, a seek)
            else if (hop_ < 0.f || hop_ >= 0.45f) { // what it is late or early by melts away
                if (!due_) { due_ = true; late_ = err; }
                late_ *= std::exp(-1.4f * dt);
                const float was = s_;
                s_ = t.wrap(due - late_);
                v_ = lerpf(v_, clampf(wrapD(s_ - was) / dt, 0.f, 20.f), 0.3f);
            }
        } else {
            // the pace that brings it there, among the laps the one nearest to an easy pace
            const float T = std::max(to - 7.4f, 0.5f);
            float best = calm, q = 1e9f;
            for (int lap = -1; lap <= 1; lap++) {
                const float v = calm + (err + lap * t.total) / T;
                const float c = v < calm ? (calm - v) * 1.7f : v - calm;
                if (c < q) { q = c; best = v; }
            }
            v_ = approach(v_, clampf(best, 2.4f, 10.5f), 0.8f, sdt);
            s_ = t.wrap(s_ + v_ * sdt);
        }
    } else {
        const float goal = overT_ >= 0.f ? 0.f : inDrop_ ? V_DROP : calm;
        v_ = approach(v_, goal, inDrop_ ? 1.6f : 0.55f, sdt);
        s_ = t.wrap(s_ + v_ * sdt);
    }
    static const char* held = std::getenv("REFALL_SWISS_S");
    if (held) s_ = t.wrap((float)std::atof(held));

    // the coaches: each to its place, making room for those that come
    for (size_t i = 0; i < coaches_.size(); i++) {
        Coach& c = coaches_[i];
        c.join = std::min(c.join + dt, 99.f);
        if (c.join < JOIN_S) c.drop = thrownAt(c.drop); // (on the train, it keeps the paint it came in)
        c.off = c.join < JOIN_S ? place((int)i) : approach(c.off, place((int)i), 5.f, dt);
    }
    for (Balloon& b : balloons_) {
        b.t += sdt;
        if (b.t < 1.f) b.drop = thrownAt(b.drop);
    }

    // the steam, on the beats
    const double every = inDrop_ ? 1.0 : 2.0, slot = std::floor(beat_ / every);
    if (slot != puffBeat_ && sdt > 0.f) {
        puffBeat_ = slot;
        const Track::At a = t.at(s_ + 1.12f);
        if (a.out > 1.5f && hop_ < 0.f && overT_ < 0.f)
            for (int k = 0; k < 3; k++)
                puffs_.push_back({a.pos + vec3(0, 1.9f, 0) - a.fwd * (0.12f * k), a.fwd * (v_ * 0.2f) + vec3(-0.35f + rng_.range(-0.2f, 0.2f), 2.1f - 0.5f * k, rng_.range(-0.2f, 0.2f)), -0.09f * k, rng_.range(0.75f, 1.05f) * (1.f - 0.18f * k)});
        if (puffs_.size() > 60) puffs_.erase(puffs_.begin(), puffs_.begin() + (puffs_.size() - 60));
    }
    for (Puff& p : puffs_) {
        p.t += sdt;
        if (p.t < 0.f) continue;
        const float dr = std::exp(-1.1f * sdt);
        p.v = vec3(p.v.x * dr - 0.35f * (1.f - dr), p.v.y * dr + 0.45f * (1.f - dr), p.v.z * dr);
        p.p += p.v * sdt;
    }
    puffs_.erase(std::remove_if(puffs_.begin(), puffs_.end(), [](const Puff& p) { return p.t > 3.4f; }), puffs_.end());
}
