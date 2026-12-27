#pragma once
// SMOKE's drop, a COLOR ORGAN: every row of the well throws its light out through the smoke, on both sides: a row that holds
// blocks a broad beam in the color of its outermost ones, the falling piece's rows its own as it comes down, an empty row
// a faint grey one. The fans swing on every beat, a crest of light running outward along them, and open or close on each
// bar. One more pass over the smoke's reduced buffer, its light added to the stage, nothing drawn where the well stands;
// the lamp's own beam dims under it, so the stage's brightness hardly moves.
#include <algorithm>
#include <cmath>
#include <vector>

#include "layout.hpp"
#include "mathutil.hpp"
#include "ugl.hpp"
#include "universe.hpp"

namespace smoke_organ {

inline const char* ORGAN = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler3D uVol;
uniform vec4 uView, uWell;
uniform vec3 uEye;
uniform float uOn, uTime, uSeed;
// thin curling sheets, 0..1
float sheets(vec3 q) {
    vec4 a = textureLod(uVol, q, 0.0);
    float g = textureLod(uVol, q * 2.3 + (a.gba - 0.5) * 0.5, 0.0).g;
    float s = 1.0 - abs(g * 2.0 - 1.0);
    s *= s;
    return s * s * smoothstep(0.36, 0.62, a.r);
}
// the ray through this pixel (the well's plane stays where the layout puts it); false behind the well
bool ray(out vec3 d, out float j) {
    vec2 xy = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec2 q = abs(xy - (uWell.xy + uWell.zw) * 0.5) - (uWell.zw - uWell.xy) * 0.5;
    d = normalize(vec3(xy, 0.0) - uEye);
    j = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)) + uSeed)); // (neighbours spread evenly: the blur over them leaves no grain)
    return max(q.x, q.y) > -0.4;
}
uniform sampler2D uRows;   // the rows' colors, bottom to top: the left side, the right side
uniform float uFar, uAim;  // how far behind the well's edge the fans start, their middle height
uniform float uReach;      // how far the light has got (the hit)
uniform float uBeat;
void main() {
    vec3 d; float j;
    if (!ray(d, j)) { frag = vec4(0.0, 0.0, 0.0, 1.0); return; }
    vec3 acc = vec3(0.0);
    const int N = 26;
    for (int i = 0; i < N; i++) {
        float z = 5.0 - (float(i) + j) * 0.7;
        vec3 p = uEye + d * ((z - uEye.z) / d.z);
        float side = p.x < 0.0 ? -1.0 : 1.0, x = abs(p.x) - uWell.z;
        if (x < 0.0) continue;
        // back along the light to the well's edge: which row it left through
        float k = uFar / (x + uFar);
        float yr = (uAim + (p.y - uAim) * k - (uWell.y + 0.2)) ;
        float zr = z * k;
        if (yr < 0.0 || yr > 20.0) continue;
        vec4 row = texelFetch(uRows, ivec2(side < 0.0 ? 0 : 1, int(yr)), 0);
        float f = fract(yr), soft = 0.06 + 0.012 * x;
        float cut = 0.04 + 0.27 * row.a, slit = smoothstep(cut, cut + soft, f) * smoothstep(1.0 - cut, 1.0 - cut - soft, f);
        slit *= 1.0 - smoothstep(1.6, 2.6, abs(zr));
        float sm = 0.06 + 6.5 * sheets(p * vec3(0.03, 0.036, 0.03) + vec3(-side * uTime * 0.05, -uTime * 0.03, uSeed));
        // a crest runs outward along the beams from every beat
        float w = fract(uBeat - x * 0.045);
        float crest = 0.62 + 0.75 * w * w * w * smoothstep(1.0, 0.94, w);
        float reach = 1.0 - smoothstep(uReach - 3.0, uReach, x);
        acc += row.rgb * slit * sm * crest * reach / (1.0 + 0.03 * x);
    }
    frag = vec4(acc * uOn * 0.2 * 16.0 / float(N), 1.0);
}
)";

