#pragma once
// GARDEN's drop, a WHOLE YEAR: on its first beat two great trees shoot up in blossom, one on each side, with a row of far
// ones on the horizon; on every bar the next season sweeps out from the well, tile by tile, over the sky, the trees, the
// grass and the earth (spring, summer, autumn, a snowy winter) while the sun crosses the sky; the beats shake the trees,
// which shed petals, leaves or snow, and heave the ground. Drawn on the garden's own canvas in its variant's colors: the
// trees are sprites made once. Included by garden16.cpp once its palette and its variants are known.
//
// The host's clock: hit() on the drop's first beat, step() every frame, the leaving over LEAVE seconds.

namespace g16year {

constexpr float LEAVE = 1.f;
constexpr uint8_t K_YEAR = 11;      // the canvas class of what it draws
constexpr uint8_t T0 = 128;         // its own palette slots start here

// A sprite: palette codes (255: transparent), mapped to slots when drawn; (ax, ay) is the pixel it is placed by.
struct Sprite {
    int w = 0, h = 0, ax = 0, ay = 0;
    std::vector<uint8_t> p;
    void make(int W, int H, int AX, int AY) { w = W; h = H; ax = AX; ay = AY; p.assign((size_t)w * h, 255); }
    uint8_t at(int x, int y) const { return x >= 0 && y >= 0 && x < w && y < h ? p[(size_t)y * w + x] : 255; }
    void set(int x, int y, uint8_t c) { if (x >= 0 && y >= 0 && x < w && y < h) p[(size_t)y * w + x] = c; }
    // one pixel of `c` around everything drawn so far
    void outline(uint8_t c) {
        const std::vector<uint8_t> o = p;
        auto was = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && o[(size_t)y * w + x] != 255; };
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++)
                if (!was(x, y) && (was(x - 1, y) || was(x + 1, y) || was(x, y - 1) || was(x, y + 1))) p[(size_t)y * w + x] = c;
    }
};

