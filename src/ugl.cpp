#include "ugl.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace ugl {

static bool webBlendExt = false, webClipExt = false;
void setWebExtensions(bool blendFuncExtended, bool clipDistance) {
    webBlendExt = blendFuncExtended;
    webClipExt = clipDistance;
}

// GLSL 3.30 core -> GLSL ES 3.00: the same language but for the header (version, precisions, extensions); the
// shaders keep to the part both share.
std::string toGlslEs(const char* src, GLenum type) {
    std::string s = src;
    size_t v = s.find("#version");
    if (v == std::string::npos) return s;
    const size_t eol = s.find('\n', v);
    std::string head = "#version 300 es\n";
    const bool clip = s.find("gl_ClipDistance") != std::string::npos;
    if (clip && webClipExt) head += "#extension GL_ANGLE_clip_cull_distance : require\n";
    const bool dual = type == GL_FRAGMENT_SHADER && s.find("index = 1") != std::string::npos;
    if (dual && webBlendExt)
        head += "#extension GL_EXT_blend_func_extended : require\n";
    head += "precision highp float;\nprecision highp int;\nprecision highp sampler2D;\nprecision highp sampler3D;\n"
            "precision highp samplerCube;\nprecision highp sampler2DArray;\nprecision highp sampler2DShadow;\n"
            "precision highp isampler2D;\nprecision highp usampler2D;\n";
    s = s.substr(0, v) + head + (eol == std::string::npos ? std::string() : s.substr(eol + 1));
    // words GLSL ES reserves that desktop drivers let pass as names: renamed (whole words)
    static const char* RESERVED[] = {"half", "patch", "cast", "sample", "filter", "input", "output", "active", "common",
                                     "partition", "resource"};
    auto word = [](char c) { return std::isalnum((unsigned char)c) || c == '_'; };
    for (const char* r : RESERVED) {
        const size_t n = std::strlen(r);
        for (size_t p = s.find(r); p != std::string::npos; p = s.find(r, p + 1)) {
            if ((p > 0 && word(s[p - 1])) || (p + n < s.size() && word(s[p + n]))) continue;
            s.replace(p, n, std::string("refall_") + r);
            p += 7;
        }
    }
    // no second output without the extension: one, its choice drawDual's
    if (dual && !webBlendExt) {
        auto swap = [&](const std::string& a, const std::string& b) { if (const size_t p = s.find(a); p != std::string::npos) s.replace(p, a.size(), b); };
        swap("layout(location = 0, index = 0) out vec4 fragAdd;", "out vec4 refallDual_; uniform int uDualPass; vec4 fragAdd;");
        swap("layout(location = 0, index = 1) out vec4 fragMul;", "vec4 fragMul;");
        swap("void main()", "void refallMain_()");
        s += "\nvoid main() { refallMain_(); refallDual_ = uDualPass == 0 ? fragMul : fragAdd; }\n";
    }
    // no clip distances without the extension: the writes go to a throwaway variable
    if (clip && !webClipExt)
        for (size_t p; (p = s.find("gl_ClipDistance[0]")) != std::string::npos;) s.replace(p, 18, "refallClip0_");
    if (clip && !webClipExt) {
        const size_t m = s.find("void main");
        if (m != std::string::npos) s.insert(m, "float refallClip0_;\n");
    }
    return s;
}

void shaderSource(GLuint shader, GLenum type, const char* src) {
    static const char* dump = std::getenv("REFALL_GLSL_DUMP");
    if (dump && *dump) { // every distinct shader once, named by its hash
        static std::mutex m;
        std::lock_guard<std::mutex> lock(m);
        char name[64];
        std::snprintf(name, sizeof(name), "%016zx.%s", std::hash<std::string>{}(src), type == GL_VERTEX_SHADER ? "vert" : "frag");
        std::error_code ec;
        std::filesystem::create_directories(dump, ec);
        const std::filesystem::path f = std::filesystem::path(dump) / name;
        if (!std::filesystem::exists(f, ec))
            if (FILE* o = std::fopen(f.string().c_str(), "wb")) { std::fputs(src, o); std::fclose(o); }
    }
#ifdef REFALL_WEB
    const std::string es = toGlslEs(src, type);
    const char* c = es.c_str();
    glShaderSource(shader, 1, &c, nullptr);
#else
    glShaderSource(shader, 1, &src, nullptr);
#endif
}

const char* FULLSCREEN_VS = R"(#version 330 core
out vec2 vUv;
void main() {
    vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    vUv = p;
    gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0);
}
)";

void texSub(GLsizei w, GLsizei h, GLenum format, GLenum type, const void* px) {
    static const char* const set = std::getenv("REFALL_UPLOAD"); // (0 straight, 1 a buffer, 2 a new image, 3 another texture)
    const int how = set ? std::atoi(set) : gfx::light() ? 3 : 0;
    if (how == 1) {
        static GLuint buf = 0;
        if (!buf) glGenBuffers(1, &buf);
        const int n = format == GL_RED ? 1 : format == GL_RG ? 2 : 4;
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, buf);
        glBufferData(GL_PIXEL_UNPACK_BUFFER, (GLsizeiptr)w * h * n * (type == GL_UNSIGNED_BYTE ? 1 : 4), px, GL_STREAM_DRAW);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, format, type, nullptr);
        glBindBuffer(GL_PIXEL_UNPACK_BUFFER, 0);
        return;
    }
#ifndef REFALL_WEB
    if (how >= 2) {
        GLint kind = 0;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_INTERNAL_FORMAT, &kind);
        if (how == 2) { glTexImage2D(GL_TEXTURE_2D, 0, kind, w, h, 0, format, type, px); return; }
        // (by size and kind, for every texture alike: as many as are written in the frames still on their way, and no more)
        struct Idle { GLint kind; GLsizei w, h; GLuint tex, fbo; long long used; };
        static std::vector<Idle> idle;
        static long long calls = 0;
        GLint to = 0, read = 0;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &to);
        glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
        Idle* one = nullptr;
        int same = 0;
        for (Idle& i : idle)
            if (i.kind == kind && i.w == w && i.h == h) {
                same++;
                if (!one || i.used < one->used) one = &i;
            }
        if (same < 6) {
            Idle i{kind, w, h, 0, 0, 0};
            glGenTextures(1, &i.tex);
            glBindTexture(GL_TEXTURE_2D, i.tex);
            glTexImage2D(GL_TEXTURE_2D, 0, kind, w, h, 0, format, type, px);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 0);
            glGenFramebuffers(1, &i.fbo);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, i.fbo);
            glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, i.tex, 0);
            idle.push_back(i);
            one = &idle.back();
        } else {
            glBindTexture(GL_TEXTURE_2D, one->tex);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, format, type, px);
            glBindFramebuffer(GL_READ_FRAMEBUFFER, one->fbo);
        }
        one->used = ++calls;
        glBindTexture(GL_TEXTURE_2D, (GLuint)to);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w, h);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read);
        return;
    }
#endif
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, w, h, format, type, px);
}

void drawFullscreen() {
    static GLuint vao = 0;
    if (!vao) glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

void warm(GLuint prog, GLuint fbo) {
    if (!prog) return;
    GLint fb0 = 0, prog0 = 0, vp0[4], sc0[4];
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb0);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog0);
    glGetIntegerv(GL_VIEWPORT, vp0);
    glGetIntegerv(GL_SCISSOR_BOX, sc0);
    const GLboolean scissor0 = glIsEnabled(GL_SCISSOR_TEST), blend0 = glIsEnabled(GL_BLEND), depth0 = glIsEnabled(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, 1, 1);
