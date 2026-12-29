// BLUEPRINT's machines on the GPU (see drafting.hpp).
#include "universes/blueprint/drafting.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

namespace blueprint {

using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

namespace {
// A view: the machine's point -> the view's axes (board units) -> the sheet, nearer things larger by uK.
const char* VIEW_GLSL = R"(
uniform mat4 uPart, uTurn;
uniform vec3 uOff;
uniform vec4 uSheet;   // the view's center on the sheet (clip), the sheet's half extent
uniform vec4 uDepth;   // A, B of the depth, its share d0, d1
uniform float uK;
vec4 toClip(vec3 q) {
    float w = 1.0 - uK * q.z;
    float z = uDepth.x * q.z + uDepth.y; // (over w: -1 near .. 1 far)
    z = (uDepth.z + uDepth.w - 1.0) * w + z * (uDepth.w - uDepth.z);
    return vec4(q.xy / uSheet.zw + uSheet.xy * w, z, w);
}
)";
const char* FACE_VS = R"(
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNor;
out vec3 vN, vM, vQ, vP;
void main() {
    vec4 m = uPart * vec4(aPos, 1.0);
    vec3 q = (uTurn * m).xyz + uOff;
    vP = aPos;
    vM = m.xyz;
    vQ = q;
    vN = (uTurn * vec4((uPart * vec4(aNor, 0.0)).xyz, 0.0)).xyz;
    gl_Position = toClip(q);
}
)";
const char* FACE_FS = R"(
in vec3 vN, vM, vQ, vP;
out vec4 frag;
uniform float uSolid, uReach;
#ifdef CUT
uniform vec4 uCut;
#endif
uniform vec3 uInk, uTone, uPaper, uMetal, uAccent, uLight;
uniform float uWash, uColor, uGlow, uHatchDir, uK2, uUnit;
float ruled(float u, float sp, float w) { // parallel lines: spacing in pixels, w their half width
    float d = abs(fract(u / sp + 0.5) - 0.5) * sp;
    return clamp(w + 0.5 - d, 0.0, 1.0);
}
void main() {
#ifdef CUT
    if (dot(uCut.xyz, vM) > uCut.w) discard;
    // (a hair nearer from inside: over the face of a part it stands on)
    gl_FragDepth = gl_FragCoord.z - (gl_FrontFacing ? 0.0 : 0.0003);
#endif
    if (uSolid < 1.0 && length(vP) > uReach * uSolid) discard;
    vec3 n = normalize(vN);
    vec3 e = normalize(vec3(0.0, 0.0, 1.0) - uK2 * vQ);
    vec2 px = gl_FragCoord.xy;
    vec3 col;
    float a;
#ifdef CUT
    if (!gl_FrontFacing) {
        // the section's own face (the solid's inside, seen through the plane): flat, hatched
        float h = ruled((px.x * uHatchDir + px.y) * 0.7071, uUnit * 0.27, uUnit * 0.018 + 0.25);
        vec3 flat_ = mix(uPaper, uMetal, 0.72);
        vec3 inC = mix(flat_, uMetal * 0.42, h * 0.6);
        inC = mix(inC, uAccent * 1.15, uGlow * 0.55);
        float wa = clamp(uWash * (0.10 + 0.75 * h), 0.0, 1.0);
        col = mix(uTone * wa, inC, uColor);
        a = mix(wa, 1.0, uColor);
    } else
#endif
    {
        if (dot(n, e) < 0.0) n = -n;
        float l = dot(n, uLight) * 0.5 + 0.5;
        // on the paper: a wash of the ink, paler where the light falls
        float wa = uWash * (0.02 + 0.24 * l * l);
        // in colour: a drafted metal, its light in soft steps, its shade ruled by the pen
        float d = max(dot(n, uLight), 0.0);
        vec3 h2 = normalize(uLight + e);
        float sp = pow(max(dot(n, h2), 0.0), 26.0);
        float rim = pow(1.0 - max(dot(n, e), 0.0), 3.0);
        float dark = 1.0 - smoothstep(0.18, 0.62, l);
        float rule = ruled((px.x - px.y) * 0.7071, uUnit * 0.17, uUnit * 0.006 + 0.2) * dark;
        vec3 c = uMetal * (0.10 + 0.22 * l + 0.78 * d) + uMetal * vec3(0.35, 0.55, 0.95) * 0.16 * (1.0 - l);
        c += (uMetal * 0.6 + 0.4) * sp * 0.34;
        c += uInk * rim * 0.09;
        c *= 1.0 - rule * 0.34;
        c = c * 0.66 + uPaper * 0.35;                     // (seen in the sheet's own blue: the pieces stay the brightest)
        c = mix(c, uAccent * (0.42 + 0.5 * l), uGlow * 0.7);
        col = mix(uTone * wa, c, uColor);
        a = mix(wa, 1.0, uColor);
    }
    frag = vec4(col, a);
}
)";
const char* ONTO_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uFace, uDepthT;
uniform vec4 uAB;    // the depth's A, B, k; the shade's amount
uniform vec2 uStep;  // a board unit, in uv
uniform float uNearer; // the share of the depth taken by the views in front
float zAt(vec2 uv) {
    float d = texture(uDepthT, uv).r;
    d = d < uNearer ? d / uNearer : (d - uNearer) / (1.0 - uNearer);
    d = d * 2.0 - 1.0;
    return (d - uAB.y) / (uAB.x + uAB.z * d);
}
void main() {
    vec4 c = texture(uFace, vUv);
    if (uAB.w > 0.001) {
        // corners and what stands behind something else: darker, by how much nearer things around are
        float z = zAt(vUv), s = 0.0;
        float a0 = fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453) * 0.785;
        for (int i = 0; i < 10; i++) {
            float a = a0 + float(i) * 2.39996, r = 0.12 + 0.085 * float(i);
            float d = zAt(vUv + vec2(cos(a), sin(a)) * r * uStep) - z;
            s += smoothstep(0.03, 0.5, d) * (1.0 - smoothstep(1.2, 4.0, d));
        }
        c.rgb *= 1.0 - uAB.w * 0.62 * s / 10.0 * step(0.001, c.a);
    }
    frag = c;
}
)";
const char* LINE_VS = R"(
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec3 aA;
layout(location = 2) in vec3 aB;
layout(location = 3) in vec3 aN0;
layout(location = 4) in vec3 aN1;
layout(location = 5) in vec4 aS;   // s0, s1, start, dur
layout(location = 6) in vec3 aW;   // run, weight, smooth
uniform float uDrawn, uHidden, uWidth, uAlpha;
uniform vec2 uRes;
uniform vec4 uCut;
uniform float uCutting;
flat out vec4 vSeg;   // pixels
flat out vec4 vD;     // depth 0, 1, width, dash run
flat out vec3 vI;     // ink, hidden only, the chain's length per pixel
void main() {
    gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
    vSeg = vec4(0.0); vD = vec4(0.0); vI = vec3(0.0);
    // how far the pen is along the chain: it sets off and stops gently
    float t = clamp((uDrawn * 1.06 - aS.z) / max(aS.w, 1e-4), 0.0, 1.0);
    t = t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
    if (t <= aS.x) return;
    float far = clamp((t - aS.x) / max(aS.y - aS.x, 1e-6), 0.0, 1.0);
    vec4 ma = uPart * vec4(aA, 1.0), mb = uPart * vec4(mix(aA, aB, far), 1.0);
    if (uCutting > 0.5 && aW.z < 1.5) { // cut with the solid
        float da = uCut.w - dot(uCut.xyz, ma.xyz), db = uCut.w - dot(uCut.xyz, mb.xyz);
        if (da < 1e-4 && db < 1e-4) return;
        if (da < 0.0) ma = mix(ma, mb, da / (da - db));
        else if (db < 0.0) mb = mix(mb, ma, db / (db - da));
    }
    vec3 a = (uTurn * ma).xyz + uOff, b = (uTurn * mb).xyz + uOff;
    float w = aW.y * uWidth;
    float hid = 0.0, faint = 1.0;
    if (aW.z < 1.5) {
        vec3 e = vec3(0.0, 0.0, 1.0) - uK * (a + b) * 0.5;
        vec3 n0 = (uTurn * vec4((uPart * vec4(aN0, 0.0)).xyz, 0.0)).xyz, n1 = (uTurn * vec4((uPart * vec4(aN1, 0.0)).xyz, 0.0)).xyz;
        float f0 = dot(n0, e), f1 = dot(n1, e);
        bool outline = f0 * f1 < 0.0;
        if (aW.z > 0.5 && !outline) return;               // a smooth surface: its outline only
        if (f0 < 0.0 && f1 < 0.0 && uCutting < 0.5) {
            if (uHidden <= 0.0) return;                   // round the back
            hid = 1.0;
        }
        w *= outline ? 1.35 : 0.68;                       // (a thick outline, thin edges within)
        if (!outline) faint = 0.86;
    } else w *= 1.4;
    // in front of the eye
    if (uK > 0.0) {
        float zn = 0.955 / uK;
        if (a.z > zn && b.z > zn) return;
        if (a.z > zn) a = mix(b, a, (zn - b.z) / (a.z - b.z));
        if (b.z > zn) b = mix(a, b, (zn - a.z) / (b.z - a.z));
    }
    vec4 ca = toClip(a), cb = toClip(b);
    // (a hair nearer than the faces it edges)
    const float LIFT = 0.012;
    vec4 la = toClip(a + (vec3(0, 0, 1) - uK * a) * LIFT), lb = toClip(b + (vec3(0, 0, 1) - uK * b) * LIFT);
    vec2 pa = (ca.xy / ca.w * 0.5 + 0.5) * uRes, pb = (cb.xy / cb.w * 0.5 + 0.5) * uRes;
    vec2 d = pb - pa;
    float L = length(d);
    vec2 u = L > 1e-4 ? d / L : vec2(1.0, 0.0), n = vec2(-u.y, u.x);
    float hw = w * 0.5 + 1.0;
    vec2 p = mix(pa - u * hw, pb + u * hw, aPos.x * 0.5 + 0.5) + n * aPos.y * hw;
    vSeg = vec4(pa, pb);
    vD = vec4(la.z / la.w * 0.5 + 0.5, lb.z / lb.w * 0.5 + 0.5, w, aW.x * length(uTurn[0].xyz));
    vI = vec3(uAlpha * faint, hid, length(b - a) / max(L, 1e-3));
    gl_Position = vec4(p / uRes * 2.0 - 1.0, 0.0, 1.0);
}
)";
const char* LINE_FS = R"(#version 330 core
flat in vec4 vSeg;
flat in vec4 vD;
flat in vec3 vI;
out vec4 frag;
uniform sampler2D uDepthT;
uniform vec3 uInk, uHidInk, uAccent;
uniform float uHidden, uGlowL, uUnit;
void main() {
    vec2 d = vSeg.zw - vSeg.xy;
    float L = max(length(d), 1e-4);
    vec2 u = d / L, n = vec2(-u.y, u.x), p = gl_FragCoord.xy - vSeg.xy;
    float along = clamp(dot(p, u), 0.0, L), hw = vD.z * 0.5;
    float r = length(p - u * along);
    float a = hw < 0.5 ? clamp(1.0 - r, 0.0, 1.0) * hw * 2.0 : clamp(hw + 0.5 - r, 0.0, 1.0);
    if (a <= 0.0) discard;
    // seen or hidden: asked where the line itself runs, not at this pixel (its whole width goes the same way)
    float seen = 0.0;
    if (vI.y < 0.5) {
        ivec2 top = textureSize(uDepthT, 0) - 1;
        for (int k = -1; k <= 1; k += 2) {
            float s = clamp(along + float(k) * 0.75, 0.0, L);
            float z = mix(vD.x, vD.y, s / L);
            vec2 c = vSeg.xy + u * s;
            float far = 0.0;
            for (int j = -1; j <= 1; j++) far = max(far, texelFetch(uDepthT, clamp(ivec2(c + n * float(j) * 1.25), ivec2(0), top), 0).r);
            seen += z <= far + 1e-6 ? 0.5 : 0.0;
        }
    }
    float dash = 1.0;
    if (seen < 1.0) {
        float f = fract((vD.w + along * vI.z) / (uUnit * 0.30));
        float px = uUnit * 0.30 / max(vI.z, 1e-4);
        dash = clamp((0.6 - f) * px, 0.0, 1.0) * clamp(f * px + 0.5, 0.0, 1.0);
    }
    float vis = a * seen, hid = a * (1.0 - seen) * dash * uHidden * 0.8;
    float al = (vis + hid) * vI.x;
    vec3 c = mix(uHidInk, mix(uInk, uAccent, uGlowL * 0.8), vis / max(vis + hid, 1e-4));
    frag = vec4(c * al, al);
}
)";
std::string glsl(const char* a, const char* b = "") { return std::string("#version 330 core\n") + a + b; }

