#pragma once
// A world's drawing spread over frames (Universe::splittableWorld), under what is drawn at every frame (the well, the
// pieces, the previews, the HUD): the GL commands of the world's drawing are recorded once every N frames, their data
// copied (so the world stands as it was at that frame), then replayed in N shares of about the same GPU time, a heavy
// draw in slices (a fullscreen pass by bands, a mesh by its indices, instances by lots). Its targets are copied once
// whole, and only the copies are shown: nothing half drawn ever is. In between, the copy is seen from where the camera
// is now (its depth, or as if far away), so the camera keeps moving at every frame.
//
// A universe: `split_.begin(worldSplit(), f.time)` where its world's drawing starts, `split_.end({&worldT_, ...})`
// where it ends (what was drawn read from then on through split_.tex(worldT_)), `split_.reset()` in resize(). Between
// them GL only writes: no glGet, no readback, no buffer object remade. At N = 1 all this does nothing.
//
// This header (through ugl.hpp) routes the GL calls it records; outside a world's drawing they go straight through.
#include <initializer_list>
#include <memory>

#include <glad/gl.h>

#include "mathutil.hpp"

namespace ugl { struct Target; }

namespace wsplit {

// The warp's program built and drawn once (at the start: not at a split world's first frame, in play).
void prebuild();

class World {
public:
    World();
    ~World();
    // n: the frames a drawing is spread over (1: none). time: the frame's (a frame may draw the scene twice: the world
    // goes on once).
    void begin(int n, double time);
    // the targets the world's drawing made, the first one seen from this frame's camera: vp, its view-projection
    // (nullptr: shown as it was), eye: where the eye is if vp has it at its origin (a world drawn relative to the eye:
    // the two composed in double, far from the origin); zFar: the depth (0 .. 1) taken where the target has no depth
    // texture.
    void end(std::initializer_list<const ugl::Target*> made, const mat4* vp = nullptr, const vec3* eye = nullptr, float zFar = 1.f);
    GLuint tex(const ugl::Target& made) const;   // what to show of one of them
    GLuint depth(const ugl::Target& made) const; // its depth texture (0 if it has none of its own)
    const ugl::Target& target(const ugl::Target& made) const;
    void reset(); // its targets were remade: the next drawing whole
private:
    struct Impl;
    std::unique_ptr<Impl> p_;
};

// Between begin and end: GL run straight away all the same (a texture filled once in a while).
class Direct {
public:
    Direct();
    ~Direct();
private:
    int mode_;
};

// The GPU's timers (the shares' balance): off where something else is timing; pause() is called before one starts (a
// timer of the frame's own must not be running).
void setTimers(bool on, void (*pause)());

// ---- The routed calls
void UseProgram(GLuint p);
void BindVertexArray(GLuint v);
void DeleteVertexArrays(GLsizei n, const GLuint* v);
void BindBuffer(GLenum t, GLuint b);
void BufferData(GLenum t, GLsizeiptr n, const void* d, GLenum u);
void BufferSubData(GLenum t, GLintptr o, GLsizeiptr n, const void* d);
void VertexAttribPointer(GLuint i, GLint n, GLenum t, GLboolean norm, GLsizei stride, const void* off);
void EnableVertexAttribArray(GLuint i);
void DisableVertexAttribArray(GLuint i);
void VertexAttribDivisor(GLuint i, GLuint d);
void ActiveTexture(GLenum t);
void BindTexture(GLenum t, GLuint x);
void BindSampler(GLuint u, GLuint s);
void TexParameteri(GLenum t, GLenum p, GLint v);
void BindFramebuffer(GLenum t, GLuint f);
void FramebufferTexture2D(GLenum t, GLenum a, GLenum tt, GLuint x, GLint l);
void FramebufferTextureLayer(GLenum t, GLenum a, GLuint x, GLint l, GLint layer);
void DrawBuffer(GLenum b);
void DrawBuffers(GLsizei n, const GLenum* b);
void ReadBuffer(GLenum b);
void Enable(GLenum c);
void Disable(GLenum c);
void DepthMask(GLboolean m);
void DepthFunc(GLenum f);
void DepthRange(GLdouble n, GLdouble f);
void ColorMask(GLboolean r, GLboolean g, GLboolean b, GLboolean a);
void BlendFunc(GLenum s, GLenum d);
void BlendFuncSeparate(GLenum s, GLenum d, GLenum sa, GLenum da);
void BlendEquation(GLenum e);
void BlendColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void CullFace(GLenum f);
void FrontFace(GLenum f);
void PolygonOffset(GLfloat f, GLfloat u);
void StencilFunc(GLenum f, GLint r, GLuint m);
void StencilOp(GLenum a, GLenum b, GLenum c);
void Viewport(GLint x, GLint y, GLsizei w, GLsizei h);
void Scissor(GLint x, GLint y, GLsizei w, GLsizei h);
void ClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a);
void ClearDepth(GLdouble d);
void Clear(GLbitfield m);
void BlitFramebuffer(GLint a, GLint b, GLint c, GLint d, GLint e, GLint f, GLint g, GLint h, GLbitfield m, GLenum fl);
void GenerateMipmap(GLenum t);
void CopyTexSubImage2D(GLenum t, GLint l, GLint xo, GLint yo, GLint x, GLint y, GLsizei w, GLsizei h);
void DrawArrays(GLenum m, GLint f, GLsizei c);
void DrawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n);
void DrawElements(GLenum m, GLsizei c, GLenum t, const void* o);
void DrawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* o, GLsizei n);
void Uniform1f(GLint l, GLfloat a);
void Uniform2f(GLint l, GLfloat a, GLfloat b);
void Uniform3f(GLint l, GLfloat a, GLfloat b, GLfloat c);
void Uniform4f(GLint l, GLfloat a, GLfloat b, GLfloat c, GLfloat d);
void Uniform1i(GLint l, GLint a);
void Uniform2i(GLint l, GLint a, GLint b);
void Uniform1fv(GLint l, GLsizei n, const GLfloat* v);
void Uniform2fv(GLint l, GLsizei n, const GLfloat* v);
void Uniform3fv(GLint l, GLsizei n, const GLfloat* v);
void Uniform4fv(GLint l, GLsizei n, const GLfloat* v);
void Uniform1iv(GLint l, GLsizei n, const GLint* v);
void UniformMatrix3fv(GLint l, GLsizei n, GLboolean t, const GLfloat* v);
void UniformMatrix4fv(GLint l, GLsizei n, GLboolean t, const GLfloat* v);

} // namespace wsplit