#ifndef REFALL_XBOX // (Mesa's Direct3D 12 driver builds a program apart for each set of states, the scissor test among
                    // them: warmed with it on, each was built again in play, seconds of it in TIDE POOL)
    glEnable(GL_SCISSOR_TEST);
    glScissor(0, 0, 1, 1);
#endif
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(prog);
    drawFullscreen();
    glUseProgram(glIsProgram(prog0) ? prog0 : 0); // (one deleted while in use is gone once we used another)
    glBindFramebuffer(GL_FRAMEBUFFER, fb0);
    glViewport(vp0[0], vp0[1], vp0[2], vp0[3]);
    glScissor(sc0[0], sc0[1], sc0[2], sc0[3]);
    if (!scissor0) glDisable(GL_SCISSOR_TEST);
    if (blend0) glEnable(GL_BLEND);
    if (depth0) glEnable(GL_DEPTH_TEST);
}

// (REFALL_XBOX, or REFALL_MASK_DISCARD=1 anywhere, to check that the shaders still compile)
// On this console a fragment shader with a `discard` anywhere in it gets its derivatives (fwidth) wrong along its
// triangles' edges: stray lines across the blocks. An empty sample mask removes the pixel just as well (its depth too).
//
// (one in a branch the preprocessor leaves out counts for nothing, and is taken out first: a shader that writes its mask
// is run on every pixel, hidden or not, the depth test left for after it; #ifdef X, #ifndef X, #if X, #if X == N, #else
// are understood, what isn't is taken as there)
static std::string withoutDeadDiscards(const char* src) {
    std::string out;
    std::map<std::string, int> defs{{"REFALL_XBOX", 1}};
    struct If { int now; bool taken; }; // now: 0 left out, 1 in, 2 not known
    std::vector<If> ifs;
    auto value = [&](const std::string& x) { // 0, 1, 2 not known
        char a[64] = {}, junk[8] = {};
        int n = 0;
        if (std::sscanf(x.c_str(), " %63[A-Za-z0-9_] == %d %7s", a, &n, junk) == 2) return defs.count(a) ? int(defs[a] == n) : 2;
        if (std::sscanf(x.c_str(), " %63[A-Za-z0-9_] %7s", a, junk) == 1) return defs.count(a) ? int(defs[a] != 0) : 2;
        return 2;
    };
    for (const char* p = src; *p;) {
        const char* e = std::strchr(p, '\n');
        std::string line = e ? std::string(p, e + 1) : std::string(p);
        p = e ? e + 1 : p + line.size();
        const bool dead = std::any_of(ifs.begin(), ifs.end(), [](const If& i) { return i.now == 0; });
        const size_t h = line.find_first_not_of(" \t");
        if (h != std::string::npos && line[h] == '#') {
            char word[16] = {}, name[64] = {};
            int v = 1;
            const std::string rest = line.substr(h + 1, line.find("//", h) == std::string::npos ? std::string::npos : line.find("//", h) - h - 1);
            const int got = std::sscanf(rest.c_str(), " %15s %63[A-Za-z0-9_] %d", word, name, &v);
            const std::string w = word;
            if (w == "define" && got >= 2 && !dead) defs[name] = got == 3 ? v : 1;
            else if (w == "ifdef" || w == "ifndef") {
                const int k = defs.count(name) ? w == "ifdef" : w == "ifndef";
                ifs.push_back({k, k == 1});
            } else if (w == "if") {
                const int k = value(rest.substr(rest.find("if") + 2));
                ifs.push_back({k, k == 1});
            } else if (w == "elif" && !ifs.empty()) {
                const int k = ifs.back().taken ? 0 : value(rest.substr(rest.find("elif") + 4));
                ifs.back() = {k, ifs.back().taken || k == 1};
            } else if (w == "else" && !ifs.empty()) ifs.back().now = ifs.back().taken ? 0 : ifs.back().now == 2 ? 2 : 1;
            else if (w == "endif" && !ifs.empty()) ifs.pop_back();
        } else if (dead)
            for (size_t d; (d = line.find("discard;")) != std::string::npos;) line.replace(d, 7, "");
        out += line;
    }
    return out;
}
static std::string maskForDiscard(const char* src) {
    if (!std::strstr(src, "discard;")) return src;
    std::string s = withoutDeadDiscards(src);
    // (a depth alone, no derivative in it: the discard itself, a little faster)
    if (s.find("#define DEPTH_ALONE") != std::string::npos) return s;
    if (s.find("discard;") == std::string::npos) return s;
    // (not where the shader writes the depth itself: the mask leaves that written, and a sky or a sea drawn over the
    // whole screen then hid all that came after it, SKY WHALE's whale first)
    if (s.find("gl_FragDepth") != std::string::npos) return s;
    const size_t eol = s.find('\n', s.find("#version"));
    if (eol == std::string::npos) return s;
    s.insert(eol + 1, "#extension GL_ARB_sample_shading : require\n");
    size_t m = s.find("void main()");
    if (m == std::string::npos || (m = s.find('{', m)) == std::string::npos) return src;
    s.insert(m + 1, " gl_SampleMask[0] = -1; ");
    const size_t last = std::max({(long)s.rfind("fwidth("), (long)s.rfind("dFdx("), (long)s.rfind("dFdy("), (long)s.rfind("texture("), 0L});
    long moved = 0;
    for (size_t p = 0; (p = s.find("discard;", p)) != std::string::npos;) {
        // (main goes on where a derivative is still to come: its neighbours need this pixel's value)
        const bool leave = p > m && (long)p > (long)last + moved;
        const std::string by = leave ? "{ gl_SampleMask[0] = 0; return; }" : "{ gl_SampleMask[0] = 0; }";
        s.replace(p, 8, by);
        if (p < last + moved) moved += (long)by.size() - 8;
        p += by.size();
    }
    return s;
}

static GLuint stage(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    shaderSource(s, type, src);
    glCompileShader(s);
    return s;
}

static void checkNow(GLuint p, GLuint vs, GLuint fs, const char* name) {
    char log[4096];
    for (GLuint s : {vs, fs}) {
        GLint ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (ok) continue;
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[gl] %s %s shader error:\n%s\n", name, s == vs ? "vertex" : "fragment", log);
    }
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[gl] %s link error:\n%s\n", name, log);
    }
}

#ifdef REFALL_WEB
namespace {
struct Unchecked { GLuint p, vs, fs; std::string name; void (*first)(GLuint) = nullptr; };
std::vector<Unchecked> g_unchecked;
} // namespace
bool g_building = false;

// (a program about to be used: what atFirstUse put off)
void beforeUse(GLuint p) {
    for (Unchecked& u : g_unchecked)
        if (u.p == p && u.first) {
            std::exchange(u.first, nullptr)(p);
            return;
        }
}
#endif

void checkProgram(GLuint p, GLuint vs, GLuint fs, const char* name) {
#ifdef REFALL_WEB
    g_unchecked.push_back({p, vs, fs, name ? name : "?"});
    g_building = true;
#else
    checkNow(p, vs, fs, name);
    glDeleteShader(vs);
    glDeleteShader(fs);
#endif
}

void atFirstUse(GLuint p, void (*set)(GLuint)) {
#ifdef REFALL_WEB
    for (Unchecked& u : g_unchecked)
        if (u.p == p) { u.first = set; return; }
#endif
    set(p);
}

