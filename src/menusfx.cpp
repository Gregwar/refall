#include "menusfx.hpp"

#include <algorithm>
#include <cmath>
#include <initializer_list>

#include "audio.hpp"

namespace {

constexpr float TAU = 6.2831853f;
constexpr float GRID = 60.f / 145.f / 8.f; // the song's 32nd note, 52 ms: the spacing of a sound's own notes

// The scale: G minor pentatonic (G Bb C D F), every note of it at home on all the song's chords. 0: G3, 5: G4...
float hz(float n) {
    static const float DEG[5] = {0, 3, 5, 7, 10};
    const int i = (int)std::floor(n), o = (int)std::floor((float)i / 5.f);
    return 440.f * std::pow(2.f, (55.f + 12.f * (float)o + DEG[i - 5 * o] - 69.f) / 12.f);
}

// A sound being made: tones and breaths laid into it, then its level.
struct Sketch {
    const float sr;
    const size_t most; // its longest, frames
    float cents;       // this take's detune
    uint32_t seed;
    std::vector<float> l, r;
    Sketch(float rate, float longest, float detune, uint32_t s) : sr(rate), most((size_t)(longest * rate)), cents(detune), seed(s) {}

    float noise() {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        return (float)seed / 2147483648.f - 1.f;
    }
    void room(size_t n) { if (l.size() < n) { l.resize(n, 0.f); r.resize(n, 0.f); } }

    // A sine from `at` (s): it comes in over `in`, then dies away with the time constant `tau`; `bend` semitones away from
    // its pitch at first, there within a few `bendTau`; `pan` -1 .. 1.
    void tone(float at, float f, float amp, float in, float tau, float pan = 0.f, float bend = 0.f, float bendTau = 0.02f) {
        constexpr int BLOCK = 16;
        const size_t a = (size_t)(at * sr), n = std::min((size_t)((in + 7.f * tau) * sr), most > a ? most - a : 0);
        room(a + n);
        f *= std::pow(2.f, cents / 1200.f);
        const float gl = amp * std::sqrt(0.5f * (1.f - pan)), gr = amp * std::sqrt(0.5f * (1.f + pan));
        const float fall = std::exp(-1.f / (tau * sr));
        float c = 1.f, s = 0.f, e = 1.f; // (from a sine's zero)
        for (size_t i = 0; i < n; i += BLOCK) {
            const float t = (float)i / sr, fi = bend == 0.f ? f : f * std::pow(2.f, bend * std::exp(-t / bendTau) / 12.f);
            const float w = TAU * std::min(fi, 0.45f * sr) / sr, cw = std::cos(w), sw = std::sin(w);
            for (size_t k = i; k < std::min(n, i + BLOCK); k++) {
                const float u = (float)k / (in * sr), up = u < 1.f ? u * u * (3.f - 2.f * u) : 1.f;
                if ((float)k > in * sr) e *= fall;
                l[a + k] += gl * up * e * s;
                r[a + k] += gr * up * e * s;
                const float c2 = c * cw - s * sw;
                s = s * cw + c * sw;
                c = c2;
            }
            const float fix = 1.5f - 0.5f * (c * c + s * s);
            c *= fix; s *= fix;
        }
    }

    // A breath: noise through a resonance going from f0 to f1 (Hz) over its length; `q` how much of a pitch it has. The two
    // sides are of the same air but for a part of their own, `wide`.
    void breath(float at, float f0, float f1, float q, float amp, float in, float tau, float wide) {
        constexpr int BLOCK = 16;
        const size_t a = (size_t)(at * sr), n = std::min((size_t)((in + 6.f * tau) * sr), most > a ? most - a : 0);
        room(a + n);
        const float k = 1.f / q, fall = std::exp(-1.f / (tau * sr)), len = (in + 2.f * tau) * sr, bw = amp * std::sqrt(q);
        float z[2][4] = {}, e = 1.f;
        for (size_t i = 0; i < n; i += BLOCK) {
            const float f = f0 * std::pow(f1 / f0, std::min(1.f, (float)i / len));
            const float g = std::tan(TAU * 0.5f * std::min(f, 0.4f * sr) / sr), a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1;
            for (size_t j = i; j < std::min(n, i + BLOCK); j++) {
                const float u = std::min(1.f, (float)j / (in * sr)), up = 0.5f - 0.5f * std::cos(0.5f * TAU * u);
                if ((float)j > in * sr) e *= fall;
                const float mid = noise();
                for (int c = 0; c < 2; c++) {
                    float x = mid + wide * (noise() - mid);
                    for (int p = 0; p < 2; p++) { // (twice: the hiss far from the pitch is gone)
                        float* s = z[c] + 2 * p;
                        const float v3 = x - s[1], v1 = a1 * s[0] + a2 * v3, v2 = s[1] + g * v1;
                        s[0] = 2.f * v1 - s[0];
                        s[1] = 2.f * v2 - s[1];
                        x = v1 * k;
                    }
                    (c ? r : l)[a + j] += bw * up * e * x;
                }
            }
        }
    }

