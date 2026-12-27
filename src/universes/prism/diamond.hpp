#pragma once
// PRISM's drop, the DIAMOND: a round brilliant as wide as the room, behind the well, its table to the viewer. Over the
// seconds before the drop its facets begin to show in the dark; it lights up on the hit, turns a notch on every beat and
// tips another way on every bar, so that its reflections jump from facet to facet, and goes out where it stands. Its light
// is traced through its 57 facets (a ray in, up to five reflections inside, out with the colors parted), under a jeweller's
// few lamps.
//
// The well stays black, the stone dimmer behind the HUD. Cost: the tracing is the universe's heaviest pass, so it is drawn
// into its own buffer of at most 1080 lines, half that and one sample a pixel on a small GPU (gfx::effectsLow).
#include <cmath>

#include "layout.hpp"
#include "ugl.hpp"

namespace prism_drop {

inline const char* STONE_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;            // the board plane seen: center xy, half extents xy
uniform float uDist, uPx;      // the camera's distance to the board's plane, a pixel on it
uniform float uFine;           // two samples a pixel
uniform vec3 uLightA, uLightB;
uniform vec4 uVeil;
const float TAU = 6.2831853;
// the spectrum, x: 0 red .. 1 violet (seven samples of it at 1/14, 3/14... sum to white)
vec3 spectrum(float x) {
    vec3 d = (vec3(x) - vec3(0.10, 0.46, 0.80)) / vec3(0.23, 0.21, 0.18);
    vec3 c = exp(-d * d) + vec3(0.22, 0.0, 0.0) * exp(-pow((x - 0.99) / 0.10, 2.0));
    return c * vec3(0.443, 0.384, 0.471);
}
uniform vec4 uPlane[57];
uniform mat3 uRot;             // world -> the stone
uniform vec3 uPos;
uniform float uSize;
// a jeweller's dark room, on the viewer's side: a few lamps, a breath of grey between them
float bar(float x, float w, float e) { return 1.0 - smoothstep(w - e, w + e, abs(x)); }
float lamps(vec3 d) {
    if (d.z < 0.0) return 0.012;
    vec2 q = d.xy / (0.35 + d.z);
    float r = length(q), a = atan(q.y, q.x) / TAU;
    float s = 0.008 + 0.06 * smoothstep(-0.4, 1.8, q.y + 0.3 * q.x);
    s += bar(fract(a * 5.0 + 0.1) - 0.5, 0.17, 0.05) * bar(r - 1.12, 0.13, 0.05);
    s += bar(fract(a * 3.0 + 0.45) - 0.5, 0.07, 0.03) * bar(r - 0.62, 0.10, 0.05) * 1.4;
    s += bar(fract(a * 7.0 + 0.7) - 0.5, 0.07, 0.04) * bar(r - 1.80, 0.2, 0.06);
    return s;
}
// how far off the crease of two faces a ray passes, from the gap between them along it
float crease(vec3 d, vec3 a, vec3 b, float gap) {
    float da = dot(d, a), db = dot(d, b);
    return gap / max(length((a - d * da) / da - (b - d * db) / db), 1e-4);
}
vec3 stone(vec2 p, bool well, out float hitA) {
    vec3 ro = vec3(uView.xy, uDist), rd = normalize(vec3(p, 0.0) - ro);
    ro = uRot * (ro - uPos) / uSize; rd = uRot * rd;
    float px = uPx / uSize * (uDist - uPos.z) / uDist;
    float t0 = 0.0, t0b = 0.0, t1 = 1e9; int f0 = -1, f0b = 0, f1 = 0;
    for (int i = 0; i < 57; i++) {
        float dn = dot(rd, uPlane[i].xyz), h = uPlane[i].w - dot(ro, uPlane[i].xyz);
        float t = h / dn;
        if (dn < 0.0) { if (t > t0) { t0b = t0; f0b = max(f0, 0); t0 = t; f0 = i; } else if (t > t0b) { t0b = t; f0b = i; } }
        else if (t < t1) { t1 = t; f1 = i; }
    }
    hitA = 0.0;
    if (f0 < 0 || t0 > t1) return vec3(0.0);
    hitA = 1.0;
    if (well) return vec3(0.0); // (black in the well: its outline is enough)
    vec3 n = uPlane[f0].xyz, q = ro + rd * t0;
    float e0 = crease(rd, n, uPlane[f0b].xyz, t0 - t0b), e1 = crease(rd, n, uPlane[f1].xyz, t1 - t0);
    mat3 inv = transpose(uRot);
    float F = 0.17 + 0.83 * pow(1.0 - max(-dot(rd, n), 0.0), 5.0);
    vec3 col = uLightB * F * lamps(inv * reflect(rd, n)) * 0.35;
    // the cut's edges, and the outline
    col += uLightB * 0.38 * exp(-pow(e0 / px, 2.0));
    col += uLightB * 0.8 * exp(-pow(e1 / (px * 1.6), 2.0));
    vec3 d = refract(rd, n, 1.0 / 2.42);
    vec3 w = vec3(1.0 - F);
    for (int b = 0; b < 5; b++) {
        float te = 1e9, tb = 1e9; int fe = 0, fb = 0;
        for (int i = 0; i < 57; i++) {
            float dn = dot(d, uPlane[i].xyz);
            if (dn > 1e-5) {
                float t = (uPlane[i].w - dot(q, uPlane[i].xyz)) / dn;
                if (t < te) { tb = te; fb = fe; te = t; fe = i; } else if (t < tb) { tb = t; fb = i; }
            }
        }
        q += d * max(te, 0.0);
        if (b < 2) col += w * uLightB * (b == 0 ? 0.30 : 0.14) * exp(-pow(crease(d, uPlane[fe].xyz, uPlane[fb].xyz, tb - te) / (px * 0.8), 2.0));
        n = uPlane[fe].xyz;
        float c = dot(d, n), k = 1.0 - 2.42 * 2.42 * (1.0 - c * c);
        if (k > 0.0) {
            float Fo = 0.17 + 0.83 * pow(1.0 - sqrt(k), 5.0);
            // out of the stone: each color its own way
            vec3 o = vec3(0.0);
            for (int j = 0; j < 7; j++) {
                float x = (float(j) + 0.5) / 7.0;
                vec3 dd = refract(d, -n, 2.42 + 0.13 * (x - 0.5));
                if (dot(dd, dd) > 0.5) o += spectrum(x) * lamps(inv * dd);
            }
            col += w * (1.0 - Fo) * o * uLightA;
            w *= Fo;
        }
        w *= vec3(0.94, 0.965, 0.995);
        if (w.y < 0.02) break;
        d = reflect(d, n);
    }
    return col;
}
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    bool well = p.x > uVeil.x + 2.0 * uPx && p.x < uVeil.z - 2.0 * uPx;
    float a, b;
    vec3 col = stone(p + uPx * vec2(0.25, 0.12), well, a);
    b = a;
    if (uFine > 0.5 && !well) col = (col + stone(p + uPx * vec2(-0.25, -0.38), false, b)) * 0.5;
    col = col / (1.0 + 0.4 * col);
    frag = vec4(col * 0.95, 0.5 * (a + b));
}
)";