float easeOut(float t) { t = saturate(t); return 1.f - (1.f - t) * (1.f - t) * (1.f - t); }
// 0 to 1 in `d` seconds, a little past it, and back
float popIn(float t, float d) {
    if (t <= 0.f) return 0.f;
    const float k = t / d;
    return k < 1.f ? 1.12f * easeOut(k) : 1.f + 0.12f * std::exp(-(k - 1.f) * 1.6f) * std::cos((k - 1.f) * 2.2f);
}
// ---- A great tree: its branches, and its leaves in clumps lit from the top left, as two sprites of one size.
enum { TC_OUT, TC_SH, TC_BASE, TC_HI, TC_HI2, TC_WOUT, TC_WSH, TC_WOOD, TC_WHI, TC_SNOW, TC_N };
struct Tree { Sprite wood, leaf; std::vector<vec3> clumps; };
Tree makeTree(int w, int h, uint64_t seed) {
    Tree t;
    Rng r(seed);
    t.wood.make(w, h, w / 2, h - 1);
    t.leaf.make(w, h, w / 2, h - 1);
    // the wood: limbs forking, drawn from the thick ones to the thin ones
    struct Limb { float x, y, a, len, th; int gen; };
    std::vector<Limb> q{{w * 0.5f, (float)h, -PI * 0.5f, h * 0.36f, w * 0.085f, 0}};
    std::vector<vec3> tips;
    for (size_t i = 0; i < q.size() && q.size() < 200; i++) {
        const Limb L = q[i];
        float x = L.x, y = L.y, a = L.a;
        const int n = (int)L.len;
        for (int k = 0; k < n; k++) {
            const float th = L.th * (1.f - 0.4f * k / n) + (L.gen == 0 && k < 14 ? (14 - k) * 0.4f : 0.f);
            const int hw = (int)std::ceil(th * 0.5f);
            for (int d = -hw; d <= hw; d++) {
                const float f = th < 1.5f ? 0.f : d / (th * 0.5f);
                if (std::fabs(f) > 1.f || (th < 1.5f && d != 0)) continue;
                const bool flat = std::fabs(std::cos(a)) > 0.7f;
                const int X = iround(x) + (flat ? 0 : d), Y = iround(y) + (flat ? d : 0);
                uint8_t c = f < -0.45f ? TC_WHI : f > 0.3f ? TC_WSH : TC_WOOD;
                if (th > 4.f && hash01(X, Y / 5, 71) < 0.16f) c = TC_WSH;
                if (th < 1.5f) c = TC_WSH;
                t.wood.set(X, Y, c);
            }
            x += std::cos(a); y += std::sin(a);
            a += r.range(-0.035f, 0.035f);
        }
        if (L.gen >= 4) continue;
        if (L.gen >= 1) tips.push_back({x, y, (float)L.gen});
        const int forks = L.gen == 0 ? 4 : 2;
        for (int k = 0; k < forks; k++) {
            const float sp = L.gen == 0 ? -0.93f + 0.62f * k : (k ? 0.55f : -0.5f);
            q.push_back({x, y, a + sp + r.range(-0.15f, 0.15f), L.len * (L.gen == 0 ? 0.47f : 0.68f) * r.range(0.85f, 1.1f), L.th * 0.55f, L.gen + 1});
        }
    }
    t.wood.outline(TC_WOUT);
    // the snow lies on whatever looks up
    for (int y = h - 1; y > 0; y--)
        for (int x = 0; x < w; x++)
            if (t.wood.at(x, y) != 255 && t.wood.at(x, y) != TC_SNOW && t.wood.at(x, y - 1) == 255 && y < h * 3 / 4) {
                t.wood.set(x, y, TC_SNOW);
                if (hash01(x, y, 5) < 0.6f) t.wood.set(x, y - 1, TC_SNOW);
            }
    // the leaves: clumps from the back (the lower, darker ones) to the front
    std::vector<vec3> cl;
    const float cx = w * 0.5f, cy = h * 0.33f, rx = w * 0.36f, ry = h * 0.225f;
    for (int i = 0; i < 9; i++) {
        const float a = TAU * i / 9.f + 0.3f;
        cl.push_back({cx + std::cos(a) * rx * r.range(0.82f, 1.f), cy + std::sin(a) * ry * r.range(0.85f, 1.f), w * r.range(0.125f, 0.165f)});
    }
    for (int i = 0; i < 7; i++) {
        const float a = TAU * i / 7.f;
        cl.push_back({cx + std::cos(a) * rx * 0.5f, cy + std::sin(a) * ry * 0.5f - 2.f, w * r.range(0.13f, 0.175f)});
    }
    std::sort(cl.begin(), cl.end(), [](const vec3& a, const vec3& b) { return a.y > b.y; });
    for (const vec3& c : cl) {
        const int R = (int)c.z + 3;
        for (int dy = -R; dy <= R; dy++)
            for (int dx = -R; dx <= R; dx++) {
                const float a = std::atan2((float)dy, (float)dx), d = std::sqrt((float)(dx * dx + dy * dy));
                const float edge = c.z + 1.6f * std::sin(a * 9.f + c.x) + 0.9f * std::sin(a * 17.f + c.y);
                if (d > edge) continue;
                const int X = iround(c.x) + dx, Y = iround(c.y) + dy;
                // small tufts: the shade is taken on blocks of three pixels, jittered
                const int bx = floorDiv(X + ((Y / 2) & 1), 3), by = floorDiv(Y, 2);
                const float v = (-0.45f * dx - 0.85f * dy) / c.z + (hash01(bx, by, 33) - 0.5f) * 0.75f;
                uint8_t col = v > 0.72f ? TC_HI2 : v > 0.25f ? TC_HI : v > -0.38f ? TC_BASE : TC_SH;
                if (d > edge - 1.1f) col = dy > 0 || dx > 0 ? TC_OUT : TC_BASE;
                t.leaf.set(X, Y, col);
            }
    }
    t.leaf.outline(TC_OUT);
    t.clumps = cl;
    return t;
}

} // namespace g16year
using namespace g16year;

