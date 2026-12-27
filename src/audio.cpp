#include "audio.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "miniaudio.h"

AudioEngine::AudioEngine() = default;
AudioEngine::~AudioEngine() { shutdown(); }

bool AudioEngine::init(bool silent) {
    if (silent) {
        context_ = new ma_context();
        const ma_backend nul = ma_backend_null;
        if (ma_context_init(&nul, 1, nullptr, context_) != MA_SUCCESS) { delete context_; context_ = nullptr; return false; }
    }
    device_ = new ma_device();
    ma_device_config cfg = ma_device_config_init(ma_device_type_playback);
    cfg.playback.format = ma_format_f32;
    cfg.playback.channels = 2;
    cfg.sampleRate = 48000;
    cfg.dataCallback = [](ma_device* d, void* o, const void* i, ma_uint32 n) { dataCallback(d, o, i, n); };
    cfg.pUserData = this;
    // left and right to the front speakers alone: copied to all six of a 5.1 output, as miniaudio does otherwise, the
    // music comes back too loud once mixed down (a console set to 5.1 on a TV), and distorts
    cfg.playback.channelMixMode = ma_channel_mix_mode_simple;
#ifdef REFALL_XBOX // (10 ms blocks left gaps there: the app's threads have no audio priority)
    cfg.periodSizeInMilliseconds = std::getenv("REFALL_AUDIO_MS") ? (ma_uint32)std::atoi(std::getenv("REFALL_AUDIO_MS")) : 20;
#endif
    if (ma_device_init(context_, &cfg, device_) != MA_SUCCESS) {
        std::fprintf(stderr, "[audio] could not open playback device\n");
        delete device_;
        device_ = nullptr;
        return false;
    }
    sampleRate_ = device_->sampleRate;
#ifdef REFALL_XBOX
    std::printf("[audio] %u Hz, %u channels, format %d, %u x %u frames\n", device_->playback.internalSampleRate, device_->playback.internalChannels,
                (int)device_->playback.internalFormat, device_->playback.internalPeriods, device_->playback.internalPeriodSizeInFrames);
#endif
    if (ma_device_start(device_) != MA_SUCCESS) {
        std::fprintf(stderr, "[audio] could not start playback device\n");
        ma_device_uninit(device_);
        delete device_;
        device_ = nullptr;
        return false;
    }
    return true;
}

void AudioEngine::shutdown() {
    if (device_) {
        ma_device_uninit(device_);
        delete device_;
        device_ = nullptr;
    }
    if (context_) {
        ma_context_uninit(context_);
        delete context_;
        context_ = nullptr;
    }
}

void AudioEngine::play(std::shared_ptr<Track> track, bool fadeIn) {
    std::lock_guard<std::mutex> lock(mutex_);
    previous_ = current_;
    prevPos_ = pos_;
    prevFade_ = previous_ ? fade_ : 0.f;
    current_ = std::move(track);
    pos_ = 0;
    frac_ = 0;
    atomicPos_ = 0;
    gen_++;
    fade_ = fadeIn ? 0.f : 1.f;
    leaving_ = 0.f;
    // (a song starting at once waits for its moment, paused: the last one's tail would wait with it and come back over it)
    if (!fadeIn) previous_.reset();
}

void AudioEngine::fadeOut(float seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    leaving_ = std::max(0.01f, seconds);
}

void AudioEngine::seek(double seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!current_) return;
    uint64_t f = (uint64_t)std::max(0.0, seconds * sampleRate_);
    pos_ = std::min<uint64_t>(f, current_->frames());
    frac_ = 0;
    atomicPos_ = pos_;
    gen_++;
}

void AudioEngine::setBed(std::shared_ptr<const std::vector<int16_t>> pcm) {
    std::lock_guard<std::mutex> lock(mutex_);
    bed_ = std::move(pcm);
    bedPos_ = 0;
    bedLooped_ = false;
}

void AudioEngine::setBedGain(float gain, float seconds) {
    bedGlide_ = seconds;
    bedTarget_ = gain;
}