vec2 depthAB(const View& v) { // near -> -1, far -> 1, over w = 1 - k z
    const float zn = v.k > 0.f ? std::min(v.zNear, 0.93f / v.k) : v.zNear, zf = v.zFar;
    const float A = (2.f - v.k * (zf + zn)) / (zf - zn);
    return {A, 1.f - v.k * zf - A * zf};
}
} // namespace

bool Drafting::init() {
    progFace_ = ugl::program(glsl(VIEW_GLSL, FACE_VS).c_str(), glsl(FACE_FS).c_str(), "blueprint faces");
    progCut_ = ugl::program(glsl(VIEW_GLSL, FACE_VS).c_str(), glsl("#define CUT\n", FACE_FS).c_str(), "blueprint cut faces");
    progLine_ = ugl::program(glsl(VIEW_GLSL, LINE_VS).c_str(), LINE_FS, "blueprint edges");
    progOnto_ = ugl::program(ugl::FULLSCREEN_VS, ONTO_FS, "blueprint onto");
    const float q[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quad_);
    glBindBuffer(GL_ARRAY_BUFFER, quad_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STATIC_DRAW);
    glGenVertexArrays(1, &cutVao_);
    glGenBuffers(1, &cutVbo_);
    edgeVao(cutVao_, cutVbo_);
    return true;
}