void settlePrograms() {
#ifdef REFALL_WEB
    for (Unchecked& u : g_unchecked) {
        // (one deleted meanwhile, a table's, once baked: nothing to say. Its link alone first: right in almost all cases)
        GLint ok = GL_TRUE;
        if (glIsProgram(u.p)) glGetProgramiv(u.p, GL_LINK_STATUS, &ok);
        if (!ok) checkNow(u.p, u.vs, u.fs, u.name.c_str());
        else if (u.first && glIsProgram(u.p)) std::exchange(u.first, nullptr)(u.p);
        glDeleteShader(u.vs);
        glDeleteShader(u.fs);
    }
    g_unchecked.clear();
    g_building = false;
#endif
}

void drawDual(GLuint prog, const std::function<void()>& draw) {
#ifdef REFALL_WEB
    if (!webBlendExt) {
        set1i(prog, "uDualPass", 0);
        glBlendFunc(GL_ZERO, GL_SRC_COLOR);
        draw();
        set1i(prog, "uDualPass", 1);
        glBlendFunc(GL_ONE, GL_ONE);
        draw();
        return;
    }
#endif
    (void)prog;
    glBlendFunc(GL_ONE, GL_SRC1_COLOR);
    draw();
}

void drawTexture(GLuint tex) {
    static GLuint prog = 0;
    if (!prog) {
        prog = program(FULLSCREEN_VS, R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
void main() { frag = texture(uTex, vUv); }
)", "texture");
    }
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
    drawFullscreen();
}

// ---- FSR 1 (AMD FidelityFX Super Resolution 1.0, MIT licence: EASU and RCAS, after ffx_fsr1.h)
namespace {
const char* EASU_FS = R"(#version 330 core
out vec4 frag;
uniform sampler2D uTex;
uniform vec2 uScale;   // input size / output size
uniform ivec2 uMax;    // the input's last texel
vec3 tx(ivec2 p) { return texelFetch(uTex, clamp(p, ivec2(0), uMax), 0).rgb; }
float lum(vec3 c) { return c.g + 0.5 * (c.r + c.b); }
void setF(inout vec2 dir, inout float len, float w, float lA, float lB, float lC, float lD, float lE) {
    float lenX = max(abs(lD - lC), abs(lC - lB));
    float dirX = lD - lB;
    dir.x += dirX * w;
    lenX = clamp(abs(dirX) / max(lenX, 1e-6), 0.0, 1.0);
    len += lenX * lenX * w;
    float lenY = max(abs(lE - lC), abs(lC - lA));
    float dirY = lE - lA;
    dir.y += dirY * w;
    lenY = clamp(abs(dirY) / max(lenY, 1e-6), 0.0, 1.0);
    len += lenY * lenY * w;
}
void tap(inout vec3 aC, inout float aW, vec2 off, vec2 dir, vec2 len, float lob, float clp, vec3 c) {
    vec2 v = vec2(dot(off, dir), dot(off, vec2(-dir.y, dir.x))) * len;
    float d2 = min(dot(v, v), clp);
    float wB = 0.4 * d2 - 1.0, wA = lob * d2 - 1.0;
    wB *= wB;
    wA *= wA;
    wB = 1.5625 * wB - 0.5625;
    float w = wB * wA;
    aC += c * w;
    aW += w;
}
void main() {
    // the output pixel in the input's texels, the 2 x 2 texels f g / j k around it, the 12 taps
    //     b c
    //   e f g h
    //   i j k l
    //     n o
    vec2 pp = (floor(gl_FragCoord.xy) + 0.5) * uScale - 0.5;
    vec2 fp = floor(pp);
    pp -= fp;
    ivec2 p = ivec2(fp);
    vec4 f4 = texelFetch(uTex, clamp(p, ivec2(0), uMax), 0), g4 = texelFetch(uTex, clamp(p + ivec2(1, 0), ivec2(0), uMax), 0);
    vec4 j4 = texelFetch(uTex, clamp(p + ivec2(0, 1), ivec2(0), uMax), 0), k4 = texelFetch(uTex, clamp(p + ivec2(1, 1), ivec2(0), uMax), 0);
    vec3 fC = f4.rgb, gC = g4.rgb, jC = j4.rgb, kC = k4.rgb;
    // (its alpha, where the world keeps one: bilinear)
    float alpha = mix(mix(f4.a, g4.a, pp.x), mix(j4.a, k4.a, pp.x), pp.y);
    float fL = lum(fC), gL = lum(gC), jL = lum(jC), kL = lum(kC);
    // (no edge between the four texels around it, a flat sky, a plain wall: their bilinear mix, the same to the eye,
    // without the other eight taps and the edge's analysis)
    float lo4 = min(min(fL, gL), min(jL, kL)), hi4 = max(max(fL, gL), max(jL, kL));
    if (hi4 - lo4 <= 0.02 * hi4 + 1e-4) {
        frag = vec4(mix(mix(fC, gC, pp.x), mix(jC, kC, pp.x), pp.y), alpha);
        return;
    }
    vec3 bC = tx(p + ivec2(0, -1)), cC = tx(p + ivec2(1, -1));
    vec3 eC = tx(p + ivec2(-1, 0)), hC = tx(p + ivec2(2, 0));
    vec3 iC = tx(p + ivec2(-1, 1)), lC = tx(p + ivec2(2, 1));
    vec3 nC = tx(p + ivec2(0, 2)), oC = tx(p + ivec2(1, 2));
    float bL = lum(bC), cL = lum(cC), eL = lum(eC), hL = lum(hC);
    float iL = lum(iC), lL = lum(lC), nL = lum(nC), oL = lum(oC);
    vec2 dir = vec2(0.0);
    float len = 0.0;
    setF(dir, len, (1.0 - pp.x) * (1.0 - pp.y), bL, eL, fL, gL, jL);
    setF(dir, len, pp.x * (1.0 - pp.y), cL, fL, gL, hL, kL);
    setF(dir, len, (1.0 - pp.x) * pp.y, fL, iL, jL, kL, nL);
    setF(dir, len, pp.x * pp.y, gL, jL, kL, lL, oL);
    vec2 dir2 = dir * dir;
    float dirR = dir2.x + dir2.y;
    bool zro = dirR < 1.0 / 32768.0;
    dirR = zro ? 1.0 : inversesqrt(dirR);
    dir.x = zro ? 1.0 : dir.x;
    dir *= dirR;
    len = len * 0.5;
    len *= len;
    float stretch = dot(dir, dir) / max(abs(dir.x), abs(dir.y));
    vec2 len2 = vec2(1.0 + (stretch - 1.0) * len, 1.0 - 0.5 * len);
    float lob = 0.5 - 0.29 * len, clp = 1.0 / lob;
    vec3 mn4 = min(min(fC, gC), min(jC, kC)), mx4 = max(max(fC, gC), max(jC, kC));
    vec3 aC = vec3(0.0);
    float aW = 0.0;
    tap(aC, aW, vec2(0.0, -1.0) - pp, dir, len2, lob, clp, bC);
    tap(aC, aW, vec2(1.0, -1.0) - pp, dir, len2, lob, clp, cC);
    tap(aC, aW, vec2(-1.0, 1.0) - pp, dir, len2, lob, clp, iC);
    tap(aC, aW, vec2(0.0, 1.0) - pp, dir, len2, lob, clp, jC);
    tap(aC, aW, vec2(0.0, 0.0) - pp, dir, len2, lob, clp, fC);
    tap(aC, aW, vec2(-1.0, 0.0) - pp, dir, len2, lob, clp, eC);
    tap(aC, aW, vec2(1.0, 1.0) - pp, dir, len2, lob, clp, kC);
    tap(aC, aW, vec2(2.0, 1.0) - pp, dir, len2, lob, clp, lC);
    tap(aC, aW, vec2(2.0, 0.0) - pp, dir, len2, lob, clp, hC);
    tap(aC, aW, vec2(1.0, 0.0) - pp, dir, len2, lob, clp, gC);
    tap(aC, aW, vec2(1.0, 2.0) - pp, dir, len2, lob, clp, oC);
    tap(aC, aW, vec2(0.0, 2.0) - pp, dir, len2, lob, clp, nC);
    frag = vec4(min(mx4, max(mn4, aC / aW)), alpha);
}
)";
// (RCAS on a world in linear light, above 1 where it glows: its lobe from the colours clamped to 0..1, applied to them
// as they are)
const char* RCAS_FS = R"(#version 330 core
out vec4 frag;
uniform sampler2D uTex, uDepth;
uniform ivec2 uMax;
uniform float uSharp;  // 2^-sharpness (0: the sharpest)
uniform int uWithDepth;
vec3 tx(ivec2 p) { return texelFetch(uTex, clamp(p, ivec2(0), uMax), 0).rgb; }
void main() {
    ivec2 p = ivec2(gl_FragCoord.xy);
    vec4 e4 = texelFetch(uTex, clamp(p, ivec2(0), uMax), 0);
    vec3 b = tx(p + ivec2(0, -1)), d = tx(p + ivec2(-1, 0)), e = e4.rgb, f = tx(p + ivec2(1, 0)), h = tx(p + ivec2(0, 1));
    // (its depth: at the world's own resolution, its texel under this pixel)
    if (uWithDepth != 0) gl_FragDepth = texelFetch(uDepth, ivec2(gl_FragCoord.xy * vec2(textureSize(uDepth, 0)) / vec2(uMax + 1)), 0).r;
    // (flat around it: nothing to sharpen)
    vec3 lo = min(min(min(b, d), min(f, h)), e), hi = max(max(max(b, d), max(f, h)), e);
    if (max(hi.r - lo.r, max(hi.g - lo.g, hi.b - lo.b)) <= 0.02 * max(hi.r, max(hi.g, hi.b)) + 1e-4) {
        frag = e4;
        return;
    }
    vec3 cb = clamp(b, 0.0, 1.0), cd = clamp(d, 0.0, 1.0), cf = clamp(f, 0.0, 1.0), ch = clamp(h, 0.0, 1.0);
    vec3 mn4 = min(min(cb, cd), min(cf, ch)), mx4 = max(max(cb, cd), max(cf, ch));
    vec3 hitMin = mn4 / max(4.0 * mx4, 1e-4);
    vec3 hitMax = (1.0 - mx4) / min(4.0 * mn4 - 4.0, -1e-4);
    vec3 lobeRGB = max(-hitMin, hitMax);
    float lobe = max(-0.1875, min(max(lobeRGB.r, max(lobeRGB.g, lobeRGB.b)), 0.0)) * uSharp;
    frag = vec4((lobe * (b + d + h + f) + e) / (4.0 * lobe + 1.0), e4.a);
}
)";
// Two sizes at once, the last ones asked for: a world enlarged into its universe, the universe into the screen, each frame.
struct Two {
    Target t[2];
    int last = 0;
    Target& at(int w, int h, GLenum filter) {
        for (int i = 0; i < 2; i++)
            if (t[i].fbo && t[i].w == w && t[i].h == h) { last = i; return t[i]; }
        last = 1 - last;
        t[last].create(w, h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, false, filter);
        return t[last];
    }
};
Two g_fsrTmps;
} // namespace

