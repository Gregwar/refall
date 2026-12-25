// The Xbox test: is Refall's OpenGL 3.3 drawable on an Xbox Series console, through Mesa (OpenGL over Direct3D 12)?
// One of the game's own scenes (ABYSS's water, linear HDR, 4x multisampled, tone-mapped), the gamepad read by GLFW as
// the game reads it, the GPU's time on screen, and a log in the app's LocalState folder.
//   A: next resolution (720p, 1080p, 1440p, 2160p)   X: multisampling on / off   left stick: the fish
// Also built on Linux (see README.md) to check the picture without a console: `--shot out.ppm` draws one frame.
#include <glad/gl.h>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "../src/universes/abyss/shaders.hpp"
#define STB_EASY_FONT_IMPLEMENTATION
#include "../third_party/stb_easy_font.h"

#ifdef REFALL_XBOX
#include <windows.h>
#include <share.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Storage.h>
#include <winrt/Windows.System.h>
#include "libuwp.h"
#endif

static FILE* g_log = nullptr;
static void say(const char* fmt, ...) {
    va_list a;
    va_start(a, fmt);
    char line[2048];
    vsnprintf(line, sizeof line, fmt, a);
    va_end(a);
    if (g_log) { fprintf(g_log, "%s\n", line); fflush(g_log); }
    else printf("%s\n", line);
}

static const char* FULL_VS = R"(#version 330 core
out vec2 vUv;
void main() { vec2 p = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2); vUv = p; gl_Position = vec4(p * 2.0 - 1.0, 0.0, 1.0); }
)";
static const char* POST_FS = R"(#version 330 core
in vec2 vUv; out vec4 frag; uniform sampler2D uTex;
void main() {
    vec3 c = texture(uTex, vUv).rgb;
    c = c * (2.51 * c + 0.03) / (c * (2.43 * c + 0.59) + 0.14);
    frag = vec4(pow(clamp(c, 0.0, 1.0), vec3(1.0 / 2.2)), 1.0);
}
)";
static const char* FLAT_VS = R"(#version 330 core
layout(location = 0) in vec2 aPos; uniform vec2 uRes;
void main() { gl_Position = vec4(aPos.x / uRes.x * 2.0 - 1.0, 1.0 - aPos.y / uRes.y * 2.0, 0.0, 1.0); }
)";
static const char* FLAT_FS = R"(#version 330 core
out vec4 frag; uniform vec4 uCol; void main() { frag = uCol; }
)";

static GLuint compile(const char* vs, std::string fs, const char* name) {
    GLuint p = glCreateProgram();
    const char* src[2] = {vs, fs.c_str()};
    const GLenum type[2] = {GL_VERTEX_SHADER, GL_FRAGMENT_SHADER};
    char msg[1500];
    GLint ok = 0;
    for (int i = 0; i < 2; i++) {
        GLuint s = glCreateShader(type[i]);
        glShaderSource(s, 1, &src[i], nullptr);
        glCompileShader(s);
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) { glGetShaderInfoLog(s, sizeof msg, nullptr, msg); say("SHADER %s (%d): %s", name, i, msg); }
        glAttachShader(p, s);
        glDeleteShader(s);
    }
    glLinkProgram(p);
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) { glGetProgramInfoLog(p, sizeof msg, nullptr, msg); say("LINK %s: %s", name, msg); }
    else say("program %s: ok", name);
    return p;
}