struct Garden16Year {
    Garden16Universe& U;
    explicit Garden16Year(Garden16Universe& u) : U(u) { make(); }

    // ---- The clock.
    bool on = false;
    float t = 0.f, out = 9.f;        // seconds since the hit, since the end
    double beat0 = 0.0, beats = 0.0; // the hit's beat, beats since
    int beatN = -1;
    float sinceBeat = 9.f, sinceBar = 9.f;
    int barN = 0;
    Rng rng{99};
    bool live() const { return on || out < LEAVE; }
    float gone() const { return on ? 0.f : saturate(out / LEAVE); }

    // ---- What falls from the trees, never over the board.
    struct Leaf { float x, y, vx, vy, age, life, seed; };
    std::vector<Leaf> leaves;
    void leaf(float x, float y, float vx, float vy, float life) {
        if (leaves.size() < 1400) leaves.push_back({x, y, vx, vy, 0.f, life, rng.uniform() * 50.f});
    }

    // ---- Where things may be drawn: outside the well (its panel and what is above it).
    int wx0() const { return U.bx0_ - 2; }
    int wx1() const { return U.bx0_ + Game::W * CELL + 1; }
    bool overWell(int x, int y) const { return x >= wx0() && x <= wx1() && y < U.floor_; }
    void put(int x, int y, uint8_t c) {
        if (!overWell(x, y)) U.cv_.set(x, y, c, K_YEAR);
    }
    // The free ground on a side (canvas pixels): from the HUD's column to the edge of the picture.
    void side(int s, int& in, int& edge) const {
        in = U.lx(s < 0 ? -11.3f : 11.3f);
        edge = s < 0 ? 0 : U.W_ - 1;
        if ((edge - in) * s < 60) in = edge - s * 60; // (a narrow screen)
    }
    int groundAt(int x) const { return U.topOf(floorDiv(x - U.bx0_, CELL)); }

    // ---- The palette: its own slots in the variant's colors, under the same dusk as the rest.
    C3 P(int i) const { return {U.pal_[i][0], U.pal_[i][1], U.pal_[i][2]}; }
    void setP(int i, C3 c) { U.pal_[i][0] = saturate(c.r); U.pal_[i][1] = saturate(c.g); U.pal_[i][2] = saturate(c.b); }
    void own(int i, C3 c) {
        const float k = std::max(U.slow_, U.evening_) * 0.75f;
        if (k > 0.001f) {
            const C3 d = H(VAR(U.variant_).dusk);
            c = mix(c, C3{c.r * 0.42f + d.r * 0.35f, c.g * 0.42f + d.g * 0.35f, c.b * 0.5f + d.b * 0.45f}, k);
        }
        setP(i, c);
    }
    // The variant's light on a color given in daylight: the night cools and darkens it, the dusk warms it.
    C3 lit(unsigned c) const {
        const VariantDef& V = VAR(U.variant_);
        C3 o = H(c);
        if (V.stars > 0.5f) o = mix(mul(o, 0.8f), C3{0.2f, 0.27f, 0.58f}, 0.2f);
        else if (V.sunR > 10) o = mix(o, C3{0.95f, 0.5f, 0.36f}, 0.16f);
        else if (V.rains) o = mix(o, C3{0.6f, 0.66f, 0.7f}, 0.14f);
        return o;
    }

