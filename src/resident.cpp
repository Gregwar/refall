#include "resident.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#include <glad/gl.h>

#include "ugl.hpp"

#ifdef REFALL_WEB
namespace resident { void install() {} void frame() {} }
#else
namespace {
constexpr int SOON = 20;               // the frames after which what was not bound is touched
constexpr GLsizeiptr SMALL = 16384;    // (smaller buffers share the driver's own)
bool g_on = false;
int g_now = 0;
GLuint g_prog = 0, g_vao = 0, g_fbo = 0, g_out = 0, g_to = 0;

struct Texture { int used = -1; signed char plain = -1; }; // used: the frame it was last bound at, -1: none such; plain: read as colors
struct Buffer { int used = -1; GLsizeiptr size = 0; };
std::vector<Texture> g_textures;
std::vector<Buffer> g_buffers;
template <class T> T& at(std::vector<T>& v, GLuint id) {
    if (id >= v.size()) v.resize(id + 64);
    return v[id];
}

PFNGLBINDTEXTUREPROC o_bindTexture;
PFNGLDELETETEXTURESPROC o_deleteTextures;
PFNGLTEXIMAGE2DPROC o_texImage;
PFNGLBINDBUFFERPROC o_bindBuffer;
PFNGLDELETEBUFFERSPROC o_deleteBuffers;
PFNGLBUFFERDATAPROC o_bufferData;

void GLAD_API_PTR bindTexture(GLenum target, GLuint id) {
    if (id && target == GL_TEXTURE_2D) at(g_textures, id).used = g_now;
    o_bindTexture(target, id);
}
void GLAD_API_PTR deleteTextures(GLsizei n, const GLuint* ids) {
    for (int i = 0; i < n; i++) if (ids[i] < g_textures.size()) g_textures[ids[i]] = Texture{};
    o_deleteTextures(n, ids);
}
void GLAD_API_PTR texImage(GLenum target, GLint level, GLint kind, GLsizei w, GLsizei h, GLint border, GLenum format, GLenum type, const void* px) {
    o_texImage(target, level, kind, w, h, border, format, type, px);
    if (target != GL_TEXTURE_2D || level) return;
    GLint id = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &id);
    const bool whole = format == GL_RED_INTEGER || format == GL_RG_INTEGER || format == GL_RGB_INTEGER || format == GL_RGBA_INTEGER;
    if (id) at(g_textures, (GLuint)id).plain = !whole && format != GL_DEPTH_COMPONENT && format != GL_DEPTH_STENCIL && w > 0 && h > 0;
}
void GLAD_API_PTR bindBuffer(GLenum target, GLuint id) {
    if (id) at(g_buffers, id).used = g_now;
    o_bindBuffer(target, id);
}
void GLAD_API_PTR deleteBuffers(GLsizei n, const GLuint* ids) {
    for (int i = 0; i < n; i++) if (ids[i] < g_buffers.size()) g_buffers[ids[i]] = Buffer{};
    o_deleteBuffers(n, ids);
}
void GLAD_API_PTR bufferData(GLenum target, GLsizeiptr size, const void* data, GLenum usage) {
    o_bufferData(target, size, data, usage);
    const GLenum of = target == GL_ARRAY_BUFFER ? GL_ARRAY_BUFFER_BINDING : target == GL_ELEMENT_ARRAY_BUFFER ? GL_ELEMENT_ARRAY_BUFFER_BINDING : 0;
    GLint id = 0;
    if (of) glGetIntegerv(of, &id);
    if (id) at(g_buffers, (GLuint)id).size = size;
}
} // namespace

namespace resident {

void install() {
    const char* set = std::getenv("REFALL_RESIDENT");
#ifdef REFALL_XBOX
    g_on = !set || std::strcmp(set, "0");
#else
    g_on = set && !std::strcmp(set, "1");
#endif
    if (!g_on) return;
    o_bindTexture = glad_glBindTexture; glad_glBindTexture = bindTexture;
    o_deleteTextures = glad_glDeleteTextures; glad_glDeleteTextures = deleteTextures;
    o_texImage = glad_glTexImage2D; glad_glTexImage2D = texImage;
    o_bindBuffer = glad_glBindBuffer; glad_glBindBuffer = bindBuffer;
    o_deleteBuffers = glad_glDeleteBuffers; glad_glDeleteBuffers = deleteBuffers;
    o_bufferData = glad_glBufferData; glad_glBufferData = bufferData;
}

void frame() {
    if (!g_on) return;
    g_now++;
    if (!g_prog) {
        g_prog = ugl::program(ugl::FULLSCREEN_VS, R"(#version 330 core
out vec4 frag;
uniform sampler2D uTex;
void main() { frag = texelFetch(uTex, ivec2(0), 0); }
)", "resident");
        glGenVertexArrays(1, &g_vao);
        glGenTextures(1, &g_out);
        o_bindTexture(GL_TEXTURE_2D, g_out);
        o_texImage(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glGenFramebuffers(1, &g_fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, g_fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_out, 0);
        glGenBuffers(1, &g_to);
        o_bindBuffer(GL_COPY_WRITE_BUFFER, g_to);
        o_bufferData(GL_COPY_WRITE_BUFFER, 16, nullptr, GL_STATIC_DRAW);
    }
    // (each looked at three times a second: what it takes stays the same from frame to frame)
    bool ready = false;
    for (size_t id = 1 + g_now % SOON; id < g_textures.size(); id += SOON) {
        Texture& t = g_textures[id];
        if (t.used < 0 || g_now - t.used < SOON || t.plain != 1) continue;
        if (!ready) {
            ready = true;
            glBindFramebuffer(GL_FRAMEBUFFER, g_fbo);
            glViewport(0, 0, 1, 1);
            glDisable(GL_BLEND);
            glDisable(GL_DEPTH_TEST);
            glDisable(GL_SCISSOR_TEST);
            glDisable(GL_CULL_FACE);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
            glUseProgram(g_prog);
            glUniform1i(ugl::U(g_prog, "uTex"), 0);
            glActiveTexture(GL_TEXTURE0);
            glBindVertexArray(g_vao);
        }
        o_bindTexture(GL_TEXTURE_2D, (GLuint)id);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }
    if (ready) {
        o_bindTexture(GL_TEXTURE_2D, 0);
        glBindVertexArray(0);
        glUseProgram(0);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    bool to = false;
    for (size_t id = 1 + g_now % SOON; id < g_buffers.size(); id += SOON) {
        const Buffer& b = g_buffers[id];
        if (b.used < 0 || g_now - b.used < SOON || b.size < SMALL) continue;
        if (!to) o_bindBuffer(GL_COPY_WRITE_BUFFER, g_to);
        to = true;
        o_bindBuffer(GL_COPY_READ_BUFFER, (GLuint)id);
        glCopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, 0, 0, 4);
    }
    if (to) {
        o_bindBuffer(GL_COPY_READ_BUFFER, 0);
        o_bindBuffer(GL_COPY_WRITE_BUFFER, 0);
    }
}

} // namespace resident
#endif
