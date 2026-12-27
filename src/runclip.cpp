#include "runclip.hpp"

#include <cstdlib>
#include <filesystem>
#include <fstream>

#include <glad/gl.h>

#include "platform.hpp"

static std::string ffmpeg() {
    return std::getenv("REFALL_FFMPEG") ? std::getenv("REFALL_FFMPEG") : platform::findExecutable("ffmpeg");
}

void RunClip::frame(int w, int h, AudioEngine& audio, bool gpuEncoder) {
    if (!on() || (pipe_ && (w != w_ || h != h_))) return;
    if (!pipe_) {
        const std::string ff = ffmpeg();
        if (ff.empty()) { std::fprintf(stderr, "[clip] ffmpeg not found\n"); path_.clear(); return; }
        w_ = w;
        h_ = h;
        char spec[160];
        std::snprintf(spec, sizeof(spec), " -y -loglevel error -f rawvideo -pix_fmt rgb24 -s %dx%d -r 60 -i - ", w, h);
        pipe_ = platform::openWrite(platform::quoteArg(ff) + spec + "-vf vflip " +
                                    (gpuEncoder ? "-c:v h264_nvenc -preset p5 -rc vbr -cq 21 -b:v 0" : "-c:v libx264 -preset medium -crf 19") +
                                    " -pix_fmt yuv420p " + platform::quoteArg(path_));
        if (!pipe_) { std::fprintf(stderr, "[clip] could not start ffmpeg\n"); path_.clear(); return; }
    }
    px_.resize((size_t)w * h * 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, px_.data());
    std::fwrite(px_.data(), 1, px_.size(), pipe_);
    rate_ = audio.sampleRate();
    const unsigned n = rate_ / 60;
    sound_.resize(sound_.size() + n * 2);
    audio.renderOffline(sound_.data() + sound_.size() - n * 2, n);
}

bool RunClip::close() {
    if (!pipe_) return false;
    int rc = platform::closeRead(pipe_);
    pipe_ = nullptr;
    if (rc == 0) {
        const std::string raw = path_ + ".f32", mixed = path_ + ".sound.mp4";
        std::ofstream(raw, std::ios::binary).write((const char*)sound_.data(), (std::streamsize)(sound_.size() * sizeof(float)));
        char spec[80];
        std::snprintf(spec, sizeof(spec), " -f f32le -ar %u -ac 2 -i ", rate_);
        FILE* mux = platform::openWrite(platform::quoteArg(ffmpeg()) + " -y -loglevel error -i " + platform::quoteArg(path_) + spec + platform::quoteArg(raw) +
                                        " -c:v copy -c:a aac -b:a 192k -movflags +faststart " + platform::quoteArg(mixed));
        rc = mux ? platform::closeRead(mux) : 1;
        std::error_code ec;
        if (rc == 0) std::filesystem::rename(mixed, path_, ec);
        std::filesystem::remove(raw, ec);
    }
    std::printf("[clip] %s %s (%.1f s)\n", rc == 0 ? "wrote" : "FAILED", path_.c_str(), (double)sound_.size() / 2.0 / rate_);
    path_.clear();
    return rc == 0;
}