    // ---- The trees and the seasons.
    static constexpr int TR = T0, TF = T0 + TC_N, AIR = TF + TC_N; // the near tree, the far ones, what falls (2)
    Tree tree[2], small;
    float seasons[4][256][3];
    std::vector<uint8_t> tile; // each tile's season
    int tw = 0;
    void make() {
        tree[0] = makeTree(150, 236, 0x7e11ull);
        tree[1] = makeTree(144, 222, 0x7e29ull);
        small = makeTree(74, 100, 0x51ull);
    }
    int seasonAt(int X, int Y) const {
        const int tx = floorDiv(X, CELL), ty = floorDiv(Y, CELL);
        return tw && tx >= 0 && tx < tw && ty >= 0 && ty * tw + tx < (int)tile.size() ? tile[(size_t)ty * tw + tx] : 0;
    }
    void stepYear() {
        tw = U.W_ / CELL + 2;
        const int th = U.H_ / CELL + 2;
        tile.resize((size_t)tw * th);
        const int now = barN & 3, old = barN > 0 ? (barN - 1) & 3 : 0;
        const float front = sinceBar * 1050.f;
        const float cx = (float)U.lx(0.f), cy = (float)U.ly(-2.f);
        for (int y = 0; y < th; y++)
            for (int x = 0; x < tw; x++) {
                const float dx = x * CELL + 6 - cx, dy = y * CELL + 6 - cy;
                const float d = std::sqrt(dx * dx + dy * dy) + 40.f * hash01(x, y, 61);
                tile[(size_t)y * tw + x] = (uint8_t)(d < front ? now : old);
            }
    }
    void shake(int count, float power) {
        for (int s : {-1, 1}) {
            const Tree& T = tree[s > 0];
            const int X = treeX(s), Y = groundAt(X) + 3;
            for (int i = 0; i < count; i++) {
                const vec3& c = T.clumps[rng.irange(0, (int)T.clumps.size() - 1)];
                const float a = rng.range(0.f, TAU), r = c.z * std::sqrt(rng.uniform());
                leaf(X - T.leaf.ax + c.x + std::cos(a) * r, Y - T.leaf.ay + c.y + std::sin(a) * r, rng.range(-55.f, 55.f) * power,
                    rng.range(-50.f, 30.f) * power, rng.range(1.8f, 3.4f));
            }
        }
    }
    int treeX(int s) const {
        int in, edge;
        side(s, in, edge);
        return in + iround((edge - in) * 0.56f);
    }
    void paletteYear() {
        const VariantDef& V = VAR(U.variant_);
        const C3 shade = H(V.shade);
        C3 base[256];
        for (int i = 0; i < 256; i++) base[i] = P(i);
        static const unsigned LEAF[4] = {0xf29ac0, 0x3f9c42, 0xe2742c, 0xe9f1fa};
        static const unsigned GRASS[4] = {0x86c452, 0x3a9a40, 0xc98f3c, 0xdfe9f4};
        static const unsigned SKY[4] = {0xf7bcd4, 0x4f9ff0, 0xf2a44e, 0xb9cbe0};
        static const unsigned FALL[4] = {0xffc4dc, 0xd8e86a, 0xf0a030, 0xffffff};
        const float a = on ? 1.f : 1.f - smoothstepf(0.35f, 1.f, gone());
        const C3 wood = lit(0x7a5238);
        for (int s = 0; s < 4; s++) {
            auto put3 = [&](int i, C3 c) { own(i, c); };
            // the sky keeps each band's own brightness, only its color turns
            for (int i = 0; i < 6; i++) {
                const C3 b = base[SKY0 + i];
                C3 k = H(SKY[s]);
                const float want = lum(b), have = std::max(0.02f, lum(k));
                k = want < have ? mul(k, want / have) : mix(k, C3{1, 1, 1}, saturate((want - have) / std::max(0.02f, 1.f - have)));
                const float w = (s == 1 ? 0.55f : 0.4f + 0.09f * i) * (V.stars > 0.5f ? 0.6f : 1.f);
                setP(SKY0 + i, mix(b, k, w * a));
            }
            C3 g[4], l[4];
            ramp4(lit(GRASS[s]), shade, g);
            for (int i = 0; i < 4; i++) setP(GR_OUT + i, mix(base[GR_OUT + i], s == 3 && i == 0 ? mix(g[1], shade, 0.35f) : g[i], a));
            if (s == 3) // under the snow: no flowers, a colder earth
                for (int i = 0; i < 9; i++) setP(FL0 + i, mix(base[FL0 + i], i & 1 ? g[1] : g[2], a));
            for (int i = 0; i < 5; i++) setP(G_OUT + i, mix(base[G_OUT + i], s == 3 ? lit(0x8d93a6) : s == 2 ? lit(0xa8622c) : base[G_OUT + i], (s == 3 ? 0.3f : 0.16f) * a));
            ramp4(lit(LEAF[s]), shade, l);
            const C3 hi2 = s == 0 ? lit(0xfff0f6) : s == 1 ? lit(0xa6d85a) : s == 2 ? lit(0xffd45a) : lit(0xffffff);
            const C3 leaf[5] = {l[0], s == 2 ? lit(0xa83c2a) : l[1], l[2], s == 2 ? lit(0xf29a38) : l[3], hi2};
            C3 w5[5];
            ramp5(wood, shade, w5);
            const C3 wd[5] = {w5[0], w5[1], w5[2], w5[3], lit(0xf6faff)};
            for (int i = 0; i < 5; i++) {
                put3(TR + i, leaf[i]);
                put3(TR + TC_WOUT + i, s != 3 && i == 4 ? w5[3] : wd[i]);
                put3(TF + i, mix(leaf[i], P(SKY0 + 4), 0.45f));
                put3(TF + TC_WOUT + i, mix(s != 3 && i == 4 ? w5[3] : wd[i], P(SKY0 + 4), 0.45f));
            }
            const C3 f = lit(FALL[s]);
            put3(AIR, f);
            put3(AIR + 1, s == 3 ? mix(f, P(SKY0 + 2), 0.25f) : mix(mul(f, 0.75f), shade, 0.2f));
            std::memcpy(seasons[s], U.pal_, sizeof(seasons[s]));
            for (int i = 0; i < 256; i++) setP(i, base[i]);
        }
        // (the letters' ink reads the sky from here)
        std::memcpy(U.pal_[T0], seasons[barN & 3][T0], sizeof(float) * 3 * (256 - T0));
    }
    void drawTree(const Tree& T, int X, int Y, float k, int base, int jx, bool flip) {
        if (k <= 0.03f) return;
        const Sprite& S = T.leaf;
        const int w = std::max(1, iround(S.w * k)), h = std::max(1, iround(S.h * k));
        const int x0 = X - w / 2, y0 = Y - h + 1;
        const int fx = (S.w << 16) / w, fy = (S.h << 16) / h;
        for (int j = std::max(0, -y0); j < h && y0 + j < U.H_; j++) {
            const int sy = std::min(S.h - 1, (j * fy + fy / 2) >> 16);
            // shaken: the crown slides on whole pixels, row by row, the foot holds
            const int sx0 = iround(jx * (1.f - (float)sy / S.h) * 1.2f);
            for (int i = 0; i < w; i++) {
                const int px = x0 + i + sx0, py = y0 + j;
                if (px < 0 || px >= U.W_) continue;
                int sx = std::min(S.w - 1, (i * fx + fx / 2) >> 16);
                if (flip) sx = S.w - 1 - sx;
                const size_t q = (size_t)sy * S.w + sx;
                const uint8_t lf = S.p[q], wd = T.wood.p[q];
                if (lf == 255 && wd == 255) continue;
                const int se = seasonAt(px, py);
                uint8_t c = lf;
                if (se == 3) c = wd;
                else if (se == 2 && lf != 255 && hash01(sx / 2, sy / 2, 77) < 0.1f) c = wd;
                else if (lf == 255) c = wd;
                if (c != 255) put(px, py, (uint8_t)(base + c));
            }
        }
    }
    void drawYear() {
        const float k = popIn(t, 0.13f) * (1.f - smoothstepf(0.25f, 0.9f, gone()));
        const int j = sinceBeat < 0.05f ? 3 : sinceBeat < 0.11f ? -2 : sinceBeat < 0.18f ? 1 : 0;
        const int jx = (beatN & 1) ? -j : j;
        // far ones on the horizon, on both sides and between the well and the HUD
        static const float FX[8] = {-21.f, -16.5f, -12.2f, -7.4f, 7.2f, 12.f, 16.8f, 21.5f};
        for (int i = 0; i < 8; i++) {
            const int X = U.lx(FX[i]);
            drawTree(small, X, groundAt(X) + 6, popIn(t - 0.03f * (i & 3), 0.14f) * (0.72f + 0.3f * hash01(i, 3, 9)) * std::min(1.f, k), TF, jx / 2, i & 1);
        }
        for (int s : {-1, 1}) {
            const int X = treeX(s);
            drawTree(tree[s > 0], X, groundAt(X) + 3, k, TR, jx * s, false);
        }
    }
    // the sun crosses the whole sky in a bar
    void sun(int& cx, int& cy) const {
        if (!live()) return;
        const float w = std::max(1.f, (float)U.W_), q0 = cx / w;
        const float adv = t < 9e8f ? (float)(beats / 4.0) : 0.f;
        float q = q0 + adv;
        q -= std::floor(q);
        const float x = q * w * 1.12f - w * 0.06f, y = cy - 14.f + 130.f * (2.f * q - 1.f) * (2.f * q - 1.f);
        const float k = std::min(1.f, t / 0.3f) * (1.f - smoothstepf(0.f, 0.9f, gone()));
        cx = iround(lerpf((float)cx, x, k));
        cy = iround(lerpf((float)cy, y, k));
    }

