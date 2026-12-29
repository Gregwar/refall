#include "clearedword.hpp"

#include <algorithm>
#include <cmath>

#include "layout.hpp"
#include "ugl.hpp"

namespace {
using F = Painter::Font;
const char WORD[] = "CLEARED";
constexpr int LETTERS = 7;
constexpr float WIDE = 0.88f, TALL = 0.4f;   // of the screen: the word's width; the most of its height the band may take
constexpr float EACH = 0.10f, OPENS = 0.22f; // seconds from a letter to the next, and for one to come
constexpr float LEAVES = 1.3f, LEAVES_LEAST = 1.f, SEEN_LEAST = 1.85f; // how long they take to leave, and how long after the game stops at least
constexpr float SKIP_FROM = 0.7f;            // (a key pressed for the game would end it at once)

const char* VS = R"(#version 330 core
layout(location = 0) in vec4 aPos; // pixels from the top left; the letter's texture
uniform vec2 uRes;
out vec2 vUv;
void main() {
    vUv = aPos.zw;
    gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0);
}
)";
// A letter with the picture in it. On the black it must read whatever is there: a dark picture is lifted as a whole (uGamma, from
// how light it is), and nothing goes under uFloor; what is light already is left as it is.
const char* FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uLetter, uPic;
uniform vec2 uAt; // the copied band's corner
uniform float uGamma, uFloor, uAlpha;
void main() {
    vec2 q = fwidth(vUv) * vec2(textureSize(uLetter, 0));
    float a = clamp((texture(uLetter, vUv).r - 0.5) * clamp(1.0 / max(max(q.x, q.y), 1e-3), 1.0, 8.0) + 0.5, 0.0, 1.0) * uAlpha;
    vec3 c = texelFetch(uPic, ivec2(gl_FragCoord.xy - uAt), 0).rgb;
    float l = max(dot(c, vec3(0.2126, 0.7152, 0.0722)), 0.004);
    float want = pow(pow(l, 3.0 * uGamma) + uFloor * uFloor * uFloor, 1.0 / 3.0);
    float gain = min(want / l, 3.0); // (in its own colors as far as they go, the rest a pale grey)
    c = c * gain + vec3(0.97, 0.98, 1.04) * max(want - l * gain, 0.0);
    frag = vec4(min(c, 1.0) * a, a);
}
)";

float ease(float a, float b, float t) { return smoothstepf(a, b, t); }
} // namespace