Drafting::~Drafting() {
    faceT_.destroy();
    for (GLuint p : {progFace_, progCut_, progLine_, progOnto_}) if (p) glDeleteProgram(p);
    for (auto& l : loaded_)
        if (l) {
            glDeleteVertexArrays(1, &l->vaoTri); glDeleteVertexArrays(1, &l->vaoEdge);
            glDeleteBuffers(1, &l->vboTri); glDeleteBuffers(1, &l->vboEdge);
        }
    if (quad_) glDeleteBuffers(1, &quad_);
    if (cutVao_) glDeleteVertexArrays(1, &cutVao_);
    if (cutVbo_) glDeleteBuffers(1, &cutVbo_);
}

void Drafting::resize(int w, int h) {
    w_ = w; h_ = h;
    faceT_.create(w, h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    faceT_.attachDepthTexture();
}

void Drafting::bindEdges(int first) {
    const size_t st = sizeof(Edge), at0 = (size_t)first * st;
    const int sizes[6] = {3, 3, 3, 3, 4, 3};
    const size_t offs[6] = {offsetof(Edge, a), offsetof(Edge, b), offsetof(Edge, n0), offsetof(Edge, n1), offsetof(Edge, s0), offsetof(Edge, run)};
    for (int i = 0; i < 6; i++) glVertexAttribPointer(1 + i, sizes[i], GL_FLOAT, GL_FALSE, (GLsizei)st, (void*)(at0 + offs[i]));
}

void Drafting::edgeVao(GLuint vao, GLuint vbo) {
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, quad_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    bindEdges(0);
    for (int i = 1; i <= 6; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribDivisor(i, 1);
    }
    glBindVertexArray(0);
}

Drafting::Loaded& Drafting::get(int s) {
    if (loaded_[s]) return *loaded_[s];
    auto l = std::make_unique<Loaded>();
    l->m = makeMachine(s);
    std::vector<Vert> v;
    std::vector<Edge> e;
    for (const Solid& o : l->m.solids) {
        Range r{(int)v.size(), (int)o.tri.size(), (int)e.size(), (int)o.edges.size(), 0.f};
        for (const Vert& q : o.tri) r.reach = std::max(r.reach, std::sqrt(q.p[0] * q.p[0] + q.p[1] * q.p[1] + q.p[2] * q.p[2]));
        r.reach *= 1.001f;
        l->ranges.push_back(r);
        v.insert(v.end(), o.tri.begin(), o.tri.end());
        e.insert(e.end(), o.edges.begin(), o.edges.end());
    }
    glGenVertexArrays(1, &l->vaoTri);
    glGenBuffers(1, &l->vboTri);
    glBindVertexArray(l->vaoTri);
    glBindBuffer(GL_ARRAY_BUFFER, l->vboTri);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vert), v.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)(sizeof(float) * 3));
    glGenVertexArrays(1, &l->vaoEdge);
    glGenBuffers(1, &l->vboEdge);
    glBindBuffer(GL_ARRAY_BUFFER, l->vboEdge);
    glBufferData(GL_ARRAY_BUFFER, e.size() * sizeof(Edge), e.data(), GL_STATIC_DRAW);
    edgeVao(l->vaoEdge, l->vboEdge);
    loaded_[s] = std::move(l);
    return *loaded_[s];
}
const Machine& Drafting::machine(int s) { return get(s).m; }
void Drafting::prepare(int s) { get(s); }

