#pragma once
// The endless descent into the Julia flower: which of its points the camera zooms into, how it goes from one to another
// without ever coming back out, and the flower's own breathing (its parameter moving) in a drop.
//
// Every point is on a repelling cycle of z -> z^2 + c: near it, one level deeper (k iterations, its multiplier m) is the
// very same picture, turned by m's angle. So the view is kept between two depths, for ever, the bands' count following the
// levels passed. The cycles were picked out of all those of period 1 to 6, each at twelve turns and thirty places on
// screen, by what the view shows at every depth of a level: petals and contour on both sides of the well (rich).
//
// From one cycle to another: every point of the contour has, as close as one likes, preimages of the other cycle's points.
// The one that shows the fairest way (look) takes the camera over, where it is, slides to its place and turns to its angle over some seconds,
// and, the zoom going on, the world around it becomes the other cycle's (f^n maps the one onto the other, the colors
// too). Once deep enough the preimage is left for the cycle itself.
#include <algorithm>
#include <cmath>
#include <complex>
#include <vector>

#include "mathutil.hpp"

namespace fractal_descent {

using cplx = std::complex<double>;

// The center of the Mandelbrot set's 1/4 bulb: a super-attracting 4-cycle, four petals at every pinch point.
inline const cplx C0(0.2822713907669139, 0.5300606175785253);
constexpr int PERIOD = 4;
constexpr double SCALE = 0.08;  // complex units a board unit, at depth 0
constexpr double DEEP = 9.0;    // e-folds under which a level is the same picture to a tenth of a pixel
constexpr int REF = 112;        // the reference orbit's steps

struct Cycle { cplx p; int k; vec2 screen; double spin; };
inline const std::vector<Cycle>& cycles() {
    static const std::vector<Cycle> C = {
        {{-0.24688207700725437, -1.0470625930225355}, 2, {15.f, -7.f}, TAU * 10 / 12}, // a wide bay under the petals
        {{0.82235124222198308, -1.0251564630701424}, 3, {-15.f, 7.f}, TAU * 6 / 12}, // sheets overhead, flowers under them
        {{-0.42148541172870235, -0.46434757096545043}, 3, {-12.f, -7.f}, TAU * 0 / 12}, // garlands round four petals
        {{-0.25976272203318829, -0.93124312967768919}, 5, {15.f, 4.f}, TAU * 7 / 12}, // two bays facing
        {{0.99938497117634373, -0.53071342568632229}, 1, {15.f, 7.f}, TAU * 11 / 12}, // the tip of the flower, a wide curl round it
        {{-0.76152192774592664, 0.61212385477953657}, 5, {-15.f, 0.f}, TAU * 0 / 12}, // a big petal comes behind the well
        {{-0.22552721821768335, -0.78947830582319678}, 6, {12.f, 4.f}, TAU * 6 / 12}, // flowers on both sides
        {{0.8383470261579562, -1.0070002316089848}, 4, {15.f, -7.f}, TAU * 0 / 12}, // petals in a ring
        {{-1.0202720565311409, 0.66695798545346097}, 6, {-15.f, 4.f}, TAU * 2 / 12}, // slopes on both sides
    };
    return C;
}

// f^n(z) and its derivative.
inline void iterate(cplx& z, cplx& d, int n, const cplx& c) {
    for (int i = 0; i < n; i++) {
        d *= 2.0 * z;
        z = z * z + c;
    }
}

struct Descent {
    int at = 0;            // the cycle
    double depth = 0.0;    // levels
    double turn = 0.0;     // a slow rocking, over the cycle's own turn
    double count = 0.0;    // the bands' count of the levels passed (iterations)
    // now (update)
    cplx c = C0, center, mul;
    vec2 screen;
    cplx sink;
    float open = 0.f;      // how far the flower is from its rest (the attracting cycle's multiplier)

    void start(int cycle) {
        at = cycle;
        n_ = 0;
        slide_ = 1.0;
        c = C0;
        p_ = cycles()[at].p;
        lm_ = 0.0;
        solve();
        depth = std::ceil(DEEP / lm_.real()) + 0.05;
        turn = count = 0.0;
        view();
    }
    bool sliding() const { return slide_ < 1.0; }
    // The way up through the levels: an e-fold, and the turn that goes with it.
    cplx spiral() const { return lm_ / lm_.real(); }
    // On the way from one cycle to another, 1 .. 0 as the flower closes round the new point.
    float crossing() const { return n_ > 0 ? 1.f - smoothstepf(1.6f, 3.4f, (float)(depth * lm_.real())) : 0.f; }

