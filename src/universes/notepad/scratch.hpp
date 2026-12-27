#pragma once
// NOTEPAD's drop, SCRATCH ART: on its first beat the game is torn out of the page: the well, the HUD's columns and the
// corners' words stay where they are on their own scraps of paper with ragged edges (the final pass, shaders.hpp), and
// round them black wax is scribbled over the page in a tenth of a second, then scratched open down to the colours laid
// under it: great rays from behind the game on each bar, fireworks on the beats, the little figure dancing, curls of wax
// flying off. The wax is laid again just before each bar, and rubbed off at the end.
#include <algorithm>
#include <cmath>
#include <vector>

#include "layout.hpp"
#include "ugl.hpp"
#include "universes/notepad/notepad.hpp"
#include "universes/notepad/story.hpp"

namespace notepad_scratch {

using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

// The curls of wax: small strips rolled up, tumbling (black, the colour that came off with them on the back).
inline const char* CURL_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec4 iA; // position, where the roll starts
layout(location = 2) in vec4 iQ; // rotation (a quaternion)
layout(location = 3) in vec4 iS; // half size, curvature
layout(location = 4) in vec4 iC; // its back
uniform mat4 uVP;
out vec3 vN;
flat out vec3 vC;
vec3 turn(vec4 q, vec3 v) { return v + 2.0 * cross(q.xyz, cross(q.xyz, v) + q.w * v); }
void main() {
    vec3 p = vec3(aPos * iS.xy, 0.0), n = vec3(0.0, 0.0, 1.0);
    vec2 d = vec2(cos(0.3), sin(0.3));
    float t = dot(p.xy, d) - iA.w;
    if (t > 0.0) {
        float a = min(t * iS.z, 7.0), rest = t - a / iS.z;
        p.xy += d * (sin(a) / iS.z + rest * cos(a) - t);
        p.z += (1.0 - cos(a)) / iS.z + rest * sin(a);
        n = vec3(-d * sin(a), cos(a));
    }
    vN = turn(iQ, n);
    vC = iC.rgb;
    gl_Position = uVP * vec4(iA.xyz + turn(iQ, p), 1.0);
}
)";
inline const char* CURL_FS = R"(#version 330 core
in vec3 vN;
flat in vec3 vC;
out vec4 frag;
uniform float uLight;
void main() {
    vec3 n = normalize(vN);
    if (!gl_FrontFacing) n = -n;
    float lit = dot(n, normalize(vec3(-0.45, 0.6, 0.66))) / 0.66;
    float k = uLight > 0.5 ? clamp(0.6 + 0.4 * lit, 0.56, 1.1) : clamp(0.3 + 0.7 * lit, 0.25, 1.9);
    frag = vec4((gl_FrontFacing ? vec3(0.05, 0.05, 0.06) : vC) * k, 1.0);
}
)";