// What the driver takes as a framebuffer, in the formats the game draws to: as a texture, then as renderbuffers and as
// multisampled textures of 2, 4 and 8 samples ("ok", or the reason).
static void probe() {
    struct F { const char* name; GLenum internal, format, type, at; };
    static const F FORMATS[] = {
        {"RGBA8", GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_COLOR_ATTACHMENT0},
        {"SRGB8_A8", GL_SRGB8_ALPHA8, GL_RGBA, GL_UNSIGNED_BYTE, GL_COLOR_ATTACHMENT0},
        {"RGBA16F", GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT, GL_COLOR_ATTACHMENT0},
        {"RGB16F", GL_RGB16F, GL_RGB, GL_HALF_FLOAT, GL_COLOR_ATTACHMENT0},
        {"R11F_G11F_B10F", GL_R11F_G11F_B10F, GL_RGB, GL_FLOAT, GL_COLOR_ATTACHMENT0},
        {"RGBA32F", GL_RGBA32F, GL_RGBA, GL_FLOAT, GL_COLOR_ATTACHMENT0},
        {"RG16F", GL_RG16F, GL_RG, GL_HALF_FLOAT, GL_COLOR_ATTACHMENT0},
        {"R16F", GL_R16F, GL_RED, GL_HALF_FLOAT, GL_COLOR_ATTACHMENT0},
        {"R8", GL_R8, GL_RED, GL_UNSIGNED_BYTE, GL_COLOR_ATTACHMENT0},
        {"DEPTH24", GL_DEPTH_COMPONENT24, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, GL_DEPTH_ATTACHMENT},
        {"DEPTH32F", GL_DEPTH_COMPONENT32F, GL_DEPTH_COMPONENT, GL_FLOAT, GL_DEPTH_ATTACHMENT},
        {"DEPTH24_S8", GL_DEPTH24_STENCIL8, GL_DEPTH_STENCIL, GL_UNSIGNED_INT_24_8, GL_DEPTH_STENCIL_ATTACHMENT},
    };
    auto why = [] {
        const GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER), e = glGetError();
        char t[40];
        if (st == GL_FRAMEBUFFER_COMPLETE && !e) return std::string("ok");
        snprintf(t, sizeof t, "%04x/%04x", st, e);
        return std::string(t);
    };
    while (glGetError() != GL_NO_ERROR) {}
    for (const F& f : FORMATS) {
        std::string line;
        GLuint fb, tex, rb;
        glGenFramebuffers(1, &fb);
        glBindFramebuffer(GL_FRAMEBUFFER, fb);
        if (f.at != GL_COLOR_ATTACHMENT0) { glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); }
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, (GLint)f.internal, 256, 256, 0, f.format, f.type, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, f.at, GL_TEXTURE_2D, tex, 0);
        line = "texture " + why();
        glDeleteTextures(1, &tex);
        for (int kind = 0; kind < 2; kind++) {
            line += kind ? " | multisampled texture" : " | renderbuffer";
            for (int n : {0, 2, 4, 8}) {
                if (kind && !n) continue;
                GLint got = -1;
                if (kind) {
                    glGenTextures(1, &tex);
                    glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, tex);
                    glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, n, f.internal, 256, 256, GL_TRUE);
                    glFramebufferTexture2D(GL_FRAMEBUFFER, f.at, GL_TEXTURE_2D_MULTISAMPLE, tex, 0);
                } else {
                    glGenRenderbuffers(1, &rb);
                    glBindRenderbuffer(GL_RENDERBUFFER, rb);
                    glRenderbufferStorageMultisample(GL_RENDERBUFFER, n, f.internal, 256, 256);
                    glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_SAMPLES, &got);
                    glFramebufferRenderbuffer(GL_FRAMEBUFFER, f.at, GL_RENDERBUFFER, rb);
                }
                line += " x" + std::to_string(n) + (got >= 0 && got != n ? "(got " + std::to_string(got) + ")" : "") + " " + why();
                if (kind) glDeleteTextures(1, &tex); else glDeleteRenderbuffers(1, &rb);
            }
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fb);
        say("%-15s %s", f.name, line.c_str());
    }
}

