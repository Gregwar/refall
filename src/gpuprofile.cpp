#include "gpuprofile.hpp"

#ifndef REFALL_WEB
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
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

#include <chrono>
// (on the Xbox, or with REFALL_HITCH) The console's driver builds a program at its first draw, waited for: each draw over 80 ms told in the log.
namespace {
PFNGLDRAWARRAYSPROC s_drawArrays;
PFNGLDRAWELEMENTSPROC s_drawElements;
PFNGLDRAWARRAYSINSTANCEDPROC s_drawArraysInstanced;
PFNGLDRAWELEMENTSINSTANCEDPROC s_drawElementsInstanced;
std::vector<std::string> g_slowCalls;
void slowCall(const char* name, double ms) {
    char b[200];
    std::snprintf(b, sizeof(b), "%s: %.1f ms (%s)", name, ms, programKey().c_str());
    if (g_slowCalls.size() < 40) g_slowCalls.push_back(b);
}
template <class F> void watched(F&& draw) {
    auto call = [&] { draw(); };
    const auto t0 = std::chrono::steady_clock::now();
    call();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (ms > 80.0) std::printf("[pace] %s: %.0f ms to its draw\n", programKey().c_str(), ms);
    else if (ms > 3.0) slowCall("draw", ms);
    // REFALL_FIRST_DRAWS=1: each draw waited for, those over 40 ms told (the driver finishes a program behind our back,
    // at its first draw: which ones take it long)
    static const bool first = std::getenv("REFALL_FIRST_DRAWS") != nullptr;
    if (!first) return;
    glFinish();
    const double all = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (all > 40.0) {
        GLint fmt = 0, bufs = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fmt);
        glGetIntegerv(GL_DRAW_BUFFER1, &bufs);
        std::printf("[first] %.0f ms %s (framebuffer %d, second target %x)\n", all, programKey().c_str(), fmt, bufs);
    }
}
void GLAD_API_PTR sw_drawArrays(GLenum m, GLint f, GLsizei c) { watched([&] { s_drawArrays(m, f, c); }); }
void GLAD_API_PTR sw_drawElements(GLenum m, GLsizei c, GLenum t, const void* i) { watched([&] { s_drawElements(m, c, t, i); }); }
void GLAD_API_PTR sw_drawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n) { watched([&] { s_drawArraysInstanced(m, f, c, n); }); }
void GLAD_API_PTR sw_drawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n) { watched([&] { s_drawElementsInstanced(m, c, t, i, n); }); }
// REFALL_SLOW_CALLS=ms: any other GL call over that long too, told with the late frame it is in (REFALL_HITCH).
template <class F> void called(const char* name, F&& call) {
    static const double over = std::max(1.0, std::atof(std::getenv("REFALL_SLOW_CALLS")));
    const auto t0 = std::chrono::steady_clock::now();
    call();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    if (ms > over) slowCall(name, ms);
}
PFNGLFINISHPROC s_Finish;
void GLAD_API_PTR sw_Finish() { called("glFinish", [&] { s_Finish(); }); }
PFNGLFLUSHPROC s_Flush;
void GLAD_API_PTR sw_Flush() { called("glFlush", [&] { s_Flush(); }); }
PFNGLCLEARPROC s_Clear;
void GLAD_API_PTR sw_Clear(GLbitfield mask) { called("glClear", [&] { s_Clear(mask); }); }
PFNGLBLITFRAMEBUFFERPROC s_BlitFramebuffer;
void GLAD_API_PTR sw_BlitFramebuffer(GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter) { called("glBlitFramebuffer", [&] { s_BlitFramebuffer(srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter); }); }
PFNGLGENERATEMIPMAPPROC s_GenerateMipmap;
void GLAD_API_PTR sw_GenerateMipmap(GLenum target) { called("glGenerateMipmap", [&] { s_GenerateMipmap(target); }); }
PFNGLCOPYTEXSUBIMAGE2DPROC s_CopyTexSubImage2D;
void GLAD_API_PTR sw_CopyTexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height) { called("glCopyTexSubImage2D", [&] { s_CopyTexSubImage2D(target, level, xoffset, yoffset, x, y, width, height); }); }
PFNGLTEXIMAGE2DPROC s_TexImage2D;
void GLAD_API_PTR sw_TexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void * pixels) { called("glTexImage2D", [&] { s_TexImage2D(target, level, internalformat, width, height, border, format, type, pixels); }); }
PFNGLTEXSUBIMAGE2DPROC s_TexSubImage2D;
void GLAD_API_PTR sw_TexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void * pixels) { char what[64]; std::snprintf(what, sizeof(what), "glTexSubImage2D %dx%d %x", width, height, format); called(what, [&] { s_TexSubImage2D(target, level, xoffset, yoffset, width, height, format, type, pixels); }); }
PFNGLTEXIMAGE3DPROC s_TexImage3D;
void GLAD_API_PTR sw_TexImage3D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLenum format, GLenum type, const void * pixels) { called("glTexImage3D", [&] { s_TexImage3D(target, level, internalformat, width, height, depth, border, format, type, pixels); }); }
PFNGLBUFFERDATAPROC s_BufferData;
void GLAD_API_PTR sw_BufferData(GLenum target, GLsizeiptr size, const void * data, GLenum usage) { char what[64]; std::snprintf(what, sizeof(what), "glBufferData %lld", (long long)size); called(what, [&] { s_BufferData(target, size, data, usage); }); }
PFNGLBUFFERSUBDATAPROC s_BufferSubData;
void GLAD_API_PTR sw_BufferSubData(GLenum target, GLintptr offset, GLsizeiptr size, const void * data) { called("glBufferSubData", [&] { s_BufferSubData(target, offset, size, data); }); }
PFNGLGETERRORPROC s_GetError;
GLenum GLAD_API_PTR sw_GetError() { GLenum r{}; called("glGetError", [&] { r = s_GetError(); }); return r; }
PFNGLGETQUERYOBJECTUI64VPROC s_GetQueryObjectui64v;
void GLAD_API_PTR sw_GetQueryObjectui64v(GLuint id, GLenum pname, GLuint64 * params) { called("glGetQueryObjectui64v", [&] { s_GetQueryObjectui64v(id, pname, params); }); }
PFNGLGETQUERYOBJECTIVPROC s_GetQueryObjectiv;
void GLAD_API_PTR sw_GetQueryObjectiv(GLuint id, GLenum pname, GLint * params) { called("glGetQueryObjectiv", [&] { s_GetQueryObjectiv(id, pname, params); }); }
PFNGLMAPBUFFERRANGEPROC s_MapBufferRange;
void * GLAD_API_PTR sw_MapBufferRange(GLenum target, GLintptr offset, GLsizeiptr length, GLbitfield access) { void * r{}; called("glMapBufferRange", [&] { r = s_MapBufferRange(target, offset, length, access); }); return r; }
PFNGLREADPIXELSPROC s_ReadPixels;
void GLAD_API_PTR sw_ReadPixels(GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, void * pixels) { called("glReadPixels", [&] { s_ReadPixels(x, y, width, height, format, type, pixels); }); }
PFNGLGETTEXIMAGEPROC s_GetTexImage;
void GLAD_API_PTR sw_GetTexImage(GLenum target, GLint level, GLenum format, GLenum type, void * pixels) { called("glGetTexImage", [&] { s_GetTexImage(target, level, format, type, pixels); }); }
PFNGLUSEPROGRAMPROC s_UseProgram;
void GLAD_API_PTR sw_UseProgram(GLuint program) { called("glUseProgram", [&] { s_UseProgram(program); }); }
PFNGLBINDFRAMEBUFFERPROC s_BindFramebuffer;
void GLAD_API_PTR sw_BindFramebuffer(GLenum target, GLuint framebuffer) { called("glBindFramebuffer", [&] { s_BindFramebuffer(target, framebuffer); }); }
PFNGLGETINTEGERVPROC s_GetIntegerv;
void GLAD_API_PTR sw_GetIntegerv(GLenum pname, GLint * data) { called("glGetIntegerv", [&] { s_GetIntegerv(pname, data); }); }
PFNGLCHECKFRAMEBUFFERSTATUSPROC s_CheckFramebufferStatus;
GLenum GLAD_API_PTR sw_CheckFramebufferStatus(GLenum target) { GLenum r{}; called("glCheckFramebufferStatus", [&] { r = s_CheckFramebufferStatus(target); }); return r; }
PFNGLCLIENTWAITSYNCPROC s_ClientWaitSync;
GLenum GLAD_API_PTR sw_ClientWaitSync(GLsync sync, GLbitfield flags, GLuint64 timeout) { GLenum r{}; called("glClientWaitSync", [&] { r = s_ClientWaitSync(sync, flags, timeout); }); return r; }
PFNGLLINKPROGRAMPROC s_LinkProgram;
void GLAD_API_PTR sw_LinkProgram(GLuint program) { called("glLinkProgram", [&] { s_LinkProgram(program); }); }
PFNGLCOMPILESHADERPROC s_CompileShader;
void GLAD_API_PTR sw_CompileShader(GLuint shader) { called("glCompileShader", [&] { s_CompileShader(shader); }); }
PFNGLGETPROGRAMIVPROC s_GetProgramiv;
void GLAD_API_PTR sw_GetProgramiv(GLuint program, GLenum pname, GLint * params) { called("glGetProgramiv", [&] { s_GetProgramiv(program, pname, params); }); }
PFNGLGETSHADERIVPROC s_GetShaderiv;
void GLAD_API_PTR sw_GetShaderiv(GLuint shader, GLenum pname, GLint * params) { called("glGetShaderiv", [&] { s_GetShaderiv(shader, pname, params); }); }
PFNGLDELETEPROGRAMPROC s_DeleteProgram;
void GLAD_API_PTR sw_DeleteProgram(GLuint program) { called("glDeleteProgram", [&] { s_DeleteProgram(program); }); }
PFNGLDELETETEXTURESPROC s_DeleteTextures;
void GLAD_API_PTR sw_DeleteTextures(GLsizei n, const GLuint * textures) { called("glDeleteTextures", [&] { s_DeleteTextures(n, textures); }); }
PFNGLDELETEFRAMEBUFFERSPROC s_DeleteFramebuffers;
void GLAD_API_PTR sw_DeleteFramebuffers(GLsizei n, const GLuint * framebuffers) { called("glDeleteFramebuffers", [&] { s_DeleteFramebuffers(n, framebuffers); }); }
PFNGLFENCESYNCPROC s_FenceSync;
GLsync GLAD_API_PTR sw_FenceSync(GLenum condition, GLbitfield flags) { GLsync r{}; called("glFenceSync", [&] { r = s_FenceSync(condition, flags); }); return r; }
PFNGLUNMAPBUFFERPROC s_UnmapBuffer;
GLboolean GLAD_API_PTR sw_UnmapBuffer(GLenum target) { GLboolean r{}; called("glUnmapBuffer", [&] { r = s_UnmapBuffer(target); }); return r; }
PFNGLGETUNIFORMLOCATIONPROC s_GetUniformLocation;
GLint GLAD_API_PTR sw_GetUniformLocation(GLuint program, const GLchar * name) { GLint r{}; called("glGetUniformLocation", [&] { r = s_GetUniformLocation(program, name); }); return r; }
void watch() {
    if (std::getenv("REFALL_SLOW_CALLS")) {
        s_Finish = glad_glFinish; glad_glFinish = sw_Finish;
        s_Flush = glad_glFlush; glad_glFlush = sw_Flush;
        s_Clear = glad_glClear; glad_glClear = sw_Clear;
        s_BlitFramebuffer = glad_glBlitFramebuffer; glad_glBlitFramebuffer = sw_BlitFramebuffer;
        s_GenerateMipmap = glad_glGenerateMipmap; glad_glGenerateMipmap = sw_GenerateMipmap;
        s_CopyTexSubImage2D = glad_glCopyTexSubImage2D; glad_glCopyTexSubImage2D = sw_CopyTexSubImage2D;
        s_TexImage2D = glad_glTexImage2D; glad_glTexImage2D = sw_TexImage2D;
        s_TexSubImage2D = glad_glTexSubImage2D; glad_glTexSubImage2D = sw_TexSubImage2D;
        s_TexImage3D = glad_glTexImage3D; glad_glTexImage3D = sw_TexImage3D;
        s_BufferData = glad_glBufferData; glad_glBufferData = sw_BufferData;
        s_BufferSubData = glad_glBufferSubData; glad_glBufferSubData = sw_BufferSubData;
        s_GetError = glad_glGetError; glad_glGetError = sw_GetError;
        s_GetQueryObjectui64v = glad_glGetQueryObjectui64v; glad_glGetQueryObjectui64v = sw_GetQueryObjectui64v;
        s_GetQueryObjectiv = glad_glGetQueryObjectiv; glad_glGetQueryObjectiv = sw_GetQueryObjectiv;
        s_MapBufferRange = glad_glMapBufferRange; glad_glMapBufferRange = sw_MapBufferRange;
        s_ReadPixels = glad_glReadPixels; glad_glReadPixels = sw_ReadPixels;
        s_GetTexImage = glad_glGetTexImage; glad_glGetTexImage = sw_GetTexImage;
        s_UseProgram = glad_glUseProgram; glad_glUseProgram = sw_UseProgram;
        s_BindFramebuffer = glad_glBindFramebuffer; glad_glBindFramebuffer = sw_BindFramebuffer;
        s_GetIntegerv = glad_glGetIntegerv; glad_glGetIntegerv = sw_GetIntegerv;
        s_CheckFramebufferStatus = glad_glCheckFramebufferStatus; glad_glCheckFramebufferStatus = sw_CheckFramebufferStatus;
        s_ClientWaitSync = glad_glClientWaitSync; glad_glClientWaitSync = sw_ClientWaitSync;
        s_LinkProgram = glad_glLinkProgram; glad_glLinkProgram = sw_LinkProgram;
        s_CompileShader = glad_glCompileShader; glad_glCompileShader = sw_CompileShader;
        s_GetProgramiv = glad_glGetProgramiv; glad_glGetProgramiv = sw_GetProgramiv;
        s_GetShaderiv = glad_glGetShaderiv; glad_glGetShaderiv = sw_GetShaderiv;
        s_DeleteProgram = glad_glDeleteProgram; glad_glDeleteProgram = sw_DeleteProgram;
        s_DeleteTextures = glad_glDeleteTextures; glad_glDeleteTextures = sw_DeleteTextures;
        s_DeleteFramebuffers = glad_glDeleteFramebuffers; glad_glDeleteFramebuffers = sw_DeleteFramebuffers;
        s_FenceSync = glad_glFenceSync; glad_glFenceSync = sw_FenceSync;
        s_UnmapBuffer = glad_glUnmapBuffer; glad_glUnmapBuffer = sw_UnmapBuffer;
        s_GetUniformLocation = glad_glGetUniformLocation; glad_glGetUniformLocation = sw_GetUniformLocation;
    }
    s_drawArrays = glad_glDrawArrays; glad_glDrawArrays = sw_drawArrays;
    s_drawElements = glad_glDrawElements; glad_glDrawElements = sw_drawElements;
    s_drawArraysInstanced = glad_glDrawArraysInstanced; glad_glDrawArraysInstanced = sw_drawArraysInstanced;
    s_drawElementsInstanced = glad_glDrawElementsInstanced; glad_glDrawElementsInstanced = sw_drawElementsInstanced;
}
} // namespace

