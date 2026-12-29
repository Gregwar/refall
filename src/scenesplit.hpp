#pragma once
// A scene's drawing spread over frames (World::splittableScene), under what is drawn at every frame (the well, the
// pieces, the previews, the HUD): the GL commands of the scene's drawing are recorded once every N frames, their data
// copied (so the scene stands as it was at that frame), then replayed in N shares of about the same GPU time, a heavy
// draw in slices (a fullscreen pass by bands, a mesh by its indices, instances by lots). Its targets are copied once
// whole, and only the copies are shown: nothing half drawn ever is. In between, the copy is seen from where the camera
// is now (its depth, or as if far away), so the camera keeps moving at every frame.
//
// A world: `split_.begin(sceneSplit(), f.time)` where its scene's drawing starts, `split_.end({&worldT_, ...})`
// where it ends (what was drawn read from then on through split_.tex(worldT_)), `split_.reset()` in resize(). Between
// them GL only writes: no glGet, no readback, no buffer object remade. At N = 1 all this does nothing.
//
// This header (through ugl.hpp) routes the GL calls it records; outside a scene's drawing they go straight through.
#include <initializer_list>
#include <memory>

#include <glad/gl.h>

#include "mathutil.hpp"

namespace ugl { struct Target; }

namespace scenesplit {

// The warp's program built and drawn once (at the start: not at a split scene's first frame, in play).
void prebuild();

class Scene {
public:
    Scene();
    ~Scene();
    // n: the frames a drawing is spread over (1: none). time: the frame's (a frame may draw the scene twice: the world
    // goes on once).
    void begin(int n, double time);
    // the targets the scene's drawing made, the first one seen from this frame's camera: vp, its view-projection
    // (nullptr: shown as it was), eye: where the eye is if vp has it at its origin (a scene drawn relative to the eye:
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

} // namespace scenesplit

#ifndef SCENESPLIT_REAL_GL
#undef glUseProgram
#define glUseProgram scenesplit::UseProgram
#undef glBindVertexArray
#define glBindVertexArray scenesplit::BindVertexArray
#undef glDeleteVertexArrays
#define glDeleteVertexArrays scenesplit::DeleteVertexArrays
#undef glBindBuffer
#define glBindBuffer scenesplit::BindBuffer
#undef glBufferData
#define glBufferData scenesplit::BufferData
#undef glBufferSubData
#define glBufferSubData scenesplit::BufferSubData
#undef glVertexAttribPointer
#define glVertexAttribPointer scenesplit::VertexAttribPointer
#undef glEnableVertexAttribArray
#define glEnableVertexAttribArray scenesplit::EnableVertexAttribArray
#undef glDisableVertexAttribArray
#define glDisableVertexAttribArray scenesplit::DisableVertexAttribArray
#undef glVertexAttribDivisor
#define glVertexAttribDivisor scenesplit::VertexAttribDivisor
#undef glActiveTexture
#define glActiveTexture scenesplit::ActiveTexture
#undef glBindTexture
#define glBindTexture scenesplit::BindTexture
#undef glBindSampler
#define glBindSampler scenesplit::BindSampler
#undef glTexParameteri
#define glTexParameteri scenesplit::TexParameteri
#undef glBindFramebuffer
#define glBindFramebuffer scenesplit::BindFramebuffer
#undef glFramebufferTexture2D
#define glFramebufferTexture2D scenesplit::FramebufferTexture2D
#undef glFramebufferTextureLayer
#define glFramebufferTextureLayer scenesplit::FramebufferTextureLayer
#undef glDrawBuffer
#define glDrawBuffer scenesplit::DrawBuffer
#undef glDrawBuffers
#define glDrawBuffers scenesplit::DrawBuffers
#undef glReadBuffer
#define glReadBuffer scenesplit::ReadBuffer
#undef glEnable
#define glEnable scenesplit::Enable
#undef glDisable
#define glDisable scenesplit::Disable
#undef glDepthMask
#define glDepthMask scenesplit::DepthMask
#undef glDepthFunc
#define glDepthFunc scenesplit::DepthFunc
#undef glDepthRange
#define glDepthRange scenesplit::DepthRange
#undef glColorMask
#define glColorMask scenesplit::ColorMask
#undef glBlendFunc
#define glBlendFunc scenesplit::BlendFunc
#undef glBlendFuncSeparate
#define glBlendFuncSeparate scenesplit::BlendFuncSeparate
#undef glBlendEquation
#define glBlendEquation scenesplit::BlendEquation
#undef glBlendColor
#define glBlendColor scenesplit::BlendColor
#undef glCullFace
#define glCullFace scenesplit::CullFace
#undef glFrontFace
#define glFrontFace scenesplit::FrontFace
#undef glPolygonOffset
#define glPolygonOffset scenesplit::PolygonOffset
#undef glStencilFunc
#define glStencilFunc scenesplit::StencilFunc
#undef glStencilOp
#define glStencilOp scenesplit::StencilOp
#undef glViewport
#define glViewport scenesplit::Viewport
#undef glScissor
#define glScissor scenesplit::Scissor
#undef glClearColor
#define glClearColor scenesplit::ClearColor
#undef glClearDepth
#define glClearDepth scenesplit::ClearDepth
#undef glClear
#define glClear scenesplit::Clear
#undef glBlitFramebuffer
#define glBlitFramebuffer scenesplit::BlitFramebuffer
#undef glGenerateMipmap
#define glGenerateMipmap scenesplit::GenerateMipmap
#undef glCopyTexSubImage2D
#define glCopyTexSubImage2D scenesplit::CopyTexSubImage2D
#undef glDrawArrays
#define glDrawArrays scenesplit::DrawArrays
#undef glDrawArraysInstanced
#define glDrawArraysInstanced scenesplit::DrawArraysInstanced
#undef glDrawElements
#define glDrawElements scenesplit::DrawElements
#undef glDrawElementsInstanced
#define glDrawElementsInstanced scenesplit::DrawElementsInstanced
#undef glUniform1f
#define glUniform1f scenesplit::Uniform1f
#undef glUniform2f
#define glUniform2f scenesplit::Uniform2f
#undef glUniform3f
#define glUniform3f scenesplit::Uniform3f
#undef glUniform4f
#define glUniform4f scenesplit::Uniform4f
#undef glUniform1i
#define glUniform1i scenesplit::Uniform1i
#undef glUniform2i
#define glUniform2i scenesplit::Uniform2i
#undef glUniform1fv
#define glUniform1fv scenesplit::Uniform1fv
#undef glUniform2fv
#define glUniform2fv scenesplit::Uniform2fv
#undef glUniform3fv
#define glUniform3fv scenesplit::Uniform3fv
#undef glUniform4fv
#define glUniform4fv scenesplit::Uniform4fv
#undef glUniform1iv
#define glUniform1iv scenesplit::Uniform1iv
#undef glUniformMatrix3fv
#define glUniformMatrix3fv scenesplit::UniformMatrix3fv
#undef glUniformMatrix4fv
#define glUniformMatrix4fv scenesplit::UniformMatrix4fv
#endif