// How large a multisampled buffer it gives: 256 x 256 passes in every format, 1080p RGBA16F x4 did not.
static void probeSizes() {
    struct F { const char* name; GLenum internal, at; };
    for (const F& f : {F{"RGBA16F", GL_RGBA16F, GL_COLOR_ATTACHMENT0}, F{"R11F_G11F_B10F", GL_R11F_G11F_B10F, GL_COLOR_ATTACHMENT0},
                       F{"RGBA8", GL_RGBA8, GL_COLOR_ATTACHMENT0}, F{"DEPTH32F", GL_DEPTH_COMPONENT32F, GL_DEPTH_ATTACHMENT}})
        for (int n : {2, 4}) {
            std::string line;
            for (int h : {540, 720, 900, 1080, 1440, 2160})
                for (int kind = 0; kind < 2; kind++) {
                    GLuint fb, o;
                    glGenFramebuffers(1, &fb);
                    glBindFramebuffer(GL_FRAMEBUFFER, fb);
                    if (f.at != GL_COLOR_ATTACHMENT0) { glDrawBuffer(GL_NONE); glReadBuffer(GL_NONE); }
                    if (kind) {
                        glGenTextures(1, &o);
                        glBindTexture(GL_TEXTURE_2D_MULTISAMPLE, o);
                        glTexImage2DMultisample(GL_TEXTURE_2D_MULTISAMPLE, n, f.internal, h * 16 / 9, h, GL_TRUE);
                        glFramebufferTexture2D(GL_FRAMEBUFFER, f.at, GL_TEXTURE_2D_MULTISAMPLE, o, 0);
                    } else {
                        glGenRenderbuffers(1, &o);
                        glBindRenderbuffer(GL_RENDERBUFFER, o);
                        glRenderbufferStorageMultisample(GL_RENDERBUFFER, n, f.internal, h * 16 / 9, h);
                        glFramebufferRenderbuffer(GL_FRAMEBUFFER, f.at, GL_RENDERBUFFER, o);
                    }
                    const GLenum e = glGetError(), st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
                    char t[48];
                    if (st == GL_FRAMEBUFFER_COMPLETE && !e) snprintf(t, sizeof t, "%s ok", kind ? "/" : "");
                    else snprintf(t, sizeof t, "%s %04x (error %04x)", kind ? "/" : "", st, e);
                    line += (kind ? "" : "  " + std::to_string(h) + "p:") + std::string(t);
                    glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    glDeleteFramebuffers(1, &fb);
                    if (kind) glDeleteTextures(1, &o); else glDeleteRenderbuffers(1, &o);
                }
            say("%s x%d (renderbuffer / texture)%s", f.name, n, line.c_str());
        }
}

struct Scene { // where the world is drawn: multisampled (or not), resolved into a texture
    int w = 0, h = 0, samples = 0;
    bool direct = false;
    GLuint fbo = 0, rb = 0, outFbo = 0, tex = 0;
    void make(int W, int H, int s) {
        if (fbo) { glDeleteFramebuffers(1, &fbo); glDeleteRenderbuffers(1, &rb); glDeleteFramebuffers(1, &outFbo); glDeleteTextures(1, &tex); }
        w = W; h = H; samples = s;
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        for (GLenum e : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, e, GL_LINEAR);
        for (GLenum e : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, e, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &outFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, outFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        const GLenum a = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        glGenFramebuffers(1, &fbo);
        glGenRenderbuffers(1, &rb);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glBindRenderbuffer(GL_RENDERBUFFER, rb);
        glRenderbufferStorageMultisample(GL_RENDERBUFFER, s, GL_RGBA16F, w, h);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb);
        const GLenum b = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        say("scene %dx%d, %d samples: resolved 0x%04x, drawn 0x%04x (0x8cd5: complete)", w, h, s, a, b);
        if (b != GL_FRAMEBUFFER_COMPLETE && a == GL_FRAMEBUFFER_COMPLETE) { // drawn straight into the texture instead
            say("  no multisampling then");
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
            samples = 0;
            direct = true;
        } else direct = false;
    }
};