// Over the room: nothing of it in the well, less behind the lettering.
inline const char* OVER_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec4 uView, uVeil, uColL, uColR;
uniform float uPx, uK;
// what shows of the world at a place: nearly none in the well, less behind the HUD's columns
float shown(vec2 p, float well, float col) {
    float e = uPx * 1.5;
    float w = smoothstep(uVeil.x - e, uVeil.x + e, p.x) * (1.0 - smoothstep(uVeil.z - e, uVeil.z + e, p.x));
    float l = smoothstep(uColL.x - 1.5, uColL.x + 1.5, p.x) * (1.0 - smoothstep(uColL.z - 1.0, uColL.z + 1.0, p.x)) * smoothstep(uColL.y - 1.5, uColL.y + 1.0, p.y);
    float r = smoothstep(uColR.x - 1.0, uColR.x + 1.0, p.x) * (1.0 - smoothstep(uColR.z - 1.5, uColR.z + 1.5, p.x)) * smoothstep(uColR.y - 1.5, uColR.y + 1.0, p.y);
    // (and the song's title, the section and the universe's name, in the left corners)
    vec2 k = vec2(uView.x - uView.z, uView.y);
    float t = (1.0 - smoothstep(6.0, 9.5, p.x - k.x)) * smoothstep(uView.w - 2.6, uView.w - 1.2, abs(p.y - k.y) + step(p.y, k.y) * -0.6);
    return mix(1.0, well, w) * mix(1.0, col, max(max(l, r), t));
}
void main() {
    vec4 s = texture(uTex, vUv);
    frag = vec4(s.rgb * shown(uView.xy + (vUv * 2.0 - 1.0) * uView.zw, 0.0, 0.3), s.a) * uK;
}
)";