    // Done: its loudest 50 ms at `level` dB (heard through a gentle low cut, as the ear does); the silence at its end cut off,
    // both ends at zero.
    std::shared_ptr<const std::vector<float>> done(float level) {
        const size_t win = (size_t)(0.05f * sr);
        size_t n = l.size();
        std::vector<float> e(n);
        const float hp = std::exp(-TAU * 200.f / sr);
        float zl = 0, zr = 0;
        for (size_t i = 0; i < n; i++) {
            zl += (1.f - hp) * (l[i] - zl);
            zr += (1.f - hp) * (r[i] - zr);
            e[i] = 0.5f * ((l[i] - zl) * (l[i] - zl) + (r[i] - zr) * (r[i] - zr));
        }
        double sum = 0, best = 1e-12;
        for (size_t i = 0; i < n; i++) {
            sum += e[i];
            if (i >= win) sum -= e[i - win];
            best = std::max(best, sum / (double)win);
        }
        const float g = std::pow(10.f, level / 20.f) / (float)std::sqrt(best);
        while (n > win && std::max(std::fabs(l[n - 1]), std::fabs(r[n - 1])) * g < 3e-5f) n--;
        auto out = std::make_shared<std::vector<float>>(n * 2);
        const size_t fade = std::max<size_t>(1, std::min(n, n / 4 + (size_t)(0.01f * sr)));
        for (size_t i = 0; i < n; i++) {
            const float k = std::min(1.f, (float)(n - 1 - i) / (float)fade), w = g * k * k * (3.f - 2.f * k);
            (*out)[i * 2] = l[i] * w;
            (*out)[i * 2 + 1] = r[i] * w;
        }
        return out;
    }
};

// One touch: a bar of wood struck with a felt mallet: its body, its double octave, the felt's own thud. `n` its note, `len` how long
// it rings (1: a move).
void wood(Sketch& s, float at, float n, float amp, float len = 1.f, float pan = 0.f) {
    const float f = hz(n);
    s.tone(at, f, amp, 0.003f, 0.030f * len, pan, 0.35f, 0.006f);
    s.tone(at, f * 3.93f, 0.16f * amp, 0.002f, 0.009f, pan);
    s.tone(at, 0.5f * f, 0.22f * amp, 0.004f, 0.018f, 0.f);
    s.breath(at, 520.f, 330.f, 0.9f, 0.55f * amp, 0.002f, 0.006f, 0.2f);
}

using K = MenuSound::Kind;

// A list of touches (when in GRID steps, note, level, length).
struct Touch { float when, n, amp, len; };
template <typename F> void touches(std::initializer_list<Touch> l, F&& f) { for (const Touch& t : l) f(t.when * GRID, t.n, t.amp, t.len); }

// How each kind is said.
void compose(Sketch& s, K k, int note) {
    const float n = 5.f + (float)note;
    const auto w = [&](float at, float m, float a, float len) { wood(s, at, m, a, len, 0.25f * std::sin(m * 2.4f)); };
    switch (k) {
    case K::MOVE: wood(s, 0, n, 1.f); break;
    case K::VALUE: wood(s, 0, n, 0.5f, 0.6f); wood(s, GRID, n, 1.f, 0.8f); break;
    case K::PLANET: wood(s, 0, n, 1.f, 1.8f); wood(s, 0.02f, n + 5, 0.3f, 1.5f); break;
    case K::GOLD: wood(s, 0, n + 2, 0.8f, 2.f); wood(s, 0.5f * GRID, n + 5, 0.5f, 2.f); break;
    case K::CONFIRM: touches({{0, 3, 0.7f, 1.6f}, {2, 5, 1.f, 3.2f}, {2.1f, 8, 0.45f, 2.6f}}, w); break;
    case K::BACK: touches({{0, 5, 0.9f, 1.2f}, {2, 3, 0.8f, 2.f}}, w); break;
    case K::ON: touches({{0, 6, 0.7f, 1.f}, {1, 8, 1.f, 2.f}}, w); break;
    case K::OFF: touches({{0, 8, 0.7f, 1.f}, {1, 6, 0.8f, 1.4f}}, w); break;
    case K::REFUSED: touches({{0, 0, 1.f, 0.5f}, {1.6f, 0, 0.7f, 0.45f}}, w); break;
    case K::WIDE: touches({{0, 5, 0.5f, 1.5f}, {1, 8, 0.6f, 1.5f}, {2, 10, 0.7f, 1.6f}, {3, 11, 0.7f, 1.8f}, {4, 13, 0.6f, 2.4f}}, w); break;
    case K::DIVE: touches({{0, 13, 0.45f, 1.2f}, {1, 10, 0.55f, 1.2f}, {2, 8, 0.7f, 1.4f}, {3, 5, 0.8f, 1.6f}, {4, 0, 1.f, 3.4f}}, w); break;
    case K::START: touches({{0, 5, 0.7f, 1.4f}, {1, 8, 0.7f, 1.4f}, {3, 0, 0.8f, 5.f}, {3.1f, 5, 0.9f, 5.f}, {3.3f, 8, 0.6f, 4.6f}, {3.6f, 11, 0.5f, 4.f}}, w); break;
    case K::UNLOCK: touches({{0, 6, 0.7f, 1.6f}, {2, 8, 0.8f, 1.6f}, {4, 10, 1.f, 4.f}, {4.1f, 13, 0.4f, 3.f}}, w); break;
    default: touches({{0, 5, 0.7f, 1.5f}, {1, 6, 0.7f, 1.5f}, {2, 8, 0.8f, 1.8f}, {4, 10, 1.f, 4.4f}, {4.1f, 6, 0.6f, 4.4f}, {4.3f, 13, 0.4f, 3.f}}, w); break;
    }
}

// Each kind's level (dB, its loudest 50 ms; the song at the menu's level is at about -21) and its longest (s).
struct Level { float db, longest; };
constexpr Level LEVEL[MenuSound::KINDS] = {
    {-37.f, 0.15f}, {-37.f, 0.17f}, {-36.f, 0.35f}, {-36.f, 0.45f},  // MOVE, VALUE, PLANET, GOLD
    {-33.f, 0.40f}, {-35.f, 0.32f}, {-35.f, 0.28f}, {-36.f, 0.26f}, {-35.f, 0.20f}, // CONFIRM, BACK, ON, OFF, REFUSED
    {-34.f, 0.60f}, {-33.f, 0.60f}, {-31.f, 0.70f}, {-32.f, 0.65f}, {-31.f, 0.70f}, // WIDE, DIVE, START, UNLOCK, BEST
};
// The song's level (dB) under which the sounds follow it, by how much, and the most they lose (dB).
constexpr float QUIET = -25.f, SOFTER = 0.5f, SOFTEST = 6.f;
} // namespace