static int run(const char* shot) {
    glfwSetErrorCallback([](int c, const char* m) { say("GLFW error %d: %s", c, m); });
    if (!glfwInit()) { say("glfwInit failed"); return 1; }
    int sw = 1920, sh = 1080;
#ifdef REFALL_XBOX
    uwp_GetScreenSize(&sw, &sh);
    say("screen %dx%d at %.1f Hz", sw, sh, uwp_GetRefreshRate());
#else
    if (shot) glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
#endif
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
    GLFWwindow* win = glfwCreateWindow(sw, sh, "Refall", nullptr, nullptr);
    if (!win) { say("no window"); return 1; }
    glfwMakeContextCurrent(win);
    if (!gladLoadGL((GLADloadfunc)glfwGetProcAddress)) { say("OpenGL's functions did not load"); return 1; }
    glfwSwapInterval(shot ? 0 : 1);
    const std::string gpu = (const char*)glGetString(GL_RENDERER);
    GLint maxSamples = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    say("GL %s | GLSL %s | %s | %d samples at most", glGetString(GL_VERSION), glGetString(GL_SHADING_LANGUAGE_VERSION), gpu.c_str(), maxSamples);

    std::string world = abyss_shaders::WORLD_FS;
    world.insert(world.find('\n') + 1, abyss_shaders::COMMON_GLSL);
    const GLuint pWorld = compile(FULL_VS, world, "abyss world"), pPost = compile(FULL_VS, POST_FS, "post"),
                 pFlat = compile(FLAT_VS, FLAT_FS, "flat");
    GLuint vao[2], vbo, query[4];
    glGenVertexArrays(2, vao);
    glGenBuffers(1, &vbo);
    glGenQueries(4, query);
    glBindVertexArray(vao[1]);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 8, nullptr);

    probe();
    probeSizes();
    static const int HEIGHTS[] = {720, 1080, 1440, 2160};
    int res = 1, samples = std::min(4, (int)maxSamples);
    Scene scene;
    scene.make(HEIGHTS[res] * 16 / 9, HEIGHTS[res], samples);

    auto u = [&](const char* n) { return glGetUniformLocation(pWorld, n); };
    float lx = 0.f, ly = 0.f, gpuMs = 0.f, frameMs = 16.7f, worst = 0.f, worstNow = 0.f;
    double last = glfwGetTime(), worstAt = last, loggedAt = last;
    int tour = 0;
    double tourAt = last;
    bool wasA = false, wasX = false, hadPad = false;
    for (long frame = 0; !glfwWindowShouldClose(win); frame++) {
        glfwPollEvents();
        const double now = shot ? 12.0 + frame / 60.0 : glfwGetTime();
        const float dt = (float)std::max(now - last, 1e-4);
        last = now;
        if (frame > 30) { frameMs += (dt * 1000.f - frameMs) * 0.05f; worstNow = std::max(worstNow, dt * 1000.f); }
        if (now - worstAt > 2.0) { worst = worstNow; worstNow = 0.f; worstAt = now; }

        GLFWgamepadstate pad{};
        int jid = -1;
        for (int j = 0; j <= GLFW_JOYSTICK_LAST && jid < 0; j++)
            if (glfwGetGamepadState(j, &pad)) jid = j;
        if ((jid >= 0) != hadPad) { hadPad = jid >= 0; say("gamepad: %s", hadPad ? glfwGetGamepadName(jid) : "none"); }
        if (hadPad) {
            auto dead = [](float v) { return std::fabs(v) < 0.15f ? 0.f : v; };
            lx = std::clamp(lx + dead(pad.axes[GLFW_GAMEPAD_AXIS_LEFT_X]) * dt * 12.f, -16.f, 16.f);
            ly = std::clamp(ly - dead(pad.axes[GLFW_GAMEPAD_AXIS_LEFT_Y]) * dt * 12.f, -9.f, 9.f);
        }
        const bool a = pad.buttons[GLFW_GAMEPAD_BUTTON_A], x = pad.buttons[GLFW_GAMEPAD_BUTTON_X];
        if (a || x) tour = -1;
        if (tour >= 0 && !shot && now - tourAt > 6.0) { // (measured by itself, until a button takes over)
            say("tour: %dp, %d samples: GPU %.2f ms, frame %.2f ms, worst %.1f ms", scene.h, scene.samples, gpuMs, frameMs, worst);
            tour = tour + 1 < 8 ? tour + 1 : -1;
            res = tour < 0 ? 1 : tour % 4;
            samples = tour < 0 || tour >= 4 ? std::min(4, (int)maxSamples) : 0;
            tourAt = now;
            scene.make(HEIGHTS[res] * 16 / 9, HEIGHTS[res], samples);
        }
        if (a && !wasA) res = (res + 1) % 4;
        if (x && !wasX) samples = samples ? 0 : std::min(4, (int)maxSamples);
        if ((a && !wasA) || (x && !wasX)) scene.make(HEIGHTS[res] * 16 / 9, HEIGHTS[res], samples);
        wasA = a; wasX = x;

        const int q = (int)(frame % 4);
        if (frame >= 4) {
            GLuint64 ns = 0;
            glGetQueryObjectui64v(query[q], GL_QUERY_RESULT, &ns);
            if (frame > 30) gpuMs += ((float)ns / 1e6f - gpuMs) * 0.05f;
        }
        glBeginQuery(GL_TIME_ELAPSED, query[q]);
        // the world, as ABYSS sets it in a busy passage
        glBindFramebuffer(GL_FRAMEBUFFER, scene.fbo);
        glViewport(0, 0, scene.w, scene.h);
        glDisable(GL_BLEND);
        glUseProgram(pWorld);
        const float hy = 12.f, hx = hy * 16.f / 9.f, beat = (float)std::exp(-3.0 * std::fmod(now, 0.5) / 0.5);
        glUniform4f(u("uView"), 0.f, 0.f, hx, hy);
        glUniform1f(u("uPx"), 2.f * hy / scene.h);
        glUniform1f(u("uTime"), (float)now);
        glUniform1f(u("uLv"), 0.6f);
        glUniform1f(u("uSeed"), 3.7f);
        glUniform3f(u("uDeep"), 0.002f, 0.006f, 0.018f);
        glUniform3f(u("uWater"), 0.008f, 0.045f, 0.09f);
        glUniform3f(u("uSurf"), 0.05f, 0.22f, 0.30f);
        glUniform3f(u("uGlow"), 0.05f, 0.75f, 0.85f);
        glUniform3f(u("uGlow2"), 0.55f, 0.15f, 0.85f);
        glUniform1f(u("uRays"), 0.8f);
        glUniform1f(u("uLights"), 1.f);
        glUniform1f(u("uPlankton"), 0.8f);
        glUniform1f(u("uBloom"), beat);
        glUniform1f(u("uBio"), 0.7f);
        glUniform1f(u("uDrive"), 0.6f);
        glUniform1f(u("uBeat"), beat);
        glUniform1f(u("uQuad"), 99.f);
        glUniform4f(u("uLure"), lx, ly, 1.f, 1.f);
        glUniform3f(u("uLureCol"), 1.f, 0.75f, 0.35f);
        glUniform4f(u("uWell"), -5.f, 10.f, 5.f, -10.f);
        glBindVertexArray(vao[0]);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, scene.fbo);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, scene.outFbo);
        if (!scene.direct) glBlitFramebuffer(0, 0, scene.w, scene.h, 0, 0, scene.w, scene.h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
        // to the screen
        int fw = sw, fh = sh;
        glfwGetFramebufferSize(win, &fw, &fh);
        if (fw <= 0 || fh <= 0) { fw = sw; fh = sh; }
        if (frame == 0) say("window's framebuffer %dx%d", fw, fh);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, fw, fh);
        glUseProgram(pPost);
        glBindTexture(GL_TEXTURE_2D, scene.tex);
        glDrawArrays(GL_TRIANGLES, 0, 3);
        glEndQuery(GL_TIME_ELAPSED);

        // the overlay, laid out on 960 x 540
        char text[700];
        snprintf(text, sizeof text,
                 "REFALL - XBOX TEST\n\n%s\n%s\nWorld %dx%d, %s - screen %dx%d\n\nGPU %.2f ms   frame %.1f ms (%.0f fps)   worst %.1f ms\n\n"
                 "Gamepad: %s\nA: resolution   X: multisampling   left stick: the fish",
                 gpu.substr(0, 90).c_str(), (const char*)glGetString(GL_VERSION), scene.w, scene.h,
                 scene.samples ? "4x MSAA" : "no MSAA", fw, fh, gpuMs, frameMs, 1000.f / frameMs, worst,
                 hadPad ? glfwGetGamepadName(jid) : "none seen");
        static char quads[200000];
        const int nq = stb_easy_font_print(0, 0, text, nullptr, quads, sizeof quads);
        std::vector<float> v;
        auto quad = [&](const float* p) { for (int k : {0, 1, 2, 0, 2, 3}) { v.push_back(p[k * 2]); v.push_back(p[k * 2 + 1]); } };
        for (int i = 0; i < nq; i++) {
            float p[8];
            for (int k = 0; k < 4; k++) {
                float xy[2];
                std::memcpy(xy, quads + (i * 4 + k) * 16, 8);
                p[k * 2] = 48.f + xy[0] * 1.5f;
                p[k * 2 + 1] = 36.f + xy[1] * 1.5f;
            }
            quad(p);
        }
        const int nText = (int)v.size() / 2;
        for (int i = 0; i < 15; i++) { // one square per button, lit while it is held
            const float X = 48.f + i * 22.f, Y = 480.f, p[8] = {X, Y, X + 16.f, Y, X + 16.f, Y + 16.f, X, Y + 16.f};
            quad(p);
        }
        glUseProgram(pFlat);
        glUniform2f(glGetUniformLocation(pFlat, "uRes"), 960.f, 540.f);
        const GLint col = glGetUniformLocation(pFlat, "uCol");
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glBindVertexArray(vao[1]);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * 4), v.data(), GL_STREAM_DRAW);
        glUniform4f(col, 0.9f, 0.97f, 1.f, 1.f);
        glDrawArrays(GL_TRIANGLES, 0, nText);
        for (int i = 0; i < 15; i++) {
            const bool on = pad.buttons[i] == GLFW_PRESS;
            glUniform4f(col, on ? 1.f : 0.5f, on ? 0.8f : 0.6f, on ? 0.3f : 0.7f, on ? 1.f : 0.3f);
            glDrawArrays(GL_TRIANGLES, nText + i * 6, 6);
        }
        for (GLenum e; (e = glGetError()) != GL_NO_ERROR;)
            if (frame < 5) say("GL error 0x%04x at frame %ld", e, frame);
        if (now - loggedAt > 5.0) {
            loggedAt = now;
            say("%dx%d %d samples: GPU %.2f ms, frame %.2f ms, worst %.1f ms", scene.w, scene.h, scene.samples, gpuMs, frameMs, worst);
        }
        if (shot && frame == 5) {
            std::vector<unsigned char> px((size_t)fw * fh * 3);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, fw, fh, GL_RGB, GL_UNSIGNED_BYTE, px.data());
            if (FILE* f = fopen(shot, "wb")) {
                fprintf(f, "P6 %d %d 255\n", fw, fh);
                for (int y = fh - 1; y >= 0; y--) fwrite(&px[(size_t)y * fw * 3], 1, (size_t)fw * 3, f);
                fclose(f);
            }
            break;
        }
        glfwSwapBuffers(win);
    }
    glfwTerminate();
    return 0;
}

#ifdef REFALL_XBOX
static int start() {
    try {
        const std::wstring dir(winrt::Windows::Storage::ApplicationData::Current().LocalFolder().Path());
        g_log = _wfsopen((dir + L"\\refall.log").c_str(), L"w", _SH_DENYNO); // (readable while the test runs)
        say("memory limit %.0f MB", winrt::Windows::System::MemoryManager::AppMemoryUsageLimit() / 1048576.0); // (about 5 GB as a game, less as an app)
    } catch (const winrt::hresult_error&) {}
    try {
        return run(nullptr);
    } catch (const winrt::hresult_error& e) {
        say("stopped: %s", winrt::to_string(e.message()).c_str());
    } catch (const std::exception& e) {
        say("stopped: %s", e.what());
    }
    return 1;
}
int CALLBACK WinMain(HINSTANCE, HINSTANCE, LPSTR, int) { return uwp_main(start); }
#else
int main(int argc, char** argv) { return run(argc > 2 && !strcmp(argv[1], "--shot") ? argv[2] : nullptr); }
#endif
