#include "gpuprofile.hpp"

#ifndef REFALL_WEB
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

#include <glad/gl.h>

#include "ugl.hpp"

// Every draw, blit, clear and mipmap generation timed on the GPU (GL_TIME_ELAPSED around each), the times summed by
// the program drawing (its name from ugl::program), printed every REFALL_GPU_PROFILE frames. The glad function
// pointers are swapped for wrappers: no universe changes. The timing serializes the GPU a little: the sums are what
// each pass costs, the frame's total a little more than without.
namespace {

struct Pending { GLuint query; std::string key; };
std::vector<Pending> g_pending;
std::vector<GLuint> g_free;
std::map<std::string, std::pair<double, int>> g_sums; // ms, calls
int g_every = 0, g_frames = 0;
FILE* g_log = nullptr; // REFALL_FRAME_LOG
double g_time = 0;
double g_tris = 0; // triangles drawn since the last print
double tris(GLenum mode, GLsizei count, GLsizei inst) {
    const double n = mode == GL_TRIANGLES ? count / 3.0 : mode == GL_TRIANGLE_STRIP || mode == GL_TRIANGLE_FAN ? std::max(0, count - 2) : 0.0;
    return n * inst;
}

PFNGLDRAWARRAYSPROC o_drawArrays;
PFNGLDRAWELEMENTSPROC o_drawElements;
PFNGLDRAWARRAYSINSTANCEDPROC o_drawArraysInstanced;
PFNGLDRAWELEMENTSINSTANCEDPROC o_drawElementsInstanced;
PFNGLBLITFRAMEBUFFERPROC o_blit;
PFNGLCLEARPROC o_clear;
PFNGLGENERATEMIPMAPPROC o_mipmap;
PFNGLCOPYTEXSUBIMAGE2DPROC o_copyTex;

std::string programKey() {
    GLint p = 0;
    glGetIntegerv(GL_CURRENT_PROGRAM, &p);
    const char* n = ugl::programName((GLuint)p);
    return n ? std::string(n) : "program " + std::to_string(p);
}

template <class F> void timed(const std::string& key, F&& call) {
    GLuint q;
    if (g_free.empty()) glGenQueries(1, &q);
    else { q = g_free.back(); g_free.pop_back(); }
    glBeginQuery(GL_TIME_ELAPSED, q);
    call();
    glEndQuery(GL_TIME_ELAPSED);
    g_pending.push_back({q, key});
}

void GLAD_API_PTR w_drawArrays(GLenum m, GLint f, GLsizei c) { g_tris += tris(m, c, 1); timed(programKey(), [&] { o_drawArrays(m, f, c); }); }
void GLAD_API_PTR w_drawElements(GLenum m, GLsizei c, GLenum t, const void* i) { g_tris += tris(m, c, 1); timed(programKey(), [&] { o_drawElements(m, c, t, i); }); }
void GLAD_API_PTR w_drawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n) {
    g_tris += tris(m, c, n);
    timed(programKey(), [&] { o_drawArraysInstanced(m, f, c, n); });
}
void GLAD_API_PTR w_drawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n) {
    g_tris += tris(m, c, n);
    timed(programKey(), [&] { o_drawElementsInstanced(m, c, t, i, n); });
}
void GLAD_API_PTR w_blit(GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield m, GLenum fl) {
    timed(std::string("[blit") + (m & GL_DEPTH_BUFFER_BIT ? " depth" : "") + "]", [&] { o_blit(a, b, c, d, e, f, g, h, m, fl); });
}
void GLAD_API_PTR w_clear(GLbitfield m) {
    timed(std::string("[clear") + (m & GL_COLOR_BUFFER_BIT ? " color" : "") + (m & GL_DEPTH_BUFFER_BIT ? " depth" : "") + "]",
          [&] { o_clear(m); });
}
void GLAD_API_PTR w_mipmap(GLenum t) { timed("[mipmap]", [&] { o_mipmap(t); }); }
void GLAD_API_PTR w_copyTex(GLenum t, GLint l, GLint xo, GLint yo, GLint x, GLint y, GLsizei w, GLsizei h) {
    timed("[copy tex]", [&] { o_copyTex(t, l, xo, yo, x, y, w, h); });
}

} // namespace