// (built at the start, see prebuild: made at their first use they stalled a frame in play, the web's sound with it)
GLuint g_easuProg = 0, g_rcasProg = 0, g_upDepthProg = 0;

bool fsrOn() {
    static const bool on = !(std::getenv("REFALL_FSR") && std::atoi(std::getenv("REFALL_FSR")) == 0);
    return on;
}

GLuint fsrUpscale(GLuint tex, int w, int h, int W, int H) {
    if (!g_easuProg) g_easuProg = program(FULLSCREEN_VS, EASU_FS, "fsr easu");
    const GLuint prog = g_easuProg;
    Target& tmp = g_fsrTmps.at(W, H, GL_NEAREST);
    tmp.bind();
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);
    glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
    glUniform2f(glGetUniformLocation(prog, "uScale"), (float)w / W, (float)h / H);
    glUniform2i(glGetUniformLocation(prog, "uMax"), w - 1, h - 1);
    drawFullscreen();
    return tmp.tex;
}

void fsrSharpen(GLuint upscaled, GLuint depth) {
    if (!g_rcasProg) g_rcasProg = program(FULLSCREEN_VS, RCAS_FS, "fsr rcas");
    const GLuint prog = g_rcasProg;
    glUseProgram(prog);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, depth);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, upscaled);
    glUniform1i(glGetUniformLocation(prog, "uTex"), 0);
    glUniform1i(glGetUniformLocation(prog, "uDepth"), 1);
    glUniform2i(glGetUniformLocation(prog, "uMax"), g_fsrTmps.t[g_fsrTmps.last].w - 1, g_fsrTmps.t[g_fsrTmps.last].h - 1);
    glUniform1f(glGetUniformLocation(prog, "uSharp"), std::exp2(-0.2f)); // (sharpness 0.2 stops, AMD's default)
    glUniform1i(glGetUniformLocation(prog, "uWithDepth"), depth ? 1 : 0);
    drawFullscreen();
}

GLuint fsrWorld(GLuint tex, int w, int h, int W, int H) {
    if (!fsrOn() || (w >= W && h >= H)) return tex;
    static Two outs;
    Target& out = outs.at(W, H, GL_LINEAR);
    GLint fb0 = 0, vp0[4], prog0 = 0, active0 = GL_TEXTURE0, tex0 = 0, tex1 = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb0);
    glGetIntegerv(GL_VIEWPORT, vp0);
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog0);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active0);
    glActiveTexture(GL_TEXTURE1);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex1);
    glActiveTexture(GL_TEXTURE0);
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0);
    const GLboolean blendOn = glIsEnabled(GL_BLEND), depthOn = glIsEnabled(GL_DEPTH_TEST);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    const GLuint easu = fsrUpscale(tex, w, h, W, H);
    out.bind();
    fsrSharpen(easu);
    // (the caller's state given back)
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)fb0);
    glViewport(vp0[0], vp0[1], vp0[2], vp0[3]);
    if (blendOn) glEnable(GL_BLEND);
    if (depthOn) glEnable(GL_DEPTH_TEST);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, (GLuint)tex0);
    glActiveTexture((GLenum)active0);
    glUseProgram((GLuint)prog0);
    return out.tex;
}

