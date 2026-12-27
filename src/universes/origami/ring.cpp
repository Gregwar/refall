// ORIGAMI's drop, the turning ring (see ring.hpp).
#include "universes/origami/ring.hpp"

#include <cstddef>

#include "layout.hpp"

using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

namespace {

constexpr float EYE = 30.f;   // the eye's height over the sheet
constexpr float LEAVE = 0.95f; // seconds to go

const char* PAPER_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNrm;
layout(location = 2) in vec3 aFront;
layout(location = 3) in vec3 aBack;
layout(location = 4) in vec4 aEdge; // the distances to the facet's edges
layout(location = 5) in vec2 aMisc; // open to the sky, a white band along the edges
uniform mat4 uVP, uLightVP;
uniform vec3 uEye;
out vec3 vPos;
out vec4 vEdge;
out vec2 vMisc;
flat out vec3 vNrm;
flat out vec3 vCol;
void main() {
    vPos = aPos;
    vEdge = aEdge;
    vMisc = aMisc;
    // (the side turned to the eye: a facet is flat, so any of its corners tells)
    float s = dot(aNrm, uEye - aPos) >= 0.0 ? 1.0 : -1.0;
    vNrm = aNrm * s;
    vCol = s > 0.0 ? aFront : aBack;
    gl_Position = uVP * vec4(aPos, 1.0);
}
)";
const char* PAPER_FS = R"(#version 330 core
in vec3 vPos;
in vec4 vEdge;
in vec2 vMisc;
flat in vec3 vNrm;
flat in vec3 vCol;
out vec4 frag;
uniform mat4 uLightVP;
uniform vec3 uLight, uSheet;
uniform float uPx, uDark, uTexel, uFoil;
uniform sampler2DShadow uShadow;
float lit(vec3 p) {
    vec4 q = uLightVP * vec4(p, 1.0);
    vec3 s = q.xyz * 0.5 + 0.5;
    if (s.x < 0.0 || s.y < 0.0 || s.x > 1.0 || s.y > 1.0 || s.z > 1.0) return 1.0;
    float a = 0.0;
    for (int i = 0; i < 9; i++) a += texture(uShadow, vec3(s.xy + (vec2(float(i % 3), float(i / 3)) - 1.0) * uTexel * 1.7, s.z));
    return a / 9.0;
}
void main() {
    vec3 n = normalize(vNrm);
    float d = dot(n, uLight);
    float sun = max(d, 0.0) / uLight.z;
    if (d > 0.0) sun *= lit(vPos + n * 0.09);
    // a flat, open facet gets exactly the flat sheet's light
    float sky = 0.42 * vMisc.x * (0.72 + 0.28 * n.z);
    float edge = min(min(vEdge.x, vEdge.y), min(vEdge.z, vEdge.w));
    vec3 col = mix(vCol, uSheet, vMisc.y > 0.0 ? 1.0 - smoothstep(vMisc.y - uPx, vMisc.y + uPx, edge) : 0.0);
    vec3 c = col * (sky * vec3(0.93, 0.98, 1.09) + 0.58 * min(sun, 1.45) * vec3(1.05, 1.014, 0.935));
    // thin paper: a facet turned away from the light lets a little of it through
    c += col * col * vec3(1.0, 0.86, 0.7) * 0.16 * max(-d, 0.0) * vMisc.x;
    // a dark sheet's facets catch some light of their own
    float sheen = pow(max(dot(n, normalize(uLight + vec3(0.0, 0.0, 1.0))), 0.0), 14.0);
    c += uDark * (col * 0.5 + 0.025) * ((min(sun, 1.45) - 1.0) * 0.55 + 0.45 * (1.0 - n.z) + 0.25 * (1.0 - min(sun, 1.0)));
    c += uFoil * (col + 0.06) * sheen * min(sun, 1.0) * 0.5;
    // the crease, a fine pressed line
    float line = 1.0 - smoothstep(0.5 * uPx, 1.7 * uPx, edge);
    c *= 1.0 + line * mix(-0.13, 0.35, uDark);
    frag = vec4(max(c, 0.0), 1.0);
}
)";
const char* DEPTH_VS = R"(#version 330 core
layout(location = 0) in vec3 aPos;
uniform mat4 uLightVP;
void main() { gl_Position = uLightVP * vec4(aPos, 1.0); }
)";
const char* DEPTH_FS = R"(#version 330 core
out vec4 frag;
void main() { frag = vec4(1.0); }
)";
const char* OUT_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex, uShadow;
uniform vec4 uView;
uniform vec4 uLeft, uRight, uTitle, uName; // the HUD's columns, its corners
uniform vec3 uSheet;
uniform vec2 uLightXY, uTexel;
uniform float uMix, uCorners, uQuiet, uLevel, uWarm, uDark;
float box(vec2 p, vec4 r) {
    vec2 d = max(r.xy - p, p - r.zw);
    return 1.0 - smoothstep(-0.8, 1.3, max(d.x, d.y));
}
void main() {
    vec2 v = vUv * 2.0 - 1.0;
    vec2 w = uView.xy + v * uView.zw;
    if (abs(w.x) < 5.06 && w.y > -10.06) discard; // the well: a window over all this, never crossed
    vec4 s = texture(uTex, vUv);
    float q = max(max(box(w, uLeft), box(w, uRight)) * uQuiet, max(box(w, uTitle), box(w, uName)) * uCorners);
    vec3 c = mix(s.rgb, uSheet, q);
    float sh = texture(uShadow, vUv).r * 0.4 + (texture(uShadow, vUv + uTexel).r + texture(uShadow, vUv - uTexel).r
             + texture(uShadow, vUv + uTexel * vec2(1.0, -1.0)).r + texture(uShadow, vUv - uTexel * vec2(1.0, -1.0)).r) * 0.15;
    c *= 1.0 - sh * mix(0.32, 0.5, uDark);
    float light = uLevel * (1.0 + 0.06 * dot(v, uLightXY)) * (1.0 - 0.14 * dot(v * vec2(0.7, 1.0), v * vec2(0.7, 1.0)));
    float side = clamp(0.5 + 0.45 * dot(v, normalize(uLightXY)), 0.0, 1.0);
    c *= mix(vec3(1.0), mix(vec3(0.965, 0.985, 1.03), vec3(1.04, 1.0, 0.95), side), uWarm) * light;
    frag = vec4(c * uMix, uMix);
}
)";