#ifdef REFALL_XBOX
#include <chrono>
// The console's driver builds a program at its first draw, waited for: each draw over 80 ms told in the log.
namespace {
PFNGLDRAWARRAYSPROC s_drawArrays;
PFNGLDRAWELEMENTSPROC s_drawElements;
PFNGLDRAWARRAYSINSTANCEDPROC s_drawArraysInstanced;
PFNGLDRAWELEMENTSINSTANCEDPROC s_drawElementsInstanced;
template <class F> void watched(F&& call) {
    const auto t0 = std::chrono::steady_clock::now();
    call();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (ms > 80.0) std::printf("[pace] %s: %.0f ms to its draw\n", programKey().c_str(), ms);
}
void GLAD_API_PTR sw_drawArrays(GLenum m, GLint f, GLsizei c) { watched([&] { s_drawArrays(m, f, c); }); }
void GLAD_API_PTR sw_drawElements(GLenum m, GLsizei c, GLenum t, const void* i) { watched([&] { s_drawElements(m, c, t, i); }); }
void GLAD_API_PTR sw_drawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n) { watched([&] { s_drawArraysInstanced(m, f, c, n); }); }
void GLAD_API_PTR sw_drawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n) { watched([&] { s_drawElementsInstanced(m, c, t, i, n); }); }
// A multisampled depth copied into a plain one: Mesa's Direct3D 12 driver asks Direct3D to resolve it, which gives nothing
// usable here (PLANKS', BRICKS', BRUTALIST's and DOCKS' pieces all hidden behind their enlarged world). With the scissor
// test on, over the whole target, it draws the copy itself instead.
PFNGLBLITFRAMEBUFFERPROC s_blit;
void GLAD_API_PTR sw_blit(GLint sx0, GLint sy0, GLint sx1, GLint sy1, GLint dx0, GLint dy0, GLint dx1, GLint dy1, GLbitfield mask, GLenum filter) {
    const GLbitfield depth = mask & (GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    if (mask & ~depth) s_blit(sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, mask & ~depth, filter);
    if (!depth) return;
    const GLboolean on = glIsEnabled(GL_SCISSOR_TEST);
    GLint box[4];
    glGetIntegerv(GL_SCISSOR_BOX, box);
    if (!on) {
        glEnable(GL_SCISSOR_TEST);
        glScissor(0, 0, 16384, 16384);
    }
    s_blit(sx0, sy0, sx1, sy1, dx0, dy0, dx1, dy1, depth, filter);
    if (!on) {
        glDisable(GL_SCISSOR_TEST);
        glScissor(box[0], box[1], box[2], box[3]);
    }
}
void watch() {
    s_blit = glad_glBlitFramebuffer; glad_glBlitFramebuffer = sw_blit;
    s_drawArrays = glad_glDrawArrays; glad_glDrawArrays = sw_drawArrays;
    s_drawElements = glad_glDrawElements; glad_glDrawElements = sw_drawElements;
    s_drawArraysInstanced = glad_glDrawArraysInstanced; glad_glDrawArraysInstanced = sw_drawArraysInstanced;
    s_drawElementsInstanced = glad_glDrawElementsInstanced; glad_glDrawElementsInstanced = sw_drawElementsInstanced;
}
} // namespace
#endif

namespace gpuprofile {

void install() {
#ifdef REFALL_XBOX
    watch();
#endif
    const char* v = std::getenv("REFALL_GPU_PROFILE");
    if (!v) return;
    g_every = std::max(1, std::atoi(v));
    o_drawArrays = glad_glDrawArrays; glad_glDrawArrays = w_drawArrays;
    o_drawElements = glad_glDrawElements; glad_glDrawElements = w_drawElements;
    o_drawArraysInstanced = glad_glDrawArraysInstanced; glad_glDrawArraysInstanced = w_drawArraysInstanced;
    o_drawElementsInstanced = glad_glDrawElementsInstanced; glad_glDrawElementsInstanced = w_drawElementsInstanced;
    o_blit = glad_glBlitFramebuffer; glad_glBlitFramebuffer = w_blit;
    o_clear = glad_glClear; glad_glClear = w_clear;
    o_mipmap = glad_glGenerateMipmap; glad_glGenerateMipmap = w_mipmap;
    o_copyTex = glad_glCopyTexSubImage2D; glad_glCopyTexSubImage2D = w_copyTex;
    std::printf("[gpu] profiling every draw, printed every %d frames\n", g_every);
    if (const char* f = std::getenv("REFALL_FRAME_LOG")) g_log = std::fopen(f, "w");
}

void setTime(double seconds) { g_time = seconds; }
void mark(const char* text) {
    if (g_log) {
        std::fprintf(g_log, "# %.3f %s\n", g_time, text);
        std::fflush(g_log);
    }
}

void frame() {
    if (!g_every) return;
    double frameMs = 0;
    for (const Pending& p : g_pending) { // (waits for the GPU: profiling only)
        GLuint64 ns = 0;
        glGetQueryObjectui64v(p.query, GL_QUERY_RESULT, &ns);
        frameMs += ns * 1e-6;
        auto& s = g_sums[p.key];
        s.first += ns * 1e-6;
        s.second++;
        g_free.push_back(p.query);
    }
    g_pending.clear();
    if (g_log) {
        std::fprintf(g_log, "%.3f %.3f\n", g_time, frameMs);
        std::fflush(g_log); // (the run may end without closing it)
    }
    if (++g_frames < g_every) return;
    std::vector<std::pair<std::string, std::pair<double, int>>> v(g_sums.begin(), g_sums.end());
    std::sort(v.begin(), v.end(), [](auto& a, auto& b) { return a.second.first > b.second.first; });
    double total = 0;
    for (auto& e : v) total += e.second.first;
    std::printf("[gpu] %.2f ms/frame over %d frames, %.2f M triangles/frame\n", total / g_frames, g_frames, g_tris / g_frames * 1e-6);
    g_tris = 0;
    for (size_t i = 0; i < v.size() && i < 14; i++)
        std::printf("[gpu]   %6.2f ms  %5.1f/frame  %s\n", v[i].second.first / g_frames, (double)v[i].second.second / g_frames,
                    v[i].first.c_str());
    g_sums.clear();
    g_frames = 0;
}

} // namespace gpuprofile
#endif
