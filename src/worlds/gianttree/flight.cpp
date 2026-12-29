// GIANT TREE's drop, the leaves' flight (see flight.hpp).
#include "universes/gianttree/flight.hpp"

#include <utility>

namespace {
float inOut(float u) { return smoothstepf(0.f, 1.f, u); }
// how far a leaf has gone along the way, x laps after its turn came: eased out of the crown
float eased(float x) { return x > 0.12f ? x - 0.06f : x > 0.f ? x * x / 0.24f : 0.f; }

// The scarf's shapes, one a bar: how wide, how twisted, how it waves in the picture and in depth.
struct Shape { float wide, twist, wave, billow; };
constexpr Shape SHAPES[4] = {{0.125f, 0.35f, 0.02f, 0.02f}, {0.105f, 0.3f, 0.085f, 0.03f}, {0.2f, 0.12f, 0.03f, 0.075f}, {0.135f, 1.6f, 0.03f, 0.02f}};
// Its way round the well (screen x, y, depth), from the crown (the first point: wherever it stands) back to it: at the
// sides of a wide picture; on an upright one, whose columns reach its sides, over and under them.
constexpr int WAY = 10;
constexpr float COLUMNS = 0.535f; // (the columns' end the wide way was drawn for)
const vec3 WIDE[WAY] = {{0.f, 0.f, 0.f}, {0.66f, 0.92f, 1.4f}, {0.22f, 0.95f, 1.9f}, {-0.36f, 0.93f, 1.75f}, {-0.76f, 0.56f, 1.15f},
                        {-0.8f, -0.06f, 0.82f}, {-0.72f, -0.72f, 0.72f}, {-0.2f, -1.16f, 0.74f}, {0.5f, -0.98f, 0.85f}, {0.92f, -0.42f, 0.98f}};
const vec3 TALL[WAY] = {{0.f, 0.f, 0.f}, {0.72f, 0.68f, 1.2f}, {0.1f, 0.74f, 1.5f}, {-0.6f, 0.7f, 1.35f}, {-1.25f, 0.45f, 1.05f},
                        {-1.45f, -0.1f, 0.9f}, {-0.95f, -0.62f, 0.85f}, {-0.1f, -0.74f, 0.9f}, {0.8f, -0.68f, 0.95f}, {1.3f, -0.2f, 1.f}};
} // namespace

void LeafFlight::init(GLuint program) {
    prog_ = program;
    // a blade of 8 x 2 quads
    constexpr int NX = 8, NY = 2;
    std::vector<float> v;
    std::vector<uint16_t> ix;
    for (int i = 0; i <= NX; i++)
        for (int j = 0; j <= NY; j++) { v.push_back((float)i / NX); v.push_back((float)j / NY); }
    for (int i = 0; i < NX; i++)
        for (int j = 0; j < NY; j++) {
            const int a = i * (NY + 1) + j, c = a + NY + 1;
            for (int k : {a, c, a + 1, a + 1, c, c + 1}) ix.push_back((uint16_t)k);
        }
    count_ = (GLsizei)ix.size();
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glGenBuffers(1, &ibo_);
    glGenBuffers(1, &ivbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, ix.size() * sizeof(uint16_t), ix.data(), GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, ivbo_);
    for (int i = 0; i < 5; i++) {
        glEnableVertexAttribArray(1 + i);
        glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Inst), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(1 + i, 1);
    }
    glBindVertexArray(0);
}

void LeafFlight::destroy() {
    glDeleteProgram(prog_);
    glDeleteVertexArrays(1, &vao_);
    for (GLuint b : {vbo_, ibo_, ivbo_}) glDeleteBuffers(1, &b);
}

void LeafFlight::reset() {
    on_ = false;
    gone_ = carry_ = 99.f;
    ready_ = hold_ = loose_ = shiver_ = swell_ = lit_ = 0.f;
    leaves_.clear();
    pose_.clear();
    from_.clear();
}

