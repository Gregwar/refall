#pragma once
// TOPOGRAPHY's drop, CUT PAPER: every contour interval is a sheet of coloured card, and on the drop's first beat the
// twelve sheets leave the table toward the viewer, a stepped amphitheatre round the well, casting their shadows on one
// another; a hop runs up through them on every beat, and on each bar the pile rises higher and twists the other way.
// It covers the whole view but the well (its window on the usual map, neat line and ticks), over the map's pass: the
// pieces, the ghost and the HUD are drawn after it. The map goes on under it, untouched.
#include <algorithm>
#include <cmath>
#include <vector>

#include "ugl.hpp"
#include "universes/topography/topography.hpp"

namespace topography_sheets {

// The card's colors, from the deepest to the highest (sRGB), and the shade of the land in shadow, per variant.
struct Ramp { unsigned c[5], shade; };
inline const Ramp RAMPS[] = {
    {{0x3f86bd, 0x86c0dc, 0xb7dba8, 0xf3d18c, 0xfffaf0}, 0x24466e}, // SWISS
    {{0x0b151b, 0x0f3440, 0x1c6470, 0x5a5f9c, 0xc79fb8}, 0x030506}, // NIGHT SURVEY
    {{0x4c90d8, 0x8fc4ee, 0xa8d08c, 0xf2cd80, 0xe98c5c}, 0x1f3f63}, // QUADRANGLE
    {{0x84888b, 0xa8acae, 0xc6c9ca, 0xdededd, 0xffffff}, 0x2a2c2e}, // GRAPHITE
    {{0x4180c0, 0x6aa8dc, 0xa3cdec, 0xdcedf8, 0xffffff}, 0x1d3c6b}, // GLACIER
    {{0x071a30, 0x0e3258, 0x1f5f96, 0x5b9fd4, 0xcfe6f8}, 0x030d1a}, // CYANOTYPE
    {{0x0b0806, 0x2c1c0c, 0x6a471c, 0xb0823a, 0xf0d08a}, 0x030202}, // LACQUER
};

inline const char* SHEETS_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uField;
uniform vec4 uGrid;      // x0, y0, 1 / spacing (board units)
uniform vec4 uView;      // center, half extents (board units)
uniform vec2 uRes;
uniform float uLineW;
uniform vec3 uPaper, uIndex, uShadeCol;
uniform vec3 uRamp[5];
uniform float uDark, uAmt, uIn;
uniform float uBridge;
uniform vec3 uBridgeCol;
uniform vec4 uHud[40];
uniform int uHudN;

vec4 cubicW(float v) {
    vec4 n = vec4(1.0, 2.0, 3.0, 4.0) - v;
    vec4 s = n * n * n;
    float x = s.x, y = s.y - 4.0 * s.x, z = s.z - 4.0 * s.y + 6.0 * s.x;
    return vec4(x, y, z, 6.0 - x - y - z) * (1.0 / 6.0);
}
float bspline(sampler2D t, vec2 tc) { // texel coordinates
    vec2 size = vec2(textureSize(t, 0));
    tc -= 0.5;
    vec2 f = fract(tc);
    tc -= f;
    vec4 xc = cubicW(f.x), yc = cubicW(f.y);
    vec4 c = tc.xxyy + vec2(-0.5, 1.5).xyxy;
    vec4 s = vec4(xc.xz + xc.yw, yc.xz + yc.yw);
    vec4 o = (c + vec4(xc.yw, yc.yw) / s) / size.xxyy;
    float sx = s.x / (s.x + s.y), sy = s.z / (s.z + s.w);
    return mix(mix(textureLod(t, o.yw, 0.0).r, textureLod(t, o.xw, 0.0).r, sx),
               mix(textureLod(t, o.yz, 0.0).r, textureLod(t, o.xz, 0.0).r, sx), sy);
}
float land(vec2 w) { return bspline(uField, (w - uGrid.xy) * uGrid.z + 0.5); }
float landRough(vec2 w) { return textureLod(uField, ((w - uGrid.xy) * uGrid.z + 0.5) / vec2(textureSize(uField, 0)), 0.0).r; }
float stroke(float d, float w) { return 1.0 - smoothstep(w * 0.5 - 0.5, w * 0.5 + 0.5, d); }
vec3 rampAt(float x) {
    x = clamp(x, 0.0, 1.0) * 4.0;
    vec3 c = mix(uRamp[0], uRamp[1], clamp(x, 0.0, 1.0));
    c = mix(c, uRamp[2], clamp(x - 1.0, 0.0, 1.0));
    c = mix(c, uRamp[3], clamp(x - 2.0, 0.0, 1.0));
    return mix(c, uRamp[4], clamp(x - 3.0, 0.0, 1.0));
}
// the distance to the well's window (its neat line and ticks kept)
float wellD(vec2 w) {
    vec2 q = abs(w) - vec2(5.38, 10.38);
    return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0);
}
// the pass's color over the map: outside the well's window, a thin frame round it
vec4 finish(vec3 col, vec2 w, float amt) {
    float px = 2.0 * uView.w / uRes.y;
    float d = wellD(w) / px;
    float edge = stroke(abs(d - 1.0), max(uLineW * 1.6, 1.2));
    col = mix(col, uIndex, edge);
    col = mix(col, uBridgeCol, uBridge);
    return vec4(col, clamp(d + 0.5, 0.0, 1.0) * amt);
}
// behind the HUD's lines and the previews
float hudAt() {
    vec2 pix = vec2(gl_FragCoord.x, uRes.y - gl_FragCoord.y);
    float hud = 0.0;
    for (int i = 0; i < uHudN; i++) {
        vec4 r = uHud[i];
        vec2 dd = max(r.xy - pix, pix - r.zw);
        float k = length(max(dd, 0.0)) + min(max(dd.x, dd.y), 0.0);
        hud = max(hud, 1.0 - smoothstep(-4.0, 30.0 * uRes.y / 1080.0, k));
    }
    return hud;
}
uniform float uTwist;
uniform float uLift[12];  // how high each sheet hangs (board units)
const int N = 12;
void main() {
    vec2 w = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float px = 2.0 * uView.w / uRes.y;
    float wd = wellD(w);
    float hud = hudAt();
    vec3 acc = vec3(0.0);
    float left = 1.0;
    vec2 light = normalize(vec2(-0.62, 0.78));
    float above = uLift[N - 1] + 0.4;
    for (int k = N - 1; k >= 0; k--) {
        float z = uLift[k];
        // nearer the viewer, a sheet is seen bigger; each is turned a little more than the one under it
        float a = uTwist * float(k);
        mat2 r = mat2(cos(a), -sin(a), sin(a), cos(a));
        vec2 p = r * w * (1.0 - z / 25.0);
        float side = smoothstep(3.5, 15.0, wellD(p)) * 8.0 * uAmt;
        float h = land(p) + side;
        float lev = float(k) - 2.0;
        float d = k == 0 ? 1e3 : (h - lev) / max(fwidth(h), 1e-4);
        // cut back round the well, step by step
        d = min(d, k == 0 ? 1e3 : (wd - (0.1 + 0.26 * float(k)) * uAmt) / px);
        float cover = clamp(d + 0.5, 0.0, 1.0);
        // the shadow of the sheet above, falling away from the light
        vec2 q = p + light * (above - z) * 0.85;
        float hs = landRough(q) + smoothstep(3.5, 15.0, wellD(q)) * 8.0 * uAmt;
        float open = wellD(w + light * (above - z) * 0.85) - (0.1 + 0.26 * float(k + 1)) * uAmt;
        float sh = k == N - 1 ? 0.0 : smoothstep(-0.25, 0.35, hs - lev - 1.0) * smoothstep(-0.12, 0.12, open);
        vec3 col = rampAt((float(k) + 0.3) / float(N - 1));
        col = mix(col, mix(col * 0.35, uShadeCol, 0.45), sh * 0.62 * uAmt * (1.0 - 0.5 * hud));
        // the card's cut edge: its pale core, then the contour itself
        float core = clamp(d + 0.5, 0.0, 1.0) * (1.0 - smoothstep(3.0, 4.2, d / (uRes.y / 1080.0)));
        col = mix(col, uDark > 0.5 ? uIndex : vec3(1.0), core * 0.75 * (k == 0 ? 0.0 : 1.0) * (1.0 - 0.7 * hud));
        float idx = k == 2 || k == 7 ? 1.0 : 0.0;
        float ln = stroke(abs(d - 0.5), max(uLineW * (1.1 + 0.9 * idx), 1.0));
        col = mix(col, uDark > 0.5 ? uPaper : uIndex * 0.7, ln * (1.0 - 0.7 * hud));
        acc += col * cover * left;
        left *= 1.0 - cover;
        above = z;
    }
    frag = finish(acc, w, uIn);
}
)";

} // namespace topography_sheets