// Over the stage at full resolution: softly upsampled, cut at the well's edge, a little darker under the HUD's columns.
inline const char* OVER = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uTexel;
uniform vec4 uView, uWell;
uniform float uPx;
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    vec2 q = abs(p - (uWell.xy + uWell.zw) * 0.5) - (uWell.zw - uWell.xy) * 0.5;
    float out1 = smoothstep(0.5, 2.0, max(q.x, q.y) / uPx);
    vec3 c = texture(uTex, vUv).rgb * 0.28;
    for (int i = 0; i < 6; i++) {
        float a = float(i) * 1.0472 + 0.3;
        c += texture(uTex, vUv + uTexel * vec2(cos(a), sin(a)) * (i % 2 == 0 ? 0.9 : 1.6)).rgb * 0.12;
    }
    float foot = smoothstep(-13.0, -16.0, p.x) * smoothstep(9.0, 10.6, abs(p.y));
    float hud = exp(-pow((abs(p.x) - 8.6) / 1.9, 2.0)) * smoothstep(-9.5, -6.5, p.y) * step(uWell.x, 100.0);
    c *= 1.0 - 0.6 * max(hud, foot);
    frag = vec4(c * out1, 0.0);
}
)";

// The drop's time: its envelope (in within a tenth of a second, out over one) and its beats counted from its first.
struct Clock {
    bool on = false;
    float age = 99.f, out = 99.f, k = 0.f, from = 0.f, beat = 0.f;
    double beat0 = 0.0;
    int n() const { return (int)beat; }
    float phase() const { return beat - std::floor(beat); }
    void step(bool want, double songBeat, float dt) {
        if (want && !on) { age = 0.f; beat0 = std::round(songBeat); from = k; beat = 0.f; }
        if (!want && on) { out = 0.f; from = k; }
        on = want;
        age += dt;
        out += dt;
        if (on || k > 0.f) beat = std::max(beat, (float)(songBeat - beat0));
        if (on) { const float u = 1.f - std::min(1.f, age / 0.1f); k = std::max(from, 1.f - u * u); }
        else { const float u = std::min(1.f, out / 1.1f); k = u >= 1.f ? 0.f : std::min(k, from * (1.f - u * u * (3.f - 2.f * u))); }
    }
};

struct Look { vec3 piece[7]; float on; vec2 viewC, viewH; float eye; vec4 well; float seed; };

class Organ {
public:
    Clock clock;