#ifndef WSPLIT_REAL_GL
#undef glUseProgram
#define glUseProgram wsplit::UseProgram
#undef glBindVertexArray
#define glBindVertexArray wsplit::BindVertexArray
#undef glDeleteVertexArrays
#define glDeleteVertexArrays wsplit::DeleteVertexArrays
#undef glBindBuffer
#define glBindBuffer wsplit::BindBuffer
#undef glBufferData
#define glBufferData wsplit::BufferData
#undef glBufferSubData
#define glBufferSubData wsplit::BufferSubData
#undef glVertexAttribPointer
#define glVertexAttribPointer wsplit::VertexAttribPointer
#undef glEnableVertexAttribArray
#define glEnableVertexAttribArray wsplit::EnableVertexAttribArray
#undef glDisableVertexAttribArray
#define glDisableVertexAttribArray wsplit::DisableVertexAttribArray
#undef glVertexAttribDivisor
#define glVertexAttribDivisor wsplit::VertexAttribDivisor
#undef glActiveTexture
#define glActiveTexture wsplit::ActiveTexture
#undef glBindTexture
#define glBindTexture wsplit::BindTexture
#undef glBindSampler
#define glBindSampler wsplit::BindSampler
#undef glTexParameteri
#define glTexParameteri wsplit::TexParameteri
#undef glBindFramebuffer
#define glBindFramebuffer wsplit::BindFramebuffer
#undef glFramebufferTexture2D
#define glFramebufferTexture2D wsplit::FramebufferTexture2D
#undef glFramebufferTextureLayer
#define glFramebufferTextureLayer wsplit::FramebufferTextureLayer
#undef glDrawBuffer
#define glDrawBuffer wsplit::DrawBuffer
#undef glDrawBuffers
#define glDrawBuffers wsplit::DrawBuffers
#undef glReadBuffer
#define glReadBuffer wsplit::ReadBuffer
#undef glEnable
#define glEnable wsplit::Enable
#undef glDisable
#define glDisable wsplit::Disable
#undef glDepthMask
#define glDepthMask wsplit::DepthMask
#undef glDepthFunc
#define glDepthFunc wsplit::DepthFunc
#undef glDepthRange
#define glDepthRange wsplit::DepthRange
#undef glColorMask
#define glColorMask wsplit::ColorMask
#undef glBlendFunc
#define glBlendFunc wsplit::BlendFunc
#undef glBlendFuncSeparate
#define glBlendFuncSeparate wsplit::BlendFuncSeparate
#undef glBlendEquation
#define glBlendEquation wsplit::BlendEquation
#undef glBlendColor
#define glBlendColor wsplit::BlendColor
#undef glCullFace
#define glCullFace wsplit::CullFace
#undef glFrontFace
#define glFrontFace wsplit::FrontFace
#undef glPolygonOffset
#define glPolygonOffset wsplit::PolygonOffset
#undef glStencilFunc
#define glStencilFunc wsplit::StencilFunc
#undef glStencilOp
#define glStencilOp wsplit::StencilOp
#undef glViewport
#define glViewport wsplit::Viewport
#undef glScissor
#define glScissor wsplit::Scissor
#undef glClearColor
#define glClearColor wsplit::ClearColor
#undef glClearDepth
#define glClearDepth wsplit::ClearDepth
#undef glClear
#define glClear wsplit::Clear
#undef glBlitFramebuffer
#define glBlitFramebuffer wsplit::BlitFramebuffer
#undef glGenerateMipmap
#define glGenerateMipmap wsplit::GenerateMipmap
#undef glCopyTexSubImage2D
#define glCopyTexSubImage2D wsplit::CopyTexSubImage2D
#undef glDrawArrays
#define glDrawArrays wsplit::DrawArrays
#undef glDrawArraysInstanced
#define glDrawArraysInstanced wsplit::DrawArraysInstanced
#undef glDrawElements
#define glDrawElements wsplit::DrawElements
#undef glDrawElementsInstanced
#define glDrawElementsInstanced wsplit::DrawElementsInstanced
#undef glUniform1f
#define glUniform1f wsplit::Uniform1f
#undef glUniform2f
#define glUniform2f wsplit::Uniform2f
#undef glUniform3f
#define glUniform3f wsplit::Uniform3f
#undef glUniform4f
#define glUniform4f wsplit::Uniform4f
#undef glUniform1i
#define glUniform1i wsplit::Uniform1i
#undef glUniform2i
#define glUniform2i wsplit::Uniform2i
#undef glUniform1fv
#define glUniform1fv wsplit::Uniform1fv
#undef glUniform2fv
#define glUniform2fv wsplit::Uniform2fv
#undef glUniform3fv
#define glUniform3fv wsplit::Uniform3fv
#undef glUniform4fv
#define glUniform4fv wsplit::Uniform4fv
#undef glUniform1iv
#define glUniform1iv wsplit::Uniform1iv
#undef glUniformMatrix3fv
#define glUniformMatrix3fv wsplit::UniformMatrix3fv
#undef glUniformMatrix4fv
#define glUniformMatrix4fv wsplit::UniformMatrix4fv
#endif