int MenuSfx::fold(int note) {
    constexpr int TOP = MenuSound::NOTES - 1;
    const int m = ((note % (2 * TOP)) + 2 * TOP) % (2 * TOP);
    return m > TOP ? 2 * TOP - m : m;
}

MenuSfx::Pcm MenuSfx::make(int kind, int note, int take) const {
    const Level& l = LEVEL[kind];
    Sketch s(rate_, l.longest, take ? 4.f : -4.f, 0x2545f491u + 7919u * (uint32_t)(kind * 64 + note * 4 + take));
    compose(s, (K)kind, note);
    // (the higher, the softer: the song leaves more room there, and the ear hears them better)
    return s.done(l.db - (kind < MenuSound::NOTED ? 0.6f * (float)note : 0.f));
}

float MenuSfx::random() {
    rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5;
    return (float)(rng_ >> 8) / 16777216.f;
}

void MenuSfx::play(AudioEngine& audio, const MenuSound& s, double now) {
    const bool noted = s.kind < MenuSound::NOTED, move = s.kind == MenuSound::MOVE || s.kind == MenuSound::VALUE;
    float gain = s.gain * std::pow(10.f, (2.f * random() - 1.f) / 20.f); // (1 dB either way)
    if (noted) {
        if (now - last_ < 0.065 && s.kind != MenuSound::GOLD) return; // (a held key steps faster than this: not all of them are heard)
        run_ = move && now - lastMove_ < 0.24 ? std::min(run_ + 1, 6) : 0;
        gain *= std::pow(10.f, -1.2f * (float)run_ / 20.f);
        if (move) lastMove_ = now;
    } else run_ = 0;
    last_ = now;
    // (a few dB softer while the menu's song is quiet, between the chords of its opening)
    gain *= std::pow(10.f, -std::clamp(SOFTER * (QUIET - audio.bedLevel()), 0.f, SOFTEST) / 20.f);
    const int note = noted ? fold(s.note) : 0, take = random() < 0.5f ? 0 : 1;
    Pcm& p = bank_[s.kind][note][take];
    if (!p) p = make(s.kind, note, take);
    // (what is still heard makes way for it, gently)
    audio.playSample(p, gain, move ? 0.05f : noted ? 0.30f : 0.12f);
}