#ifdef REFALL_XBOX
// A multisampled depth blitted into a plain one comes out all 0 on this console (the enlarged world then hid the well, the
// pieces, and the skies drawn after it): it is read by a shader instead. That takes a texture where the universes
// have a renderbuffer: at a framebuffer's first call its depth is changed for one, used from the next frame on (this
// one's depth: the far plane). False then.
static bool readMsDepth(GLuint msFbo, int w, int h, const Target& low) {
    static std::map<GLuint, GLuint> made; // framebuffer -> the depth texture given to it
    GLint type = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, msFbo);
    glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
    if (type == GL_RENDERBUFFER) {
        GLint rb = 0, rb0 = 0, samples = 0, format = 0, tex0 = 0;
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &rb);
        glGetIntegerv(GL_RENDERBUFFER_BINDING, &rb0);
        glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)rb);
        glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_SAMPLES, &samples);
        glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_INTERNAL_FORMAT, &format);
        glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)rb0);
        if (samples < 2) { // (not multisampled: a plain copy)
            glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo);
            glBindFramebuffer(GL_DRAW_FRAMEBUFFER, low.fbo);
            glBlitFramebuffer(0, 0, w, h, 0, 0, low.w, low.h, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
            return true;
        }
        for (auto it = made.begin(); it != made.end();) { // (those of framebuffers gone since, or made again)
            if (it->first != msFbo && glIsFramebuffer(it->first)) { ++it; continue; }
            glDeleteTextures(1, &it->second);
            it = made.erase(it);
        }
        GLuint tex = 0;
        glGenTextures(1, &tex);
        glGetIntegerv(GL_TEXTURE_BINDING_2D_MULTISAMPLE, &tex0);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, tex);
        glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, samples, (GLenum)format, w, h, GL_TRUE);
        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, (GLuint)tex0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D_MULTISAMPLE, tex, 0);
        const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
        std::printf("[gl] a depth to read, %dx%d x%d: %s\n", w, h, samples, ok ? "made" : "refused");
        made[msFbo] = tex;
        return false;
    }
    const auto it = made.find(msFbo);
    if (it == made.end()) return false;
    static const GLuint prog = program(FULLSCREEN_VS, R"(#version 330 core
uniform sampler2DMS uMs;
out vec4 frag;
void main() { frag = vec4(0.0); gl_FragDepth = texelFetch(uMs, ivec2(gl_FragCoord.xy), 0).r; }
)", "depth read");
    GLint func = GL_LESS, vp[4];
    glGetIntegerv(GL_DEPTH_FUNC, &func);
    glGetIntegerv(GL_VIEWPORT, vp);
    glBindFramebuffer(GL_FRAMEBUFFER, low.fbo);
    glViewport(0, 0, low.w, low.h);
    glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    glDepthMask(GL_TRUE);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, it->second);
    glUseProgram(prog);
    glUniform1i(glGetUniformLocation(prog, "uMs"), 0);
    drawFullscreen();
    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, 0);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDepthFunc(func);
    glViewport(vp[0], vp[1], vp[2], vp[3]);
    return true;
}
#endif

void upscaleWorld(GLuint msFbo, int w, int h, const Target& low, const MsTarget& up, bool depth) {
    const GLboolean blendOn = glIsEnabled(GL_BLEND), depthOn = glIsEnabled(GL_DEPTH_TEST), cullOn = glIsEnabled(GL_CULL_FACE);
    GLboolean mask = GL_TRUE;
    glGetBooleanv(GL_DEPTH_WRITEMASK, &mask);
    GLint func = GL_LESS, prog0 = 0, vao0 = 0, active0 = GL_TEXTURE0, tex0[2] = {0, 0};
    glGetIntegerv(GL_DEPTH_FUNC, &func);
    // (the caller's program, vertex array and textures on the units used here, given back)
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog0);
    glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &vao0);
    glGetIntegerv(GL_ACTIVE_TEXTURE, &active0);
    for (int i = 0; i < 2; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &tex0[i]);
    }
    glBindFramebuffer(GL_READ_FRAMEBUFFER, msFbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, low.fbo);
#ifdef REFALL_XBOX
    glBlitFramebuffer(0, 0, w, h, 0, 0, low.w, low.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (depth) depth = readMsDepth(msFbo, w, h, low);
#else
    glBlitFramebuffer(0, 0, w, h, 0, 0, low.w, low.h, depth ? GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT, GL_NEAREST);
#endif
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    // (smaller than the full resolution: FSR 1's upscale, then its sharpening as it is laid there)
    const bool fsr = fsrOn() && (low.w < up.w || low.h < up.h);
    const GLuint easu = fsr ? fsrUpscale(low.tex, low.w, low.h, up.w, up.h) : 0;
    up.bind();
    if (fsr) {
        if (depth) {
            glEnable(GL_DEPTH_TEST);
            glDepthFunc(GL_ALWAYS);
        } else glDisable(GL_DEPTH_TEST);
        fsrSharpen(easu, depth ? low.depthTex : 0);
        if (depth) glDepthFunc(func);
        else glClear(GL_DEPTH_BUFFER_BIT);
    } else if (depth) {
        if (!g_upDepthProg) g_upDepthProg = program(FULLSCREEN_VS, UPSAMPLE_DEPTH_FS, "upsample with depth");
        const GLuint prog = g_upDepthProg;
        glUseProgram(prog);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, low.depthTex);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, low.tex);
        glUniform1i(glGetUniformLocation(prog, "uColor"), 0);
        glUniform1i(glGetUniformLocation(prog, "uDepth"), 1);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_ALWAYS);
        drawFullscreen();
        glDepthFunc(func);
    } else {
        glDisable(GL_DEPTH_TEST);
        drawTexture(low.tex);
        glClear(GL_DEPTH_BUFFER_BIT);
    }
    glDepthMask(mask);
    if (blendOn) glEnable(GL_BLEND);
    if (depthOn) glEnable(GL_DEPTH_TEST);
    else glDisable(GL_DEPTH_TEST);
    if (cullOn) glEnable(GL_CULL_FACE);
    for (int i = 0; i < 2; i++) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, (GLuint)tex0[i]);
    }
    glActiveTexture((GLenum)active0);
    glUseProgram((GLuint)prog0);
    glBindVertexArray((GLuint)vao0);
}

namespace {
std::mutex g_namesMutex;
std::unordered_map<GLuint, std::string> g_names; // (a worker thread's context makes programs too)
} // namespace

const char* programName(GLuint p) {
    std::lock_guard<std::mutex> lock(g_namesMutex);
    auto it = g_names.find(p);
    return it == g_names.end() ? nullptr : it->second.c_str();
}

// Test hook: REFALL_SHADER_EDIT=FILE edits a program's shaders as they are built (tried on a console without a build):
// the program's name on the first line, then for each edit the text to find, a line "===", its replacement, a line "---".
static bool editShaders(const char* name, std::string& vs, std::string& fs) {
    static const char* path = std::getenv("REFALL_SHADER_EDIT");
    if (!path || !name) return false;
    std::ifstream f(path, std::ios::binary);
    std::string line, from, to;
    if (!std::getline(f, line) || line != name) return false;
    bool second = false;
    while (std::getline(f, line)) {
        if (line == "===") { second = true; continue; }
        if (line != "---") { (second ? to : from) += line + "\n"; continue; }
        int n = 0;
        for (std::string* s : {&vs, &fs})
            for (size_t p = 0; !from.empty() && (p = s->find(from, p)) != std::string::npos; p += to.size(), n++) s->replace(p, from.size(), to);
        std::printf("[gl] %s: an edit applied %d times\n", name, n);
        from.clear(); to.clear();
        second = false;
    }
    return true;
}