// ---- The frame's first drawing into the window (see gpuprofile::onWindow)
namespace {
GLuint g_bound = 0;               // the framebuffer drawn into
bool g_windowed = true;           // already drawn into the window in this frame
void (*g_beforeWindow)() = nullptr;
void (*g_afterWindow)() = nullptr;
template <class F> void toWindow(F&& call) {
    if (g_bound != 0 || g_windowed || !g_beforeWindow) { call(); return; }
    g_windowed = true;
    g_beforeWindow();
    call();
    g_afterWindow();
}
PFNGLBINDFRAMEBUFFERPROC w0_Bind;
void GLAD_API_PTR w0w_Bind(GLenum t, GLuint f) { if (t != GL_READ_FRAMEBUFFER) g_bound = f; w0_Bind(t, f); }
PFNGLCLEARPROC w0_Clear;
void GLAD_API_PTR w0w_Clear(GLbitfield m) { toWindow([&] { w0_Clear(m); }); }
PFNGLBLITFRAMEBUFFERPROC w0_Blit;
void GLAD_API_PTR w0w_Blit(GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield m, GLenum fl) { toWindow([&] { w0_Blit(a, b, c, d, e, f, g, h, m, fl); }); }
PFNGLDRAWARRAYSPROC w0_drawArrays;
PFNGLDRAWELEMENTSPROC w0_drawElements;
PFNGLDRAWARRAYSINSTANCEDPROC w0_drawArraysInstanced;
PFNGLDRAWELEMENTSINSTANCEDPROC w0_drawElementsInstanced;
void GLAD_API_PTR w0w_drawArrays(GLenum m, GLint f, GLsizei c) { toWindow([&] { w0_drawArrays(m, f, c); }); }
void GLAD_API_PTR w0w_drawElements(GLenum m, GLsizei c, GLenum t, const void* i) { toWindow([&] { w0_drawElements(m, c, t, i); }); }
void GLAD_API_PTR w0w_drawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n) { toWindow([&] { w0_drawArraysInstanced(m, f, c, n); }); }
void GLAD_API_PTR w0w_drawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n) { toWindow([&] { w0_drawElementsInstanced(m, c, t, i, n); }); }
} // namespace