class Diamond {
public:
    float k = 0.f; // presence, 0..1

    void init() {
        prog_ = ugl::program(ugl::FULLSCREEN_VS, STONE_FS, "prism diamond");
        over_ = ugl::program(ugl::FULLSCREEN_VS, OVER_FS, "prism diamond over");
    }
    void destroy() {
        if (prog_) glDeleteProgram(prog_);
        if (over_) glDeleteProgram(over_);
        prog_ = over_ = 0;
        target_.destroy();
        lines_ = wide_ = 0;
    }

    // `on`: in the DROP section; beat: the song's; toDrop: the seconds of it to the next drop, -1 when none is known
    void update(bool on, double beat, float secPerBeat, float dt, float toDrop) {
        const bool soon = !on && toDrop >= 0.f && toDrop < SOON;
        if (k < 0.004f && (on || soon)) beat0_ = std::round(beat + (on ? 0.0 : toDrop / secPerBeat)); // (its notches on the beats)
        time_ += dt;
        const float want = on ? 1.f : soon ? GLIMMER * smoothstepf(SOON, 0.f, toDrop) : 0.f;
        if (on) k = std::min(1.f, k + dt / 0.07f);
        else k += (want - k) * (1.f - std::exp(-dt * (want > k ? 9.f : 3.4f)));
        if (!on && want <= 0.f && k < 0.0015f) k = 0.f;
        beat_ = (float)(beat - beat0_);
        spb_ = secPerBeat;
    }

    float sinceBeat() const { return (beat_ - std::floor(beat_)) * spb_; } // seconds
    float turn() const { return step(1.f, 0.075f); }                      // the notches turned, eased

    struct View { vec2 c, h; float dist; vec3 lightA, lightB; vec4 veil; };