float Drafting::partDrawn(const View& v, const Part& p) {
    // (each part takes a third of the drawing's time)
    return saturate((v.drawn * 1.34f - p.order) / 0.34f);
}

mat4 Drafting::poseOf(const Loaded& l, const View& v, size_t i) const {
    const Part& p = l.m.parts[i];
    // it comes into its place, along its axis, as it is drawn
    const float d = partDrawn(v, p), come = 1.f - d;
    const float a = v.apart + 0.35f * come * come * come;
    return translate(p.apart.x * a, p.apart.y * a, p.apart.z * a) * at_[i];
}

vec2 Drafting::place(const View& v, const vec3& p) {
    const vec4 q = v.turn * vec4(p, 1.f);
    const float w = 1.f - v.k * (q.z + v.off.z);
    return {v.center.x + (q.x + v.off.x) / w, v.center.y + (q.y + v.off.y) / w};
}

void Drafting::common(GLuint prog, const View& v, vec2 vc, vec2 vh) const {
    glUseProgram(prog);
    setMat(prog, "uTurn", v.turn);
    set3f(prog, "uOff", v.off);
    set4f(prog, "uSheet", (v.center.x - vc.x) / vh.x, (v.center.y - vc.y) / vh.y, vh.x, vh.y);
    const vec2 ab = depthAB(v);
    set4f(prog, "uDepth", ab.x, ab.y, v.d0, v.d1);
    set1f(prog, "uK", v.k);
    set4f(prog, "uCut", v.cut.x, v.cut.y, v.cut.z, v.cut.w);
}

