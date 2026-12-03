#include "ugl.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <unordered_map>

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
    if (type == GL_FRAGMENT_SHADER && s.find("index = 1") != std::string::npos)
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

void drawFullscreen() {
    static GLuint vao = 0;
    if (!vao) glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, 3);
}

static GLuint stage(GLenum type, const char* src, const char* name, bool check = true) {
    GLuint s = glCreateShader(type);
    shaderSource(s, type, src);
    glCompileShader(s);
    if (!check) return s;
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(s, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[gl] %s %s shader error:\n%s\n", name, type == GL_VERTEX_SHADER ? "vertex" : "fragment",
                     log);
    }
    return s;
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
    glBlitFramebuffer(0, 0, w, h, 0, 0, low.w, low.h, depth ? GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT : GL_COLOR_BUFFER_BIT, GL_NEAREST);
    up.bind();
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    glDepthMask(GL_TRUE);
    if (depth) {
        static GLuint prog = 0;
        if (!prog) prog = program(FULLSCREEN_VS, UPSAMPLE_DEPTH_FS, "upsample with depth");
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

GLuint program(const char* vs, const char* fs, const char* name, bool check) {
    GLuint p = glCreateProgram();
    if (name) {
        std::lock_guard<std::mutex> lock(g_namesMutex);
        g_names[p] = name;
    }
    GLuint a = stage(GL_VERTEX_SHADER, vs, name, check), b = stage(GL_FRAGMENT_SHADER, fs, name, check);
    glAttachShader(p, a);
    glAttachShader(p, b);
    glLinkProgram(p);
    GLint ok = 0;
    if (check) glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (check && !ok) {
        char log[4096];
        glGetProgramInfoLog(p, sizeof(log), nullptr, log);
        std::fprintf(stderr, "[gl] %s link error:\n%s\n", name, log);
    }
    glDeleteShader(a);
    glDeleteShader(b);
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
    glUseProgram(prog);
    const GLint a = glGetUniformLocation(prog, "uLat2"), b = glGetUniformLocation(prog, "uLat3");
    if (a >= 0) glUniform1i(a, LAT2_UNIT);
    if (b >= 0) glUniform1i(b, LAT3_UNIT);
    glUseProgram(0);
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
int msaa(int want) {
    // (AUTO: what the universe asks on a dedicated GPU, 2x at most on an integrated one; FXAA: none, the frame
    // smoothed at its end instead)
    int cap = want;
    switch (g_settings.aa) {
    case AA_AUTO: cap = g_integrated ? 2 : want; break;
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
float resolution() {
    static const float R[] = {0.f, 1.f, 0.75f, 0.5f};
    return g_settings.resolution > 0 && g_settings.resolution < 4 ? R[g_settings.resolution] : 0.f;
}
} // namespace gfx