// The bed loops over its first n - xf frames; from the second pass on, its first xf frames are mixed with its last xf
// (the tail fading out as the head fades in, equal power), so the loop point is seamless.
void AudioEngine::mixBed(float* out, unsigned int frames) {
    if (!bed_) { bedLevel_ = 0.f; return; }
    if (bedRewind_.exchange(false)) { bedPos_ = 0; bedLooped_ = false; bedPosAtomic_ = 0; }
    const float target = bedTarget_, glide = bedGlide_;
    if (bedGain_ == 0.f && target == 0.f) { bedPower_ = 1.f; bedLevel_ = 0.f; return; } // silent: it waits where it was
    const std::vector<int16_t>& pcm = *bed_;
    const uint64_t n = pcm.size() / 2;
    if (n < 4) return;
    const uint64_t xf = std::min<uint64_t>(sampleRate_, n / 4), L = n - xf;
    const float step = glide > 0.f ? 1.f / (glide * sampleRate_) : 1.f;
    constexpr float K = 1.f / 32768.f;
    float power = 0.f;
    for (unsigned int i = 0; i < frames; i++) {
        bedGain_ = bedGain_ < target ? std::min(target, bedGain_ + step) : std::max(target, bedGain_ - step);
        if (bedGain_ <= 0.f) break;
        const float g = bedGain_;
        for (int c = 0; c < 2; c++) {
            float v = pcm[bedPos_ * 2 + c] * K;
            if (bedLooped_ && bedPos_ < xf) {
                const float k = (float)bedPos_ / xf;
                v = v * std::sin(k * 1.5707963f) + pcm[(L + bedPos_) * 2 + c] * K * std::cos(k * 1.5707963f);
            }
            out[i * 2 + c] += v * g;
            power += v * v;
        }
        if (++bedPos_ >= L) { bedPos_ = 0; bedLooped_ = true; }
    }
    power /= (float)std::max(1u, 2 * frames);
    const float dt = (float)frames / sampleRate_;
    bedPower_ += (power - bedPower_) * (1.f - std::exp(-dt / (power > bedPower_ ? 0.05f : 0.35f)));
    bedLevel_ = 10.f * std::log10(bedPower_ + 1e-9f);
    bedGainNow_ = bedGain_;
    bedPosAtomic_ = bedPos_;
}

void AudioEngine::playSample(std::shared_ptr<const std::vector<float>> pcm, float gain, float hush) {
    if (!pcm || pcm->empty()) return;
    std::lock_guard<std::mutex> lock(mutex_);
    if (hush > 0.f)
        for (Voice& v : voices_) v.fall = std::max(v.fall, 1.f / (hush * sampleRate_));
    if (voices_.size() >= 8) voices_.erase(voices_.begin()); // drop the oldest
    voices_.push_back({std::move(pcm), 0, gain});
}

void AudioEngine::bend(float depth, float seconds) {
    std::lock_guard<std::mutex> lock(mutex_);
    bendDepth_ = depth;
    bendLen_ = (uint64_t)std::max(1.0, (double)seconds * sampleRate_);
    bendPos_ = 0;
}

// Low-pass (RBJ biquad) on the song: its cutoff slides from out of hearing (amount 0) down to ~700 Hz (amount 1),
// on an exponential scale so the slide sounds even. Bypassed when fully off.
void AudioEngine::applyMuffle(float* out, unsigned int frames) {
    const float target = muffleTarget_, glide = muffleGlide_;
    if (muffle_ == 0.f && target == 0.f) {
        lpZ_[0][0] = lpZ_[0][1] = lpZ_[1][0] = lpZ_[1][1] = 0.f;
        return;
    }
    const float step = glide > 0.f ? 1.f / (glide * sampleRate_) : 1.f;
    const float fHi = std::min(20000.f, 0.45f * sampleRate_), fLo = 700.f, Q = 0.8f;
    constexpr unsigned int BLOCK = 32; // coefficients are recomputed every BLOCK frames
    for (unsigned int b = 0; b < frames; b += BLOCK) {
        const unsigned int e = std::min(frames, b + BLOCK);
        muffle_ = muffle_ < target ? std::min(target, muffle_ + step * (e - b)) : std::max(target, muffle_ - step * (e - b));
        const float amt = muffle_ * muffle_ * (3.f - 2.f * muffle_); // smoothstep
        const float fc = fHi * std::pow(fLo / fHi, amt);
        const float w = 6.2831853f * fc / sampleRate_, cw = std::cos(w), alpha = std::sin(w) / (2.f * Q);
        const float a0 = 1.f + alpha;
        const float b0 = (1.f - cw) * 0.5f / a0, b1 = (1.f - cw) / a0, b2 = b0;
        const float a1 = -2.f * cw / a0, a2 = (1.f - alpha) / a0;
        for (unsigned int i = b; i < e; i++)
            for (int c = 0; c < 2; c++) { // transposed direct form II
                float x = out[i * 2 + c], y = b0 * x + lpZ_[c][0];
                lpZ_[c][0] = b1 * x - a1 * y + lpZ_[c][1];
                lpZ_[c][1] = b2 * x - a2 * y;
                out[i * 2 + c] = y;
            }
    }
}