void Drafting::faces(int s, const std::vector<View>& views, double bars, const Inks& inks, vec2 vc, vec2 vh, GLuint onto, float shade) {
    Loaded& l = get(s);
    l.m.pose(bars, at_, glow_);
    faceT_.bind();
    glClearColor(0, 0, 0, 0);
    glDepthMask(GL_TRUE);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
    glBindVertexArray(l.vaoTri);
    const float unit = h_ / (2.f * vh.y);
    for (const View& v : views) for (const bool cut : {false, true}) { // (the parts a section cuts, apart)
        if (v.drawn <= 0.f || (cut && !v.cutting)) continue;
        const GLuint p = cut ? progCut_ : progFace_;
        common(p, v, vc, vh);
        set1f(p, "uK2", v.k);
        set1f(p, "uUnit", unit);
        set1f(p, "uColor", v.color);
        set3f(p, "uInk", inks.line);
        set3f(p, "uTone", lerp(inks.line, inks.hidden, 0.55f));
        set3f(p, "uPaper", inks.paper);
        set3f(p, "uAccent", inks.accent);
        set3f(p, "uLight", normalize(inks.light));
        const GLint uPart = ugl::U(p, "uPart"), uMetal = ugl::U(p, "uMetal"), uSolid = ugl::U(p, "uSolid"), uReach = ugl::U(p, "uReach"), uGlow = ugl::U(p, "uGlow"), uDir = ugl::U(p, "uHatchDir"), uWash = ugl::U(p, "uWash");
        for (size_t i = 0; i < l.m.parts.size(); i++) {
            const Part& q = l.m.parts[i];
            const float d = partDrawn(v, q);
            if (d <= 0.02f || cut != (v.cutting && q.cut)) continue;
            const Range& r = l.ranges[q.solid];
            const mat4 at = poseOf(l, v, i);
            glUniformMatrix4fv(uPart, 1, GL_FALSE, at.m);
            const vec3& m = inks.metal[q.metal];
            glUniform3f(uMetal, m.x, m.y, m.z);
            glUniform1f(uSolid, d >= 0.9f ? 1.f : d / 0.9f);
            glUniform1f(uReach, r.reach);
            glUniform1f(uGlow, glow_[i] * v.glow);
            glUniform1f(uDir, i % 2 ? 1.f : -1.f);
            glUniform1f(uWash, v.wash * smoothstepf(0.45f, 1.f, d));
            glDrawArrays(GL_TRIANGLES, r.tri0, r.triN);
        }
    }
    glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, onto);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(progOnto_);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, faceT_.depthTex);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, faceT_.tex);
    set1i(progOnto_, "uFace", 0);
    set1i(progOnto_, "uDepthT", 1);
    const View& v0 = views.back();
    const vec2 ab = depthAB(v0);
    set4f(progOnto_, "uAB", ab.x, ab.y, v0.k, shade);
    set1f(progOnto_, "uNearer", v0.d0);
    set2f(progOnto_, "uStep", 0.5f / vh.x, 0.5f / vh.y);
    ugl::drawFullscreen();
}

