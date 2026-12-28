#pragma once
// Small shared GL helpers for universes and the host: shader programs, uniforms, render targets, a fullscreen
// triangle, HUD text placement. Nothing here imposes a look.
#include <functional>
#include <string>

#include <glad/gl.h>

#include "mathutil.hpp"
#include "universe.hpp"
#include "worldsplit.hpp"

namespace ugl {

// A fullscreen triangle: vertex shader with `out vec2 vUv` (0..1), drawn by drawFullscreen().
extern const char* FULLSCREEN_VS;
// The bound 2D texture's whole first level anew (as glTexSubImage2D at 0, 0). A driver may wait there for the frame that
// still reads it: on a light machine it goes by a texture nothing reads any more, copied into it by the GPU.
void texSub(GLsizei w, GLsizei h, GLenum format, GLenum type, const void* px);
void drawFullscreen();
// A program drawn once into a framebuffer, over its pixel (0, 0) only (a fullscreen triangle, the scissor on one
// pixel; the next frame draws it over): a driver builds a program for the target it guesses at its link (Mesa: not
// multisampled, a color buffer) and again at its first draw into another, up to a second for a big world's; so done
// while the universe is made (on the web under LOADING), not in play. The state (program, framebuffer, viewport,
// scissor, blending, depth test) is put back.
void warm(GLuint prog, GLuint fbo);
// A texture over the whole viewport, filtered (e.g. a world drawn at a share of the resolution, upscaled)
void drawTexture(GLuint tex);

// Compiles and links a program; errors go to stderr, prefixed by `name`.
// check = false: the driver isn't asked for the result, so it may build the program in the background (the web).
GLuint program(const char* vs, const char* fs, const char* name, bool check = true);
// The programs kept once deleted (the console, whose driver builds each at its first draws, again for every set of
// states, and forgets it all with it): one asked again with the same shaders is the same program, its uniforms as new.
void keepPrograms(); // (not on the web)
// What a program just linked (from its vertex and fragment shaders) gave: its errors to stderr, its shaders deleted. On
// the web later (settlePrograms): a status asked waits for that program's build, one after the other, while the browser
// builds side by side those asked in a row.
void checkProgram(GLuint p, GLuint vs, GLuint fs, const char* name);
// The web: the programs not checked yet, waited for (a universe made, before its first drawing).
void settlePrograms();
// The uniforms a program keeps for good (its textures' units), set by `set` (which uses it): at once, or on the web at
// its first use or once all are built, as using a program waits for its build.
void atFirstUse(GLuint p, void (*set)(GLuint));
#ifdef REFALL_WEB
extern bool g_building;     // some are waiting
void beforeUse(GLuint p);   // (every glUseProgram)
#endif
// glShaderSource for one string, which every shader goes through: the web build turns the game's GLSL 3.30 into
// GLSL ES 3.00 there (its #version, default precisions, the extensions it needs). REFALL_GLSL_DUMP=<folder> writes
// each shader as given to a file there (to check them all against GLSL ES offline).
void shaderSource(GLuint shader, GLenum type, const char* src);
// The web build: whether the browser gave the WebGL extensions behind dual-source blending and clip distances
// (set at start-up; without the second, clip distances are ignored).
void setWebExtensions(bool blendFuncExtended, bool clipDistance);
std::string toGlslEs(const char* src, GLenum type); // (the conversion itself)
// Drawn with `prog` (in use), whose fragment shader has two outputs, fragAdd (index 0) and fragMul (index 1), laid as
// picture x fragMul + fragAdd (blending on; its function is set here). A browser without dual-source blending (it is an
// extension there) draws it twice, multiplied then added (toGlslEs gives the shader its uDualPass).
void drawDual(GLuint prog, const std::function<void()>& draw);

inline GLint U(GLuint p, const char* n) { return glGetUniformLocation(p, n); }
inline void set1f(GLuint p, const char* n, float v) { glUniform1f(U(p, n), v); }
inline void set1i(GLuint p, const char* n, int v) { glUniform1i(U(p, n), v); }
inline void set2f(GLuint p, const char* n, float a, float b) { glUniform2f(U(p, n), a, b); }
inline void set3f(GLuint p, const char* n, const vec3& v) { glUniform3f(U(p, n), v.x, v.y, v.z); }
inline void set4f(GLuint p, const char* n, float a, float b, float c, float d) { glUniform4f(U(p, n), a, b, c, d); }
inline void setMat(GLuint p, const char* n, const mat4& m) { glUniformMatrix4fv(U(p, n), 1, GL_FALSE, m.m); }

// A universe's own value noise's lattice in a texture (256 x 256, repeating): `hashGlsl` defines `float hash(vec2 p)`,
// its value at each whole point of -128 .. 127 kept, so a shader reads its four corners mixed in one fetch instead of
// working out four hashes: textureLod(tex, (floor(p) + smoothed fract(p) + 0.5) / 256.0, 0.0).r, the same pattern. (The
// filter's fractions have 8 bits: for cells up to some 256 pixels on screen.)
GLuint bakeNoise(const char* hashGlsl);
// The same for any value (GLSL: a vec4 of `vec2 i`), read with texelFetch(tex, ivec2(i) & 255, 0).
GLuint bakeLattice(const char* hashGlsl, const char* value, GLenum internal, GLenum format);
// A universe's value noises on baked lattices, for its fragment shaders: LATTICE_GLSL, put before its noise, gives
// corners(vec2 i) and corners3(vec3 i, out near z, out far z), the hashes at a cell's corners (x, y: 00 10 01 11),
// in one fetch and two instead of four and eight hashes. make() bakes them from the universe's own hash(vec2) (and
// hash3(vec3), if any); use() once on each program; bind() at each frame's start.
extern const char* LATTICE_GLSL;
struct Lattice {
    GLuint tex2 = 0, tex3 = 0;
    void make(const char* hashGlsl, const char* hash2d, const char* hash3d = nullptr);
    void bind() const;
    void destroy();
    static void use(GLuint prog);
};

// An offscreen target: one color texture, optionally a depth (+ stencil) renderbuffer.
struct Target {
    GLuint fbo = 0, tex = 0, depth = 0, depthTex = 0;
    int w = 0, h = 0;
    GLenum depthFormat = 0; // its depth texture's (attachDepthTexture, or one attached by hand), if any
    // internal / format / type as for glTexImage2D (e.g. GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE).
    void create(int width, int height, GLenum internal = GL_RGBA8, GLenum format = GL_RGBA,
                GLenum type = GL_UNSIGNED_BYTE, bool withDepth = false, GLenum filter = GL_LINEAR);
    // a depth texture (32-bit float, nearest) attached in place of the renderbuffer, to be sampled later
    void attachDepthTexture(GLenum internal = GL_DEPTH_COMPONENT32F);
    void destroy();
    void bind() const; // binds the framebuffer and sets the viewport
};

// A multisampled target (color + 32-bit float depth renderbuffers), resolved into a Target of the same size.
struct MsTarget {
    GLuint fbo = 0, color = 0, depth = 0;
    int w = 0, h = 0, samples = 0;
    // samples: clamped to what the driver offers
    void create(int width, int height, int samples = 4, GLenum internal = GL_RGBA16F);
    void destroy();
    void bind() const;
    void resolve(const Target& dst, bool withDepth = false) const; // the color (and the depth) averaged into dst
};
// A world drawn at a share of the resolution (Universe::scalableWorld) under what stays sharp (the well, the pieces):
// its multisampled framebuffer `msFbo` (w x h) resolved into `low`, upscaled into `up` (the full resolution,
// multisampled), left bound with its depth cleared (the blending, the depth test and its writes as they were). With
// `depth` (low has a depth texture of msFbo's depth format, attachDepthTexture): the world's depth upscaled too,
// so what is drawn after it hides behind what stands in front.
void upscaleWorld(GLuint msFbo, int w, int h, const Target& low, const MsTarget& up, bool depth = false);
// AMD FidelityFX Super Resolution 1 (FSR 1, MIT): a texture at a share of the resolution (w x h) upscaled to the full
// one (W x H) along its edges (EASU, into an inner target), its texture returned for fsrSharpen; then sharpened by its
// local contrast (RCAS) wherever the caller draws (a fullscreen pass; with `depth`, that texture's depth written too).
// REFALL_FSR=0: off (a plain bilinear upscale), for comparisons.
bool fsrOn();
GLuint fsrUpscale(GLuint tex, int w, int h, int W, int H);
void fsrSharpen(GLuint upscaled, GLuint depth = 0);
void prebuild(); // FSR's and the upscale's programs built and drawn once (at the start: not at their first use in play)
// A world's texture (w x h) for a universe's own composite at the full resolution (W x H): FSR 1's upscale and sharpening
// into a texture of the full resolution (its alpha kept), or the texture itself where it is already whole or FSR is off.
// The caller's framebuffer, viewport, program, blending, depth test and textures 0, 1 are given back.
GLuint fsrWorld(GLuint tex, int w, int h, int W, int H);


// Reduced resolution under full resolution: draws a low-resolution layer (uColor, filtered) with its depth (uDepth,
// a depth texture, taken at the nearest texel) into the current target, so that meshes drawn after are depth tested
// against it. Fragment shader for FULLSCREEN_VS.
extern const char* UPSAMPLE_DEPTH_FS;
// the name a program was made with (ugl::program), or null (the GPU profiler's labels)
const char* programName(GLuint p);
} // namespace ugl