// ---- REFALL_DRAW_KEYS (see gpuprofile.hpp)
namespace {
PFNGLDRAWARRAYSPROC k_drawArrays;
PFNGLDRAWELEMENTSPROC k_drawElements;
PFNGLDRAWARRAYSINSTANCEDPROC k_drawArraysInstanced;
PFNGLDRAWELEMENTSINSTANCEDPROC k_drawElementsInstanced;
bool g_keys = false, g_rehearsing = false;
std::set<std::string> g_seen;
std::vector<std::string> g_new; // since the last frame
int g_rehearsed = 0;

void appendf(std::string& s, const char* f, ...) {
    char b[160];
    va_list a;
    va_start(a, f);
    std::vsnprintf(b, sizeof(b), f, a);
    va_end(a);
    s += b;
}
GLint geti(GLenum e) { GLint v = 0; glGetIntegerv(e, &v); return v; }
void drawKey(GLenum mode) {
    std::string k = programKey();
    appendf(k, " #%d mode %d", geti(GL_CURRENT_PROGRAM), (int)mode);
    if (glIsEnabled(GL_BLEND)) appendf(k, " blend %x,%x,%x,%x/%x", geti(GL_BLEND_SRC_RGB), geti(GL_BLEND_DST_RGB), geti(GL_BLEND_SRC_ALPHA), geti(GL_BLEND_DST_ALPHA), geti(GL_BLEND_EQUATION_RGB));
    if (glIsEnabled(GL_DEPTH_TEST)) appendf(k, " depth %x w%d", geti(GL_DEPTH_FUNC), geti(GL_DEPTH_WRITEMASK));
    if (glIsEnabled(GL_CULL_FACE)) appendf(k, " cull %x/%x", geti(GL_CULL_FACE_MODE), geti(GL_FRONT_FACE));
    if (glIsEnabled(GL_STENCIL_TEST)) appendf(k, " stencil %x", geti(GL_STENCIL_FUNC));
    if (glIsEnabled(GL_SCISSOR_TEST)) k += " scissor";
    if (glIsEnabled(GL_POLYGON_OFFSET_FILL)) k += " offset";
    for (int i = 0; i < 4; i++) if (glIsEnabled(GL_CLIP_DISTANCE0 + i)) appendf(k, " clip%d", i);
    if (glIsEnabled(GL_SAMPLE_ALPHA_TO_COVERAGE)) k += " a2c";
    GLboolean cm[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, cm);
    if (!(cm[0] && cm[1] && cm[2] && cm[3])) appendf(k, " mask %d%d%d%d", cm[0], cm[1], cm[2], cm[3]);
    // the target: its formats and samples
    const GLint fb = geti(GL_DRAW_FRAMEBUFFER_BINDING);
    if (!fb) k += " | window";
    else {
        appendf(k, " | x%d", geti(GL_SAMPLES));
        for (int i = 0; i < 5; i++) {
            const GLenum at = i < 4 ? GL_COLOR_ATTACHMENT0 + i : GL_DEPTH_ATTACHMENT;
            GLint type = 0, name = 0, fmt = 0;
            glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, at, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
            if (type == GL_NONE) continue;
            glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, at, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
            if (type == GL_RENDERBUFFER) {
                const GLint r0 = geti(GL_RENDERBUFFER_BINDING);
                glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)name);
                glGetRenderbufferParameteriv(GL_RENDERBUFFER, GL_RENDERBUFFER_INTERNAL_FORMAT, &fmt);
                glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)r0);
            } else {
                const GLint t0 = geti(GL_TEXTURE_BINDING_2D);
                while (glGetError() != GL_NO_ERROR) {}
                glBindTexture(GL_TEXTURE_2D, (GLuint)name);
                if (glGetError() == GL_NO_ERROR) {
                    GLint lv = 0;
                    glGetFramebufferAttachmentParameteriv(GL_DRAW_FRAMEBUFFER, at, GL_FRAMEBUFFER_ATTACHMENT_TEXTURE_LEVEL, &lv);
                    glGetTexLevelParameteriv(GL_TEXTURE_2D, lv, GL_TEXTURE_INTERNAL_FORMAT, &fmt);
                    glBindTexture(GL_TEXTURE_2D, (GLuint)t0);
                } else fmt = -1; // (layered, multisampled)
            }
            appendf(k, " %s%x", i < 4 ? "c" : "d", fmt);
        }
    }
    k += " |";
    for (GLuint i = 0; i < 16; i++) {
        GLint on = 0, n = 0, type = 0, norm = 0, div = 0;
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_ENABLED, &on);
        if (!on) continue;
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_SIZE, &n);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_TYPE, &type);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_NORMALIZED, &norm);
        glGetVertexAttribiv(i, GL_VERTEX_ATTRIB_ARRAY_DIVISOR, &div);
        appendf(k, " %u:%dx%x%s/%d", i, n, type, norm ? "n" : "", div);
    }
    if (!g_seen.insert(k).second) return;
    if (g_rehearsing) g_rehearsed++;
    else g_new.push_back(k);
}
void GLAD_API_PTR kw_drawArrays(GLenum m, GLint f, GLsizei c) { drawKey(m); k_drawArrays(m, f, c); }
void GLAD_API_PTR kw_drawElements(GLenum m, GLsizei c, GLenum t, const void* i) { drawKey(m); k_drawElements(m, c, t, i); }
void GLAD_API_PTR kw_drawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n) { if (n > 0) drawKey(m); k_drawArraysInstanced(m, f, c, n); }
void GLAD_API_PTR kw_drawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n) { if (n > 0) drawKey(m); k_drawElementsInstanced(m, c, t, i, n); }
void watchKeys() {
    if (!std::getenv("REFALL_DRAW_KEYS")) return;
    g_keys = true;
    k_drawArrays = glad_glDrawArrays; glad_glDrawArrays = kw_drawArrays;
    k_drawElements = glad_glDrawElements; glad_glDrawElements = kw_drawElements;
    k_drawArraysInstanced = glad_glDrawArraysInstanced; glad_glDrawArraysInstanced = kw_drawArraysInstanced;
    k_drawElementsInstanced = glad_glDrawElementsInstanced; glad_glDrawElementsInstanced = kw_drawElementsInstanced;
}
void tellKeys() {
    for (const std::string& k : g_new) std::printf("[keys] %.2f s new: %s\n", g_time, k.c_str());
    g_new.clear();
}
} // namespace

