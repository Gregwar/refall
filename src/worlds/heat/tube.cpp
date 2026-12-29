// HEAT's drop, the lava tube (see tube.hpp).
#include "universes/heat/tube.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>

#include "layout.hpp"
#include "universes/heat/tube_shaders.hpp"

namespace {

namespace shaders = heat_tube_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set4f;

GLuint build(const char* fs, const char* name) {
    std::string s = fs;
    const std::string tag = "//COMMON";
    s.replace(s.find(tag), tag.size(), shaders::COMMON);
    return ugl::program(ugl::FULLSCREEN_VS, s.c_str(), name);
}

} // namespace

void HeatTube::init() {
    progTube_ = build(shaders::TUBE_FS, "heat tube");
    progLay_ = build(shaders::LAY_FS, "heat tube lay");
}

void HeatTube::resize(int width, int height, vec2 viewC, vec2 viewH) {
    width_ = width;
    height_ = height;
    viewC_ = viewC;
    viewH_ = viewH;
    scene_.create(width, height, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
}

void HeatTube::destroy() {
    scene_.destroy();
    for (GLuint p : {progTube_, progLay_})
        if (p) glDeleteProgram(p);
}

void HeatTube::hit(uint64_t seed) {
    on_ = rebase_ = true;
    amt_ = 1.f;
    t_ = clock_ = 0.f;
    seed_ = seed;
}

void HeatTube::update(const MusicState& music, float dt) {
    if (amt_ <= 0.f) return;
    bps_ = std::max(0.5f, music.bpm / 60.f);
    if (rebase_ || (music.hasSong && music.beat < beat0_ - 1.0)) {
        beat0_ = std::floor(music.beat + 0.5);
        rebase_ = false;
    } else {
        t_ += dt;
    }
    clock_ += dt * bps_;
    beat_ = std::max(0.0, music.hasSong ? music.beat - beat0_ : (double)clock_);
    if (!on_) amt_ = std::max(0.f, amt_ - dt / 1.1f);
}

void HeatTube::common(GLuint p) {
    glUseProgram(p);
    set4f(p, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set4f(p, "uClock", t_, (float)beat_, bps_, amt_);
    set1f(p, "uSeed", (float)(seed_ % 1000) * 0.137f);
}

void HeatTube::render(const ugl::Target& temp, float well) {
    if (amt_ <= 0.f) return;
    scene_.bind();
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    common(progTube_);
    ugl::drawFullscreen();
    temp.bind();
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    common(progLay_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene_.tex);
    set1i(progLay_, "uScene", 0);
    set1f(progLay_, "uWell", well);
    set1f(progLay_, "uPx", 2.f * viewH_.y / height_);
    const float box[16] = {layout::HOLD_CENTER.x, layout::HOLD_CENTER.y, 1.42f, 1.31f,
                           layout::nextCenter(0).x, layout::nextCenter(0).y, 1.42f, 1.31f,
                           layout::nextCenter(1).x, layout::nextCenter(1).y, 1.42f, 1.31f,
                           layout::nextCenter(2).x, layout::nextCenter(2).y, 1.42f, 1.31f};
    glUniform4fv(ugl::U(progLay_, "uBox"), 4, box);
    float quiet[8];
    std::memcpy(quiet, layout::LEFT_COLUMN, sizeof(layout::LEFT_COLUMN));
    std::memcpy(quiet + 4, layout::RIGHT_COLUMN, sizeof(layout::RIGHT_COLUMN));
    glUniform4fv(ugl::U(progLay_, "uQuiet"), 2, quiet);
    ugl::drawFullscreen();
    glDisable(GL_BLEND);
}