// The section's outline: each triangle of the solids it cuts gives a piece of it.
void Drafting::slice(const Loaded& l, const View& v) {
    cutLines_.clear();
    for (size_t i = 0; i < l.m.parts.size(); i++) {
        const Part& q = l.m.parts[i];
        if (!q.cut || partDrawn(v, q) < 0.9f) continue;
        const mat4 m = poseOf(l, v, i);
        const vec3 N(v.cut.x, v.cut.y, v.cut.z);
        const vec3 n(N.x * m.at(0, 0) + N.y * m.at(1, 0) + N.z * m.at(2, 0), N.x * m.at(0, 1) + N.y * m.at(1, 1) + N.z * m.at(2, 1),
                     N.x * m.at(0, 2) + N.y * m.at(1, 2) + N.z * m.at(2, 2));
        const float w = v.cut.w - (N.x * m.at(0, 3) + N.y * m.at(1, 3) + N.z * m.at(2, 3));
        const Range& r = l.ranges[q.solid];
        if (std::fabs(w) > r.reach) continue;
        const std::vector<Vert>& t = l.m.solids[q.solid].tri;
        for (size_t k = 0; k + 2 < t.size(); k += 3) {
            float d[3];
            for (int j = 0; j < 3; j++) d[j] = n.x * t[k + j].p[0] + n.y * t[k + j].p[1] + n.z * t[k + j].p[2] - w + 1e-6f;
            const bool s0 = d[0] > 0, s1 = d[1] > 0, s2 = d[2] > 0;
            if (s0 == s1 && s1 == s2) continue;
            vec3 e[2];
            int c = 0;
            for (int j = 0; j < 3 && c < 2; j++) {
                const int o = (j + 1) % 3;
                if ((d[j] > 0) == (d[o] > 0)) continue;
                const float f = d[j] / (d[j] - d[o]);
                const float *a = t[k + j].p, *b = t[k + o].p;
                e[c++] = vec3(a[0] + (b[0] - a[0]) * f, a[1] + (b[1] - a[1]) * f, a[2] + (b[2] - a[2]) * f);
            }
            if (c < 2) continue;
            auto to = [&](const vec3& p) { const vec4 g = m * vec4(p, 1.f); return vec3(g.x, g.y, g.z); };
            const vec3 a = to(e[0]), b = to(e[1]);
            cutLines_.push_back({{a.x, a.y, a.z}, {b.x, b.y, b.z}, {0, 0, 0}, {0, 0, 0}, 0.f, 1.f, 0.f, 0.01f, 0.f, 1.f, 2.f});
        }
    }
}

