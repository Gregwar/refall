#include "analysis.hpp"

#include <algorithm>
#include <cmath>
#include <complex>
#include <functional>
#include <numeric>
#include <thread>
#include <cstdio>
#include <cstdlib>

namespace {

using cfloat = std::complex<float>;

void fft(std::vector<cfloat>& a) {
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; i++) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1) {
        float ang = -2.0f * 3.14159265358979f / (float)len;
        cfloat wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len) {
            cfloat w(1);
            for (size_t k = 0; k < len / 2; k++) {
                cfloat u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

float percentile(std::vector<float> v, float p) {
    if (v.empty()) return 0;
    size_t k = (size_t)std::clamp(p * (float)(v.size() - 1), 0.f, (float)(v.size() - 1));
    std::nth_element(v.begin(), v.begin() + k, v.end());
    return v[k];
}

std::vector<float> movingAverage(const std::vector<float>& x, int radius) {
    std::vector<double> pre(x.size() + 1, 0.0);
    for (size_t i = 0; i < x.size(); i++) pre[i + 1] = pre[i] + x[i];
    std::vector<float> out(x.size());
    for (int i = 0; i < (int)x.size(); i++) {
        int a = std::max(0, i - radius), b = std::min((int)x.size(), i + radius + 1);
        out[i] = (float)((pre[b] - pre[a]) / std::max(1, b - a));
    }
    return out;
}

float map01(float v, float lo, float hi) { return std::clamp((v - lo) / (hi - lo), 0.f, 1.f); }

uint64_t fnv(uint64_t h, uint64_t v) {
    for (int i = 0; i < 8; i++) {
        h ^= (v >> (i * 8)) & 0xff;
        h *= 0x100000001b3ull;
    }
    return h;
}

} // namespace

const char* segmentName(int kind) {
    static const char* names[SEG_COUNT] = {"INTRO", "VERSE", "BUILD", "CHORUS", "DROP", "BREAK", "OUTRO"};
    return kind >= 0 && kind < SEG_COUNT ? names[kind] : "";
}

std::string keyName(int key, bool minor) {
    static const char* names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    return std::string(names[((key % 12) + 12) % 12]) + (minor ? " MINOR" : " MAJOR");
}

Analysis analyzeAudio(const std::vector<float>& mono, uint32_t sr) {
    Analysis an;
    const int N = 2048, HOP = 512;
    an.hop = (double)HOP / sr;
    const int nFrames = mono.size() > (size_t)N ? (int)((mono.size() - N) / HOP) + 1 : 0;
    an.fp.duration = (float)mono.size() / sr;
    if (nFrames < 16) return an;

    std::vector<float> window(N);
    for (int i = 0; i < N; i++) window[i] = 0.5f - 0.5f * std::cos(2 * 3.14159265f * i / (N - 1));

    // Log-spaced band edges (in bins) from 30 Hz to 16 kHz.
    int edges[NUM_BANDS + 1];
    for (int b = 0; b <= NUM_BANDS; b++) {
        float f = 30.f * std::pow(16000.f / 30.f, (float)b / NUM_BANDS);
        edges[b] = std::clamp((int)std::lround(f * N / sr), 1, N / 2);
    }
    for (int b = 1; b <= NUM_BANDS; b++) edges[b] = std::max(edges[b], edges[b - 1] + 1);

    std::vector<std::array<float, NUM_BANDS>> rawBands(nFrames);
    std::vector<float> rawLoud(nFrames), rawFlux(nFrames), centroid(nFrames), rawLow(nFrames);
    const int low0 = std::max(1, (int)std::lround(30.0 * N / sr)), low1 = std::max(low0 + 1, (int)std::lround(120.0 * N / sr));
    std::array<double, 12> chroma{};
    std::array<double, NUM_BANDS> bandPowerSum{};

    // Short-time spectra, split across threads. Each chunk re-derives the previous frame's spectrum
    // so spectral flux stays continuous across chunk boundaries.
    auto spectrumFrame = [&](int f, std::vector<cfloat>& buf, double& rms) {
        const float* s = &mono[(size_t)f * HOP];
        rms = 0;
        for (int i = 0; i < N; i++) {
            buf[i] = cfloat(s[i] * window[i], 0);
            rms += s[i] * s[i];
        }
        fft(buf);
    };
    auto processRange = [&](int f0, int f1, std::array<double, NUM_BANDS>& powerSum) {
        std::vector<cfloat> buf(N);
        std::vector<float> prevLog(N / 2, 0.f), curLog(N / 2);
        double rms;
        if (f0 > 0) {
            spectrumFrame(f0 - 1, buf, rms);
            for (int k = 1; k < N / 2; k++) prevLog[k] = std::log1p(1000.f * std::abs(buf[k]) * (2.0f / N));
        }
        for (int f = f0; f < f1; f++) {
            spectrumFrame(f, buf, rms);
            rawLoud[f] = 10.f * std::log10((float)(rms / N) + 1e-9f);
            double flux = 0, wsum = 0, msum = 0;
            for (int k = 1; k < N / 2; k++) {
                float mag = std::abs(buf[k]) * (2.0f / N);
                curLog[k] = std::log1p(1000.f * mag);
                float d = curLog[k] - prevLog[k];
                if (d > 0 && k < N / 2 * 0.75) flux += d;
                wsum += (float)k * sr / N * mag;
                msum += mag;
            }
            std::swap(prevLog, curLog);
            rawFlux[f] = (float)flux;
            double low = 0;
            for (int k = low0; k <= low1; k++) low += std::norm(buf[k]);
            rawLow[f] = (float)std::sqrt(low);
            centroid[f] = msum > 1e-9 ? (float)(wsum / msum) : 0.f;
            for (int b = 0; b < NUM_BANDS; b++) {
                double p = 0;
                for (int k = edges[b]; k < edges[b + 1]; k++) p += std::norm(buf[k]);
                p /= (edges[b + 1] - edges[b]);
                powerSum[b] += p;
                rawBands[f][b] = 10.f * std::log10((float)p + 1e-10f);
            }
        }
    };

    // Chroma from a high-resolution FFT (needed to resolve semitones in the low-mids).
    auto computeChroma = [&]() {
        const int NC = 16384;
        std::vector<cfloat> cb(NC);
        std::vector<float> cw(NC);
        for (int i = 0; i < NC; i++) cw[i] = 0.5f - 0.5f * std::cos(2 * 3.14159265f * i / (NC - 1));
        const size_t stepSamples = (size_t)(sr * 0.5);
        for (size_t start = 0; start + NC < mono.size(); start += stepSamples) {
            for (int i = 0; i < NC; i++) cb[i] = cfloat(mono[start + i] * cw[i], 0);
            fft(cb);
            std::array<double, 12> c{};
            for (int k = 1; k < NC / 2; k++) {
                double freq = (double)k * sr / NC;
                if (freq < 90 || freq > 3000) continue;
                double midi = 12.0 * std::log2(freq / 440.0) + 69.0;
                double nearest = std::round(midi);
                double dev = midi - nearest;
                double w = std::exp(-dev * dev / (2 * 0.2 * 0.2));
                int pc = (((int)nearest) % 12 + 12) % 12;
                c[pc] += std::abs(cb[k]) * w;
            }
            double tot = 0;
            for (double v : c) tot += v;
            if (tot > 1e-9)
                for (int i = 0; i < 12; i++) chroma[i] += c[i] / tot;
        }
    };

    {
        const int T = (int)std::clamp(std::thread::hardware_concurrency() / 2u, 1u, 6u);
        std::vector<std::array<double, NUM_BANDS>> sums(T, std::array<double, NUM_BANDS>{});
        std::vector<std::thread> pool;
        pool.emplace_back(computeChroma);
        for (int t = 0; t < T; t++) {
            int f0 = (int)((int64_t)nFrames * t / T), f1 = (int)((int64_t)nFrames * (t + 1) / T);
            pool.emplace_back(processRange, f0, f1, std::ref(sums[t]));
        }
        for (auto& th : pool) th.join();
        for (auto& ps : sums)
            for (int b = 0; b < NUM_BANDS; b++) bandPowerSum[b] += ps[b];
    }

    // ---- Normalize frame features against the song's own distribution.
    an.frames.resize(nFrames);
    for (int b = 0; b < NUM_BANDS; b++) {
        std::vector<float> col(nFrames);
        for (int f = 0; f < nFrames; f++) col[f] = rawBands[f][b];
        float lo = percentile(col, 0.05f), hi = percentile(col, 0.985f);
        if (hi - lo < 1) hi = lo + 1;
        for (int f = 0; f < nFrames; f++) an.frames[f].bands[b] = map01(rawBands[f][b], lo, hi);
    }
    float loudLo = percentile(rawLoud, 0.05f), loudHi = percentile(rawLoud, 0.99f);
    if (loudHi - loudLo < 1) loudHi = loudLo + 1;

    // Onset envelope: flux minus local mean, rectified.
    std::vector<float> fluxAvg = movingAverage(rawFlux, (int)(0.25 / an.hop));
    std::vector<float> onset(nFrames);
    for (int f = 0; f < nFrames; f++) onset[f] = std::max(0.f, rawFlux[f] - fluxAvg[f]);
    float onsetHi = percentile(onset, 0.985f) + 1e-6f;

    for (int f = 0; f < nFrames; f++) {
        FrameFeatures& ff = an.frames[f];
        auto avg = [&](int a, int b) {
            float s = 0;
            for (int i = a; i <= b; i++) s += ff.bands[i];
            return s / (b - a + 1);
        };
        ff.bass = avg(0, 3);
        ff.mid = avg(4, 9);
        ff.high = avg(10, 15);
        ff.loud = map01(rawLoud[f], loudLo, loudHi);
        ff.onset = std::min(1.f, onset[f] / onsetHi);
    }

    // ---- Tempo and beats: dynamic-programming beat tracker (Ellis 2007).
    {
        std::vector<float> o(nFrames);
        for (int f = 0; f < nFrames; f++) o[f] = onset[f] / onsetHi;
        // The beats are the kicks', not the hats' halfway between them, as marked in the flux: the low end's attacks (over two
        // frames, a kick's rise) count four times as much. The tempo is the flux's.
        std::vector<float> kick(nFrames, 0.f);
        for (int f = 2; f < nFrames; f++) kick[f] = std::max(0.f, rawLow[f] - rawLow[f - 2]);
        const float kickHi = percentile(kick, 0.985f) + 1e-6f;
        const float minBpm = 60, maxBpm = 190;
        int lagMin = (int)(60.0 / (maxBpm * an.hop)), lagMax = (int)(60.0 / (minBpm * an.hop)) + 1;
        std::vector<double> ac(lagMax * 2 + 2, 0.0);
        for (int L = lagMin / 2; L <= std::min((int)ac.size() - 1, nFrames - 1); L++) {
            double s = 0;
            for (int i = L; i < nFrames; i++) s += o[i] * o[i - L];
            ac[L] = s / (nFrames - L);
        }
        double best = -1;
        float bestLag = 60.f / (120.f * (float)an.hop);
        for (int L = lagMin; L <= lagMax; L++) {
            double bpm = 60.0 / (L * an.hop);
            double oct = std::log2(bpm / 115.0);
            double w = std::exp(-0.5 * oct * oct / (0.9 * 0.9));
            double s = (ac[L] + 0.5 * ac[std::min((int)ac.size() - 1, 2 * L)] + 0.25 * ac[L / 2]) * w;
            if (s > best) {
                best = s;
                bestLag = (float)L;
                if (L > lagMin && L < lagMax) { // parabolic refinement
                    double a = ac[L - 1], b = ac[L], c = ac[L + 1];
                    double den = a - 2 * b + c;
                    if (std::fabs(den) > 1e-12) bestLag = (float)(L + 0.5 * (a - c) / den);
                }
            }
        }
        const float period = bestLag;
        an.fp.bpm = (float)(60.0 / (period * an.hop));

        std::vector<double> score(nFrames, 0.0);
        std::vector<int> back(nFrames, -1);
        const double tightness = 40.0; // (steady: a half beat's jump, from the kicks to the hats and back, costs more than it brings)
        for (int t = 0; t < nFrames; t++) {
            int a = t - (int)std::lround(2 * period), b = t - (int)std::lround(period / 2);
            double bestPrev = 0;
            int bestIdx = -1;
            for (int p = std::max(0, a); p <= b && p < t; p++) {
                double lr = std::log((t - p) / period);
                double v = score[p] - tightness * lr * lr;
                if (bestIdx < 0 || v > bestPrev) { bestPrev = v; bestIdx = p; }
            }
            score[t] = 0.5 * o[t] + 2.0 * std::min(1.f, kick[t] / kickHi) + (bestIdx >= 0 ? std::max(0.0, bestPrev) : 0.0);
            back[t] = (bestIdx >= 0 && bestPrev > 0) ? bestIdx : -1;
        }
        // Start from the best score in the last period.
        int t = nFrames - 1;
        for (int i = std::max(0, nFrames - 1 - (int)period); i < nFrames; i++)
            if (score[i] > score[t]) t = i;
        std::vector<int> beats;
        while (t >= 0) {
            beats.push_back(t);
            t = back[t];
        }
        std::reverse(beats.begin(), beats.end());
        // Reference beat: median phase of beats in the middle of the song (robust to intro weirdness).
        if (!beats.empty()) an.fp.beatOffset = beats[beats.size() / 2] * an.hop;
        else an.fp.beatOffset = 0;
        // Store beat times; used for beat-accurate gravity.
        an.beats.reserve(beats.size());
        for (int bIdx : beats) an.beats.push_back(bIdx * an.hop);
    }

    // ---- Key (Krumhansl-Schmuckler).
    {
        const double maj[12] = {6.35, 2.23, 3.48, 2.33, 4.38, 4.09, 2.52, 5.19, 2.39, 3.66, 2.29, 2.88};
        const double min[12] = {6.33, 2.68, 3.52, 5.38, 2.60, 3.53, 2.54, 4.75, 3.98, 2.69, 3.34, 3.17};
        auto corr = [&](const double* prof, int root) {
            double mx = 0, my = 0;
            for (int i = 0; i < 12; i++) { mx += chroma[(i + root) % 12]; my += prof[i]; }
            mx /= 12; my /= 12;
            double sxy = 0, sxx = 0, syy = 0;
            for (int i = 0; i < 12; i++) {
                double x = chroma[(i + root) % 12] - mx, y = prof[i] - my;
                sxy += x * y; sxx += x * x; syy += y * y;
            }
            return sxy / std::sqrt(sxx * syy + 1e-12);
        };
        double best = -2;
        for (int r = 0; r < 12; r++) {
            double a = corr(maj, r), b = corr(min, r);
            if (a > best) { best = a; an.fp.key = r; an.fp.minor = false; }
            if (b > best) { best = b; an.fp.key = r; an.fp.minor = true; }
        }
    }

    // ---- Global character.
    {
        std::vector<float> c = centroid;
        float med = percentile(c, 0.5f);
        an.fp.brightness = map01(std::log2(std::max(med, 1.f)), std::log2(700.f), std::log2(3500.f));

        double tot = 0, low = 0, air = 0;
        for (int b = 0; b < NUM_BANDS; b++) {
            // Tilt-compensate: music spectra fall ~ with frequency; weight by band index.
            double w = bandPowerSum[b] * std::pow(1.9, b);
            tot += w;
            if (b <= 3) low += w;
            if (b >= 11) air += w;
        }
        an.fp.bassWeight = map01((float)std::log10(low / tot + 1e-9), -1.3f, -0.25f);
        an.fp.airWeight = map01((float)std::log10(air / tot + 1e-9), -1.3f, -0.6f);

        std::vector<float> smooth = movingAverage(rawLoud, (int)(1.0 / an.hop));
        float lo = percentile(smooth, 0.1f), hi = percentile(smooth, 0.9f);
        an.fp.dynamics = map01(hi - lo, 3.f, 16.f);

        int peaks = 0;
        for (int f = 1; f + 1 < nFrames; f++)
            if (an.frames[f].onset > 0.3f && an.frames[f].onset >= an.frames[f - 1].onset &&
                an.frames[f].onset > an.frames[f + 1].onset)
                peaks++;
        an.fp.density = map01(peaks / an.fp.duration, 1.0f, 6.0f);
    }

    // ---- Slow intensity curve (drives pace and scene energy).
    {
        std::vector<float> e(nFrames);
        for (int f = 0; f < nFrames; f++) e[f] = 0.7f * an.frames[f].loud + 0.3f * an.frames[f].onset;
        std::vector<float> s = movingAverage(e, (int)(2.5 / an.hop));
        s = movingAverage(s, (int)(1.5 / an.hop));
        float lo = percentile(s, 0.05f), hi = percentile(s, 0.95f);
        if (hi - lo < 1e-3f) hi = lo + 1e-3f;
        an.intensity.resize(nFrames);
        for (int f = 0; f < nFrames; f++) an.intensity[f] = map01(s[f], lo, hi);
    }

    // ---- Song structure: boundaries from timbre novelty and energy steps, snapped to bar lines,
    //      then each segment is labelled (intro, verse, build, chorus, drop, break, outro) and
    //      grouped with the segments that sound alike (so a returning chorus is recognized).
    {
        const int step = 8;
        const double dur = an.fp.duration;
        struct Cand { double t; float score; };
        std::vector<Cand> cands;

        // Timbre / loudness novelty between adjacent 6 s windows.
        const int D = NUM_BANDS + 1;
        std::vector<std::vector<double>> pre(D, std::vector<double>(nFrames + 1, 0.0));
        for (int f = 0; f < nFrames; f++)
            for (int d = 0; d < D; d++)
                pre[d][f + 1] = pre[d][f] + (d < NUM_BANDS ? an.frames[f].bands[d] : an.frames[f].loud * 2.0);
        auto windowMean = [&](int d, int a, int b) { return (pre[d][b] - pre[d][a]) / std::max(1, b - a); };
        const int W = (int)(6.0 / an.hop);
        std::vector<float> nov;
        std::vector<int> novIdx;
        for (int f = W; f + W < nFrames; f += step) {
            double dist = 0;
            for (int d = 0; d < D; d++) {
                double x = windowMean(d, f - W, f) - windowMean(d, f, f + W);
                dist += x * x;
            }
            nov.push_back((float)std::sqrt(dist));
            novIdx.push_back(f);
        }
        auto pickPeaks = [&](const std::vector<float>& v, float thr, float weight) {
            const int nb = (int)(6.0 / (an.hop * step));
            for (int i = 0; i < (int)v.size(); i++) {
                if (v[i] < thr) continue;
                bool isMax = true;
                for (int j = std::max(0, i - nb); j < std::min((int)v.size(), i + nb + 1) && isMax; j++)
                    if (v[j] > v[i]) isMax = false;
                if (isMax) cands.push_back({novIdx[i] * an.hop, v[i] * weight});
            }
        };
        if (!nov.empty()) {
            float mean = std::accumulate(nov.begin(), nov.end(), 0.f) / nov.size(), var = 0;
            for (float v : nov) var += (v - mean) * (v - mean);
            float sd = std::sqrt(var / nov.size()) + 1e-6f;
            std::vector<float> z(nov.size());
            for (size_t i = 0; i < nov.size(); i++) z[i] = (nov[i] - mean) / sd;
            pickPeaks(z, 0.4f, 1.f);
        }
        // Energy steps (drops, breakdowns) on the slow intensity curve, 4 s windows.
        {
            std::vector<double> ip(nFrames + 1, 0.0);
            for (int f = 0; f < nFrames; f++) ip[f + 1] = ip[f] + an.intensity[f];
            const int E = (int)(4.0 / an.hop);
            std::vector<float> steps(novIdx.size(), 0.f);
            for (size_t i = 0; i < novIdx.size(); i++) {
                int f = novIdx[i];
                int a0 = std::max(0, f - E), b1 = std::min(nFrames, f + E);
                double before = (ip[f] - ip[a0]) / std::max(1, f - a0), after = (ip[b1] - ip[f]) / std::max(1, b1 - f);
                steps[i] = (float)std::fabs(after - before);
            }
            pickPeaks(steps, 0.22f, 6.f);
        }

        // Downbeat: which beat of 4 carries the most low-end attack.
        if (an.beats.size() >= 8) {
            float best = -1;
            for (int k = 0; k < 4; k++) {
                float sc = 0;
                for (size_t i = k; i < an.beats.size(); i += 4) {
                    const FrameFeatures& ff = an.frames[std::min((size_t)nFrames - 1, (size_t)(an.beats[i] / an.hop))];
                    sc += ff.bass + ff.onset;
                }
                if (sc > best) { best = sc; an.downbeat = k; }
            }
        }
        auto snap = [&](double t) {
            double bestT = t, bestD = 1e9;
            for (size_t i = an.downbeat; i < an.beats.size(); i += 4) {
                double d = std::fabs(an.beats[i] - t);
                if (d < bestD) { bestD = d; bestT = an.beats[i]; }
            }
            return bestD < 2.5 ? bestT : t;
        };

        std::sort(cands.begin(), cands.end(), [](const Cand& a, const Cand& b) { return a.score > b.score; });
        std::vector<double> bounds;
        for (const Cand& c : cands) {
            double t = snap(c.t);
            bool ok = t > 6.0 && t < dur - 6.0;
            for (double o : bounds) if (std::fabs(o - t) < 8.0) ok = false;
            if (ok) bounds.push_back(t);
        }
        std::sort(bounds.begin(), bounds.end());

        std::vector<double> eventBounds; // boundaries that start with a salient event
        std::vector<double> returnBounds; // boundaries where the full bass comes back (see below)
        std::vector<double> punchBounds;  // returns that land harder than the bars before them
        // ---- Boundary localization (change-point detection at beat resolution).
        // The coarse detectors above say *that* the song changes around a time, but they work on wide,
        // smoothed windows, so they are imprecise (typically late). A listener hears a new section as
        // soon as the old texture stops: a gap, a bass cut, a riser or new elements. For each boundary:
        //   1. model the old section and the new one from their beats (per-dimension mean and spread of
        //      the 16 band levels + loudness), away from the transition zone;
        //   2. mark each beat of the transition zone as "changed" when it no longer fits the old model
        //      (outside the old section's own variation) or fits the new model better;
        //   3. if a salient event (gap, bass cut, hit: far outside the old texture) is followed by changed
        //      beats, the section starts there (a build-up before it still belongs to the old section);
        //   4. otherwise the change is gradual: place the boundary at the split that best separates
        //      unchanged beats (before) from changed beats (after), a robust step fit.
        // Boundaries keep beat accuracy: a change can start on a pickup, not only on a bar line.
        if (an.beats.size() >= 16) {
            const int nb = (int)an.beats.size();
            const double beatLen = 60.0 / std::max(40.f, an.fp.bpm);
            // Beat-synchronous feature vectors.
            std::vector<std::vector<double>> bv(nb, std::vector<double>(D, 0.0));
            for (int i = 0; i + 1 < nb; i++) {
                int a0 = std::clamp((int)(an.beats[i] / an.hop), 0, nFrames - 1);
                int b1 = std::clamp((int)(an.beats[i + 1] / an.hop), a0 + 1, nFrames);
                for (int d = 0; d < D; d++) bv[i][d] = windowMean(d, a0, b1);
            }
            bv[nb - 1] = bv[nb - 2];
            auto beatIndex = [&](double t) {
                int i = (int)(std::upper_bound(an.beats.begin(), an.beats.end(), t) - an.beats.begin()) - 1;
                return std::clamp(i, 0, nb - 1);
            };
            struct Model { std::vector<double> mu, sd; bool ok = false; };
            auto fit = [&](int i0, int i1) {
                Model m;
                i0 = std::clamp(i0, 0, nb);
                i1 = std::clamp(i1, 0, nb);
                if (i1 - i0 < 4) return m;
                m.mu.assign(D, 0.0);
                m.sd.assign(D, 0.0);
                for (int i = i0; i < i1; i++)
                    for (int d = 0; d < D; d++) m.mu[d] += bv[i][d];
                for (double& x : m.mu) x /= (i1 - i0);
                for (int i = i0; i < i1; i++)
                    for (int d = 0; d < D; d++) m.sd[d] += (bv[i][d] - m.mu[d]) * (bv[i][d] - m.mu[d]);
                for (double& x : m.sd) x = std::max(0.06, std::sqrt(x / (i1 - i0)));
                m.ok = true;
                return m;
            };
            auto dev = [&](const Model& m, int i) { // RMS z-score of beat i under model m
                double s2 = 0;
                for (int d = 0; d < D; d++) {
                    double z = (bv[i][d] - m.mu[d]) / m.sd[d];
                    s2 += z * z;
                }
                return std::sqrt(s2 / D);
            };

            std::vector<int> changeBeats;
            eventBounds.clear();
            for (size_t k = 0; k < bounds.size(); k++) {
                const double prevB = k > 0 ? bounds[k - 1] : 0.0, nextB = k + 1 < bounds.size() ? bounds[k + 1] : dur;
                const int ib = beatIndex(bounds[k]);
                const int ip = beatIndex(prevB), in = beatIndex(nextB);
                // Transition zone: 4 bars before to 3 bars after the coarse boundary, inside the neighbours.
                const int z0 = std::max(ip + 4, ib - 16), z1 = std::min(in - 4, ib + 12);
                // Old model: the 4 bars just before the zone (what the ear compares to), else what exists.
                Model mOld = fit(std::max(ip + 2, z0 - 16), z0);
                if (!mOld.ok) mOld = fit(ip + 2, std::max(ip + 6, ib - 8));
                // New model: the new section after the zone.
                Model mNew = fit(z1, std::min(in - 1, z1 + 16));
                if (!mNew.ok) mNew = fit(ib + 4, std::min(in - 1, ib + 20));
                if (!mOld.ok || !mNew.ok || z1 - z0 < 4) { changeBeats.push_back(ib); continue; }
                // The old section's own variation sets what "no longer fits" means.
                std::vector<float> selfDev;
                for (int i = std::max(ip + 2, z0 - 16); i < z0; i++) selfDev.push_back((float)dev(mOld, i));
                double tau = std::max(1.8, selfDev.size() >= 4 ? 1.2 * (double)percentile(selfDev, 0.9f) : 1.8);
                std::vector<int> changed(z1 - z0);
                std::vector<double> dOld(z1 - z0);
                for (int i = z0; i < z1; i++) {
                    double dO = dev(mOld, i), dN = dev(mNew, i);
                    dOld[i - z0] = dO;
                    // Changed: clearly outside the old texture, or clearly closer to the new one.
                    changed[i - z0] = (dO > tau || dN < 0.7 * dO) ? 1 : 0;
                }
                // Case 1: a salient event (gap, cut, hit) far outside the old texture, followed by changed
                // beats, is where the section is heard to start. Extend back through contiguous beats that
                // are already outside the old texture (a fill leading into it).
                const double tauEvent = std::max(3.0, 2.0 * tau);
                int event = -1;
                for (int i = z0; i < z1 && event < 0; i++) {
                    if (dOld[i - z0] < tauEvent) continue;
                    int cnt = 0, tot = 0;
                    for (int j = i; j < std::min(z1, i + 8); j++, tot++) cnt += changed[j - z0];
                    if (cnt * 4 >= tot * 3) event = i;
                }
                if (event >= 0) {
                    while (event > z0 && dOld[event - 1 - z0] > tau) event--;
                    changeBeats.push_back(event);
                    eventBounds.push_back(an.beats[event]);
                    continue;
                }
                // Case 2: a gradual change: step fit on the changed labels.
                // Step fit: cost(c) = unchanged beats at/after c + changed beats before c.
                int after0 = 0;
                for (int v : changed) after0 += 1 - v;
                int best = z0, bestCost = after0, before = 0, after = after0;
                for (int c = z0 + 1; c <= z1; c++) {
                    before += changed[c - 1 - z0];
                    after -= 1 - changed[c - 1 - z0];
                    int cost = before + after;
                    if (cost < bestCost) { bestCost = cost; best = c; }
                }
                changeBeats.push_back(std::min(best, nb - 1));
            }
            for (size_t k = 0; k < bounds.size(); k++) bounds[k] = an.beats[changeBeats[k]];

            // Structural downbeat: section changes land on bar lines, so when most changes agree on a beat
            // phase (mod 4), that phase is the downbeat (the bass/onset guess is only a fallback).
            if (changeBeats.size() >= 3) {
                int votes[4] = {0, 0, 0, 0};
                for (int cb : changeBeats) votes[cb % 4]++;
                int bestPhase = (int)(std::max_element(votes, votes + 4) - votes);
                if (votes[bestPhase] * 2 > (int)changeBeats.size()) an.downbeat = bestPhase;
            }

            std::sort(bounds.begin(), bounds.end());
            std::vector<double> kept;
            for (double t : bounds)
                if (t > 4.0 && t < dur - 4.0 && (kept.empty() || t - kept.back() >= std::max(6.0, 8 * beatLen)))
                    kept.push_back(t);
            bounds = kept;

            // ---- Landing: a section that gets louder is heard where it lands, not where the old one stops.
            // Before a drop the old texture often stops a bar or two early (a gap, a bass cut, a "shhh"
            // riser): the new section starts on the first beat where both bass and loudness reach its own
            // level, and hold there on the next beat. Likewise a section that gets quieter (a break) is
            // heard when the sound drops out, not at the first change of texture.
            std::vector<float> beatBass(nb, 0.f), beatLoud(nb, 0.f);
            for (int i = 0; i + 1 < nb; i++) {
                int a0 = std::clamp((int)(an.beats[i] / an.hop), 0, nFrames - 1);
                int b1 = std::clamp((int)(an.beats[i + 1] / an.hop), a0 + 1, nFrames);
                for (int f = a0; f < b1; f++) beatBass[i] += an.frames[f].bass, beatLoud[i] += an.frames[f].loud;
                beatBass[i] /= b1 - a0;
                beatLoud[i] /= b1 - a0;
            }
            auto beatIntensity = [&](int i0, int i1) {
                double s = 0;
                for (int i = i0; i < i1; i++) s += an.intensity[std::clamp((int)(an.beats[i] / an.hop), 0, nFrames - 1)];
                return s / std::max(1, i1 - i0);
            };
            for (size_t k = 0; k < bounds.size(); k++) {
                const int ib = beatIndex(bounds[k]);
                const int ip = k > 0 ? beatIndex(bounds[k - 1]) : 0, in = k + 1 < bounds.size() ? beatIndex(bounds[k + 1]) : nb - 1;
                const double step = beatIntensity(ib, in) - beatIntensity(ip, ib);
                if (step <= -0.15) {
                    // Getting quieter: the new section starts where the sound drops out, on the first of two
                    // beats with the bass cut (below 60% of the old section's) or the loudness down (below
                    // 75%); a single quiet beat is just a gap.
                    std::vector<float> oLoud(beatLoud.begin() + std::max(ip, ib - 32), beatLoud.begin() + ib);
                    std::vector<float> oBass(beatBass.begin() + std::max(ip, ib - 32), beatBass.begin() + ib);
                    if (oLoud.size() < 8) continue;
                    const float ol = 0.75f * percentile(oLoud, 0.5f), ob = 0.6f * percentile(oBass, 0.5f);
                    auto out = [&](int i) { return beatLoud[i] < ol || beatBass[i] < ob; };
                    for (int i = ib; i <= std::min(ib + 16, in - 8); i++) {
                        if (!out(i) || !out(i + 1)) continue;
                        for (double& e : eventBounds)
                            if (std::fabs(e - bounds[k]) < 0.05) e = an.beats[i];
                        bounds[k] = an.beats[i];
                        break;
                    }
                    continue;
                }
                if (step < 0.05) continue; // not getting louder
                // The new section's level, after its first 4 bars (the landing is at most that late).
                std::vector<float> nBass(beatBass.begin() + std::min(in, ib + 16), beatBass.begin() + std::min(in, ib + 48));
                std::vector<float> nLoud(beatLoud.begin() + std::min(in, ib + 16), beatLoud.begin() + std::min(in, ib + 48));
                if (nBass.size() < 8) continue;
                const float lb = percentile(nBass, 0.5f), ll = percentile(nLoud, 0.5f);
                for (int i = ib; i <= std::min(ib + 16, in - 8); i++) {
                    if (beatBass[i] < 0.85f * lb || beatLoud[i] < 0.85f * ll) continue;
                    if (beatBass[i + 1] < 0.7f * lb || beatLoud[i + 1] < 0.7f * ll) continue;
                    for (double& e : eventBounds)
                        if (std::fabs(e - bounds[k]) < 0.05) e = an.beats[i];
                    bounds[k] = an.beats[i];
                    break;
                }
            }

            // ---- Bass returns: a drop is heard where the full bass comes back after a cut. The smoothed
            // intensity rises seconds before that (it averages the build into the drop), so the coarse
            // boundaries often start a drop on its build, or miss a drop inside a long loud stretch. A bass
            // return is a beat whose bass reaches the level of the next two bars after a bar of clearly
            // lower bass, with loud material following. Each one becomes a section boundary: a boundary
            // within a bar of it moves onto it; a boundary up to four bars late moves back onto it; a
            // boundary up to four bars early stays (it starts the build or the break before the drop) and
            // the return is added; with no boundary near, the return is added.
            {
                const double bar = 4 * beatLen, minLen = std::max(6.0, 8 * beatLen);
                for (int i = 4; i + 8 < nb; i++) {
                    std::vector<float> next(beatBass.begin() + i, beatBass.begin() + i + 8);
                    const float after = percentile(next, 0.5f);
                    // the return beat reaches the new level and the bass holds there (a riser's bass does not)
                    if (after < 0.5f || beatBass[i] < 0.85f * after) continue;
                    // A punchier landing: a gap of a beat or two, then bass and loudness peaks clearly above
                    // those of the bars before it. A drop that pumps (sidechained beats, half-time hits) keeps
                    // the same mean level as the chorus before it, but its hits land harder: it is heard as
                    // the drop although neither the mean bass nor the smoothed intensity rises. Only out of
                    // steady loud material, full bass all along (a return from a quiet or choppy part is the
                    // usual case below). The gap may be shallower (a beat or two at 60% rather than cut) between
                    // two stretches of steady full bass: a pre-drop that already has the bass, then the drop
                    // itself, the bass holding at its new level over the next two bars.
                    bool punch = false;
                    const float gapBass = std::min(beatBass[i - 1], beatBass[i - 2]), gapLoud = std::min(beatLoud[i - 1], beatLoud[i - 2]);
                    const bool deepGap = gapBass < 0.4f * beatBass[i] && gapLoud < 0.5f * beatLoud[i];
                    const bool shallowGap = gapBass < 0.6f * beatBass[i] && gapLoud < 0.65f * beatLoud[i];
                    if (i >= 18 && (deepGap || shallowGap)) {
                        std::vector<float> pb(beatBass.begin() + i - 18, beatBass.begin() + i - 2),
                            pl(beatLoud.begin() + i - 18, beatLoud.begin() + i - 2), nl(beatLoud.begin() + i, beatLoud.begin() + i + 8);
                        punch = percentile(pb, 0.25f) >= (deepGap ? 0.5f : 0.65f) && percentile(next, 0.75f) >= (deepGap ? 1.12f : 1.1f) * percentile(pb, 0.75f) &&
                                percentile(nl, 0.75f) >= 1.06f * percentile(pl, 0.75f) && percentile(next, 0.75f) >= 0.7f &&
                                (deepGap || after >= 0.8f);
                    }
                    if (!punch && std::min(beatBass[i + 1], beatBass[i + 2]) < 0.6f * after) continue;
                    float before = 0.f;
                    for (int j = i - 4; j < i; j++) before += beatBass[j];
                    if (!punch && before / 4 > 0.6f * after) continue;
                    const double te = an.beats[i];
                    if (an.intensity[std::clamp((int)((te + 6.0) / an.hop), 0, nFrames - 1)] < (punch ? 0.6f : 0.8f)) continue;
                    i += 8; // one return per two bars
                    if (te < minLen || te > dur - minLen) continue;
                    int k = -1;
                    for (int j = 0; j < (int)bounds.size(); j++)
                        if (k < 0 || std::fabs(bounds[j] - te) < std::fabs(bounds[k] - te)) k = j;
                    // A short cut (up to a bar and a half) inside a section that already had the full bass is a
                    // fill, not a drop. A long cut (a breakdown) or a section with less bass before it is.
                    {
                        const int e = i - 8;
                        int cut = e;
                        while (cut > std::max(0, e - 32) && beatBass[cut - 1] < 0.75f * after) cut--;
                        const int j0 = std::max(0, cut - 16), j1 = std::max(j0 + 1, cut);
                        float sb = 0.f;
                        for (int j = j0; j < j1; j++) sb += beatBass[j];
                        if (!punch && e - cut <= 6 && sb / (j1 - j0) >= 0.85f * after) continue;
                    }
                    const double d = k >= 0 ? bounds[k] - te : 1e9;
                    const double prevB = k >= 0 && d > 0 ? (k > 0 ? bounds[k - 1] : 0.0) : (k >= 0 ? bounds[k] : 0.0);
                    if (std::fabs(d) <= bar || (d > 0 && d <= 4 * bar && te - prevB >= minLen)) {
                        bounds[k] = te; // on the return (from a bar either side, or from up to four bars late)
                    } else if (d < 0 && -d <= 4 * bar && -d < minLen) {
                        bounds[k] = te; // too close to keep both: the drop wins
                    } else {
                        bool room = true;
                        for (double b : bounds) room = room && std::fabs(b - te) >= minLen;
                        if (!room) continue;
                        bounds.push_back(te);
                        std::sort(bounds.begin(), bounds.end());
                    }
                    returnBounds.push_back(te);
                    if (punch) punchBounds.push_back(te);
                    eventBounds.push_back(te);
                }
            }
        }
        bounds.insert(bounds.begin(), 0.0);
        bounds.push_back(dur);

        // Segment features.
        auto meanIntensity = [&](double a, double b) {
            int fa = std::clamp((int)(a / an.hop), 0, nFrames - 1), fb = std::clamp((int)(b / an.hop), fa + 1, nFrames);
            double sum = 0;
            for (int f = fa; f < fb; f++) sum += an.intensity[f];
            return (float)(sum / (fb - fa));
        };
        std::vector<std::array<float, NUM_BANDS>> timbre;
        for (size_t i = 0; i + 1 < bounds.size(); i++) {
            Segment sg;
            sg.start = bounds[i];
            sg.end = bounds[i + 1];
            double len = sg.end - sg.start;
            // Its energy is that of its body: a fade at its tail (the song ending, the sound dropping out into
            // a break) is left out, so a final drop is not taken for a quieter section because the song ends.
            {
                int fa = std::clamp((int)(sg.start / an.hop), 0, nFrames - 1), fb = std::clamp((int)(sg.end / an.hop), fa + 1, nFrames);
                std::vector<float> v(an.intensity.begin() + fa, an.intensity.begin() + fb);
                const float floorE = 0.6f * percentile(v, 0.75f);
                int body = fb;
                while (body - 1 > fa + (fb - fa) / 2 && an.intensity[body - 1] < floorE) body--;
                sg.energy = meanIntensity(sg.start, body * an.hop);
            }
            for (double e : eventBounds)
                if (std::fabs(e - sg.start) < 0.05) sg.announced = true;
            sg.rise = meanIntensity(sg.start + 0.75 * len, sg.end) - meanIntensity(sg.start, sg.start + 0.25 * len);
            int fa = std::clamp((int)(sg.start / an.hop), 0, nFrames - 1), fb = std::clamp((int)(sg.end / an.hop), fa + 1, nFrames);
            std::array<float, NUM_BANDS> tb{};
            for (int f = fa; f < fb; f++) {
                for (int b2 = 0; b2 < NUM_BANDS; b2++) tb[b2] += an.frames[f].bands[b2];
                sg.brightness += an.frames[f].high;
            }
            for (float& v : tb) v /= (fb - fa);
            sg.brightness /= (fb - fa);
            timbre.push_back(tb);
            an.segments.push_back(sg);
        }

        // Group similar segments (timbre + energy), greedy against each cluster's first member.
        const int n = (int)an.segments.size();
        auto dist = [&](int a, int b) {
            double d = 0;
            for (int k = 0; k < NUM_BANDS; k++) d += (timbre[a][k] - timbre[b][k]) * (timbre[a][k] - timbre[b][k]);
            double de = 2.0 * (an.segments[a].energy - an.segments[b].energy);
            return std::sqrt(d + de * de);
        };
        std::vector<float> all;
        for (int a = 0; a < n; a++)
            for (int b = a + 1; b < n; b++) all.push_back((float)dist(a, b));
        float thr = all.empty() ? 0.f : percentile(all, 0.5f) * 0.6f;
        std::vector<int> reps;
        for (int i = 0; i < n; i++) {
            int c = -1;
            for (int k = 0; k < (int)reps.size() && c < 0; k++)
                if (dist(i, reps[k]) < thr && std::fabs(an.segments[i].energy - an.segments[reps[k]].energy) < 0.2f) c = k;
            if (c < 0) { c = (int)reps.size(); reps.push_back(i); }
            an.segments[i].cluster = c;
        }
        // Labels, from energy and structure. A drop is the song's most intense material entered by a rise
        // (its energy near the song's maximum, clearly above the section before it or after a build; or, on a
        // bass return, at least as loud as the section before it and clearly above how that one ended),
        // whatever its group. Otherwise only the song's peak texture (the group(s) with the highest
        // energy) can be a chorus: a loud section of another group is still a verse.
        {
            int nGroups = 0;
            for (const Segment& sg : an.segments) nGroups = std::max(nGroups, sg.cluster + 1);
            std::vector<double> gE(nGroups, 0.0), gLen(nGroups, 0.0);
            for (const Segment& sg : an.segments) {
                gE[sg.cluster] += sg.energy * (sg.end - sg.start);
                gLen[sg.cluster] += sg.end - sg.start;
            }
            double maxE = 0;
            for (int g = 0; g < nGroups; g++) {
                gE[g] /= std::max(1e-6, gLen[g]);
                maxE = std::max(maxE, gE[g]);
            }
            auto peakGroup = [&](int g) { return gE[g] >= maxE - 0.1 && gE[g] >= 0.65; };
            float maxSegE = 0;
            for (const Segment& sg : an.segments) maxSegE = std::max(maxSegE, sg.energy);
            // Sections that start on a punchier landing (see the bass returns).
            std::vector<char> punchStart(n, 0);
            for (int i = 0; i < n; i++)
                for (double pt : punchBounds)
                    if (std::fabs(pt - an.segments[i].start) < 0.05) punchStart[i] = 1;
            // Sections that start on a bass return (the full bass back after a cut).
            std::vector<char> returnStart(n, 0);
            for (int i = 0; i < n; i++)
                for (double rt : returnBounds)
                    if (std::fabs(rt - an.segments[i].start) < 0.05) returnStart[i] = 1;
            for (int i = 0; i < n; i++) {
                Segment& sg = an.segments[i];
                float prevE = i > 0 ? an.segments[i - 1].energy : sg.energy;
                // How the section before it ended (its last quarter): a loud section that thins out into a breakdown
                // keeps a high mean, so the drop that follows is no louder than it on average, only than its end.
                float prevTail = prevE;
                if (i > 0) {
                    const Segment& p = an.segments[i - 1];
                    prevTail = meanIntensity(p.start + 0.75 * (p.end - p.start), p.end);
                }
                int prevKind = i > 0 ? an.segments[i - 1].kind : -1;
                bool climax = sg.energy >= std::max(0.8f, maxSegE - 0.15f);
                if (i == 0 && n > 1 && sg.energy < 0.55f) sg.kind = SEG_INTRO;
                else if (i == n - 1 && n > 1 && sg.energy < 0.5f) sg.kind = SEG_OUTRO;
                else if (sg.rise > 0.22f && sg.energy < 0.8f) sg.kind = SEG_BUILD;
                else if (i > 0 && climax && (sg.energy - prevE >= 0.08f || prevKind == SEG_BUILD)) sg.kind = SEG_DROP;
                else if (i > 0 && punchStart[i] && sg.energy >= 0.65f && sg.energy >= prevE - 0.05f) sg.kind = SEG_DROP;
                else if (i > 0 && returnStart[i] && climax && sg.energy >= prevE && sg.energy - prevTail >= 0.08f) sg.kind = SEG_DROP;
                else if (peakGroup(sg.cluster) && sg.energy >= 0.65f) sg.kind = SEG_CHORUS;
                else if (sg.energy < 0.4f) sg.kind = SEG_BREAK;
                else sg.kind = SEG_VERSE;
            }
            // Two loud sections in a row: when the second is clearly fuller, the first was the way up to it
            // (a pre-drop, a build that already has the beat) and the drop is the second.
            for (int i = 0; i + 1 < n; i++) {
                Segment &a = an.segments[i], &b = an.segments[i + 1];
                // A drop that lands harder than what came before it stays one, unless the next one lands
                // harder still: its louder second half is the same drop opening up.
                if (punchStart[i] && !punchStart[i + 1]) continue;
                if (a.kind == SEG_DROP && (b.kind == SEG_DROP || b.kind == SEG_CHORUS) && b.energy >= a.energy + 0.06f) {
                    a.kind = SEG_BUILD;
                    b.kind = SEG_DROP;
                }
            }
        }

        // ---- Drops, placed on the beat. What makes a drop heard is its beat: the bass, the loudness and the
        // drums (the transients) at the drop's level. Once the sections are labelled, the steps below check
        // the drops against that, per beat, each drop's level taken from its own body.
        if (an.beats.size() >= 16) {
            const int nb = (int)an.beats.size();
            std::vector<float> bOns(nb, 0.f), bLoud(nb, 0.f), bBass(nb, 0.f);
            for (int i = 0; i + 1 < nb; i++) {
                int a0 = std::clamp((int)(an.beats[i] / an.hop), 0, nFrames - 1);
                int b1 = std::clamp((int)(an.beats[i + 1] / an.hop), a0 + 1, nFrames);
                for (int f = a0; f < b1; f++) bOns[i] += an.frames[f].onset, bLoud[i] += an.frames[f].loud, bBass[i] += an.frames[f].bass;
                bOns[i] /= b1 - a0;
                bLoud[i] /= b1 - a0;
                bBass[i] /= b1 - a0;
            }
            auto beatIdx = [&](double t) {
                int i = (int)(std::lower_bound(an.beats.begin(), an.beats.end(), t - 0.05) - an.beats.begin());
                return std::clamp(i, 0, nb - 1);
            };
            // The mean of a per-beat level over len beats from beat i (4: a bar).
            auto mean = [&](const std::vector<float>& v, int i, int len) {
                float sum = 0;
                for (int j = i; j < i + len; j++) sum += v[std::clamp(j, 0, nb - 1)];
                return sum / len;
            };
            auto median = [&](const std::vector<float>& v, int a, int b) {
                return percentile(std::vector<float>(v.begin() + a, v.begin() + std::max(a + 1, b)), 0.5f);
            };
            // A drop's level (from its beats a..b), and a bar at that level.
            struct Level { float ons, loud, bass; };
            auto levelOf = [&](int a, int b) { return Level{median(bOns, a, b), median(bLoud, a, b), median(bBass, a, b)}; };
            auto full = [&](const Level& r, int i) {
                return mean(bOns, i, 4) >= 0.8f * r.ons && mean(bLoud, i, 4) >= 0.9f * r.loud && mean(bBass, i, 4) >= 0.8f * r.bass;
            };

            // A drop whose drums are much thinner than a later one's was a false drop: the bass and the
            // loudness are there (a vocal chorus over the full bass), but the song keeps its real drop, with the
            // full beat, for later. Its peak stretch (the drop and the loud sections straight after it: a drop
            // that opens up into the next bars) is compared with the later drops' own stretches.
            {
                auto stretchEnd = [&](int i) {
                    int j = i + 1;
                    while (j < n && (an.segments[j].kind == SEG_CHORUS || an.segments[j].kind == SEG_DROP) &&
                           an.segments[j].energy >= an.segments[i].energy - 0.1f)
                        j++;
                    return an.segments[j - 1].end;
                };
                std::vector<float> drums(n, -1.f);
                for (int i = 0; i < n; i++) {
                    if (an.segments[i].kind != SEG_DROP) continue;
                    const int a = beatIdx(an.segments[i].start), b = beatIdx(stretchEnd(i));
                    if (b - a >= 8) drums[i] = median(bOns, a, b);
                }
                for (int i = 0; i < n; i++) {
                    if (drums[i] < 0) continue;
                    float later = -1.f;
                    for (int j = i + 1; j < n; j++) later = std::max(later, drums[j]);
                    if (later > 0 && drums[i] < 0.65f * later) an.segments[i].kind = SEG_CHORUS;
                }
            }

            // A drop starts where its beat lands. The bass often comes back a bar or a few before the drums do
            // (a pre-drop riding on the bass), and the drop's boundary, found on the bass or the smoothed
            // intensity, then starts on it; or the drums are already full a bar or so before the boundary. The
            // drop is heard from the first beat where its drums, loudness and bass are all at its level and hold
            // there for two bars: up to eight bars after the boundary, or up to four bars before it.
            for (int k = 1; k < n; k++) {
                Segment &sg = an.segments[k], &prev = an.segments[k - 1];
                if (sg.kind != SEG_DROP) continue;
                const int s = beatIdx(sg.start), e = beatIdx(sg.end);
                if (e - s < 16) continue;
                const Level r = levelOf(s, e);
                // Where the boundary is a full landing (the bass and the loudness jump to the drop's level out of
                // something clearly quieter), it is heard as the drop even if the drums fill in later: it stays.
                // It moves later only from a landing that is not one: no jump (the bars before it were already
                // as loud), or a partial one (still clearly below the drop's loudness).
                const float sL = mean(bLoud, s, 8), sB = mean(bBass, s, 8);
                const bool noJump = mean(bLoud, s - 8, 8) >= 0.85f * sL && mean(bBass, s - 8, 8) >= 0.85f * sB;
                const bool partial = sL < 0.85f * r.loud;
                int land = -1;
                if (!full(r, s) || !full(r, s + 4)) {
                    if (noJump || partial)
                        for (int i = s + 1; i <= std::min(s + 32, e - 16) && land < 0; i++)
                            if (full(r, i) && full(r, i + 4)) land = i;
                } else {
                    // Already full on its boundary: it may have landed earlier, when the bars before it are just
                    // as full, back to where that run of full bars starts (at most four bars back)...
                    const int lo = std::max(beatIdx(prev.start) + 16, s - 16);
                    for (int i = s - 4; i >= lo && full(r, i); i -= 4) land = i;
                    // ...on the exact beat it lands on, within the first full bar.
                    if (land >= 0)
                        while (land > std::max(beatIdx(prev.start) + 16, s - 19) && full(r, land - 1)) land--;
                }
                if (land >= 0) sg.start = prev.end = an.beats[land];
            }

            // A drop that already landed before its boundary. Out of a breakdown, the full beat lands (the bass,
            // the loudness and the drums at the drop's level, the highs maybe still filtered), then a fill of a
            // bar or two where the drums keep going, and only then the boundary, where the highs open up: the
            // drop is heard from the landing, the fill is inside it. Walking back from the boundary over the
            // section before it (not a drop), at most ten bars: full bars, or at most two bars in a row of a fill
            // whose drums hold, back to a landing out of quieter bars. A breakdown where the drums fall out (a
            // build that stops before the drop) keeps them apart.
            for (size_t k = 1; k < an.segments.size(); k++) {
                Segment &sg = an.segments[k], &prev = an.segments[k - 1];
                if (sg.kind != SEG_DROP || prev.kind == SEG_DROP) continue;
                const int s = beatIdx(sg.start), e = beatIdx(sg.end), p0 = beatIdx(prev.start);
                if (e - s < 16 || s - p0 < 16) continue;
                const Level r = levelOf(s, e);
                int i = s - 4, gap = 0, fullBars = 0, first = -1;
                while (i >= std::max(p0 - 2, s - 40)) {
                    if (full(r, i)) gap = 0, fullBars++, first = i;
                    else if (mean(bOns, i, 4) < 0.6f * r.ons || ++gap > 2) break;
                    i -= 4;
                }
                if (fullBars < 4) continue;
                // the landing: the first beat around the earliest full bar that is full after quieter bars
                int land = -1;
                for (int j = std::max(p0 - 2, first - 4); j < first + 4 && land < 0; j++)
                    if (full(r, j) && mean(bLoud, j - 8, 8) < 0.6f * r.loud) land = j;
                if (land < 0) continue;
                sg.start = prev.end = an.beats[land];
                if (prev.end - prev.start < 4.0 && k >= 2) { // what is left of the section before joins the one before it
                    an.segments[k - 2].end = sg.start;
                    an.segments.erase(an.segments.begin() + (k - 1));
                    k--;
                }
            }

            // A drop ends where its drums thin out. The bass and the loudness can go on (a vocal part over the
            // drop's bass, a post-drop) while the beat that made it the drop is gone: from the first of four
            // bars in a row with the drums well below the drop's own, it is no longer the drop.
            for (size_t k = 0; k < an.segments.size(); k++) {
                Segment& d = an.segments[k];
                if (d.kind != SEG_DROP) continue;
                const int ds = beatIdx(d.start), de = beatIdx(d.end);
                if (de - ds < 48) continue;
                const float refO = percentile(std::vector<float>(bOns.begin() + ds, bOns.begin() + de), 0.75f);
                int cut = -1;
                for (int i = ds + 32; i + 16 <= de && cut < 0; i++) {
                    bool thin = true;
                    for (int b = 0; b < 4 && thin; b++) thin = mean(bOns, i + 4 * b, 4) < 0.6f * refO;
                    if (thin && mean(bOns, i - 4, 4) >= 0.6f * refO) cut = i;
                }
                if (cut < 0) continue;
                Segment rest = d;
                rest.start = d.end = an.beats[cut];
                rest.kind = SEG_CHORUS;
                rest.energy = meanIntensity(rest.start, rest.end);
                d.energy = meanIntensity(d.start, d.end);
                an.segments.insert(an.segments.begin() + (k + 1), rest);
                k++;
            }

            // A drop out of a breakdown inside a long section. The coarse boundaries can miss a drop when the
            // section after it steps down only a little (the drop and what follows it are then one long section
            // of middling energy). A drop is the song's own drop texture landing out of a breakdown: two bars
            // clearly quieter than the song's drops, then at least eight bars at their level (bass, loudness and
            // drums), until two bars in a row fall below it. Only in songs that already have a drop (its level is
            // the reference), never across a section that already is one, and not right before one.
            std::vector<float> dO, dL, dB;
            std::vector<char> inDrop(nb, 0);
            for (const Segment& sg : an.segments) {
                if (sg.kind != SEG_DROP) continue;
                for (int i = 0; i + 1 < nb; i++)
                    if (an.beats[i] >= sg.start && an.beats[i] < sg.end) {
                        dO.push_back(bOns[i]), dL.push_back(bLoud[i]), dB.push_back(bBass[i]);
                        inDrop[i] = 1;
                    }
            }
            if (dO.size() >= 32) {
                const Level r{percentile(dO, 0.5f), percentile(dL, 0.5f), percentile(dB, 0.5f)};
                std::vector<std::pair<double, double>> found;
                for (int i = 8; i + 32 < nb; i++) {
                    if (inDrop[i] || mean(bLoud, i - 8, 8) >= 0.6f * r.loud || !full(r, i) || !full(r, i + 4)) continue;
                    int j = i + 8;
                    while (j + 8 < nb && !inDrop[j] && (full(r, j) || full(r, j + 4))) j += 4;
                    // Less than twelve bars before a drop, it is the drop's first half or the way up to it (see
                    // the two loud sections in a row), not a drop of its own.
                    int next = j;
                    while (next < nb && !inDrop[next]) next++;
                    if (j - i >= 32 && next - j >= 48) found.push_back({an.beats[i], an.beats[std::min(j, nb - 1)]});
                    i = j;
                }
                for (const auto& [ds, de] : found) {
                    std::vector<Segment> out;
                    for (const Segment& sg : an.segments) {
                        if (sg.kind == SEG_DROP || de <= sg.start || ds >= sg.end) { out.push_back(sg); continue; }
                        const double a = std::max(ds, sg.start), b = std::min(de, sg.end);
                        if (b - a < 8.0 || meanIntensity(a, b) < 0.85f) { out.push_back(sg); continue; }
                        // the section is split around the drop (a sliver of it under 4 s joins its neighbour)
                        if (a - sg.start >= 4.0) { Segment h = sg; h.end = a; out.push_back(h); } else if (!out.empty()) out.back().end = a;
                        Segment d = sg;
                        d.start = a, d.end = b, d.kind = SEG_DROP, d.energy = meanIntensity(a, b), d.rise = 0;
                        out.push_back(d);
                        if (sg.end - b >= 4.0) { Segment t = sg; t.start = b; out.push_back(t); } else out.back().end = sg.end;
                    }
                    an.segments.swap(out);
                }
            }
        }

        // Calm neighbours with the same label are one section (a break in two parts is still one break).
        // Loud ones stay apart: their changes are what the scenes follow.
        {
            std::vector<Segment> merged;
            for (const Segment& sg : an.segments) {
                bool calm = sg.kind == SEG_BREAK || sg.kind == SEG_VERSE;
                if (merged.empty() || merged.back().kind != sg.kind || !calm) { merged.push_back(sg); continue; }
                Segment& m = merged.back();
                double la = m.end - m.start, lb = sg.end - sg.start;
                m.energy = (float)((m.energy * la + sg.energy * lb) / (la + lb));
                m.brightness = (float)((m.brightness * la + sg.brightness * lb) / (la + lb));
                m.end = sg.end;
                double len = m.end - m.start;
                m.rise = meanIntensity(m.start + 0.75 * len, m.end) - meanIntensity(m.start, m.start + 0.25 * len);
            }
            an.segments.swap(merged);
        }

        for (const Segment& sg : an.segments) an.fp.sections.push_back(sg.start);
    }

    // ---- Fingerprint hash.
    {
        uint64_t h = 0xcbf29ce484222325ull;
        h = fnv(h, (uint64_t)std::lround(an.fp.bpm));
        h = fnv(h, (uint64_t)(an.fp.key * 2 + an.fp.minor));
        h = fnv(h, (uint64_t)std::lround(an.fp.duration));
        const int SEG = 48;
        for (int i = 0; i < SEG; i++) {
            int f = (int)((int64_t)i * nFrames / SEG);
            h = fnv(h, (uint64_t)std::lround(an.intensity[f] * 7));
            h = fnv(h, (uint64_t)std::lround(an.frames[f].bass * 3) * 16 + std::lround(an.frames[f].high * 3));
        }
        an.fp.hash = h;
    }
    return an;
}

FrameFeatures Analysis::at(double t) const {
    if (frames.empty()) return {};
    double x = t / hop;
    if (x <= 0) return frames.front();
    size_t i = (size_t)x;
    if (i + 1 >= frames.size()) return frames.back();
    float a = (float)(x - i);
    const FrameFeatures &p = frames[i], &q = frames[i + 1];
    FrameFeatures r;
    for (int b = 0; b < NUM_BANDS; b++) r.bands[b] = p.bands[b] + (q.bands[b] - p.bands[b]) * a;
    r.bass = p.bass + (q.bass - p.bass) * a;
    r.mid = p.mid + (q.mid - p.mid) * a;
    r.high = p.high + (q.high - p.high) * a;
    r.loud = p.loud + (q.loud - p.loud) * a;
    r.onset = std::max(p.onset, q.onset);
    return r;
}

float Analysis::intensityAt(double t) const {
    if (intensity.empty()) return 0.3f;
    long i = std::clamp((long)(t / hop), 0L, (long)intensity.size() - 1);
    return intensity[i];
}

int Analysis::sectionAt(double t) const {
    int s = 0;
    for (size_t i = 0; i < fp.sections.size(); i++)
        if (t >= fp.sections[i]) s = (int)i;
    return s;
}

float Analysis::sectionProgress(double t) const {
    int s = sectionAt(t);
    double a = fp.sections.empty() ? 0.0 : fp.sections[s];
    double b = (s + 1 < (int)fp.sections.size()) ? fp.sections[s + 1] : fp.duration;
    return (float)std::clamp((t - a) / std::max(1e-3, b - a), 0.0, 1.0);
}

int Analysis::segmentAt(double t) const {
    int s = 0;
    for (size_t i = 0; i < segments.size(); i++)
        if (t >= segments[i].start) s = (int)i;
    return s;
}

double Analysis::beatPosition(double t) const {
    const double period = 60.0 / std::max(30.f, fp.bpm);
    if (beats.size() < 2) return (t - fp.beatOffset) / period;
    if (t <= beats.front()) return (t - beats.front()) / period;
    if (t >= beats.back()) return (beats.size() - 1) + (t - beats.back()) / period;
    size_t i = std::upper_bound(beats.begin(), beats.end(), t) - beats.begin() - 1;
    double a = beats[i], b = beats[i + 1];
    return i + (t - a) / std::max(1e-3, b - a);
}