void LeafFlight::step(bool want, double beat, float bpm, float toDrop, float shed, float dt) {
    const float spb = 60.f / std::max(bpm, 40.f);
    if (want && !on_) {
        // the hit; the leaves still on their way home from another one start again from where they are
        carry_ = live() && !pose_.empty() ? 0.f : 99.f;
        if (carry_ == 0.f) from_ = pose_;
        ready0_ = live() ? 1.f : ready_;
        loose0_ = loose_;
        beat_ = sec_ = 0.f;
        songBeat_ = beat;
    }
    if (!want && on_) gone_ = 0.f;
    on_ = want;
    // (it goes by the song's beats; over a jump in the song, by the clock)
    float beats = (float)(beat - songBeat_);
    if (beats < 0.f || beats > 1.f) beats = dt / spb;
    songBeat_ = beat;
    if (live()) beat_ += beats;
    if (on_) {
        sec_ += beats * spb;
        head_ = 0.62f * (1.f - std::exp(-sec_ * 1.25f)) + beat_ / LAP;   // a great sweep out of the crown, then on and on
        speed_ = 0.62f * 1.25f * std::exp(-sec_ * 1.25f) + 1.f / (LAP * spb);
    } else {
        gone_ += dt;
    }
    carry_ += dt;

    // ready for a drop it knows of
    const float goal = !live() && toDrop >= 0.f && toDrop < READY && shed < 0.05f ? inOut(1.f - toDrop / READY) : 0.f;
    ready_ = live() ? 0.f : approach(ready_, goal, goal > ready_ ? 14.f : 4.f, dt);
    const float since = sec_ + (on_ ? 0.f : gone_);
    shiver_ = live() ? std::exp(-since * 2.f) * ready0_ : ready_;
    swell_ = live() ? std::exp(-since * 3.f) * ready0_ : ready_;
    shed_ = shed;
    if (on_) loose_ = std::max(loose0_, smoothstepf(0.f, 0.75f, sec_));
    else if (live() && shed < 0.05f) loose_ = std::min(loose_, 1.f - smoothstepf(1.3f, 2.7f, gone_));
    else if (shed < 0.05f) loose_ = approach(loose_, 0.f, 2.f, dt);   // (a game over: the boughs stay bare)
    if (loose_ < 0.001f) loose_ = 0.f;
    hold_ = live() ? (on_ ? std::max(hold_, smoothstepf(0.f, 0.3f, sec_)) : std::min(hold_, 1.f - smoothstepf(2.f, TAIL, gone_))) : ready_;
    const float phase = beat_ - std::floor(beat_);
    lit_ = !live() ? 0.f : 0.6f * (on_ ? std::max(carry_ < CARRY ? lit_ / 0.6f : 0.f, std::min(1.f, sec_ / 0.12f)) : 1.f - std::min(1.f, gone_ / 1.05f)) *
                               (0.75f + 0.25f * smoothstepf(0.f, 0.13f, phase) * std::exp(-phase * 4.f));
}

// The leaves, drawn off the crown's puffs, the big ones bearing more.
void LeafFlight::pick(const View& v) {
    leaves_.clear();
    std::vector<std::pair<int, float>> on;
    float sum = 0.f;
    for (size_t i = 0; i * 16 < v.puffs->size(); i++) {
        const float* q = &(*v.puffs)[i * 16];
        if (q[4] != 0.f || q[7] > 0.5f || q[5] > v.g - 0.1f) continue;   // (the crown's, foliage, open)
        sum += q[3] * q[3];
        on.push_back({(int)i, sum});
    }
    if (on.empty()) return;
    Rng r(0x1EAFull);
    leaves_.reserve(COUNT);
    for (int i = 0; i < COUNT; i++) {
        const float x = r.uniform() * sum;
        size_t k = 0;
        while (k + 1 < on.size() && on[k].second < x) k++;
        Leaf l;
        l.puff = on[k].first;
        do {
            l.on.x = r.range(-1.f, 1.f);
            l.on.y = r.range(-1.f, 1.f);
            l.on.z = r.range(-1.f, 1.f);
        } while (dot(l.on, l.on) > 1.f || dot(l.on, l.on) < 0.01f);
        l.on = normalize(l.on);
        l.u = r.uniform();
        l.v = r.range(-1.f, 1.f);
        l.v *= 0.55f + 0.45f * std::fabs(l.v);   // (thicker along its middle, fine at its edges)
        l.w = r.range(-1.f, 1.f);
        l.s1 = r.uniform();
        l.s2 = r.uniform();
        l.size = (0.026f + 0.016f * l.s1) * (1.f - 0.35f * std::fabs(l.v));
        leaves_.push_back(l);
    }
    pose_.assign(leaves_.size(), Pose{});
}