void Drafting::lines(int s, const std::vector<View>& views, double bars, const Inks& inks, vec2 vc, vec2 vh, float widthPx) {
    Loaded& l = get(s);
    l.m.pose(bars, at_, glow_);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendEquation(GL_MAX);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, faceT_.depthTex);
    for (const View& v : views) {
        if (v.drawn <= 0.f || v.ink <= 0.004f) continue;
        const GLuint p = progLine_;
        common(p, v, vc, vh);
        set1i(p, "uDepthT", 0);
        set2f(p, "uRes", (float)w_, (float)h_);
        set3f(p, "uInk", inks.line);
        set3f(p, "uHidInk", inks.hidden);
        set3f(p, "uAccent", inks.accent);
        set1f(p, "uHidden", v.hidden);
        set1f(p, "uWidth", widthPx * v.weight);
        set1f(p, "uAlpha", v.ink);
        set1f(p, "uUnit", 1.f);
        const GLint uPart = ugl::U(p, "uPart"), uDrawn = ugl::U(p, "uDrawn"), uCutting = ugl::U(p, "uCutting"), uGlow = ugl::U(p, "uGlowL");
        glBindVertexArray(l.vaoEdge);
        glBindBuffer(GL_ARRAY_BUFFER, l.vboEdge);
        for (size_t i = 0; i < l.m.parts.size(); i++) {
            const Part& q = l.m.parts[i];
            const float d = partDrawn(v, q);
            if (d <= 0.f) continue;
            const Range& r = l.ranges[q.solid];
            const mat4 at = poseOf(l, v, i);
            glUniformMatrix4fv(uPart, 1, GL_FALSE, at.m);
            glUniform1f(uDrawn, d);
            glUniform1f(uCutting, v.cutting && q.cut ? 1.f : 0.f);
            glUniform1f(uGlow, glow_[i] * v.glow);
            bindEdges(r.edge0);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, r.edgeN);
        }
        if (v.cutting) {
            slice(l, v);
            if (!cutLines_.empty()) {
                glBindVertexArray(cutVao_);
                glBindBuffer(GL_ARRAY_BUFFER, cutVbo_);
                glBufferData(GL_ARRAY_BUFFER, cutLines_.size() * sizeof(Edge), cutLines_.data(), GL_STREAM_DRAW);
                const mat4 I = mat4::identity();
                glUniformMatrix4fv(uPart, 1, GL_FALSE, I.m);
                glUniform1f(uDrawn, 1.f);
                glUniform1f(uCutting, 1.f);
                glUniform1f(uGlow, v.cutInk);
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cutLines_.size());
            }
        }
    }
    glBlendEquation(GL_FUNC_ADD);
    glDisable(GL_BLEND);
}

} // namespace blueprint