class TopographySheets {
public:
    struct In {
        const TopographyUniverse::Palette& pal;
        GLuint field;
        vec4 grid;
        vec2 viewC, viewH;
        int width, height, variant;
        float dt, lineW;
        double beat;
        bool inDrop;
        float bridge;
        vec3 bridgeCol;
        const std::vector<float>& hud;
    };
    TopographySheets() { prog_ = ugl::program(ugl::FULLSCREEN_VS, topography_sheets::SHEETS_FS, "topography sheets"); }
    ~TopographySheets() { glDeleteProgram(prog_); }
    // How far they stand in for the map (0: the map alone).
    float amount() const { return in_; }

    // Over the map, into `scene` (linear light), blended.
    void draw(const In& f, const ugl::Target& scene) {
        using namespace ugl;
        clock(f);
        if (in_ <= 0.001f) return;
        scene.bind();
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glUseProgram(prog_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, f.field);
        const GLuint p = prog_;
        set1i(p, "uField", 0);
        set4f(p, "uGrid", f.grid.x, f.grid.y, f.grid.z, 0.f);
        set4f(p, "uView", f.viewC.x, f.viewC.y, f.viewH.x, f.viewH.y);
        set2f(p, "uRes", (float)f.width, (float)f.height);
        set1f(p, "uLineW", f.lineW);
        set3f(p, "uPaper", f.pal.paper);
        set3f(p, "uIndex", f.pal.index);
        const topography_sheets::Ramp& r = topography_sheets::RAMPS[f.variant];
        auto lin = [](unsigned v) { return toLinear(vec3(((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f)); };
        float c[15];
        for (int i = 0; i < 5; i++) {
            const vec3 v = lin(r.c[i]);
            c[i * 3] = v.x; c[i * 3 + 1] = v.y; c[i * 3 + 2] = v.z;
        }
        glUniform3fv(U(p, "uRamp"), 5, c);
        set3f(p, "uShadeCol", lin(r.shade));
        set1f(p, "uDark", f.pal.dark);
        set1f(p, "uAmt", amt_);
        set1f(p, "uIn", in_);
        set1f(p, "uBridge", f.bridge);
        set3f(p, "uBridgeCol", f.bridgeCol);
        set1i(p, "uHudN", (int)(f.hud.size() / 4));
        if (!f.hud.empty()) glUniform4fv(U(p, "uHud"), (GLsizei)(f.hud.size() / 4), f.hud.data());
        float lift[12];
        for (int k = 0; k < 12; k++) {
            // the beat runs up through the sheets, the lowest first
            float t = (float)(f.beat - std::floor(f.beat)) - 0.025f * k;
            if (t < 0.f) t += 1.f;
            const float hop = std::exp(-4.5f * t) * smoothstepf(0.f, 0.07f, t);
            lift[k] = amt_ * k * (0.72f + 0.62f * hop + 0.34f * barPulse_);
        }
        glUniform1fv(U(prog_, "uLift"), 12, lift);
        const int bar = (int)std::floor(f.beat / 4.0);
        const float a = (bar & 1) ? 1.f : -1.f, k = ease((float)(f.beat / 4.0 - bar) * 3.f);
        set1f(prog_, "uTwist", amt_ * 0.034f * lerpf(first_ == bar ? 0.f : -a, a, k));
        ugl::drawFullscreen();
        glDisable(GL_BLEND);
    }

private:
    static float ease(float x) { x = saturate(x); return 1.f - (1.f - x) * (1.f - x) * (1.f - x); }

    void clock(const In& f) {
        if (f.inDrop && !on_) {
            t_ = 0.f;
            beat0_ = std::floor(f.beat + 0.1);
            first_ = (int)std::floor(f.beat / 4.0 + 0.02);
        }
        on_ = f.inDrop;
        t_ += f.dt;
        // in at once, out in a second
        in_ = on_ ? std::min(1.f, in_ + f.dt / 0.07f) : std::max(0.f, in_ - f.dt / 1.0f);
        amt_ = on_ ? ease(t_ / 0.45f) : approach(amt_, 0.f, 2.6f, f.dt);
        const double b = std::max(0.0, f.beat - beat0_);
        const float bph = (float)std::fmod(b, 4.0);
        barPulse_ = smoothstepf(0.f, 0.12f, bph) * std::exp(-1.5f * bph);
    }

    GLuint prog_ = 0;
    bool on_ = false;
    int first_ = 0;       // the bar it came in
    double beat0_ = 0.0;
    float t_ = 9.f, in_ = 0.f, amt_ = 0.f, barPulse_ = 0.f; // seconds since the hit; its cover, its rise; up on each bar, settling
};