void LeafFlight::build(const View& v) {
    inst_.clear();
    if (!live() && ready_ < 0.01f) {
        leaves_.clear();
        pose_.clear();
        return;
    }
    if (leaves_.empty()) pick(v);
    if (leaves_.empty()) return;

    // ---- the scarf's shape: this bar's, coming from the last one's over a beat and a half; it breathes with the beats
    const float bar = beat_ * 0.25f, m = inOut((bar - std::floor(bar)) * 4.f / 1.6f);
    const Shape &a = SHAPES[bar < 1.f ? 0 : ((int)bar + 3) % 4], &b = SHAPES[(int)bar % 4];
    const float breath = 0.5f - 0.5f * std::cos(beat_ * TAU);
    const float free = (1.f - v.columns) / (1.f - COLUMNS);   // (the sides' width)
    const bool tall = v.columns > 0.86f;
    const float wide = lerpf(a.wide, b.wide, m) * (0.93f + 0.13f * breath) * (tall ? 0.8f : std::clamp(free, 0.5f, 1.15f));
    const float twist = lerpf(a.twist, b.twist, m), wave = lerpf(a.wave, b.wave, m), billow = lerpf(a.billow, b.billow, m) * (0.85f + 0.3f * breath);

    // ---- its way: a smooth loop through the points, a frame along it
    vec3 P[WAY];
    for (int i = 1; i < WAY; i++) {
        P[i] = tall ? TALL[i] : WIDE[i];
        const float x = std::fabs(P[i].x), s = P[i].x < 0.f ? -1.f : 1.f;
        if (!tall) P[i].x = s * (x < COLUMNS ? x * v.columns / COLUMNS : v.columns + (x - COLUMNS) * free);
    }
    const float cz = std::max(0.2f, dot(v.crown, v.look) / v.D);
    P[0] = vec3(dot(v.crown, v.right) / (v.D * cz * v.tanX), dot(v.crown, v.up) / (v.D * cz * v.tanY), cz);
    constexpr int M = 160;
    vec3 C[M + 1], T[M + 1], S[M + 1], N[M + 1];
    float scale[M + 1];
    for (int i = 0; i <= M; i++) {
        const float q = (float)i / M * WAY;
        const int k = std::min((int)q, WAY - 1);
        const float t = q - k, t2 = t * t, t3 = t2 * t;
        const vec3 &p0 = P[(k + WAY - 1) % WAY], &p1 = P[k], &p2 = P[(k + 1) % WAY], &p3 = P[(k + 2) % WAY];
        const vec3 p = (p1 * 2.f + (p2 - p0) * t + (p0 * 2.f - p1 * 5.f + p2 * 4.f - p3) * t2 + (p1 * 3.f - p0 - p2 * 3.f + p3) * t3) * 0.5f;
        C[i] = v.at(p.x, p.y, p.z);
        scale[i] = 1.f;
        // (never under the ground: as low in the picture, nearer)
        const float h = v.eye.y + C[i].y, least = 0.12f * v.eye.y;
        if (h < least && C[i].y < 0.f && v.eye.y < 0.8f * v.D) {
            scale[i] = std::max(0.12f, (v.eye.y - least) / -C[i].y);
            C[i] *= scale[i];
        }
    }
    for (int i = 0; i <= M; i++) T[i] = normalize(C[i == M ? 1 : i + 1] - C[i == 0 ? M - 1 : i - 1]);
    for (int i = 0; i <= M; i++) {
        S[i] = normalize(cross(T[i], normalize(C[i])));
        N[i] = cross(S[i], T[i]);
    }

    // ---- the leaves
    const float since = sec_ + (on_ ? 0.f : gone_);
    const float seen = live() ? std::max(ready0_, std::min(1.f, since / 0.12f)) : ready_;
    const float burst = !live() ? 0.f : (1.f - std::exp(-sec_ * 5.f)) * (on_ ? 1.f : 1.f - smoothstepf(0.f, 1.2f, gone_));
    const float home = live() && !on_ ? 1.f - smoothstepf(2.35f, 3.2f, gone_) : 1.f; // (gathered, they are the crown's again)
    const float grown = live() ? 0.65f + 0.35f * smoothstepf(0.f, 0.25f, since) : 0.65f;
    const float fallen = 1.f - smoothstepf(0.45f, 0.85f, shed_);
    const float carry = carry_ < CARRY ? 1.f - inOut(carry_ / CARRY) : 0.f;
    const vec3 dark = lerp(v.shade, v.leaf, 0.3f), darkF = lerp(v.shade, v.top, 0.3f);
    for (size_t i = 0; i < leaves_.size(); i++) {
        const Leaf& l = leaves_[i];
        Pose& pose = pose_[i];
        const float* q = &(*v.puffs)[(size_t)l.puff * 16];
        // at home on its puff
        const vec3 at = v.tip + (vec3(q[0], q[1] * (1.f + v.jelly), q[2]) + l.on * (q[3] * (1.f + 0.1f * swell_))) * v.W;
        // how far along the way: held at the crown until its part of the scarf comes out of it
        const float gone0 = live() ? eased(head_ - l.u * LEN) : 0.f;
        float way = gone0, settle = 0.f;
        if (live() && !on_) {
            // home by the shorter way: the scarf parts, both its ends come in
            const float whole = std::floor(gone0), to = whole + (gone0 - whole > 0.42f ? 1.f : 0.f), rem = to - gone0;
            const float dur = 1.3f + 1.75f * std::fabs(rem) + 0.25f * l.s1, r = std::min(1.f, gone_ / dur), r2 = r * r, r3 = r2 * r;
            way = gone0 + (3.f * r2 - 2.f * r3) * rem + (r3 - 2.f * r2 + r) * speed_ * dur;
            settle = smoothstepf(0.45f, 1.f, r) * (1.f - smoothstepf(0.f, 0.3f, shed_));
        }
        const float f = (way - std::floor(way)) * M;
        const int k = std::min((int)f, M - 1);
        const float t = f - k;
        const vec3 c = lerp(C[k], C[k + 1], t), along = normalize(lerp(T[k], T[k + 1], t)), sd = lerp(S[k], S[k + 1], t), nn = lerp(N[k], N[k + 1], t);
        const float sc = lerpf(scale[k], scale[k + 1], t) * v.D;
        // across the scarf: tapered at its ends, twisted, waving, billowing
        const float an = twist * std::sin(TAU * (0.8f * l.u - beat_ / 16.f)), ca = std::cos(an), sa = std::sin(an);
        const vec3 sr = sd * ca + nn * sa, nr = nn * ca - sd * sa;
        const float w = wide * (0.22f + 0.78f * std::pow(std::max(0.f, std::sin(PI * (0.04f + 0.93f * l.u))), 0.7f));
        const float ph = TAU * (2.2f * l.u - beat_ / 8.f);
        const float dx = 0.012f * std::sin(beat_ * 0.9f + l.s1 * 40.f), dy = 0.012f * std::sin(beat_ * 0.7f + l.s2 * 40.f);
        const vec3 scarf = c + sr * ((l.v * w + wave * std::sin(ph) + dx) * sc) + nr * ((billow * std::sin(ph * 1.3f + l.v * 2.2f) + l.w * 0.03f + dy) * sc);
        // about the crown they whirl off it, then gather onto it
        const float e = live() ? smoothstepf(0.f, 0.16f, gone0) * (1.f - settle) : 0.f;
        const float sw = 0.5f * (sec_ * (1.2f + l.s1) + l.s2 * 0.6f), cs = std::cos(sw), sn = std::sin(sw);
        const vec3 o(l.on.x * cs - l.on.z * sn, l.on.y, l.on.x * sn + l.on.z * cs);
        const vec3 whirl = at + o * (burst * (0.2f + 0.35f * l.s1) * v.crownR) + vec3(0.f, burst * 0.12f * v.crownR, 0.f);
        vec3 p = lerp(whirl, scarf, e);
        // it turns with the whole (a wave of light runs through them), and flutters on its own
        const float roll = 1.5f * std::sin(TAU * (1.6f * l.u - beat_ / 6.f) + l.v * 0.9f) + 0.55f * std::sin(v.time * (4.5f + 2.f * l.s2) + l.s1 * 50.f);
        const vec3 dirF = normalize(along + sr * (0.5f * std::sin(v.time * 2.1f + l.s2 * 60.f)) + nr * (0.3f * std::sin(v.time * 2.7f + l.s1 * 70.f)));
        const vec3 nF = nr * std::cos(roll) + sr * std::sin(roll);
        const vec3 dirH = normalize(l.on * 0.35f + vec3(0.2f * std::sin(v.time * 22.f + l.s1 * 40.f) * shiver_, -0.75f, 0.f) + v.right * (l.s2 - 0.5f));
        vec3 d = normalize(lerp(dirH, dirF, e)), n = normalize(lerp(l.on, nF, e) + d * 0.01f);
        float size = l.size * lerpf(v.D * std::min(1.f, 0.5f + 0.5f * e), sc, e) * seen * home * grown * fallen;
        if (shed_ > 0.f) p.y -= shed_ * shed_ * (0.6f + 0.8f * l.s1) * v.D;   // a game over: they fall
        auto cam = [&](const vec3& x) { return vec3(dot(x, v.right), dot(x, v.up), dot(x, v.look)); };
        auto world = [&](const vec3& x) { return v.right * x.x + v.up * x.y + v.look * x.z; };
        if (carry > 0.f && i < from_.size() && from_[i].size > 0.f) {
            const Pose& was = from_[i];
            p = lerp(p, world(was.p) * v.D, carry);
            d = normalize(lerp(d, world(was.d), carry) + d * 0.01f);
            n = normalize(lerp(n, world(was.n), carry) + n * 0.01f);
            size = lerpf(size, was.size * v.D, carry);
        }
        pose = {cam(p) / v.D, cam(d), cam(n), size / v.D};
        const float z = dot(p, v.look);
        if (z < 0.05f * sc || size <= 0.f) continue;
        // calm where the lettering and the panels stand: none there
        const float sx = dot(p, v.right) / (z * v.tanX), sy = dot(p, v.up) / (z * v.tanY);
        float keep = 1.f;
        for (size_t j = 0; j < v.clear->size() && keep > 0.f; j++) {
            const vec4& r = (*v.clear)[j];
            const float s = (*v.soft)[j], ddx = std::max(r.x - sx, sx - r.z), ddy = std::max(r.y - sy, sy - r.w);
            if (std::max(ddx, ddy) < s) keep = std::min(keep, smoothstepf(0.f, s, std::max(ddx, ddy)));
        }
        if (keep <= 0.02f) continue;
        // the crown's colors on it, its own in flight; a blossom now and then
        const bool bloom = l.s2 > 0.94f;
        const vec3 top = bloom ? v.blossom : lerp(lerp(v.leaf, l.s1 > 0.5f ? v.leaf2 : dark, 0.45f * l.s2), lerp(v.top, l.s1 > 0.5f ? v.under : darkF, 0.45f * l.s2), e);
        const vec3 under = lerp(bloom ? v.blossom : lerp(v.leaf2, v.under, e), vec3(1.f), bloom ? 0.45f : 0.12f);
        inst_.push_back({p, size * keep, d, 0.55f + 0.35f * std::sin(v.time * 5.f + l.s1 * 30.f), n, 0.f, top, 0.f, under, 0.f});
    }
}