    // One frame: `zoom` e-folds deeper, the parameter `param` (C0 at rest).
    void update(double zoom, double dt, const cplx& param) {
        c = param;
        solve();
        depth += zoom / lm_.real();
        slide_ = std::min(1.0, slide_ + dt / 13.0);
        if (n_ > 0 && slide_ >= 1.0 && depth * lm_.real() > DEEP) {   // deep in the other cycle's world: over to it
            count += n_;
            n_ = 0;
        }
        while (n_ == 0 && (depth - 1.0) * lm_.real() > DEEP) {
            depth -= 1.0;
            count += cycles()[at].k;
        }
        count = std::fmod(count, 12.0);   // (the period of every color's cycle)
        view();
    }

    // Off to another cycle: of all the preimages of its point in view, the one that shows the fairest way (the flower on both
    // sides of the well all along) and asks the least of the camera. `Leave` is one such way, `look` finds the best to a
    // cycle, `take` goes. Its cost, 1e9: none (or too deep already: tried again later).
    struct Leave {
        int next = 0, n = 0;
        cplx q;
        vec2 from;
        double depth = 0.0, off = 0.0, cost = 1e9;
    };
    Leave look(int next) const {
        Leave best;
        if (sliding() || next == at || -std::log(std::abs(mul)) > 14.6) return best;
        const Cycle& N = cycles()[next];
        cplx p = N.p;
        const cplx lm = std::log(settle(p, N.k));
        std::vector<Leave> all;
        for (float sx = -20.f; sx <= 20.f; sx += 2.5f)
            for (float sy = -10.f; sy <= 10.f; sy += 2.5f) {
                const cplx w = center + mul * cplx(sx - screen.x, sy - screen.y);
                cplx z = w, d = 1.0;
                for (int n = 1; n < 100; n++) {
                    d *= 2.0 * z;
                    z = z * z + c;
                    if (std::norm(z) > 16.0) break;
                    const double e = -std::log(std::abs(mul * d) / SCALE);   // (the depth in the other's world)
                    if (e < 0.2) break;
                    if (e > 4.0 || n <= n_) continue;
                    cplx q = w, dy = 1.0;
                    bool ok = false;
                    for (int i = 0; i < 12 && !ok; i++) {
                        cplx y = q;
                        dy = 1.0;
                        iterate(y, dy, n, c);
                        if (std::norm(y) > 1e6 || std::norm(dy) < 1e-12) break;
                        const cplx s = (y - p) / dy;
                        q -= s;
                        ok = std::abs(s) < 1e-4 * std::abs(mul);
                    }
                    if (!ok) continue;
                    const cplx o = (q - center) / mul;
                    Leave l;
                    l.next = next; l.n = n; l.q = q;
                    l.from = {screen.x + (float)o.real(), screen.y + (float)o.imag()};
                    if (std::fabs(l.from.x) > 21.f || std::fabs(l.from.y) > 11.f) continue;
                    bool known = false;
                    for (const Leave& k : all) known = known || (k.n == n && std::hypot(k.from.x - l.from.x, k.from.y - l.from.y) < 0.05f);
                    if (known) continue;
                    const cplx here = mul * dy;
                    l.depth = -std::log(std::abs(here) / SCALE) / lm.real();
                    l.off = std::remainder(std::arg(here) + l.depth * lm.imag() - N.spin - turn, (double)TAU);
                    l.cost = 0.35 * std::fabs(l.off) + 0.015 * std::hypot(l.from.x - N.screen.x, l.from.y - N.screen.y);
                    all.push_back(l);
                }
            }
        std::sort(all.begin(), all.end(), [](const Leave& a, const Leave& b) { return a.cost < b.cost; });
        if (all.size() > 24) all.resize(24);
        for (Leave& l : all) {
            // the way as it will show: sliding, then closing in
            cplx y = l.q, dy = 1.0;
            iterate(y, dy, l.n, c);
            double worst = 1.0, mean = 0.0;
            const double at4[4][2] = {{0.5, 0.7}, {1.0, 1.5}, {1.0, 2.4}, {1.0, 3.3}};
            for (const auto& a : at4) {
                const cplx m = SCALE * std::exp(-(l.depth + a[1] / lm.real()) * lm) * std::polar(1.0, N.spin + turn + l.off * (1.0 - a[0])) / dy;
                const double sx = l.from.x + (N.screen.x - l.from.x) * a[0], sy = l.from.y + (N.screen.y - l.from.y) * a[0];
                double side[2] = {0.0, 0.0};
                for (int i = 0; i < 60; i++) {
                    const double x = 9.0 + 2.3 * (i % 6), u = i / 6 % 5 * 4.4 - 8.8;
                    side[i / 30] += rich(l.q + m * cplx((i < 30 ? x : -x) - sx, u - sy), std::abs(m)) / 30.0;
                }
                const double q = std::min(side[0], side[1]);
                worst = std::min(worst, q);
                mean += q / 4.0;
            }
            l.cost += 2.2 * (1.0 - worst) + 1.2 * (1.0 - mean);
            if (l.cost < best.cost) best = l;
        }
        return best;
    }
    void take(const Leave& l) {
        const Cycle& N = cycles()[l.next];
        at = l.next;
        p_ = N.p;
        lm_ = 0.0;
        lm_ = std::log(settle(p_, N.k));
        n_ = l.n;
        depth = l.depth;
        off_ = l.off;
        from_ = l.from;
        way_.resize(n_);
        cplx q = l.q;
        for (int i = 0; i < n_; i++) { way_[i] = q; q = q * q + c; }
        slide_ = 0.0;
        solve();
        view();
    }