// The scratched wax: the colours under it wherever the wax is gone, the wax's crayon grain, the burr along a scratch.
inline const char* WAX_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uWax;   // what is left of the wax
uniform vec4 uView;
uniform vec3 uOpen;       // the crayon's sweep: covered up to, rubbed off up to; the colours' shift
uniform vec2 uTexel;
uniform vec3 uHue[6];
// the colours laid down first: patches of crayon, one over the edge of the next
vec3 patches(vec2 p, float shift) {
    float t = 0.42 * length(p - vec2(0.0, -4.0)) + 1.1 * fbm(p * 0.22) + 0.35 * (vnoise(p * 1.9) - 0.5) - shift * 6.0;
    float k = floor(t), f = fract(t);
    vec3 a = uHue[int(mod(k, 6.0))], b = uHue[int(mod(k + 1.0, 6.0))];
    return mix(a, b, smoothstep(0.7, 1.0, f + 0.25 * (vnoise(vec2(p.x * 3.0 + p.y, p.y * 14.0)) - 0.5)));
}
float sweep(vec2 p, float k, float seed) { // broad crayon strokes, one after the other from the well outwards
    float w = 2.2, y = (0.35 * p.x * sign(p.x) + p.y) + 14.0 + 0.7 * (vnoise(p * vec2(0.45, 0.8)) - 0.5) + 0.25 * (vnoise(p * vec2(4.0, 9.0)) - 0.5);
    float r = floor(y / w), x = abs(p.x) / 22.0;
    float dir = mod(r, 2.0) > 0.5 ? 1.0 - x : x;
    float at = 0.55 * hash11(r * 1.7 + seed) + 0.45 * dir + 0.06 * vnoise(vec2(y * 6.0, seed));
    return smoothstep(at, at + 0.03, k * 1.12);
}
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float wax = texture(uWax, vUv).r;
    float wx = texture(uWax, vUv + vec2(uTexel.x * 1.5, 0.0)).r - texture(uWax, vUv - vec2(uTexel.x * 1.5, 0.0)).r;
    float wy = texture(uWax, vUv + vec2(0.0, uTexel.y * 1.5)).r - texture(uWax, vUv - vec2(0.0, uTexel.y * 1.5)).r;
    // the scratches skip over the paper's tooth
    float tooth = 0.6 * vnoise(p * 13.0) + 0.4 * vnoise(p * 41.0);
    float bare = 1.0 - smoothstep(0.3, 0.62, wax + 0.25 * (tooth - 0.5));
    vec3 col = patches(p, uOpen.z);
    vec3 pure = col;
    vec2 r = vec2(0.8 * p.x + 0.6 * p.y, -0.6 * p.x + 0.8 * p.y);
    col = mix(col, vec3(0.93), 0.05 + 0.3 * smoothstep(0.62, 0.9, vnoise(vec2(r.x * 0.9, r.y * 9.0)))); // (the paper through the crayon)
    // the wax: black, laid in strokes, shining a little where it is thick
    float lay = vnoise(vec2(r.x * 0.5, r.y * 6.0)), fine = vnoise(vec2(r.x * 3.0, r.y * 26.0));
    vec3 black = vec3(0.012, 0.012, 0.018) + vec3(0.03, 0.031, 0.038) * lay * lay + 0.018 * fine;
    black += pure * 0.09 * smoothstep(0.8, 0.93, 0.5 * tooth + 0.5 * fine); // (pinholes)
    float burr = dot(vec2(wx, wy), vec2(-0.6, 0.8));
    black += vec3(0.16) * clamp(burr, 0.0, 1.0);
    vec3 c = mix(black, col, bare);
    float cover = sweep(p, uOpen.x, 3.0) * (1.0 - sweep(p, uOpen.y, 11.0));
    cover *= smoothstep(0.02, 0.2, cover + 0.12 * tooth - 0.06);
    frag = vec4(c, cover);
}
)";
// The wax laid again, stroke after stroke (uK: how far).
inline const char* REWAX_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform vec4 uView;
uniform float uK, uSeed;
uniform vec4 uPatch;    // only there (its center, its half size; 0: all over)
void main() {
    vec2 p = uView.xy + (vUv * 2.0 - 1.0) * uView.zw;
    float w = 2.6, y = 0.5 * p.x + p.y + 26.0 + 0.9 * (vnoise(p * vec2(0.45, 0.8) + uSeed) - 0.5) + 0.35 * (vnoise(p * vec2(4.0, 9.0)) - 0.5);
    float r = floor(y / w), x = clamp((p.x + 23.0) / 46.0, 0.0, 1.0);
    float dir = mod(r, 2.0) > 0.5 ? 1.0 - x : x;
    float at = 0.5 * hash11(r * 1.3 + uSeed) + 0.5 * dir;
    float a = 0.9 * smoothstep(at, at + 0.05, uK * 1.1);
    if (uPatch.z > 0.0) a = 1.0 - smoothstep(0.82, 0.94, length((p - uPatch.xy) / uPatch.zw) + 0.25 * (vnoise(vec2(0.45, 1.8) * (p + p.yx * 0.5) + uSeed) - 0.5));
    frag = vec4(1.0, 1.0, 1.0, a);
}
)";