// The graphics settings (OPTIONS > GRAPHICS), each AUTO (0) or forced. AUTO picks by the GPU: an integrated one (a
// laptop's Intel, a phone's) gets the lighter choices, a dedicated one the full ones. The universes ask here when they
// make their buffers (a change shows from the next universe made).
namespace gfx {
enum { AA_AUTO, AA_MSAA4, AA_MSAA2, AA_FXAA, AA_OFF, AA_COUNT };
struct Settings {
    int aa = 0;          // anti-aliasing: AA_*
    int shadows = 0;     // 0 auto, 1 high, 2 low (their maps at half the size)
    int effects = 0;     // 0 auto, 1 high, 2 low (light shafts at half the resolution, mirrors' reflections at 1x)
    int resolution = 0;  // 0 auto (the web adapts it to the frames), 1 100%, 2 75%, 3 50%
    int gpu = 0;         // 0 auto, 1 the fast one, 2 the low-power one (asked for at the next start)
    bool operator==(const Settings& o) const {
        return aa == o.aa && shadows == o.shadows && effects == o.effects && resolution == o.resolution && gpu == o.gpu;
    }
};
void set(const Settings& s);
const Settings& get();
// The GPU's name (GL_RENDERER, the browser's real one on the web): an integrated GPU or not
void setGpuName(const std::string& name);
const std::string& gpuName();
bool integrated();
int msaa(int want, int integrated = 2);       // the samples for a multisampled buffer asked `want` (at most the GPU's own); 0: none
// (integrated: AUTO's cap on an integrated GPU; a universe of thin geometry (ORBITAL's spokes, cables, trusses) may ask 4)
bool fxaa();              // the frame smoothed at its end (FXAA) instead
int shadowSize(int base); // a shadow map's size asked `base`
bool effectsLow();
// A machine with little to spare: the lighter ways of drawing (the depth laid first, noises baked, a heavy pass drawn
// smaller), the look the same or nearly. EFFECTS decides (HIGH: never, LOW: yes); AUTO: an Xbox, or a GPU measured slow for
// its window (WorldPace::measure), or an integrated one. REFALL_LIGHT=0 or 1: held there (testing). A universe asks as it is made, and
// keeps to it.
bool light();
void setLight(bool on);
float resolution();       // 0: auto, else the share of the screen's resolution
} // namespace gfx

namespace ugl {

// sRGB <-> linear (the 2.2 gamma used everywhere in the game).
inline vec3 toLinear(const vec3& c) { return {std::pow(c.x, 2.2f), std::pow(c.y, 2.2f), std::pow(c.z, 2.2f)}; }
inline vec3 toSrgb(const vec3& c) {
    return {std::pow(std::max(0.f, c.x), 1 / 2.2f), std::pow(std::max(0.f, c.y), 1 / 2.2f), std::pow(std::max(0.f, c.z), 1 / 2.2f)};
}
inline float luma(const vec3& c) { return 0.2126f * c.x + 0.7152f * c.y + 0.0722f * c.z; }

// HUD text placement: the left x of a text of the given width (pixels), from its anchor (center flag, negative x
// = right aligned from the right edge of a screen `screenW` wide).
inline float hudLeft(const HudText& h, float width, int screenW) {
    if (h.center) return h.x - width * 0.5f;
    if (h.x < 0) return screenW + h.x - width;
    return h.x;
}

} // namespace ugl