// Loops the compiler can't unroll: their start given by a uniform never set (0). Unrolled, a big shader's code grows by
// their turns, and with it the time it takes to build.
static std::string rolledLoops(const char* src) {
    std::string s = src;
    int n = 0;
    for (size_t p = 0; (p = s.find("for (int ", p)) != std::string::npos; p += 9) {
        const size_t eq = s.find(" = ", p), semi = s.find(';', p);
        if (eq == std::string::npos || semi == std::string::npos || eq > semi) continue;
        const std::string from = s.substr(eq + 3, semi - eq - 3);
        if (from.empty() || from.find_first_not_of("0123456789") != std::string::npos) continue; // (a plain number only)
        s.insert(semi, " + refallZero");
        n++;
    }
    const size_t eol = s.find('\n', s.find("#version"));
    if (!n || eol == std::string::npos) return src;
    return s.insert(eol + 1, "uniform int refallZero;\n");
}

#ifndef REFALL_WEB
// ---- The programs kept (see keepPrograms)
namespace {
struct KeptUniform { GLint at; GLenum type; float f[16]; GLint i[4]; };
struct Kept { GLuint p; bool used; std::vector<KeptUniform> start; };
constexpr size_t KEPT_IDLE = 250; // (the programs of some 15 universes; the oldest let go beyond)
bool g_keep = false;
std::mutex g_keepMutex; // (a worker thread's context makes programs too)
std::unordered_map<std::string, std::vector<Kept>> g_kept; // by their shaders
std::unordered_map<GLuint, std::string> g_keptKey;
std::deque<GLuint> g_idle; // those not in use, the oldest first
PFNGLDELETEPROGRAMPROC g_deleteProgram = nullptr;

int uniformFloats(GLenum t) {
    switch (t) {
    case GL_FLOAT: return 1; case GL_FLOAT_VEC2: return 2; case GL_FLOAT_VEC3: return 3; case GL_FLOAT_VEC4: return 4;
    case GL_FLOAT_MAT2: return 4; case GL_FLOAT_MAT3: return 9; case GL_FLOAT_MAT4: return 16;
    default: return 0; // (integers, samplers)
    }
}
void readUniforms(Kept& k) {
    GLint n = 0;
    glGetProgramiv(k.p, GL_ACTIVE_UNIFORMS, &n);
    for (GLint i = 0; i < n; i++) {
        char name[256];
        GLint size = 0;
        GLsizei len = 0;
        GLenum type = 0;
        glGetActiveUniform(k.p, (GLuint)i, sizeof(name) - 16, &len, &size, &type, name);
        if (size > 1) if (char* b = std::strrchr(name, '['); b && !std::strcmp(b, "[0]")) *b = 0;
        for (GLint e = 0; e < size; e++) {
            KeptUniform u{};
            const std::string one = size > 1 ? std::string(name) + "[" + std::to_string(e) + "]" : std::string(name);
            u.at = glGetUniformLocation(k.p, one.c_str());
            if (u.at < 0) continue;
            u.type = type;
            if (uniformFloats(type)) glGetUniformfv(k.p, u.at, u.f);
            else glGetUniformiv(k.p, u.at, u.i);
            k.start.push_back(u);
        }
    }
}
void resetUniforms(const Kept& k) {
    GLint prog0 = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &prog0);
    glUseProgram(k.p);
    for (const KeptUniform& u : k.start) switch (u.type) {
        case GL_FLOAT: glUniform1fv(u.at, 1, u.f); break;
        case GL_FLOAT_VEC2: glUniform2fv(u.at, 1, u.f); break;
        case GL_FLOAT_VEC3: glUniform3fv(u.at, 1, u.f); break;
        case GL_FLOAT_VEC4: glUniform4fv(u.at, 1, u.f); break;
        case GL_FLOAT_MAT2: glUniformMatrix2fv(u.at, 1, GL_FALSE, u.f); break;
        case GL_FLOAT_MAT3: glUniformMatrix3fv(u.at, 1, GL_FALSE, u.f); break;
        case GL_FLOAT_MAT4: glUniformMatrix4fv(u.at, 1, GL_FALSE, u.f); break;
        case GL_INT_VEC2: case GL_BOOL_VEC2: glUniform2iv(u.at, 1, u.i); break;
        case GL_INT_VEC3: case GL_BOOL_VEC3: glUniform3iv(u.at, 1, u.i); break;
        case GL_INT_VEC4: case GL_BOOL_VEC4: glUniform4iv(u.at, 1, u.i); break;
        case GL_UNSIGNED_INT: glUniform1ui(u.at, (GLuint)u.i[0]); break;
        default: glUniform1iv(u.at, 1, u.i); break;
    }
    glUseProgram(prog0 > 0 && glIsProgram((GLuint)prog0) ? (GLuint)prog0 : 0);
}
void GLAD_API_PTR keepDeleted(GLuint p) {
    {
        std::lock_guard<std::mutex> lock(g_keepMutex);
        if (const auto it = g_keptKey.find(p); it != g_keptKey.end()) {
            for (Kept& k : g_kept[it->second])
                if (k.p == p && k.used) { k.used = false; g_idle.push_back(p); }
            if (g_idle.size() <= KEPT_IDLE) return;
            p = g_idle.front();
            g_idle.pop_front();
            const auto old = g_keptKey.find(p);
            std::vector<Kept>& v = g_kept[old->second];
            v.erase(std::remove_if(v.begin(), v.end(), [&](const Kept& k) { return k.p == p; }), v.end());
            if (v.empty()) g_kept.erase(old->second);
            g_keptKey.erase(old);
        }
    }
    g_deleteProgram(p);
}
} // namespace

void keepPrograms() {
    if (g_keep) return;
    g_keep = true;
    g_deleteProgram = glad_glDeleteProgram;
    glad_glDeleteProgram = keepDeleted;
}
#endif