    // ---- The clock, the hooks.
    void hit() {
        if (on) return;
        on = true;
        t = 0.f; out = 0.f; beatN = -1; barN = 0; beat0 = -1.0;
        sinceBeat = sinceBar = 0.f;
        leaves.clear();
    }
    void end() {
        if (!on) return;
        on = false;
        out = 0.f;
        shake(40, 1.2f);
        for (Leaf& p : leaves) p.life = std::min(p.life, p.age + rng.range(0.7f, 1.3f));
    }
    void step(const MusicState& m, float dt) {
        if (!on && out >= LEAVE && leaves.empty()) return;
        t += dt;
        if (!on) out += dt;
        if (m.hasSong) {
            if (beat0 < 0.0) beat0 = std::floor(m.beat + 0.3);
            beats = std::max(0.0, m.beat - beat0);
        } else beats = t * 2.0;
        sinceBeat += dt; sinceBar += dt;
        const int b = (int)std::floor(beats + 1e-3);
        if (b != beatN && on) {
            beatN = b;
            sinceBeat = 0.f;
            const bool bar = b % 4 == 0;
            if (bar) { barN = b / 4; sinceBar = 0.f; }
            shake(bar ? 46 : 20, bar ? 1.4f : 1.f);
        }
        if (live()) stepYear();
        for (Leaf& p : leaves) {
            p.age += dt;
            p.vy += 34.f * dt;
            p.vx += std::sin(p.age * 4.f + p.seed) * 60.f * dt;
            const float k = std::exp(-0.9f * dt);
            p.vx *= k; p.vy *= k;
            p.x += p.vx * dt; p.y += p.vy * dt;
        }
        leaves.erase(std::remove_if(leaves.begin(), leaves.end(), [&](const Leaf& p) { return p.age > p.life || p.y > U.H_ + 10; }), leaves.end());
    }
    // the palette of this frame, once the garden's own is made
    void palette() { if (live() || !leaves.empty()) paletteYear(); }
    // the ground heaves on the beats, a wave of clods away from the well
    void heave() {
        if (!on) return;
        const int A = sinceBar < 0.5f && sinceBar <= sinceBeat + 0.01f ? 5 : 3;
        for (int c = U.cMin_; c <= U.cMax_; c++) {
            if (c >= -1 && c <= Game::W) continue;
            const float d = (float)(c < 0 ? -1 - c : c - Game::W), q = sinceBeat * 26.f - d;
            if (q > 0.f && q < 5.f) U.tops_[c - U.cMin_] -= iround(A * std::sin(PI * q / 5.f));
        }
    }
    // behind the well and the ground
    void back() { if (live()) drawYear(); }
    // over the ground, before the stack
    void front() {
        const uint8_t a = AIR, b = AIR + 1;
        for (const Leaf& p : leaves) {
            const int X = iround(p.x), Y = iround(p.y);
            if (p.age / p.life > 0.85f && ((int)(p.age * 24.f) & 1)) continue;
            const int f = (int)(p.age * 7.f + p.seed) & 3;
            put(X, Y, a); put(X + 1, Y, a);
            if (f == 0) { put(X, Y - 1, a); put(X + 1, Y + 1, b); put(X + 2, Y, b); }
            else if (f == 1) put(X + 1, Y + 1, b);
            else if (f == 2) { put(X, Y + 1, b); put(X - 1, Y, a); put(X + 1, Y - 1, b); }
            else put(X, Y - 1, b);
        }
    }
    // The letters keep a ring round them while things pass behind.
    void ink(Garden16Universe::HudItem& it) const {
        if (!live() || it.earth) return;
        const bool dark = it.ringCol == HALO;
        it.ring = true;
        it.ringCol = dark ? HALO : G_OUT;
        if (!it.color) it.ink = dark ? INK : PALE;
        it.kind = dark ? (uint8_t)K_HUD : (uint8_t)(K_HUD + 1);
    }
    // After the picture is made: the seasons' palettes tile by tile; what stands behind the HUD's two columns half taken
    // back to the sky, so the letters and the previews stay clear.
    template <class Shade> void recolor(const Shade& shade) {
        if (!live()) return;
        const int W = U.W_;
        uint8_t tab[4][256][3];
        for (int s = 0; s < 4; s++)
            for (int i = 0; i < 256; i++) shade(seasons[s][i], tab[s][i]);
        for (int Y = 0; Y < U.H_; Y++)
            for (int X = 0; X < W; X++) {
                const size_t i = (size_t)Y * W + X;
                const uint8_t k = U.cv_.cls[i];
                if (k == K_TILE || k == K_PIECE || k == K_HUD || k == K_WELL || k == K_GHOST || k == K_FX) continue;
                std::memcpy(&U.rgba_[i * 4], tab[tile[(size_t)(Y / CELL) * tw + X / CELL]][U.cv_.px[i]], 3);
            }
        for (int s = 0; s < 2; s++) {
            const int x0 = std::max(0, U.lx(s ? 6.3f : -10.9f)), x1 = std::min(W, U.lx(s ? 10.9f : -6.3f));
            const int y0 = std::max(0, U.ly(10.f)), y1 = std::min(U.H_, U.ly(s ? -5.4f : -8.f));
            for (int Y = y0; Y < y1; Y++) {
                const int band = (int)(std::pow(saturate((float)Y / std::max(1, U.floor_)), 0.9f) * 5.999f);
                uint8_t sky[3];
                shade(seasons[seasonAt((x0 + x1) / 2, Y)][SKY0 + band], sky);
                const int cut = Y == y0 || Y == y1 - 1 ? 2 : Y == y0 + 1 || Y == y1 - 2 ? 1 : 0; // (rounded like the well's)
                for (int X = x0 + cut; X < x1 - cut; X++) {
                    const size_t i = (size_t)Y * W + X;
                    if (U.cv_.cls[i] != K_YEAR) continue;
                    uint8_t* o = &U.rgba_[i * 4];
                    for (int c = 0; c < 3; c++) o[c] = (uint8_t)((o[c] * 5 + sky[c] * 11) >> 4);
                }
            }
        }
    }
};