double AudioEngine::position() const {
    if (!current_) return 0;
    return (double)atomicPos_.load() / sampleRate_;
}

static int64_t steadyNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void AudioEngine::publishClock(double posSec, int64_t ns, float rate, float period, uint32_t gen) {
    const uint32_t s = snapSeq_.load(std::memory_order_relaxed);
    snapSeq_.store(s + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    snapPos_.store(posSec, std::memory_order_relaxed);
    snapNs_.store(ns, std::memory_order_relaxed);
    snapRate_.store(rate, std::memory_order_relaxed);
    snapPeriod_.store(period, std::memory_order_relaxed);
    snapGen_.store(gen, std::memory_order_relaxed);
    snapSeq_.store(s + 2, std::memory_order_release);
}

// Between two blocks the song is taken to go on at the rate it went over the last one. The clock is anchored half a
// block back (the old clock held each block's end position for one block: on average it read the middle), and goes
// at most half a block past where the next block will end (a late block: it waits there). A phase lock keeps it on the blocks
// (their timing jitters by a few ms; on the web they can come in bursts): it runs at the song's rate and drifts toward
// where the blocks put it (time constant 0.15 s); further off than 0.1 s or 3 blocks (a stall), it jumps there.
double AudioEngine::smoothPosition() {
    if (!current_) { clockGen_ = ~0u; return 0; }
    double pos = 0;
    int64_t ns = 0;
    float rate = 0, period = 0;
    uint32_t gen = 0;
    bool ok = false;
    for (int tries = 0; tries < 64 && !ok; tries++) {
        const uint32_t s0 = snapSeq_.load(std::memory_order_acquire);
        if (s0 & 1u) continue;
        pos = snapPos_.load(std::memory_order_relaxed);
        ns = snapNs_.load(std::memory_order_relaxed);
        rate = snapRate_.load(std::memory_order_relaxed);
        period = snapPeriod_.load(std::memory_order_relaxed);
        gen = snapGen_.load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        ok = snapSeq_.load(std::memory_order_relaxed) == s0;
    }
    const int64_t now = steadyNs();
    const uint32_t g = gen_.load();
    const double raw = position(), end = current_->duration();
    const double dt = clockGen_ == g ? std::max(0.0, (now - clockNs_) * 1e-9) : 0.0;
    clockNs_ = now;
    if (!ok && clockGen_ == g) return clock_; // (the audio thread kept writing: this frame keeps the last reading)
    // No block since the last play / seek: the position they set, held.
    if (!ok || gen != g) {
        clock_ = raw;
        clockGen_ = g;
        return clock_;
    }
    const double since = std::max(0.0, (now - ns) * 1e-9);
    if (paused_ || since > 0.25) rate = 0.f; // (no block for a while: the device has stalled)
    const double target = std::min(end, pos + (std::min(since, 2.0 * period) - 0.5 * period) * rate);
    const double ceiling = std::min(end, pos + 1.5 * period * rate);
    if (clockGen_ != g || std::fabs(target - clock_) > std::max(0.1, 3.0 * period)) {
        clock_ = std::max(0.0, target); // (a new song, a seek or a stall)
        clockGen_ = g;
        return clock_;
    }
    const double predicted = clock_ + dt * rate;
    const double k = 1.0 - std::exp(-dt / 0.15);
    clock_ = std::max(clock_, std::min(ceiling, predicted + (target - predicted) * k));
    return clock_;
}

bool AudioEngine::finished() const {
    return current_ && atomicPos_.load() >= current_->frames();
}

void AudioEngine::dataCallback(ma_device* dev, void* out, const void*, unsigned int frameCount) {
    AudioEngine* e = static_cast<AudioEngine*>(dev->pUserData);
    const int64_t now = steadyNs();
    const double room = 1e9 * dev->playback.internalPeriodSizeInFrames * std::max(1u, dev->playback.internalPeriods) / std::max(1u, dev->playback.internalSampleRate);
    if (e->lastBlockNs_ && (double)(now - e->lastBlockNs_) > room) e->late_++;
    e->lastBlockNs_ = now;
    e->render(static_cast<float*>(out), frameCount);
    if (e->tap_) e->tap_(static_cast<const float*>(out), frameCount);
}

void AudioEngine::render(float* out, unsigned int frames) {
    for (unsigned int i = 0; i < frames * 2; i++) out[i] = 0.f;
    const int64_t blockNs = steadyNs(); // (before the mix: its cost varies, the block's request doesn't)
    std::lock_guard<std::mutex> lock(mutex_);
    const double startPos = (double)pos_ + frac_;
    const float period = (float)frames / sampleRate_;
    // One-shot sounds go on top of the song, after it is muffled.
    auto mixVoices = [&] {
        for (Voice& v : voices_)
            for (unsigned int i = 0; i + 1 < frames * 2 && v.pos + 1 < v.pcm->size() && v.level > 0.f; i += 2, v.pos += 2) {
                for (int c = 0; c < 2; c++) out[i + c] += (*v.pcm)[v.pos + c] * v.gain * v.level;
                v.level -= v.fall;
            }
        voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.pos + 1 >= v.pcm->size() || v.level <= 0.f; }),
                      voices_.end());
    };
    const bool hushed = !voices_.empty();
    if (held_ && holdK_ <= 0.f) { // held, faded out: silence, the song where it was
        publishClock(startPos / sampleRate_, blockNs, 0.f, period, gen_.load());
        if (++holdSilent_ >= 3) heldSilent_ = true;
        // (the menu's music on its way out as the hold began: gone too, not the rest of its fade over the song)
        if (bedTarget_ < bedGain_) bedGainNow_ = bedGain_ = bedTarget_;
        voices_.clear(); // (a one-shot faded out with the song is over: its rest must not come back with it)
        return;
    }
    holdSilent_ = 0;
    if (paused_) {
        publishClock(startPos / sampleRate_, blockNs, 0.f, period, gen_.load());
        mixVoices();
        if (muted_ || held_)
            for (unsigned int i = 0; i < frames * 2; i++) out[i] = 0.f;
        if (held_) holdK_ = 0.f; // (paused: no song to fade, silent at once)
        return;
    }

    const float fadeStep = 1.0f / (1.2f * sampleRate_);
    const float leaveStep = leaving_ > 0.f ? 1.f / (leaving_ * sampleRate_) : 0.f;
    auto mixTrack = [&](Track* t, uint64_t& pos, float& fade, bool fadingIn, float outStep) {
        if (!t) return;
        const uint64_t n = t->frames();
        for (unsigned int i = 0; i < frames && pos < n; i++, pos++) {
            fade = fadingIn ? std::min(1.f, fade + fadeStep) : std::max(0.f, fade - outStep);
            // Equal-power-ish curve.
            float g = std::sin(fade * 1.5707963f);
            out[i * 2] += t->pcm[pos * 2] * g;
            out[i * 2 + 1] += t->pcm[pos * 2 + 1] * g;
        }
    };
    const float target = speed_, glide = glide_;
    float speed = curSpeed_;
    if (glide <= 0.f) speed = target;
    const float glideStep = glide > 0.f ? 0.5f / (glide * sampleRate_) : 0.f;
    if ((speed == 1.f && target == 1.f && bendPos_ >= bendLen_) || !current_) mixTrack(current_.get(), pos_, fade_, leaving_ <= 0.f, leaveStep);
    else {
        // Slowed down: read between frames with linear interpolation.
        const Track* t = current_.get();
        const uint64_t n = t->frames();
        for (unsigned int i = 0; i < frames && pos_ < n; i++) {
            if (speed != target) speed = speed < target ? std::min(target, speed + glideStep) : std::max(target, speed - glideStep);
            fade_ = leaving_ > 0.f ? std::max(0.f, fade_ - leaveStep) : std::min(1.f, fade_ + fadeStep);
            float g = std::sin(fade_ * 1.5707963f), a = (float)frac_;
            uint64_t q = std::min(pos_ + 1, n - 1);
            out[i * 2] += (t->pcm[pos_ * 2] * (1 - a) + t->pcm[q * 2] * a) * g;
            out[i * 2 + 1] += (t->pcm[pos_ * 2 + 1] * (1 - a) + t->pcm[q * 2 + 1] * a) * g;
            float s = speed;
            if (bendPos_ < bendLen_) { // smooth bump: 0 -> depth -> 0
                s *= 1.f + bendDepth_ * std::sin(3.14159265f * (float)bendPos_ / (float)bendLen_);
                bendPos_++;
            }
            frac_ += s;
            while (frac_ >= 1.0) {
                frac_ -= 1.0;
                pos_++;
            }
        }
        if (pos_ >= n) speed = target;
    }
    curSpeed_ = speed;
    if (previous_) {
        mixTrack(previous_.get(), prevPos_, prevFade_, false, fadeStep);
        if (prevFade_ <= 0.f || prevPos_ >= previous_->frames()) previous_.reset();
    }
    atomicPos_ = pos_;
    {
        const double endPos = (double)pos_ + frac_;
        publishClock(endPos / sampleRate_, blockNs, current_ ? (float)((endPos - startPos) / frames) : 0.f, period, gen_.load());
    }
    applyMuffle(out, frames);
    {
        const float target = gainTarget_, glide = gainGlide_;
        if (gain_ != 1.f || target != 1.f) {
            const float step = glide > 0.f ? 1.f / (glide * sampleRate_) : 1.f;
            for (unsigned int i = 0; i < frames; i++) {
                gain_ = gain_ < target ? std::min(target, gain_ + step) : std::max(target, gain_ - step);
                out[i * 2] *= gain_;
                out[i * 2 + 1] *= gain_;
            }
        }
    }
    mixBed(out, frames); // after the muffle and the song's gain: the game over's sound never reaches the menu's music
    mixVoices();

    if (muted_)
        for (unsigned int i = 0; i < frames * 2; i++) out[i] = 0.f;
    // the hold's fade (out over 12 ms, 60 for a one-shot under way, a run's start in the menu; back in over 30 ms: no click)
    if (held_ || holdK_ < 1.f) {
        const float to = held_ ? 0.f : 1.f, step = 1.f / ((held_ ? hushed ? 0.06f : 0.012f : 0.03f) * sampleRate_);
        for (unsigned int i = 0; i < frames; i++) {
            holdK_ = holdK_ < to ? std::min(to, holdK_ + step) : std::max(to, holdK_ - step);
            out[i * 2] *= holdK_;
            out[i * 2 + 1] *= holdK_;
        }
    }
    // Soft clip safety, transparent below 0.9.
    for (unsigned int i = 0; i < frames * 2; i++) {
        float a = std::fabs(out[i]);
        if (a > 0.9f) out[i] = std::copysign(0.9f + 0.1f * std::tanh((a - 0.9f) * 10.f), out[i]);
    }
}

std::shared_ptr<std::vector<int16_t>> decodeAudio16(const std::string& path, uint32_t sampleRate) {
    ma_decoder_config cfg = ma_decoder_config_init(ma_format_s16, 2, sampleRate);
    ma_decoder dec;
    if (ma_decoder_init_file(path.c_str(), &cfg, &dec) != MA_SUCCESS) return nullptr;
    auto pcm = std::make_shared<std::vector<int16_t>>();
    ma_uint64 total = 0;
    if (ma_decoder_get_length_in_pcm_frames(&dec, &total) == MA_SUCCESS && total > 0) pcm->reserve((size_t)total * 2);
    std::vector<int16_t> chunk(4096 * 2);
    for (;;) {
        ma_uint64 got = 0;
        ma_decoder_read_pcm_frames(&dec, chunk.data(), 4096, &got);
        if (got == 0) break;
        pcm->insert(pcm->end(), chunk.begin(), chunk.begin() + got * 2);
    }
    ma_decoder_uninit(&dec);
    return pcm->empty() ? nullptr : pcm;
}