GLuint program(const char* vs, const char* fs, const char* name, bool check) {
    std::string vsEdit, fsEdit;
    if (static const bool edits = std::getenv("REFALL_SHADER_EDIT") != nullptr; edits) {
        vsEdit = vs;
        fsEdit = fs;
        if (editShaders(name, vsEdit, fsEdit)) { vs = vsEdit.c_str(); fs = fsEdit.c_str(); }
    }
#ifdef REFALL_XBOX
    static const bool mask = true;
#else
    static const bool mask = std::getenv("REFALL_MASK_DISCARD") != nullptr;
#endif
    std::string masked;
    // (a shader that may drop its pixels, drawn with no depth written (over a depth laid before it, or a sprite blended):
    // it says `#define EARLY_DEPTH`, and on the Xbox the depth test is made before it, which the driver then leaves for
    // after. REFALL_EARLY=name,name...: these programs too, testing)
    static const char* early = std::getenv("REFALL_EARLY");
    if ((gfx::light() && std::strstr(fs, "#define EARLY_DEPTH")) ||
        (early && name && (std::string(",") + early + ",").find(std::string(",") + name + ",") != std::string::npos)) {
        fsEdit = fs;
        fsEdit.insert(fsEdit.find('\n') + 1, "#ifdef GL_ARB_shader_image_load_store\n#extension GL_ARB_shader_image_load_store : enable\n"
                                              "layout(early_fragment_tests) in;\n#endif\n");
        fs = fsEdit.c_str();
    }
    static const bool real = std::getenv("REFALL_REAL_DISCARD") != nullptr; // (testing)
    if (mask && !real) { masked = maskForDiscard(fs); fs = masked.c_str(); }
    // On the Xbox the driver takes seconds over some big shaders (13 s for MEGACITY's sky), two to four times less with
    // their loops kept as loops. (REFALL_ROLL=name,name...: these programs' instead, anywhere, for testing; "none")
    std::string rolled;
    static const char* roll = std::getenv("REFALL_ROLL") ? std::getenv("REFALL_ROLL")
#ifdef REFALL_XBOX
        // (each looked at, with and without: LOST PANDA's city went black, CORAL REEF's blocks turned to rings)
        : "megacity sky,mycelium sky,orbital sky,gianttree sky,shadow model";
#else
        : nullptr;
#endif
    if (roll && name && (std::string(",") + roll + ",").find(std::string(",") + name + ",") != std::string::npos) {
        rolled = rolledLoops(fs);
        fs = rolled.c_str();
    }
#ifdef REFALL_XBOX // (for the shaders that have a way of their own there)
    if (const size_t eol = std::strchr(fs, '\n') ? (size_t)(std::strchr(fs, '\n') - fs) : std::string::npos;
        eol != std::string::npos && std::strstr(fs, "REFALL_XBOX")) {
        masked = std::string(fs).insert(eol + 1, "#define REFALL_XBOX\n");
        fs = masked.c_str();
    }
#endif
#ifndef REFALL_WEB
    const std::string key = g_keep ? std::string(name ? name : "") + '\n' + vs + '\n' + fs : std::string();
    if (g_keep) {
        std::lock_guard<std::mutex> lock(g_keepMutex);
        if (const auto it = g_kept.find(key); it != g_kept.end())
            for (Kept& k : it->second)
                if (!k.used) {
                    k.used = true;
                    g_idle.erase(std::remove(g_idle.begin(), g_idle.end(), k.p), g_idle.end());
                    resetUniforms(k);
                    return k.p;
                }
    }
#endif
    // REFALL_COMPILE_TIMES: each program's build (compile and link, waited for), ms
    static const bool times = std::getenv("REFALL_COMPILE_TIMES") != nullptr;
    const auto t0 = std::chrono::steady_clock::now();
    struct Report {
        const char* name; std::chrono::steady_clock::time_point t0; bool on;
        ~Report() { if (on) std::printf("[gl] %s built in %.0f ms\n", name ? name : "?", std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count()); }
    } report{name, t0, times && check};
    GLuint p = glCreateProgram();
    if (name) {
        std::lock_guard<std::mutex> lock(g_namesMutex);
        // (* : a shader that may drop its pixel, whose depth is then only known after it)
        g_names[p] = std::string(name) + (std::strstr(fs, "discard;") || std::strstr(fs, "gl_SampleMask") ? " *" : "");
    }
    GLuint a = stage(GL_VERTEX_SHADER, vs), b = stage(GL_FRAGMENT_SHADER, fs);
    glAttachShader(p, a);
    glAttachShader(p, b);
    glLinkProgram(p);
    if (check) checkProgram(p, a, b, name);
    else {
        glDeleteShader(a);
        glDeleteShader(b);
    }
#ifndef REFALL_WEB
    if (g_keep) {
        Kept k{p, true, {}};
        readUniforms(k);
        std::lock_guard<std::mutex> lock(g_keepMutex);
        g_keptKey[p] = key;
        g_kept[key].push_back(std::move(k));
    }
#endif
    return p;
}

void Target::create(int width, int height, GLenum internal, GLenum format, GLenum type, bool withDepth, GLenum filter) {
    destroy();
    w = std::max(1, width);
    h = std::max(1, height);
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, format, type, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    if (withDepth) {
        glGenRenderbuffers(1, &depth);
        glBindRenderbuffer(GL_RENDERBUFFER, depth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, depth);
    }
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "[gl] framebuffer incomplete (%dx%d)\n", w, h);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | (withDepth ? GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT : 0));
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Target::attachDepthTexture(GLenum internal) {
    if (depth) glDeleteRenderbuffers(1, &depth);
    depth = 0;
    depthFormat = internal;
    if (!depthTex) glGenTextures(1, &depthTex);
    glBindTexture(GL_TEXTURE_2D, depthTex);
    glTexImage2D(GL_TEXTURE_2D, 0, internal, w, h, 0, GL_DEPTH_COMPONENT, internal == GL_DEPTH_COMPONENT32F ? GL_FLOAT : GL_UNSIGNED_INT,
                 nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, 0);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, depthTex, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "[gl] framebuffer with a depth texture incomplete (%dx%d)\n", w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Target::destroy() {
    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (tex) glDeleteTextures(1, &tex);
    if (depth) glDeleteRenderbuffers(1, &depth);
    if (depthTex) glDeleteTextures(1, &depthTex);
    fbo = tex = depth = depthTex = 0;
    depthFormat = 0;
}

GLuint bakeLattice(const char* hashGlsl, const char* value, GLenum internal, GLenum format) {
    const std::string fs = std::string("#version 330 core\nout vec4 frag;\n") + hashGlsl +
                           "\nvoid main() {\n    vec2 i = floor(gl_FragCoord.xy);\n    i -= 256.0 * step(128.0, i);\n"
                           "    frag = " + value + ";\n}\n";
    const GLuint p = program(FULLSCREEN_VS, fs.c_str(), "noise lattice");
    Target t;
    t.create(256, 256, internal, format, GL_HALF_FLOAT);
    t.bind();
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(p);
    drawFullscreen();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glDeleteProgram(p);
    glBindTexture(GL_TEXTURE_2D, t.tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    const GLuint tex = t.tex;
    t.tex = 0; // (kept; the rest goes)
    t.destroy();
    return tex;
}

GLuint bakeNoise(const char* hashGlsl) { return bakeLattice(hashGlsl, "vec4(hash(i), 0.0, 0.0, 1.0)", GL_R16F, GL_RED); }

const char* LATTICE_GLSL = R"(
uniform highp sampler2D uLat2;
uniform highp sampler3D uLat3;
vec4 corners(vec2 i) { return texelFetch(uLat2, ivec2(i) & 255, 0); }
void corners3(vec3 i, out vec4 a, out vec4 b) {
    ivec3 k = ivec3(i);
    a = texelFetch(uLat3, k & 63, 0);
    b = texelFetch(uLat3, (k + ivec3(0, 0, 1)) & 63, 0);
}
)";
constexpr int LAT2_UNIT = 14, LAT3_UNIT = 15; // (the last two: no universe has that many textures)

void Lattice::make(const char* hashGlsl, const char* hash2d, const char* hash3d) {
    destroy();
    const std::string h2(hash2d);
    tex2 = bakeLattice(hashGlsl, ("vec4(" + h2 + "(i), " + h2 + "(i + vec2(1, 0)), " + h2 + "(i + vec2(0, 1)), " + h2 + "(i + vec2(1, 1)))").c_str(), GL_RGBA16F, GL_RGBA);
    if (!hash3d) return;
    const std::string h3(hash3d);
    const std::string fs = std::string("#version 330 core\nout vec4 frag;\nuniform float uZ;\n") + hashGlsl +
                           "\nvoid main() {\n    vec3 i = vec3(floor(gl_FragCoord.xy), uZ);\n    i -= 64.0 * step(32.0, i);\n"
                           "    frag = vec4(" + h3 + "(i), " + h3 + "(i + vec3(1, 0, 0)), " + h3 + "(i + vec3(0, 1, 0)), " + h3 + "(i + vec3(1, 1, 0)));\n}\n";
    const GLuint p = program(FULLSCREEN_VS, fs.c_str(), "noise lattice 3d");
    GLint old = 0;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &old);
    glGenTextures(1, &tex3);
    glBindTexture(GL_TEXTURE_3D, tex3);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA16F, 64, 64, 64, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    GLuint fb = 0;
    glGenFramebuffers(1, &fb);
    glBindFramebuffer(GL_FRAMEBUFFER, fb);
    glViewport(0, 0, 64, 64);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(p);
    for (int z = 0; z < 64; z++) {
        glFramebufferTextureLayer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, tex3, 0, z);
        set1f(p, "uZ", (float)z);
        drawFullscreen();
    }
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)old);
    glDeleteFramebuffers(1, &fb);
    glDeleteProgram(p);
    glBindTexture(GL_TEXTURE_3D, 0);
}