struct Quat { float x = 0, y = 0, z = 0, w = 1; };
inline Quat turned(float ax, float ay, float az, float a) {
    const float l = std::sqrt(ax * ax + ay * ay + az * az), s = l > 1e-6f ? std::sin(a * 0.5f) / l : 0.f;
    return {ax * s, ay * s, az * s, std::cos(a * 0.5f)};
}

struct Curl {
    vec3 pos{0.f}; float from = 0;
    Quat q;
    float hw = 1, hh = 1, bend = 0, pad = 0;
    vec3 back{1.f}; float pad2 = 0;
};
static_assert(sizeof(Curl) == 16 * sizeof(float), "a curl is four vec4");

// The look of a notebook, from notepad.cpp's variant (linear).
struct Look {
    int variant = 0;
    bool light = true;
};

inline float outc(float t) { t = 1.f - saturate(t); return 1.f - t * t * t; }
inline float frac(float x) { return x - std::floor(x); }
inline uint64_t key(uint64_t a, uint64_t b) { return splitmix64(a * 0x9E3779B97F4A7C15ull + b * 0xC2B2AE3D27D4EB4Full + 77u); }

class Scratch {
public:
    using Mark = NotepadUniverse::Mark;
    template <class Compile> Scratch(Compile compile, const char* fullscreen, GLuint marks) : progMark_(marks) {
        progCurl_ = compile(CURL_VS, CURL_FS, "notepad drop curls");
        progWax_ = compile(fullscreen, WAX_FS, "notepad drop wax");
        progRewax_ = compile(fullscreen, REWAX_FS, "notepad drop rewax");
        glGenVertexArrays(1, &empty_);
        glGenVertexArrays(1, &markVao_);
        glGenBuffers(1, &markVbo_);
        glGenBuffers(1, &cornerVbo_);
        const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
        glBindVertexArray(markVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cornerVbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, markVbo_);
        for (int i = 0; i < 6; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Mark), (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
        glBindVertexArray(0);
        // a curl: a strip fine enough to roll
        glGenVertexArrays(1, &curlVao_);
        glGenBuffers(1, &curlVbo_);
        glGenBuffers(1, &instVbo_);
        float strip[2 * 2 * (CURL_N + 1)];
        for (int i = 0; i <= CURL_N; i++)
            for (int k = 0; k < 2; k++) { strip[i * 4 + k * 2] = 2.f * i / CURL_N - 1.f; strip[i * 4 + k * 2 + 1] = k ? 1.f : -1.f; }
        glBindVertexArray(curlVao_);
        glBindBuffer(GL_ARRAY_BUFFER, curlVbo_);
        glBufferData(GL_ARRAY_BUFFER, sizeof(strip), strip, GL_STATIC_DRAW);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
        for (int i = 0; i < 4; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Curl), (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
        glBindVertexArray(0);
    }
    ~Scratch() {
        out_.destroy();
        wax_.destroy();
        ms_.destroy();
        for (GLuint p : {progCurl_, progWax_, progRewax_}) glDeleteProgram(p);
        for (GLuint v : {empty_, markVao_, curlVao_}) glDeleteVertexArrays(1, &v);
        for (GLuint b : {markVbo_, cornerVbo_, curlVbo_, instVbo_}) glDeleteBuffers(1, &b);
    }

    bool on() const { return on_; }
    bool full() const { return on_ && gone_ < 0.f; } // (not on its way out)
    GLuint texture() const { return out_.tex; }
    float edge() const { return edge_; } // the torn edge round the game (1), healed (0)

    void start(int w, int h, double beat, const Look& look) { // the first beat
        look_ = look;
        ready(w, h);
        beat0_ = std::round(beat);
        seed_ = key((uint64_t)look.variant + 5u, (uint64_t)(long long)beat0_);
        t_ = 0.f;
        gone_ = -1.f;
        edge_ = 1.f;
        on_ = true;
        wax_.bind();
        glClearColor(1, 1, 1, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        cuts_.clear();
        lastCut_ = -1;
        patch_.z = 0.f;
        shavings_.clear();
    }
    void end() { if (on_ && gone_ < 0.f) gone_ = 0.f; }

    // Its picture for this frame (its alpha: where it hides the page).
    void render(int w, int h, const MusicState& music, float dt, vec4 view, float px) {
        if (!on_) return;
        ready(w, h);
        view_ = view;
        px_ = px;
        t_ += dt;
        if (gone_ >= 0.f) gone_ += dt;
        spb_ = music.bpm > 1.f ? 60.f / music.bpm : 0.5f;
        const float beat = std::max(0.f, (float)(music.hasSong ? music.beat - beat0_ : t_ / spb_));
        curls_.clear();
        // in stop motion like the page, 24 drawings a second
        const float T = std::floor(t_ * 24.f + 0.5f) / 24.f;
        b_ = std::max(0.f, beat + (T - t_) / spb_);
        scratch();
        edge_ = gone_ < 0.f ? 1.f : 1.f - smoothstepf(0.3f, 0.6f, gone_);
        draw();
        if (gone_ > 0.6f) on_ = false;
    }

private:
    static constexpr int CURL_N = 24;
    vec3 hex(uint32_t h) const {
        return ugl::toLinear(vec3(((h >> 16) & 255) / 255.f, ((h >> 8) & 255) / 255.f, (h & 255) / 255.f));
    }
    // the crayons laid under the wax, a notebook's six
    vec3 hue(int i) const {
        static const uint32_t H[3][6] = {{0xff4b4b, 0xffa02c, 0xffe03a, 0x4fd05c, 0x33b9f0, 0xb865e6},
                                         {0xe0564a, 0xec9040, 0xe8c040, 0x62b468, 0x4d9fd8, 0x9a68c8},
                                         {0xe8605c, 0xee9a48, 0xe9cc50, 0x62c070, 0x4ba8de, 0xa877d8}};
        return hex(H[look_.variant][i % 6]);
    }

    struct Cut { std::vector<vec2> pts; float at, dur, width, seed; }; // `at` seconds
    void cut(std::vector<vec2> p, float at, float dur, float w, Rng& r) { cuts_.push_back({std::move(p), at, dur, w, r.range(0.f, 99.f)}); }
    void firework(vec2 c, float R, float at, Rng& r, bool big) {
        const int n = big ? 26 : 18;
        const float a0 = r.range(0.f, 1.f);
        const int kind = r.irange(0, 2);
        for (int i = 0; i < n; i++) {
            const float a = a0 + i * TAU / n, l = R * (i & 1 ? 0.62f : 1.f) * r.range(0.9f, 1.08f);
            const float ca = std::cos(a), sa = std::sin(a);
            std::vector<vec2> p;
            for (int k = 0; k <= 6; k++) {
                const float t = 0.16f + 0.84f * k / 6.f, bow = kind == 0 ? 0.f : 0.22f * t * t;
                p.push_back({c.x + l * (t * ca - bow * sa), c.y + l * (t * sa + bow * ca) - 0.12f * l * t * t});
            }
            cut(p, at + r.range(0.f, 0.03f), 0.11f, big ? 0.34f : 0.22f, r);
            const vec2 e = p.back();
            if (!(i & 1)) // a spark at its end
                for (int k = 0; k < 3; k++) {
                    const float b = a + k * 1.05f, q = big ? 0.6f : 0.4f;
                    cut({{e.x - q * std::cos(b), e.y - q * std::sin(b)}, {e.x + q * std::cos(b), e.y + q * std::sin(b)}}, at + 0.11f, 0.05f, 0.13f, r);
                }
        }
        for (int i = 0; i < (big ? 14 : 7); i++) shave(c, at, r);
    }
    void shave(vec2 c, float at, Rng& r) {
        const float a = r.range(0.f, TAU), v = r.range(8.f, 26.f);
        shavings_.push_back({at, c, {v * std::cos(a), v * std::sin(a) + 6.f}, r.range(6.f, 26.f), r.range(0.45f, 1.05f), r.next()});
    }
    void scratch() {
        const float t = b_ * spb_;
        const int e1 = (int)std::floor(b_ + 1e-3f);
        if (gone_ < 0.f && e1 != lastCut_) {
            lastCut_ = e1;
            const float at = std::max(e1 * spb_, e1 == 0 ? 0.03f : 0.f);
            Rng r(key(seed_, 100 + e1));
            if ((e1 & 3) == 0) {
                // the bar: great rays from behind the game right to the page's edges
                const int n = 46;
                const float a0 = r.range(0.f, 0.2f);
                for (int i = 0; i < n; i++) {
                    const float a = a0 + (i + r.range(-0.25f, 0.25f)) * TAU / n, w = i % 3 == 0 ? 0.95f : i % 3 == 1 ? 0.4f : 0.2f;
                    const float R0 = i % 3 == 2 ? 11.f : 5.f, R1 = r.range(21.f, 27.f) * (i % 3 == 1 ? 0.75f : 1.f);
                    std::vector<vec2> p;
                    for (int k = 0; k <= 5; k++) {
                        const float q = lerpf(R0, R1, k / 5.f);
                        p.push_back({q * std::cos(a), 0.4f + q * std::sin(a)});
                    }
                    cut(p, at + 0.02f * (i % 3), 0.12f, w, r);
                }
                for (int i = 0; i < 26; i++) shave({(i & 1 ? 1 : -1) * r.range(10.f, 18.f), r.range(-10.f, 10.f)}, at + 0.05f, r);
            } else {
                const int s = e1 & 1 ? 1 : -1;
                firework({s * r.range(15.2f, 17.2f), r.range(1.5f, 6.5f)}, r.range(5.6f, 7.2f), at, r, true);
                firework({-s * r.range(13.8f, 18.5f), r.range(-1.f, 7.f)}, r.range(2.6f, 3.6f), at + 0.5f * spb_, r, false);
                // the guy, scratched dancing on the page's foot, a new pose each beat
                std::vector<std::vector<vec2>> g;
                notepad_story::dancer(e1 * 0.5f, {s * 16.2f, -11.4f}, 4.2f, g);
                for (auto& l : g) cut(l, at, 0.1f, 0.42f, r);
                patch_ = {s * 16.2f, -7.3f, 5.6f, 5.6f}; // (on wax laid again there, or it is lost among the scratches)
                std::vector<vec2> z;
                for (int i = 0; i <= 14; i++) z.push_back({-s * (12.2f + 0.68f * i), -10.2f + (i & 1 ? 1.5f : -1.f)});
                cut(z, at, 0.18f, 0.42f, r);
            }
        }
        // the wax: laid again in the half beat before each bar
        wax_.bind();
        glDisable(GL_DEPTH_TEST);
        glEnable(GL_BLEND);
        glBindVertexArray(empty_);
        const float inBar = b_ - 4.f * std::floor(b_ / 4.f + 1e-3f);
        if (gone_ < 0.f && inBar > 3.45f) {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(progRewax_);
            set4f(progRewax_, "uView", view_.x, view_.y, view_.z, view_.w);
            set4f(progRewax_, "uPatch", 0.f, 0.f, 0.f, 0.f);
            set1f(progRewax_, "uK", (inBar - 3.45f) / 0.45f);
            set1f(progRewax_, "uSeed", (float)(e1 / 4) * 3.3f);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        }
        if (patch_.z > 0.f) {
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            glUseProgram(progRewax_);
            set4f(progRewax_, "uView", view_.x, view_.y, view_.z, view_.w);
            set4f(progRewax_, "uPatch", patch_.x, patch_.y, patch_.z, patch_.w);
            set1f(progRewax_, "uSeed", (float)e1);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            patch_.z = 0.f;
        }
        // what is being scratched now
        std::vector<Mark> m;
        for (const Cut& c : cuts_) {
            if (t < c.at) continue;
            line(m, c.pts, c.width, vec3(0.f), 1.f, notepad_story::T_MARKER, c.seed, 0.05f, saturate((t - c.at + 0.02f) / c.dur));
        }
        cuts_.erase(std::remove_if(cuts_.begin(), cuts_.end(), [&](const Cut& c) { return t > c.at + c.dur + 0.05f; }), cuts_.end());
        marks(m, mat4::ortho(view_.x - view_.z, view_.x + view_.z, view_.y - view_.w, view_.y + view_.w, -1.f, 1.f), px_, wax_.w, wax_.h, true);
        glDisable(GL_BLEND);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        // the shavings, curling off
        shavings_.erase(std::remove_if(shavings_.begin(), shavings_.end(), [&](const Shaving& s) { return t > s.at + 1.1f; }), shavings_.end());
        for (const Shaving& s : shavings_) {
            const float a = t - s.at;
            if (a < 0.f) continue;
            Rng r(s.key);
            Curl c;
            c.pos = vec3(s.p.x + s.v.x * a, s.p.y + s.v.y * a - 24.f * a * a, 0.3f + s.vz * a);
            c.hw = s.size * 1.7f;
            c.hh = s.size * 0.32f;
            c.from = -s.size * 1.6f;
            c.bend = 2.6f / s.size;
            c.back = hue(r.irange(0, 5)); // (the colour that came off with it)
            c.q = turned(r.range(-1.f, 1.f), r.range(-1.f, 1.f), r.range(-1.f, 1.f), r.range(0.f, 6.f) + r.range(4.f, 11.f) * a);
            curls_.push_back(c);
        }
    }

    // ---- GL
    void ready(int w, int h) {
        if (out_.w == w && out_.h == h && out_.tex) return;
        out_.create(w, h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
        wax_.create(w, h);
        wax_.bind();
        glClearColor(1, 1, 1, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        ms_.create(w, h, 4);
    }
    // a polyline as the hand's marks
    static void line(std::vector<Mark>& out, const std::vector<vec2>& p, float w, vec3 ink, float a, int tool, float seed, float wob, float rev) {
        float total = 0.f, acc = 0.f;
        for (size_t i = 0; i + 1 < p.size(); i++) total += std::hypot(p[i + 1].x - p[i].x, p[i + 1].y - p[i].y);
        const float drawn = total * rev;
        if (tool == notepad_story::T_PEN) tool = notepad_story::T_MARKER;
        if (tool == notepad_story::T_MARKER) a *= 1.35f; // (full, or the round ends of the segments would show)
        for (size_t i = 0; i + 1 < p.size() && acc < drawn; i++) {
            const float l = std::hypot(p[i + 1].x - p[i].x, p[i + 1].y - p[i].y);
            stroke(out, p[i], p[i + 1], w, ink, a, tool, seed, wob, l > 1e-5f ? saturate((drawn - acc) / l) : 1.f, 0);
            acc += l;
        }
    }
    static void stroke(std::vector<Mark>& out, vec2 a, vec2 b, float w, vec3 ink, float al, int tool, float seed, float wob, float rev, int joints) {
        Mark m{};
        m.head[0] = 10.f; m.head[1] = (float)tool; m.head[2] = seed; m.head[3] = al;
        m.p[0] = a.x; m.p[1] = a.y; m.p[2] = b.x; m.p[3] = b.y;
        m.q[0] = w; m.q[1] = wob; m.q[2] = rev;
        m.c[0] = ink.x; m.c[1] = ink.y; m.c[2] = ink.z;
        m.e[2] = (float)joints;
        out.push_back(m);
    }
    void marks(const std::vector<Mark>& m, const mat4& vp, float px, int w, int h, bool lines) {
        if (m.empty()) return;
        glUseProgram(progMark_);
        setMat(progMark_, "uVP", vp);
        set1f(progMark_, "uPx", px);
        set1f(progMark_, "uResidue", 0.f);
        set2f(progMark_, "uSmear", 0.f, 0.f);
        set1f(progMark_, "uSmearLen", 0.f);
        set1f(progMark_, "uWorldFade", 1.f);
        set4f(progMark_, "uWipe", 0.f, 4.f, 0.f, 1.f);
        set2f(progMark_, "uRes", (float)w, (float)h);
        set2f(progMark_, "uSlide", 1e9f, 0.f);
        glEnable(GL_BLEND);
        glBlendFuncSeparate(GL_DST_COLOR, GL_ZERO, GL_ONE, GL_ONE);
        // (a line's segments overlap at its joints: the darkest, not one over the other)
        if (lines) glBlendEquation(GL_MIN);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        glBindVertexArray(markVao_);
        glBindBuffer(GL_ARRAY_BUFFER, markVbo_);
        glBufferData(GL_ARRAY_BUFFER, m.size() * sizeof(Mark), m.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)m.size());
        glBlendEquation(GL_FUNC_ADD);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    }
    void draw() {
        ms_.bind();
        glClearColor(0, 0, 0, 0);
        glDepthMask(GL_TRUE);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_BLEND);
        glUseProgram(progWax_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, wax_.tex);
        set1i(progWax_, "uWax", 0);
        set4f(progWax_, "uView", view_.x, view_.y, view_.z, view_.w);
        set3f(progWax_, "uOpen", vec3(saturate((t_ + 0.03f) / 0.12f), gone_ < 0.f ? 0.f : saturate(gone_ / 0.5f), 0.06f * (std::floor(b_) + outc(frac(b_) * 3.f))));
        static const char* const N[6] = {"uHue[0]", "uHue[1]", "uHue[2]", "uHue[3]", "uHue[4]", "uHue[5]"};
        for (int i = 0; i < 6; i++) set3f(progWax_, N[i], hue(i));
        set2f(progWax_, "uTexel", 1.f / wax_.w, 1.f / wax_.h);
        glBindVertexArray(empty_);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        if (!curls_.empty()) {
            glUseProgram(progCurl_);
            setMat(progCurl_, "uVP", layout::camera(out_.w, out_.h).vp);
            set1f(progCurl_, "uLight", look_.light ? 1.f : 0.f);
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_LEQUAL);
            glDisable(GL_CULL_FACE);
            glBindVertexArray(curlVao_);
            glBindBuffer(GL_ARRAY_BUFFER, instVbo_);
            glBufferData(GL_ARRAY_BUFFER, curls_.size() * sizeof(Curl), curls_.data(), GL_STREAM_DRAW);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 2 * (CURL_N + 1), (GLsizei)curls_.size());
            glDisable(GL_DEPTH_TEST);
            glDepthFunc(GL_LESS);
        }
        ms_.resolve(out_);
    }

    struct Shaving { float at; vec2 p, v; float vz, size; uint64_t key; };
    GLuint progMark_, progCurl_ = 0, progWax_ = 0, progRewax_ = 0;
    GLuint empty_ = 0, markVao_ = 0, markVbo_ = 0, cornerVbo_ = 0, curlVao_ = 0, curlVbo_ = 0, instVbo_ = 0;
    ugl::Target out_, wax_;
    ugl::MsTarget ms_;
    Look look_;
    vec4 view_{0.f, 0.4f, 21.f, 12.f}, patch_{0.f, 0.f, 0.f, 0.f};
    float px_ = 0.03f;
    bool on_ = false;
    uint64_t seed_ = 1;
    double beat0_ = 0;
    float t_ = 0, gone_ = -1, edge_ = 1, spb_ = 0.46f; // seconds since the start, since the end; a beat's
    float b_ = 0;                                      // the stop motion's beat
    std::vector<Cut> cuts_;
    std::vector<Shaving> shavings_;
    std::vector<Curl> curls_;
    int lastCut_ = -1;
};

} // namespace notepad_scratch