ClearedWord::~ClearedWord() {
    if (pic_) glDeleteTextures(1, &pic_);
    if (prog_) glDeleteProgram(prog_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
}

void ClearedWord::prepare(Painter& p, int w, int h) {
    if (!prog_) {
        prog_ = ugl::program(VS, FS, "cleared word");
        glGenVertexArrays(1, &vao_);
        glGenBuffers(1, &vbo_);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
        glBindVertexArray(0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    room(w, h);
    // one drawn whole: its letters are made, and the drivers finish their programs at the first draw
    start(4.f, 0.5f, 0.f, 0.5f * (float)h, "LEVEL 0123456789 THE VOYAGE");
    draw(p, first_ + 1.f, w, h);
    stop();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);
}

void ClearedWord::room(int w, int h) {
    if (!prog_ || w <= 0 || h <= 0 || (pw_ == w && ph_ == (int)std::ceil(TALL * h))) return;
    pw_ = w;
    ph_ = (int)std::ceil(TALL * h);
    if (!pic_) glGenTextures(1, &pic_);
    glBindTexture(GL_TEXTURE_2D, pic_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, pw_, ph_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);
}

void ClearedWord::start(float left, float beat, float next, float stack, const std::string& line) {
    on_ = true;
    skipped_ = false;
    line_ = line;
    stack_ = stack;
    while (beat > 0.56f) beat *= 0.5f;
    first_ = std::fmod(std::max(0.f, next), beat);
    if (first_ < 0.06f) first_ += beat;
    // black as the song ends; a game stopped late (a line clearing) puts that off a little, for the word to be read
    leave_ = std::max(SEEN_LEAST, left - LEAVES - 0.1f);
    end_ = std::max(leave_ + LEAVES_LEAST, left - 0.1f);
}

bool ClearedWord::skip(float t) {
    if (!on_ || skipped_ || t < SKIP_FROM || t >= leave_) return false;
    leave_ = t;
    end_ = t + LEAVES_LEAST;
    return skipped_ = true;
}

float ClearedWord::hud(float t) const { return 1.f - ease(0.f, 0.3f, t); }

vec4 ClearedWord::box(int w, int h) const {
    const float mid = std::clamp(stack_, 0.42f * h, 0.66f * h), half = std::min(0.075f * w, 0.5f * TALL * h);
    return {0.5f * (1.f - WIDE) * w, mid - half, 0.5f * (1.f + WIDE) * w, mid + half};
}

ClearedWord::Place ClearedWord::place(Painter& p, float t, int w, int h) const {
    // (it settles from a little larger)
    const float near = 1.f - std::clamp((t - first_) / 1.6f, 0.f, 1.f);
    const float whole = std::min(WIDE * w / p.width(F::JOSEFIN_BOLD, WORD, 1.f), 0.8f * TALL * h / p.capHeight(F::JOSEFIN_BOLD, 1.f)); // (a very wide screen: by its height)
    const float size = whole * (1.f + 0.05f * near * near * near);
    const float cap = p.capHeight(F::JOSEFIN_BOLD, size), mid = std::clamp(stack_, 0.42f * h, 0.66f * h);
    return {0.5f * (w - p.width(F::JOSEFIN_BOLD, WORD, size)), mid + 0.5f * cap, size, cap};
}

void ClearedWord::draw(Painter& p, float t, int w, int h) {
    if (!on_ || !prog_ || pw_ != w) return;
    const Place at = place(p, t, w, h);
    const float cover = 0.8f * ease(first_ - 0.05f, first_ + 0.35f, t) + 0.2f * ease(first_ + 0.9f, leave_ - 0.1f, t);
    const bool shown = cover > 0.f && !done(t);
    const int bandY = std::max(0, (int)(h - at.base - 0.5f * ((float)ph_ - at.cap)));
    if (shown) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, pic_);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, bandY, pw_, std::min(ph_, h - bandY));
    }
    p.begin(w, h);
    if (cover > 0.f) p.rrect(-4.f, -4.f, w + 8.f, h + 8.f, 0.f, Col{0.f, 0.f, 0.f, t >= leave_ ? 1.f : cover});
    if (shown) {
        struct { GLuint tex; float open; } letters[LETTERS];
        float v[LETTERS * 6][4], x = at.x;
        const float each = (end_ - 0.4f - leave_) / (LETTERS - 1);
        for (int i = 0; i < LETTERS; i++) {
            const Painter::BigGlyph& g = p.bigGlyph(F::JOSEFIN_BOLD, WORD[i]);
            const float in = first_ + EACH * i, out = leave_ + each * i;
            letters[i] = {g.tex, ease(in, in + OPENS, t) * (1.f - ease(out, out + 0.3f, t))};
            const float x0 = x + g.x0 * at.size, x1 = x + g.x1 * at.size, y0 = at.base + g.y0 * at.size, y1 = at.base + g.y1 * at.size;
            const float q[6][4] = {{x0, y0, 0, 0}, {x1, y0, 1, 0}, {x1, y1, 1, 1}, {x0, y0, 0, 0}, {x1, y1, 1, 1}, {x0, y1, 0, 1}};
            std::copy(&q[0][0], &q[0][0] + 24, &v[i * 6][0]);
            x += p.width(F::JOSEFIN_BOLD, std::string(1, WORD[i]), at.size);
        }
        p.beginCustom();
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(prog_);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, pic_);
        glActiveTexture(GL_TEXTURE0);
        ugl::set1i(prog_, "uLetter", 0);
        ugl::set1i(prog_, "uPic", 1);
        ugl::set2f(prog_, "uRes", (float)w, (float)h);
        ugl::set2f(prog_, "uAt", 0.f, (float)bandY);
        const float dark = 1.f - ease(0.1f, 0.45f, light_);
        ugl::set1f(prog_, "uGamma", 1.f - 0.55f * dark);
        ugl::set1f(prog_, "uFloor", 0.42f + 0.08f * dark);
        glBindVertexArray(vao_);
        glBindBuffer(GL_ARRAY_BUFFER, vbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(v), v, GL_STREAM_DRAW);
        for (int i = 0; i < LETTERS; i++) {
            if (letters[i].open <= 0.f) continue;
            glBindTexture(GL_TEXTURE_2D, letters[i].tex);
            ugl::set1f(prog_, "uAlpha", letters[i].open);
            glDrawArrays(GL_TRIANGLES, i * 6, 6);
        }
        glBindVertexArray(0);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, 0);
        glActiveTexture(GL_TEXTURE0);
        p.endCustom();
        const float a = ease(first_ + 0.5f, first_ + 0.9f, t) * (1.f - ease(leave_, leave_ + 0.4f, t));
        const float em = std::max(0.034f * std::min((float)h, 1.4f * w), 12.f * std::max(layout::touchPx, layout::renderShare));
        p.text(F::JOSEFIN, line_, 0.5f * w, at.base + 0.07f * at.size + 2.1f * em, em, Col{0.97f, 0.96f, 0.93f, a}, 0, 0.5f);
    }
    p.end();
}