void Lattice::bind() const {
    glActiveTexture(GL_TEXTURE0 + LAT2_UNIT);
    glBindTexture(GL_TEXTURE_2D, tex2);
    glActiveTexture(GL_TEXTURE0 + LAT3_UNIT);
    glBindTexture(GL_TEXTURE_3D, tex3);
    glActiveTexture(GL_TEXTURE0);
}

void Lattice::destroy() {
    if (tex2) glDeleteTextures(1, &tex2);
    if (tex3) glDeleteTextures(1, &tex3);
    tex2 = tex3 = 0;
}

void Lattice::use(GLuint prog) {
    atFirstUse(prog, [](GLuint p) {
        glUseProgram(p);
        const GLint a = glGetUniformLocation(p, "uLat2"), b = glGetUniformLocation(p, "uLat3");
        if (a >= 0) glUniform1i(a, LAT2_UNIT);
        if (b >= 0) glUniform1i(b, LAT3_UNIT);
        glUseProgram(0);
    });
}

void MsTarget::create(int width, int height, int want, GLenum internal) {
    destroy();
    w = std::max(1, width);
    h = std::max(1, height);
    GLint maxS = 1;
    glGetIntegerv(GL_MAX_SAMPLES, &maxS);
    samples = gfx::msaa(std::min(want, (int)maxS)); // (OPTIONS > GRAPHICS > ANTI-ALIASING)
    glGenFramebuffers(1, &fbo);
    glGenRenderbuffers(1, &color);
    glGenRenderbuffers(1, &depth);
    glBindRenderbuffer(GL_RENDERBUFFER, color);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, internal, w, h);
    glBindRenderbuffer(GL_RENDERBUFFER, depth);
    glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_DEPTH_COMPONENT32F, w, h);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, color);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, depth);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "[gl] multisampled framebuffer incomplete (%dx%d x%d)\n", w, h, samples);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void MsTarget::destroy() {
    if (fbo) glDeleteFramebuffers(1, &fbo);
    if (color) glDeleteRenderbuffers(1, &color);
    if (depth) glDeleteRenderbuffers(1, &depth);
    fbo = color = depth = 0;
}

void MsTarget::bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
}

void MsTarget::resolve(const Target& dst, bool withDepth) const {
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, dst.fbo);
    glBlitFramebuffer(0, 0, w, h, 0, 0, dst.w, dst.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    if (withDepth) glBlitFramebuffer(0, 0, w, h, 0, 0, dst.w, dst.h, GL_DEPTH_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

const char* UPSAMPLE_DEPTH_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uColor, uDepth;
void main() {
    frag = texture(uColor, vUv);
    gl_FragDepth = texture(uDepth, vUv).r;
}
)";

// The programs used only once a world is drawn smaller than the screen, built and drawn once at the start: the
// driver's (the browser's GPU process') work done then, not at their first use in play. (Their inputs: any texture.)
void prebuild() {
    Target a, b;
    a.create(4, 4, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, true, GL_LINEAR);
    b.create(8, 8, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, true, GL_LINEAR);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_ALWAYS);
    const GLuint easu = fsrUpscale(a.tex, 4, 4, 8, 8);
    b.bind();
    fsrSharpen(easu, a.tex);
    fsrSharpen(easu, 0);
    if (!g_upDepthProg) g_upDepthProg = program(FULLSCREEN_VS, UPSAMPLE_DEPTH_FS, "upsample with depth");
    glUseProgram(g_upDepthProg);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, a.tex);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, a.tex);
    glUniform1i(glGetUniformLocation(g_upDepthProg, "uColor"), 0);
    glUniform1i(glGetUniformLocation(g_upDepthProg, "uDepth"), 1);
    drawFullscreen();
    glDepthFunc(GL_LESS);
    glDisable(GL_DEPTH_TEST);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    a.destroy();
    b.destroy();
}

void Target::bind() const {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w, h);
}

} // namespace ugl

// ---- The graphics settings (see ugl.hpp)
namespace gfx {
namespace {
Settings g_settings;
std::string g_gpu;
bool g_integrated = false;
} // namespace
void set(const Settings& s) {
    g_settings = s;
    // REFALL_GFX=aa,shadows,effects,resolution (testing): the settings forced whatever the menu says
    static const char* env = std::getenv("REFALL_GFX");
    if (env) std::sscanf(env, "%d,%d,%d,%d", &g_settings.aa, &g_settings.shadows, &g_settings.effects, &g_settings.resolution);
}
const Settings& get() { return g_settings; }
void setGpuName(const std::string& name) {
    g_gpu = name;
    std::string u = name;
    for (char& c : u) c = (char)std::toupper((unsigned char)c);
    // laptops' and phones' GPUs sharing the system's memory (AMD's APUs: "Radeon(TM) Graphics", "Radeon Vega")
    static const char* KEYS[] = {"INTEL", "IRIS", "UHD GRAPHICS", "MALI", "ADRENO", "POWERVR", "LLVMPIPE", "SWIFTSHADER",
                                 "RADEON(TM) GRAPHICS", "RADEON GRAPHICS", "VEGA ", "APPLE M", "APPLE GPU", "VIDEOCORE"};
    g_integrated = false;
    for (const char* k : KEYS)
        if (u.find(k) != std::string::npos) g_integrated = true;
    std::printf("[gfx] GPU: %s (%s)\n", name.c_str(), g_integrated ? "integrated: AUTO picks the lighter settings" : "dedicated");
}
const std::string& gpuName() { return g_gpu; }
bool integrated() { return g_integrated; }
int msaa(int want, int integrated) {
    // (AUTO: what the universe asks on a dedicated GPU, 2x at most on an integrated one or a slow one; FXAA: none, the frame
    // smoothed at its end instead)
    int cap = want;
    switch (g_settings.aa) {
    case AA_AUTO: cap = g_integrated || light() ? integrated : want; break;
    case AA_MSAA4: cap = 4; break;
    case AA_MSAA2: cap = 2; break;
    default: cap = 1; break;
    }
    const int n = std::min(want, cap);
    return n <= 1 ? 0 : n; // (0, not 1: some drivers make a buffer asked 1 sample with 2)
}
bool fxaa() { return g_settings.aa == AA_FXAA; }
int shadowSize(int base) {
    const bool low = g_settings.shadows == 2 || (g_settings.shadows == 0 && g_integrated);
    return low ? std::max(256, base / 2) : base;
}
bool effectsLow() { return g_settings.effects == 2 || (g_settings.effects == 0 && g_integrated); }
static bool g_light = false;
void setLight(bool on) { g_light = on; }
bool light() {
    static const char* held = std::getenv("REFALL_LIGHT");
    if (held) return held[0] == '1';
    return g_settings.effects == 0 ? g_light : g_settings.effects == 2;
}
float resolution() {
    static const float R[] = {0.f, 1.f, 0.75f, 0.5f};
    return g_settings.resolution > 0 && g_settings.resolution < 4 ? R[g_settings.resolution] : 0.f;
}
} // namespace gfx