float ease(float u) { u = saturate(u); return u * u * (3.f - 2.f * u); }
float easeOut(float u) { u = 1.f - saturate(u); return 1.f - u * u * u; }

} // namespace

void OrigamiRing::Spring::step(float to, float freq, float damp, float dt) {
    const float w = TAU * freq;
    for (int i = 0; i < 4; i++) {
        v += (w * w * (to - x) - 2.f * damp * w * v) * dt * 0.25f;
        x += v * dt * 0.25f;
    }
}

void OrigamiRing::init() {
    progPaper_ = ugl::program(PAPER_VS, PAPER_FS, "origami drop paper");
    progDepth_ = ugl::program(DEPTH_VS, DEPTH_FS, "origami drop shadows");
    progOut_ = ugl::program(ugl::FULLSCREEN_VS, OUT_FS, "origami drop out");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    const int size[6] = {3, 3, 3, 3, 4, 2};
    const size_t at[6] = {offsetof(Vtx, p), offsetof(Vtx, n), offsetof(Vtx, c), offsetof(Vtx, b), offsetof(Vtx, d), offsetof(Vtx, ao)};
    for (int i = 0; i < 6; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, size[i], GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)at[i]);
    }
    glBindVertexArray(0);
    shadowSize_ = gfx::shadowSize(2048);
    glGenTextures(1, &shadowTex_);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, shadowSize_, shadowSize_, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &shadowFbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    glDrawBuffer(GL_NONE);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void OrigamiRing::resize(int width, int height) {
    w_ = width;
    h_ = height;
    ms_.create(width, height, 4);
    flat_.create(width, height, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
}

OrigamiRing::~OrigamiRing() {
    ms_.destroy();
    flat_.destroy();
    for (GLuint p : {progPaper_, progDepth_, progOut_}) glDeleteProgram(p);
    if (shadowFbo_) glDeleteFramebuffers(1, &shadowFbo_);
    if (shadowTex_) glDeleteTextures(1, &shadowTex_);
    if (vao_) glDeleteVertexArrays(1, &vao_);
    if (vbo_) glDeleteBuffers(1, &vbo_);
}

// ---- Time.
void OrigamiRing::drop() {
    on_ = true;
    ending_ = false;
    t_ = out_ = 0.f;
    bar_ = 0.f;
    beats_ = 0;
    beat_ = -1;
    clock_ = spin_ = 0.f;
    turn_ = Spring();
    target_ = 0.f;
}

void OrigamiRing::update(const MusicState& m, float dt) {
    if (!active() || dt <= 0.f) return;
    t_ += dt;
    if (!m.inDrop && t_ > 0.2f) ending_ = true;
    if (ending_) out_ += dt;
    // the music's beats; the hit is one, and a bar's first
    bar_ += dt;
    clock_ += dt;
    bool beat = false, bar = false;
    if (m.hasSong) {
        const long b = (long)std::floor(m.beat + 0.02);
        if (beat_ >= 0 && b > beat_ && t_ > 0.15f) { beat = true; bar = b % 4 == 0; }
        beat_ = b;
    } else if (clock_ > 0.5f) { clock_ = 0.f; beat = true; bar = (beats_ + 1) % 4 == 0; }
    if (beat) beats_++;
    if (bar) bar_ = 0.f;
    if (!ending_) amount_ = easeOut(t_ / 0.14f);
    else amount_ = 1.f - ease(out_ / LEAVE);
    if (beat && !ending_) target_ += bar ? PI : 0.5f * PI;
    turn_.step(target_, 2.6f, 0.62f, dt);
    spin_ += dt * (0.12f + 0.5f * std::exp(-2.f * bar_));
    if (ending_ && out_ > LEAVE + 0.25f) on_ = false;
}

// ---- Facets.
// A facet, its corners' distances to its edges kept for the creases (open: a bit per edge ab, bc, ca without a crease)
void OrigamiRing::tri(vec3 a, vec3 b, vec3 c, const vec3& front, const vec3& back, float ao, float band, int open) {
    vec3 n = cross(b - a, c - a);
    const float l = length(n);
    if (l < 1e-6f) return;
    n = n / l;
    const float hc = l / std::max(1e-4f, length(b - a)), ha = l / std::max(1e-4f, length(c - b)), hb = l / std::max(1e-4f, length(a - c));
    const float o0 = open & 1 ? 99.f : 0.f, o1 = open & 2 ? 99.f : 0.f, o2 = open & 4 ? 99.f : 0.f;
    v_.push_back({a, n, front, back, {o0, ha + o1, o2, 99.f}, ao, band});
    v_.push_back({b, n, front, back, {o0, o1, hb + o2, 99.f}, ao, band});
    v_.push_back({c, n, front, back, {hc + o0, o1, o2, 99.f}, ao, band});
}

void OrigamiRing::ground(float z, const vec3& c) {
    const float x = viewH_.x * 1.6f + 6.f, y = viewH_.y * 1.6f + 6.f;
    tri({-x, -y, z}, {x, -y, z}, {x, y, z}, c, c, 1.f, 0.f, 7);
    tri({-x, -y, z}, {x, y, z}, {-x, y, z}, c, c, 1.f, 0.f, 7);
}

// The ring: a kaleidocycle, sixteen tetrahedra hinged edge to edge, turning through its own centre.
void OrigamiRing::build(const Look& k) {
    ground(0.f, k.sheet);
    const int N = 16;
    const float D = TAU / N, cd = std::cos(D), sd = std::sin(D);
    const float al = turn_.x, s = std::sin(al), c = std::cos(al);
    // Each hinge k lies in the upright plane at k D, its middle at (rho, zeta), turned by alpha there; the next one's
    // is square to it, and both square to the line between their middles (its length the same: solved exactly).
    float rho1 = cd / (sd * sd), rho0 = rho1 * cd + s * s, dz = s * c;
    const float hh = std::sqrt(rho0 * rho0 + rho1 * rho1 - 2.f * rho0 * rho1 * cd + dz * dz);
    const float size = 5.7f * lerpf(0.35f, 1.f, amount_) / hh;
    rho0 *= size; rho1 *= size; dz *= size;
    const float al1 = std::atan2(-cd * c, s), half = 4.3f * lerpf(0.35f, 1.f, amount_);
    const float z0 = 5.4f * amount_ - 6.f * (1.f - amount_);
    vec3 cols[4][2] = {{k.other, k.other}, {k.paper[1], k.paper[1]}, {k.paper[7], k.paper[7]}, {k.paper[5], k.paper[5]}};
    for (auto& c : cols) c[1] = lerp(c[1], k.sheet, 0.3f); // every other unit a shade nearer the sheet
    auto hinge = [&](int i, vec3& p, vec3& q) {
        const float f = i * D + spin_, r = i & 1 ? rho1 : rho0, a = i & 1 ? al1 : al, z = i & 1 ? 0.5f * dz : -0.5f * dz;
        const vec3 rad(std::cos(f), std::sin(f), 0.f), m = rad * r + vec3(0, 0, z0 + z), d = rad * std::cos(a) + vec3(0, 0, std::sin(a));
        p = m + d * half;
        q = m - d * half;
    };
    for (int i = 0; i < N; i++) {
        vec3 a0, a1, b0, b1;
        hinge(i, a0, a1);
        hinge(i + 1, b0, b1);
        // the four faces, the same papers on every one: the whole ring turns its colour at each quarter turn
        auto face = [&](const vec3& p, const vec3& q, const vec3& r, const vec3& in, const vec3& col) {
            // (each a low pyramid of three facets, as a folded unit's)
            vec3 n = normalize(cross(q - p, r - p));
            if (dot(n, in - p) > 0.f) n = n * -1.f;
            const vec3 top = (p + q + r) / 3.f + n * 0.85f, e[3] = {p, q, r};
            for (int t = 0; t < 3; t++) {
                const vec3 &u = e[t], &w = e[(t + 1) % 3];
                const bool ccw = dot(cross(w - u, top - u), n) > 0.f;
                if (ccw) tri(u, w, top, col, col, 1.f, 0.17f);
                else tri(w, u, top, col, col, 1.f, 0.17f);
            }
        };
        const bool odd = i & 1;
        const vec3 &e0 = odd ? b0 : a0, &e1 = odd ? b1 : a1, &o0 = odd ? a0 : b0, &o1 = odd ? a1 : b1;
        face(e0, e1, o0, o1, cols[0][i & 1]);
        face(e0, e1, o1, o0, cols[1][i & 1]);
        face(o0, o1, e0, e1, cols[2][i & 1]);
        face(o0, o1, e1, e0, cols[3][i & 1]);
    }
}

void OrigamiRing::draw(const ugl::Target& scene, const Look& k) {
    if (!active()) return;
    viewH_ = k.viewH;
    v_.clear();
    build(k);
    const mat4 vp = mat4::perspective(2.f * std::atan(k.viewH.y / EYE), k.viewH.x / k.viewH.y, 2.f, 80.f) *
                    mat4::lookAt(vec3(k.viewC.x, k.viewC.y, EYE), vec3(k.viewC.x, k.viewC.y, 0.f), vec3(0, 1, 0));
    const float r = k.viewH.x * 1.12f;
    const vec3 L = k.light;
    const mat4 lvp = mat4::ortho(-r, r, -r, r, 1.f, 120.f) * mat4::lookAt(L * 60.f, vec3(0.f), vec3(0, 1, 0));
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, v_.size() * sizeof(Vtx), v_.data(), GL_STREAM_DRAW);
    const float px = 2.f * k.viewH.y / h_;
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glViewport(0, 0, shadowSize_, shadowSize_);
    glClear(GL_DEPTH_BUFFER_BIT);
    glUseProgram(progDepth_);
    setMat(progDepth_, "uLightVP", lvp);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(2.f, 3.f);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v_.size());
    glDisable(GL_POLYGON_OFFSET_FILL);
    ms_.bind();
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    const GLuint p = progPaper_;
    glUseProgram(p);
    setMat(p, "uVP", vp);
    set3f(p, "uEye", vec3(k.viewC.x, k.viewC.y, EYE));
    set1f(p, "uPx", px);
    setMat(p, "uLightVP", lvp);
    set3f(p, "uLight", L);
    set3f(p, "uSheet", k.sheet);
    set1f(p, "uDark", k.dark);
    set1f(p, "uFoil", k.variant == 4 ? 1.f : 0.f);
    set1f(p, "uTexel", 1.f / shadowSize_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    set1i(p, "uShadow", 0);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v_.size());
    glDisable(GL_DEPTH_TEST);
    ms_.resolve(flat_);

    // over the flat sheet, but in the well; at the very end the old sheet comes back under it
    scene.bind();
    glEnable(GL_BLEND);
    glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE);
    glUseProgram(progOut_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, k.shadows);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, flat_.tex);
    set1i(progOut_, "uTex", 0);
    set1i(progOut_, "uShadow", 1);
    set4f(progOut_, "uView", k.viewC.x, k.viewC.y, k.viewH.x, k.viewH.y);
    const float *a = layout::LEFT_COLUMN, *b = layout::RIGHT_COLUMN;
    set4f(progOut_, "uLeft", a[0], a[1], a[2], a[3]);
    set4f(progOut_, "uRight", b[0], b[1], b[2], b[3]);
    set3f(progOut_, "uSheet", k.sheet);
    const float cx = k.viewC.x - k.viewH.x, cy = k.viewC.y + k.viewH.y, by = k.viewC.y - k.viewH.y;
    set4f(progOut_, "uTitle", cx - 4.f, cy - 1.7f, cx + 7.4f, cy + 4.f);
    set4f(progOut_, "uName", cx - 4.f, by - 4.f, cx + 6.2f, by + 2.4f);
    set1f(progOut_, "uCorners", 0.6f * amount_);
    set1f(progOut_, "uQuiet", 0.3f * amount_);
    set2f(progOut_, "uLightXY", L.x, L.y);
    set2f(progOut_, "uTexel", 3.f / w_, 3.f / h_);
    set1f(progOut_, "uLevel", k.level);
    set1f(progOut_, "uWarm", k.warm);
    set1f(progOut_, "uDark", k.dark);
    set1f(progOut_, "uMix", ending_ ? 1.f - ease((out_ - 0.9f) / 0.25f) : 1.f);
    ugl::drawFullscreen();
    glBindVertexArray(0);
    glDisable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
}