namespace gpuprofile {

void onWindow(void (*before)(), void (*after)()) {
    if (!w0_Bind) { // (the GL calls watched from now on only: none of it where nobody asks)
        GLint fb = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fb);
        g_bound = (GLuint)fb;
        w0_Bind = glad_glBindFramebuffer; glad_glBindFramebuffer = w0w_Bind;
        w0_Clear = glad_glClear; glad_glClear = w0w_Clear;
        w0_Blit = glad_glBlitFramebuffer; glad_glBlitFramebuffer = w0w_Blit;
        w0_drawArrays = glad_glDrawArrays; glad_glDrawArrays = w0w_drawArrays;
        w0_drawElements = glad_glDrawElements; glad_glDrawElements = w0w_drawElements;
        w0_drawArraysInstanced = glad_glDrawArraysInstanced; glad_glDrawArraysInstanced = w0w_drawArraysInstanced;
        w0_drawElementsInstanced = glad_glDrawElementsInstanced; glad_glDrawElementsInstanced = w0w_drawElementsInstanced;
    }
    g_beforeWindow = before;
    g_afterWindow = after;
}
void windowFrame() { g_windowed = false; }

void rehearsing(bool on) {
    g_rehearsing = on;
    if (!on && g_keys) std::printf("[keys] rehearsed: %d\n", g_rehearsed);
}

void hitch() {
    tellKeys();
    for (const std::string& c : g_slowCalls) std::printf("[hitch]   %s\n", c.c_str());
    g_slowCalls.clear();
}

void install() {
#ifdef REFALL_XBOX
    watch();
#else
    if (std::getenv("REFALL_HITCH")) watch();
#endif
    watchKeys();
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
    // (told if the frame comes late, forgotten else, a few frames on: the lateness is known after the next)
    if (static int n = 0; !g_slowCalls.empty() && ++n > 2) { n = 0; g_slowCalls.clear(); }
    if (g_keys) tellKeys();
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