    bool init() {
        prog_ = ugl::program(ugl::FULLSCREEN_VS, ORGAN, "smoke organ");
        over_ = ugl::program(ugl::FULLSCREEN_VS, OVER, "smoke organ over");
        glGenTextures(1, &rows_);
        glBindTexture(GL_TEXTURE_2D, rows_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, 2, ROWS, 0, GL_RGBA, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindTexture(GL_TEXTURE_2D, 0);
        return prog_ != 0;
    }
    void destroy() {
        if (prog_) glDeleteProgram(prog_);
        if (over_) glDeleteProgram(over_);
        t_.destroy();
        if (rows_) glDeleteTextures(1, &rows_);
    }
    // What is left of the lamp's own beam under it.
    float lamp() const { return lerpf(1.f, 0.22f, clock.k); }
    void step(const MusicState& m, float dt) {
        clock.step(m.inDrop && m.hasSong, m.beat, dt);
        spb_ = 60.f / std::max(40.f, m.bpm);
        time_ += dt;
    }
    void resize(int w, int h) { t_.create(w, h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT); }
    // Into `fbo` (the stage, w x h), over what it holds.
    void draw(const Look& l, const Game& g, bool bare, GLuint vol, GLuint fbo, int w, int h) {
        if (clock.k * l.on <= 0.001f) return;
        t_.bind();
        glDisable(GL_BLEND);
        glUseProgram(prog_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_3D, vol);
        ugl::set1i(prog_, "uVol", 0);
        ugl::set4f(prog_, "uView", l.viewC.x, l.viewC.y, l.viewH.x, l.viewH.y);
        ugl::set4f(prog_, "uWell", l.well.x, l.well.y, l.well.z, l.well.w);
        ugl::set3f(prog_, "uEye", vec3(l.viewC.x, l.viewC.y, l.eye));
        ugl::set1f(prog_, "uOn", clock.k);
        ugl::set1f(prog_, "uTime", time_);
        ugl::set1f(prog_, "uSeed", l.seed);
        rows(l, g, bare);
        ugl::drawFullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glViewport(0, 0, w, h);
        glUseProgram(over_);
        glBindTexture(GL_TEXTURE_2D, t_.tex);
        ugl::set1i(over_, "uTex", 0);
        ugl::set2f(over_, "uTexel", 1.f / t_.w, 1.f / t_.h);
        ugl::set4f(over_, "uView", l.viewC.x, l.viewC.y, l.viewH.x, l.viewH.y);
        ugl::set4f(over_, "uWell", l.well.x, l.well.y, l.well.z, l.well.w);
        ugl::set1f(over_, "uPx", 2.f * l.viewH.y / h);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        ugl::drawFullscreen();
        glDisable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    }

private:
    static constexpr int ROWS = 20;
    static constexpr float GREY = 0.038f; // an empty row's light (a full one's: 0.24)
    GLuint prog_ = 0, over_ = 0, rows_ = 0;
    ugl::Target t_;
    float spb_ = 0.5f, time_ = 0.f, rowT_ = 0.f;
    float row_[ROWS * 2 * 4] = {}; // the rows' colors as shown

    // The rows' light: each side takes the colors of its nearest blocks, the falling piece throws its own as it comes down;
    // an empty row throws a faint grey beam, the same for all: the color comes from the blocks alone.
    void rows(const Look& l, const Game& g, bool bare) {
        float px[ROWS * 2 * 4] = {};
        const float ease = 1.f - std::exp(-(time_ - rowT_) * 11.f);
        rowT_ = time_;
        for (int r = 0; r < ROWS && !bare; r++) {
            const int y = Game::H - 1 - r;
            for (int s = 0; s < 2; s++) {
                vec3 c(0.f);
                float w = 0.f, thin = 0.f;
                for (int i = 0; i < Game::W; i++) {
                    const int x = s ? Game::W - 1 - i : i, type = y >= 0 ? g.cell(x, y).type : -1;
                    if (type < 0) continue;
                    const float k = std::exp(-1.8f * i);
                    c = c + l.piece[type] * k;
                    w += k;
                }
                if (w > 0.f) c = c * (1.f / w);
                else { c = vec3(1.f, 0.97f, 0.93f); thin = 1.f; }
                if (g.hasPiece()) {
                    int cells[4][2];
                    g.pieceCells(g.piece(), cells);
                    for (auto& q : cells)
                        if (q[1] == y) { c = l.piece[g.piece().type] * 1.5f; thin = 0.f; break; }
                }
                float* p = px + (r * 2 + s) * 4;
                // (the pale and the deep colors as bright as each other)
                const float lum = 0.3f * c.x + 0.5f * c.y + 0.2f * c.z, lit = thin > 0.f ? GREY : 0.24f;
                c = c * (lit / std::max(lum, 0.03f));
                // (eased: a new piece must not switch the whole fan's colors at once)
                const float to[4] = {c.x * l.on, c.y * l.on, c.z * l.on, thin};
                float* e = row_ + (r * 2 + s) * 4;
                for (int i = 0; i < 4; i++) p[i] = e[i] = clock.age < 0.05f ? to[i] : e[i] + (to[i] - e[i]) * ease;
            }
        }
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, rows_);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 2, ROWS, GL_RGBA, GL_FLOAT, px);
        glActiveTexture(GL_TEXTURE0);
        ugl::set1i(prog_, "uRows", 1);
        // the fans swing on the beat, open and close on the bar
        const int n = clock.n();
        const float u = std::min(1.f, clock.phase() * spb_ / 0.22f), e = 1.f - (1.f - u) * (1.f - u) * (1.f - u);
        const float AIM[4] = {-6.f, 2.f, -8.f, -1.f}, FAR[2] = {9.f, 24.f};
        ugl::set1f(prog_, "uAim", lerpf(AIM[(n + 3) % 4], AIM[n % 4], e));
        ugl::set1f(prog_, "uFar", lerpf(FAR[(std::max(0, n - 1) / 4) % 2], FAR[(n / 4) % 2], e));
        ugl::set1f(prog_, "uBeat", clock.beat);
        ugl::set1f(prog_, "uReach", clock.age * 190.f);
    }
};

} // namespace smoke_organ
