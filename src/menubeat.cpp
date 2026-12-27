#include "menubeat.hpp"

#include <algorithm>
#include <cmath>
#include <complex>

namespace {
constexpr int N = 2048;
void fft(std::vector<std::complex<float>>& a) {
    const int n = (int)a.size();
    for (int i = 1, j = 0; i < n; i++) {
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (int len = 2; len <= n; len <<= 1) {
        const float ang = -6.2831853f / (float)len;
        const std::complex<float> wl(std::cos(ang), std::sin(ang));
        for (int i = 0; i < n; i += len) {
            std::complex<float> w(1.f, 0.f);
            for (int k = 0; k < len / 2; k++) {
                const std::complex<float> u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}
} // namespace

void MenuBeat::at(double t, float out[BANDS]) const {
    if (frames.empty()) { std::fill(out, out + BANDS, 0.f); return; }
    const double x = std::fmod(std::max(0.0, t) * RATE, (double)frames.size());
    const size_t i = (size_t)x % frames.size(), j = (i + 1) % frames.size();
    const float f = (float)(x - (double)i);
    for (int b = 0; b < BANDS; b++) out[b] = frames[i][b] + (frames[j][b] - frames[i][b]) * f;
}

std::shared_ptr<const MenuBeat> MenuBeat::listen(const std::vector<int16_t>& pcm, uint32_t sampleRate) {
    auto r = std::make_shared<MenuBeat>();
    const int dec = std::max(1, (int)(sampleRate / 22050)); // (nothing over 10 kHz is looked at)
    const float sr = (float)sampleRate / (float)dec;
    const size_t len = pcm.size() / 2 / (size_t)dec;
    std::vector<float> mono(len);
    for (size_t i = 0; i < len; i++) {
        float s = 0.f;
        for (int k = 0; k < dec; k++) s += (float)pcm[(i * dec + k) * 2] + (float)pcm[(i * dec + k) * 2 + 1];
        mono[i] = s / (65536.f * (float)dec);
    }
    const size_t frames = (size_t)((float)len / sr * RATE);
    r->frames.resize(frames);
    std::vector<std::complex<float>> buf(N);
    float edge[BANDS + 1];
    for (int b = 0; b <= BANDS; b++) edge[b] = 45.f * std::pow(8500.f / 45.f, (float)b / BANDS);
    for (size_t f = 0; f < frames; f++) {
        const long c = (long)((float)f / RATE * sr) - N / 2;
        for (int i = 0; i < N; i++) {
            const long k = c + i;
            const float w = 0.5f - 0.5f * std::cos(6.2831853f * (float)i / N);
            buf[i] = {k >= 0 && k < (long)len ? mono[k] * w : 0.f, 0.f};
        }
        fft(buf);
        for (int b = 0; b < BANDS; b++) {
            const float b0 = edge[b] * N / sr, b1 = std::max(edge[b + 1] * N / sr, b0 + 1.f);
            float e = 0.f;
            for (int k = (int)b0; k <= (int)b1 && k < N / 2; k++) {
                const float share = std::clamp(std::min((float)k + 0.5f, b1) - std::max((float)k - 0.5f, b0), 0.f, 1.f);
                e += std::norm(buf[k]) * share;
            }
            r->frames[f][b] = std::sqrt(e);
        }
    }
    // each band against its own loud moments, then a quick rise and a slow fall
    for (int b = 0; b < BANDS && frames > 0; b++) {
        std::vector<float> v(frames);
        for (size_t f = 0; f < frames; f++) v[f] = r->frames[f][b];
        std::nth_element(v.begin(), v.begin() + (long)(frames * 97 / 100), v.end());
        const float ref = std::max(1e-6f, v[frames * 97 / 100]);
        float y = 0.f;
        for (size_t f = 0; f < frames; f++) {
            const float x = std::min(1.f, std::pow(r->frames[f][b] / ref, 0.8f));
            y = x > y ? y + (x - y) * 0.45f : y + (x - y) * 0.085f;
            r->frames[f][b] = y;
        }
    }
    return r;
}