    // The center's exact orbit, for the shader's perturbation.
    void orbit(float* ref) const {
        cplx z = center;
        for (int i = 0; i <= REF; i++) {
            ref[i * 2] = (float)z.real();
            ref[i * 2 + 1] = (float)z.imag();
            z = z * z + c;
            if (std::norm(z) > 16.0) z = 1.0;   // (past its use: an orbit rounded off its cycle)
        }
    }

private:
    cplx p_, q_, lm_, dq_ = 1.0;  // the cycle's point, its preimage (n_ > 0), log m, f^n_'s derivative there
    int n_ = 0;
    std::vector<cplx> way_;       // the preimage's orbit down to the cycle
    double slide_ = 1.0, off_ = 0.0;
    vec2 from_;

    // Is there something of the flower at w (its contour, sheets and petals narrow enough), the view's scale m? 1 yes ..
    // 0 one wide sheet.
    double rich(const cplx& w, double m) const {
        cplx z = w, d = 1.0;
        for (int i = 0; i < 160; i++) {
            const double r = std::abs(z), a = std::abs(d) * m;
            if (r > 100.0) return std::clamp((3.2 - r * std::log(r) * 0.693 / a) / 1.6, 0.0, 1.0);   // (its width, board units)
            if (std::norm(z - sink) < 0.09) return std::clamp((11.0 - 0.3 / a) / 5.0, 0.0, 1.0);
            d *= 2.0 * z;
            z = z * z + c;
        }
        return 1.0;
    }

    cplx settle(cplx& p, int k) const {
        cplx d = 1.0;
        for (int i = 0; i < 6; i++) {
            cplx y = p;
            d = 1.0;
            iterate(y, d, k, c);
            const cplx s = (y - p) / (d - 1.0);
            p -= s;
            if (std::abs(s) < 1e-16) break;
        }
        return d;
    }
    // Everything that follows the parameter: the cycle's point, the preimage, the attracting cycle.
    void solve() {
        const cplx l = std::log(settle(p_, cycles()[at].k));
        lm_ = {l.real(), l.imag() + TAU * std::round((lm_.imag() - l.imag()) / TAU)};   // (its angle never jumping a turn)
        dq_ = 1.0;
        if (n_ > 0) {
            // (back from the cycle's point along the orbit, each root the one by last frame's: forward, the least move of
            // the parameter would be thrown far away)
            cplx y = p_;
            for (int i = n_ - 1; i >= 0; i--) {
                y = std::sqrt(y - c);
                if (std::norm(y + way_[i]) < std::norm(y - way_[i])) y = -y;
                way_[i] = y;
                dq_ *= 2.0 * y;
            }
            q_ = y;
        }
        for (int i = 0; i < 6; i++) {
            cplx y = sink, d = 1.0;
            iterate(y, d, PERIOD, c);
            sink -= (y - sink) / (d - 1.0);
            open = (float)std::abs(d);
        }
    }
    void view() {
        const Cycle& C = cycles()[at];
        const double e = slide_ * slide_ * slide_ * (slide_ * (slide_ * 6.0 - 15.0) + 10.0);
        mul = SCALE * std::exp(-depth * lm_) * std::polar(1.0, C.spin + turn + off_ * (slide_ < 1.0 ? 1.0 - e : 0.0)) / (n_ > 0 ? dq_ : cplx(1.0));
        center = n_ > 0 ? q_ : p_;
        screen = slide_ < 1.0 ? vec2{lerpf(from_.x, C.screen.x, (float)e), lerpf(from_.y, C.screen.y, (float)e)} : C.screen;
    }
};

} // namespace fractal_descent
