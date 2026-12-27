#include "goalline.hpp"

#include <algorithm>
#include <cmath>

#include "ugl.hpp"

namespace {
const char* FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec2 uRes;
uniform vec4 uLine;  // its ends' x, its y, the well's ends' distance to them
uniform vec3 uDot;   // a dot's radius, from a dot to the next, the rim's width
uniform float uAlpha, uWon, uLit; // uLit: how much of it is lit, from the middle
void main() {
    vec2 p = vUv * uRes;
    float half_ = 0.5 * (uLine.y - uLine.x), mid = 0.5 * (uLine.x + uLine.y), x = p.x - mid, y = p.y - uLine.z;
    // dots, one in the middle of each half column, up to the ends
    float at = (floor(x / uDot.y) + 0.5) * uDot.y;
    float d = abs(at) <= half_ ? length(vec2(x - at, y)) : 1e4;
    float on = 1.0 - smoothstep(uLit * half_ * 1.1 - uDot.y, uLit * half_ * 1.1, abs(x)); // (lit so far)
    float r = uDot.x * (1.0 + 0.35 * on);
    float dot_ = 1.0 - smoothstep(r - 0.6, r + 0.6, d);
    float rim = 1.0 - smoothstep(r + 0.2 * uDot.z, r + uDot.z + 0.6, d);
    // won: a line of light joins them, with a glow
    float bar = on * (1.0 - smoothstep(half_ - 2.0, half_ + 2.0, abs(x)));
    float core = bar * (1.0 - smoothstep(0.45 * uDot.x, 0.45 * uDot.x + 1.2, abs(y)));
    float glow = uWon * bar * exp(-abs(y) / (3.6 * uDot.x));
    vec3 pale = vec3(0.98, 0.97, 0.94), gold = vec3(1.0, 0.81, 0.42);
    vec3 c = vec3(0.05, 0.05, 0.08);
    float a = 0.62 * rim;
    c = mix(c, gold, clamp(glow / max(a + glow, 1e-4), 0.0, 1.0));
    a = max(a, 0.75 * glow);
    float ink = max(dot_, core);
    c = mix(c, mix(pale, mix(gold, vec3(1.0, 0.95, 0.8), 0.45), on), ink);
    a = max(a, ink) * uAlpha;
    frag = vec4(c * a, a);
}
)";
} // namespace

GoalLine::~GoalLine() { if (prog_) glDeleteProgram(prog_); }

void GoalLine::make() {
    if (!prog_) prog_ = ugl::program(ugl::FULLSCREEN_VS, FS, "goal line");
}

void GoalLine::draw(vec2 a, vec2 b, float cell, float alpha, float won, int w, int h) {
    if (alpha <= 0.002f || b.x <= a.x) return;
    make();
    const float k = std::max(0.f, won), out = 0.55f * cell, r = std::max(1.6f, 0.075f * cell);
    const float x0 = a.x - out, x1 = b.x + out, y = (float)h - 0.5f * (a.y + b.y);
    const float glow = won >= 0.f ? smoothstepf(0.f, 0.25f, k) * (1.f - 0.45f * smoothstepf(0.5f, 1.4f, k)) : 0.f, pad = 24.f * r;
    const int sx0 = std::max(0, (int)(x0 - pad)), sx1 = std::min(w, (int)(x1 + pad)), sy0 = std::max(0, (int)(y - pad)), sy1 = std::min(h, (int)(y + pad));
    if (sx1 <= sx0 || sy1 <= sy0) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w, h);
    glEnable(GL_SCISSOR_TEST);
    glScissor(sx0, sy0, sx1 - sx0, sy1 - sy0);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(prog_);
    ugl::set2f(prog_, "uRes", (float)w, (float)h);
    ugl::set4f(prog_, "uLine", x0, x1, y, out);
    ugl::set3f(prog_, "uDot", vec3(r, 0.5f * cell, std::max(1.f, 0.5f * r)));
    ugl::set1f(prog_, "uAlpha", alpha);
    ugl::set1f(prog_, "uWon", glow);
    ugl::set1f(prog_, "uLit", won >= 0.f ? smoothstepf(0.f, 0.45f, k) : 0.f);
    ugl::drawFullscreen();
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
}