    // Over the room drawn in `scene`, under what comes next.
    void draw(const ugl::Target& scene, const View& v, float mul) {
        using namespace ugl;
        if (k * mul <= 0.001f) return;
        // (on a light machine 800 lines and one sample, enlarged along its edges: 30 ms of an Xbox Series S otherwise)
        const bool low = gfx::effectsLow(), small = !low && gfx::light();
        const int lines = std::max(1, low ? std::min(scene.h, 1080) / 2 : small ? std::min(scene.h, 800) : std::min(scene.h, 1080));
        const int wide = std::max(1, (int)std::lround((double)scene.w * lines / scene.h));
        if (lines != lines_ || wide != wide_) {
            target_.destroy();
            target_.create(wide, lines, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
            lines_ = lines;
            wide_ = wide;
        }
        target_.bind();
        glDisable(GL_BLEND);
        glUseProgram(prog_);
        set4f(prog_, "uView", v.c.x, v.c.y, v.h.x, v.h.y);
        set1f(prog_, "uDist", v.dist);
        set1f(prog_, "uPx", 2.f * v.h.y / lines);
        set1f(prog_, "uFine", low || small ? 0.f : 1.f);
        set3f(prog_, "uLightA", v.lightA);
        set3f(prog_, "uLightB", v.lightB);
        set4f(prog_, "uVeil", v.veil.x, v.veil.y, v.veil.z, v.veil.w);
        stone();
        drawFullscreen();

        const GLuint shown = small ? fsrWorld(target_.tex, wide, lines, scene.w, scene.h) : target_.tex;
        scene.bind();
        glUseProgram(over_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, shown);
        set1i(over_, "uTex", 0);
        set4f(over_, "uView", v.c.x, v.c.y, v.h.x, v.h.y);
        set1f(over_, "uPx", 2.f * v.h.y / scene.h);
        set1f(over_, "uK", k * mul);
        set4f(over_, "uVeil", v.veil.x, v.veil.y, v.veil.z, v.veil.w);
        set4f(over_, "uColL", layout::LEFT_COLUMN[0], layout::LEFT_COLUMN[1], layout::LEFT_COLUMN[2], layout::LEFT_COLUMN[3]);
        set4f(over_, "uColR", layout::RIGHT_COLUMN[0], layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[3]);
        glEnable(GL_BLEND);
        glBlendEquation(GL_FUNC_ADD);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        drawFullscreen();
        glDisable(GL_BLEND);
    }

private:
    GLuint prog_ = 0, over_ = 0;
    ugl::Target target_;
    int lines_ = 0, wide_ = 0;
    static constexpr float SOON = 2.2f, GLIMMER = 0.10f; // how long before a drop it shows, how much
    float time_ = 0.f, beat_ = 0.f, spb_ = 0.46f;
    double beat0_ = 0.0;

    // a count of `every` beats, each step a quick move (a hair past its mark) then a hold
    float step(float every, float tau) const {
        const float x = beat_ / every, i = std::floor(x), s = (x - i) * every * spb_;
        return i + 1.f - std::exp(-s / tau) * std::cos(s / tau * 0.55f);
    }

    // The cut: the table, the crown (eight bezels, eight stars, sixteen halves), the pavilion; then where it stands.
    void stone() {
        using namespace ugl;
        float pl[57][4];
        int c = 0;
        auto put = [&](float tilt, float az, float r, float z, bool up) {
            const float s = std::sin(tilt), co = std::cos(tilt) * (up ? 1.f : -1.f);
            pl[c][0] = s * std::cos(az); pl[c][1] = s * std::sin(az); pl[c][2] = co; pl[c][3] = s * r + co * z;
            c++;
        };
        const float D = PI / 180.f, g = 0.02f, zt = g + 0.47f * std::tan(34.5f * D);
        put(0.f, 0.f, 0.f, zt, true);
        for (int i = 0; i < 8; i++) put(34.5f * D, i * 45.f * D, 1.f, g, true);
        for (int i = 0; i < 8; i++) put(21.f * D, (i * 45.f + 22.5f) * D, 0.49f, zt, true);
        for (int i = 0; i < 16; i++) put(41.5f * D, (i * 22.5f + 11.25f) * D, 0.993f, g, true);
        for (int i = 0; i < 8; i++) put(40.75f * D, i * 45.f * D, 1.f, -g, false);
        for (int i = 0; i < 16; i++) put(42.2f * D, (i * 22.5f + 11.25f) * D, 0.993f, -g, false);
        glUniform4fv(U(prog_, "uPlane"), 57, &pl[0][0]);
        // a notch a beat, tipped another way each bar
        const float a = 0.25f + step(1.f, 0.075f) * 0.13f + 0.02f * beat_;
        const float bar = step(4.f, 0.22f), i = std::floor(bar), f = bar - i;
        auto tip = [&](float n) { const float h = n * 2.4f + 0.6f; return vec2{0.17f * std::cos(h), 0.17f * std::sin(h)}; };
        const vec2 p = tip(i), q = tip(i + 1.f);
        const float tx = lerpf(p.x, q.x, f) + 0.03f * std::sin(time_ * 0.9f), ty = lerpf(p.y, q.y, f) + 0.03f * std::cos(time_ * 0.7f);
        const float ca = std::cos(a), sa = std::sin(a), cx = std::cos(tx), sx = std::sin(tx), cy = std::cos(ty), sy = std::sin(ty);
        const float M[9] = {ca * cy + sa * sx * sy, -sa * cy + ca * sx * sy, cx * sy, sa * cx, ca * cx, -sx,
                            -ca * sy + sa * sx * cy, sa * sy + ca * sx * cy, cx * cy};
        glUniformMatrix3fv(U(prog_, "uRot"), 1, GL_FALSE, M);
        set3f(prog_, "uPos", vec3(0.f, 0.4f, -14.f));
        set1f(prog_, "uSize", 29.f);
    }
};

} // namespace prism_drop
