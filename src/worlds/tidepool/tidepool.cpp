// TIDE POOL: attention as a journey, from the whole universe down to a humble rock pool and on into it. Behind the
// well, the cosmic web: filaments of galaxies glowing in the dark, clusters at their nodes. Every cleared line zooms
// deeper, one continuous dive through fifteen scales, each one already there in the one before, tiny, at the focus:
// the universe; one galaxy of the cluster at the focus, a spiral seen a little tilted, golden bulge, blue arms, dust
// lanes, rose knots of star birth, its stars resolving; a star in one of its arms, by a nebula, its planets' orbits
// threads of light; the planet on the orbit that crosses the focus, oceans, continents, ice caps, clouds, a moon,
// cities on its night side; its coast from high above, turquoise shallows, beaches, forests; the shore, surf rolling
// in on a shelf of rock with tide pools; one of them, the rock pool: clear water over sand, slate around it; its floor
// (stones with limpets and barnacles, colonies of beadlet anemones, sea lettuce, a crab or two), dotted with specks
// of plankton; the water, teeming with copepods, nauplii, chains and discs of diatoms; one diatom's glass frustule,
// rings of pores with the golden cell glowing through every one; the cell's cytoplasm streaming, chloroplasts and
// granules; molecules jostling, double helices of light; an atom, its orbital clouds breathing as contours of light;
// inside its nucleus a boiling quantum foam whose bubbles burst into ripples that interfere like rain on a pool;
// strings of light ringing with the music on a rippling fabric; and the whole universe again, a knot of light opening
// at the focus: the zoom never ends.
//
// The dive is one similarity transform about a point left of the HUD's left column, so the whole world streams out
// from it: depth z (octaves of zoom) drifts slowly inward all the time, each cleared line pushes it 1.1 octave
// deeper and a quad about a stage, eased (the zoom's speed changes smoothly and stays under a third of an octave a
// second, so a quad glides down through the next stage for some twelve seconds): the strings at about 50 lines. Each stage is a whole world in its own frame, its things of a
// fixed size, 16 times smaller than the stage before; the shader draws the stage we are in with the next one's
// things over it, then crossfades into the next one over the last octave and a half (shaders.hpp). From the universe
// to the shore the stages nest exactly (each draws the one before it as its background, the one after it at its
// focus): the crossfades there are between two drawings of the same picture, and the planet's surface is one
// function from orbit down to the rocks (its coast runs through the focus at every scale). The zoom turns a little
// as it dives. Game over: the zoom pulls all the way back out to the universe, and the next game starts there.
//
// The music is the tide: it swells slowly, once every two bars, at every scale (the galaxy's bulge and the sun's
// corona breathing, the waterline creeping over the rock, the anemones opening, the plankton hopping every two beats, the light sweeping round the glass, the cytoplasm
// streaming, the molecules' Brownian jitter, the orbitals breathing, the foam boiling, the strings ringing in
// harmonics fed by the song's bands). The drop is a jump into hyperspace: the dive surges on every bar and the world
// streaks out from the focus (a radial blur growing with the speed, a glow at its heart); with it a wave, a lace of
// foam drifting over the pool's floor, and deeper down a slow ripple through the fabric. Kicks (in a peak only) light small things: a few bright stars
// flaring, dinoflagellates sparking, glints in the diatom's pores, virtual pairs of particles, the strings plucked.
//
// The pieces are wet pebbles: matte stone in a muted tint of each piece, speckled, domed by the light, a soft wet
// glint, the water's light playing faintly over them. Cleared rows melt into bubbles.
//
// Before a song the view glides in toward the focus from an octave and a half out (from the scale before, round the
// loop at the very start), and after it the view drifts back out the same way.
#include "worlds/tidepool/tidepool.hpp"

#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "layout.hpp"
#include "worlds/registry.hpp"
#include "worlds/tidepool/shaders.hpp"

namespace {

// Instrument Serif (the labels, the song, the notices) and DM Mono Light (the numbers, the scale), SIL Open Font
// License, see OFL-InstrumentSerif.txt and OFL-DMMono.txt.
const unsigned char FONT_CAPS[] = {
#include "worlds/tidepool/InstrumentSerif-Regular.ttf.inc"
};
const unsigned char FONT_ITAL[] = {
#include "worlds/tidepool/InstrumentSerif-Italic.ttf.inc"
};
const unsigned char FONT_MONO[] = {
#include "worlds/tidepool/DMMono-Light.ttf.inc"
};


namespace shaders = tidepool_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

GLuint compile(const char* vs, const char* fs, const char* name, bool check = true) {
    std::string f(fs);
    size_t at = f.find('\n') + 1;
    while (f.compare(at, 8, "#define ") == 0) at = f.find('\n', at) + 1; // (after the pass's own defines)
    f.insert(at, shaders::COMMON_GLSL);
    std::string v(vs);
    v.insert(v.find('\n') + 1, shaders::COMMON_GLSL);
    return ugl::program(v.c_str(), f.c_str(), name, check);
}

vec2 V(float x, float y) { return vec2{x, y}; }
vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// A variant (sRGB): the deep, the water, the shallows, the light; rock, sand; the warm life (anemones), the golden
// one (ochre, chloroplasts), the weed, the cool accent, the glow; the HUD's ink and accent, the veil; the seven
// pieces; bioluminescence, fever (the hues turning with the depth).
struct VariantDef {
    const char* name;
    unsigned deep, water, shallow, light, rock, sand, warm, warm2, weed, cool, glow;
    unsigned ink, accent, veil;
    unsigned piece[7];
    float lum, fever;
};
const VariantDef VARIANTS[] = {
    // A clear morning: teal water over warm sand, rose anemones, golden light.
    {"MORNING", 0x0b2a33, 0x2c8a8f, 0x9fe0d6, 0xfff1cf, 0x5f5b58, 0xd9c39a, 0xe8566a, 0xd29a4a, 0x5f7d3a, 0x56b8e8, 0xffe7a6,
     0xf6f1e6, 0xffcf96, 0x082026,
     {0x7fd6c8, 0xf2d27a, 0xb59be8, 0x8ed58a, 0xf28f8f, 0x7aa8f0, 0xf5b06a}, 0.f, 0.f},
    // Midnight: black water lit by living things, magenta anemones, the plankton sparking blue-green.
    {"MIDNIGHT", 0x020812, 0x07263c, 0x1f6582, 0xcfe6ff, 0x1d2532, 0x52626c, 0xc84aa0, 0x7d8c5c, 0x23463a, 0x40d8ff, 0x5effd6,
     0xe4f2ff, 0x6ff0d8, 0x020a14,
     {0x5ef0e0, 0xffe48a, 0xc8a0ff, 0x7cf2a0, 0xff8ab0, 0x6aa8ff, 0xffb07a}, 1.f, 0.f},
    // The cold north sea: slate water, kelp ochre, dark red anemones, a pale steel light.
    {"NORTH SEA", 0x0c181d, 0x3a585b, 0x8aa6a2, 0xe8eef0, 0x3e4447, 0xaaa28c, 0xb5503e, 0xa8843e, 0x4f5a2e, 0x7fa8c0, 0xdff2ff,
     0xeef2f2, 0xc9dfe2, 0x0b161a,
     {0x9fd0c6, 0xe0cc8a, 0xaea2d2, 0xa2cc8e, 0xdc9a90, 0x8eaed2, 0xe0aa76}, 0.f, 0.f},
    // Fever: a psychedelic pool, violet water, acid life, the hues turning as the dive goes deeper.
    {"FEVER", 0x14052a, 0x5a1a8a, 0xff7ad0, 0xfff27a, 0x3a1650, 0xff9a5a, 0xff3a6a, 0xffd23a, 0x3affb0, 0x3ad8ff, 0xff6af0,
     0xfff4ff, 0xffe23a, 0x10041f,
     {0x3af0ff, 0xffe23a, 0xd27aff, 0x6aff8a, 0xff5a9a, 0x5a8aff, 0xff9a3a}, 0.f, 1.f},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

using Palette = TidePoolWorld::Palette;
static_assert(sizeof(Palette) % sizeof(float) == 0, "a palette is floats only");
constexpr int PAL_FLOATS = (int)(sizeof(Palette) / sizeof(float));

int wrapV(int v) { return ((v % VARIANT_COUNT) + VARIANT_COUNT) % VARIANT_COUNT; }
Palette paletteOf(int v) {
    const VariantDef& d = VARIANTS[wrapV(v)];
    auto L = [](unsigned c) { return ugl::toLinear(hex(c)); };
    Palette p;
    p.deep = L(d.deep); p.water = L(d.water); p.shallow = L(d.shallow); p.light = L(d.light); p.rock = L(d.rock);
    p.sand = L(d.sand); p.warm = L(d.warm); p.warm2 = L(d.warm2); p.weed = L(d.weed); p.cool = L(d.cool); p.glow = L(d.glow);
    p.ink = L(d.ink); p.accent = L(d.accent); p.veil = L(d.veil);
    for (int i = 0; i < 7; i++) p.piece[i] = L(d.piece[i]);
    p.lum = d.lum; p.fever = d.fever;
    return p;
}
void lerpPalette(Palette& a, const Palette& b, float k) {
    float* pa = reinterpret_cast<float*>(&a);
    const float* pb = reinterpret_cast<const float*>(&b);
    for (int i = 0; i < PAL_FLOATS; i++) pa[i] += (pb[i] - pa[i]) * k;
}

// The dive.
constexpr double STAGE_OCT = 4.0;                 // octaves per stage (16 times smaller each)
constexpr int STAGES = 15;
constexpr double LOOP = STAGE_OCT * STAGES;       // a loop of the fifteen stages: back to the whole universe
// The pace: the strings, the last stage, at about 50 lines of a game, one song (lines on the 50-line scale:
// paceLines() rescales the real lines to the song's length, 50 for a 3:20 song). A line is 1.1 octave, a quad its
// four lines (4.4 octaves, about a stage), and the slow drift adds some 0.3 octave a minute: a stage every ~3.5 lines
// in a typical game (the planet at ~11, the rock pool at ~22, the strings at ~50, the universe again at ~54).
// (Rather than shorter stages: their worlds nest 16 times smaller each (shaders.hpp), and a stage of 2 octaves would
// barely grow before the next one fades in. The speed cap is unchanged: the zoom glides more of the time instead.)
constexpr double STEP = 1.1;                      // a line
constexpr double QUAD_EXTRA = 0.0;              // a quad: 4 lines + this (already a whole stage)
constexpr float OMEGA = 0.07f;            // the zoom's turn (radians an octave; the shader's REL is 4 of them)
constexpr double PLANET_Z = 12.0;         // where the planet's stage starts in a loop (its clock slows from there)
constexpr float CLEAR_T = 0.42f;          // a cleared row melts in this long (real time)
constexpr int MAX_MOTES = 900;

// What each stage is and how big (meters, a half screen at its start; after the strings, the universe again).
const char* STAGE_NAME[STAGES] = {"the universe", "a galaxy", "a star", "a planet", "the coast", "the shore",
                                  "a rock pool", "the pool floor", "plankton", "a diatom", "a living cell",
                                  "molecules", "an atom", "quantum foam", "strings"};
const double STAGE_M[STAGES + 1] = {4e26, 1e21, 2e11, 1.6e7, 1e6, 2e3, 1.0, 6e-2, 4e-3, 2.5e-4, 1.5e-5, 2e-8,
                                    3e-10, 2e-15, 1.6e-35, 1e-35};

// Test hooks: REFALL_TIDEPOOL_LINES=N adds N lines to the dive, REFALL_GROW_RATE=R adds R lines a second,
// REFALL_TIDEPOOL_DEPTH=Z holds the dive at depth Z (octaves; 4 a stage, the rock pool at 24).
int extraLines(double t) {
    static const int n = std::getenv("REFALL_TIDEPOOL_LINES") ? std::atoi(std::getenv("REFALL_TIDEPOOL_LINES")) : 0;
    static const double rate = std::getenv("REFALL_GROW_RATE") ? std::atof(std::getenv("REFALL_GROW_RATE")) : 0.0;
    return n + (int)(rate * t);
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

// The world's program of a stage (its own pass, and with uNextPass its pass as the next stage): all built in init.
void TidePoolWorld::stagePrograms(int st, bool check) {
    if (!progWorld_[st]) progWorld_[st] = compile(ugl::FULLSCREEN_VS, shaders::worldPass(2, st).c_str(), "tidepool world", check);
}

bool TidePoolWorld::init(int width, int height) {
    static_assert(sizeof(progWorld_) / sizeof(progWorld_[0]) == STAGES);
    // every stage's program now, while the world loads (on the web under LOADING, the song held: some 4 s on an
    // Intel iGPU the first time, less once the browser keeps them): a build stalls the page's GPU process, even with
    // KHR_parallel_shader_compile (the drivers' GLSL compiler on its thread), so none of it in play, where a stage's
    // build cost frames of up to a second (REFALL_TIDEPOOL_COMPILE_TIMES: each one's, ms)
    static const bool times = std::getenv("REFALL_TIDEPOOL_COMPILE_TIMES") != nullptr;
    for (int st = 0; st < STAGES; st++) {
        const auto t0 = std::chrono::steady_clock::now();
        stagePrograms(st);
        if (times) std::printf("[tidepool] stage %d program: %.0f ms\n", st, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count());
    }
    progLimp_ = compile(ugl::FULLSCREEN_VS, shaders::worldPass(3).c_str(), "tidepool limpets");
    {
        // the value noise's lattice, once (see NOISE_TABLE): the world's noises then fetch their cells' corners
        const GLuint prog = compile(ugl::FULLSCREEN_VS, shaders::worldPass(4).c_str(), "tidepool noise");
        GLuint fbo = 0;
        glGenFramebuffers(1, &fbo);
        glGenTextures(1, &noiseTex_);
        glBindTexture(GL_TEXTURE_2D, noiseTex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, 512, 512, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, noiseTex_, 0);
        glViewport(0, 0, 512, 512);
        glDisable(GL_BLEND);
        glUseProgram(prog);
        ugl::drawFullscreen();
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glDeleteFramebuffers(1, &fbo);
        glDeleteProgram(prog);
    }
    progComp_ = compile(ugl::FULLSCREEN_VS, shaders::COMP_FS, "tidepool comp");
    progSprite_ = compile(shaders::SPRITE_VS, shaders::SPRITE_FS, "tidepool sprite");
    progVeil_ = compile(ugl::FULLSCREEN_VS, shaders::VEIL_FS, "tidepool veil");
    progCell_ = compile(shaders::CELL_VS, shaders::CELL_FS, "tidepool cell");
    progShape_ = compile(shaders::SHAPE_VS, shaders::SHAPE_FS, "tidepool shape");
    progPost_ = compile(ugl::FULLSCREEN_VS, shaders::POST_FS, "tidepool post");
    if (const char* d = std::getenv("REFALL_TIDEPOOL_DEPTH")) debugZ_ = std::atof(d);

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    auto instanced = [&](GLuint& vao, GLuint& vbo, int attribs, int stride) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < attribs; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, stride, (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(spriteVao_, spriteVbo_, 2, sizeof(SpriteInst));
    instanced(cellVao_, cellVbo_, 3, sizeof(CellInst));
    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(float) * 6, nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(float) * 6, (void*)(sizeof(float) * 2));
    glBindVertexArray(0);

    pal_ = basePal_ = paletteOf(0);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void TidePoolWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * (float)width_ / height_;
    viewH_ = vec2{hw, hh};
    viewC_ = vec2{cam.target.x, cam.target.y};
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    pxPerUnit_ = height_ / (2.f * hh);
    // the focus of the dive: in the free band left of the HUD's left column (the world flows out from it)
    const float x0 = layout::LEFT_COLUMN[0], x1 = viewC_.x - hw;
    focus_ = V(x0 - std::max(1.2f, (x0 - x1) * 0.5f), viewC_.y + 0.5f);
    // the world at the full resolution up to 1080 lines (every edge is antialiased in its shader; at 1440 lines the
    // rock pool's stages cost 2.7 times what they did at 810)
    const int wh = std::max(180, std::min(1080, sceneHeight(height_)));
    const int ww = std::max(320, (int)std::lround((float)wh * width_ / height_));
    worldT_.create(ww, wh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    split_.reset();
    {
        if (nextFbo_) { glDeleteFramebuffers(1, &nextFbo_); glDeleteTextures(2, nextTex_); }
        glGenFramebuffers(1, &nextFbo_);
        glGenTextures(2, nextTex_);
        glBindFramebuffer(GL_FRAMEBUFFER, nextFbo_);
        for (int i = 0; i < 2; i++) {
            glBindTexture(GL_TEXTURE_2D, nextTex_[i]);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, ww, wh, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0 + i, GL_TEXTURE_2D, nextTex_[i], 0);
        }
        const GLenum bufs[2] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1};
        glDrawBuffers(2, bufs);
#ifdef REFALL_XBOX
        // the world's own target with a second one beside it, never read: the stages' programs draw to two targets as the
        // next stage, and the driver builds each again for one alone (twice the wait at the start)
        if (world2Fbo_) { glDeleteFramebuffers(1, &world2Fbo_); glDeleteTextures(1, &world2Tex_); }
        glGenFramebuffers(1, &world2Fbo_);
        glGenTextures(1, &world2Tex_);
        glBindTexture(GL_TEXTURE_2D, world2Tex_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, ww, wh, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glBindFramebuffer(GL_FRAMEBUFFER, world2Fbo_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, worldT_.tex, 0);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, world2Tex_, 0);
        glDrawBuffers(2, bufs);
#endif
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    // each stage's program drawn once into each of its targets now (the next stage's two, the world's, the scene's when
    // drawn there straight): built again by the driver for each at its first draw, else in play (frames of up to 0.8 s)
    // (its textures off the units it reads: no feedback loop with the targets)
    for (int u = 0; u < 9; u++) {
        glActiveTexture(GL_TEXTURE0 + u);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
    glActiveTexture(GL_TEXTURE0);
    for (int st = 0; st < STAGES; st++)
#ifdef REFALL_XBOX // (built for each kind of target: one alone there, see world2Fbo_)
        ugl::warm(progWorld_[st], nextFbo_);
#else
        for (GLuint fbo : {nextFbo_, worldT_.fbo, sceneT_.fbo}) ugl::warm(progWorld_[st], fbo);
#endif
    { // (and the limpets', drawn from the pool's floor on alone, into a picture of their own)
        ugl::Target t;
        t.create(8, 8, GL_R8, GL_RED, GL_UNSIGNED_BYTE);
        glBindTexture(GL_TEXTURE_2D, 0); // (made bound where they read their noise: WebGL refuses to draw into a texture it may read)
        ugl::warm(progLimp_, t.fbo);
        t.destroy();
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

TidePoolWorld::~TidePoolWorld() {
    for (ugl::Target* t : {&worldT_, &sceneT_}) t->destroy();
    for (int i = 0; i < 2; i++)
        if (limpFbo_[i]) { glDeleteFramebuffers(1, &limpFbo_[i]); glDeleteTextures(1, &limpTex_[i]); }
    for (int st = 0; st < STAGES; st++) glDeleteProgram(progWorld_[st]);
    for (GLuint p : {progLimp_, progComp_, progSprite_, progVeil_, progCell_, progShape_, progPost_}) glDeleteProgram(p);
    if (noiseTex_) glDeleteTextures(1, &noiseTex_);
    if (nextFbo_) { glDeleteFramebuffers(1, &nextFbo_); glDeleteTextures(2, nextTex_); }
    if (world2Fbo_) { glDeleteFramebuffers(1, &world2Fbo_); glDeleteTextures(1, &world2Tex_); }
    for (GLuint v : {spriteVao_, cellVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, spriteVbo_, cellVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
}

// =====================================================================================================
// Song, level
// =====================================================================================================

void TidePoolWorld::setSong(const SongLook& t, float seconds) {
    int v;
    if (t.variant >= 0) v = t.variant % VARIANT_COUNT;
    else {
        float h = std::fmod(t.hue / TAU, 1.f);
        if (h < 0) h += 1.f;
        if (t.hasSong && t.minor && t.brightness < 0.45f) v = 1;                     // midnight for dark songs
        else if (t.hasSong && !t.minor && t.brightness > 0.58f) v = 0;              // morning for bright ones
        else if (t.hasSong && t.bassWeight > 0.62f && t.dynamics > 0.55f) v = 3;    // fever for heavy, dynamic ones
        else if (t.hasSong && t.airWeight < 0.4f) v = 2;                            // the north sea for dull, cold ones
        else {
            static const int BY_HUE[] = {0, 2, 1, 0, 3, 2};
            v = BY_HUE[(int)(h * 6.f) % 6];
        }
        if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    }
    variant_ = v;
    seed_ = t.seed ? t.seed : 1;
    rng_ = Rng(seed_ ^ 0x7A1DEull);
    if (seconds <= 0.f) palSet_ = false;
}

void TidePoolWorld::setLevel(int level, float energy, float seconds, float impact) {
    level = std::clamp(level, 0, 2);
    energy_ = energy;
    if (level < 2) dropMode_ = false;
    (void)impact;
    const bool instant = !hasLevel_ || seconds < 0.1f;
    if (instant) {
        hasLevel_ = true;
        level_ = level;
        lv_ = lvFrom_ = lvTo_ = (float)level;
        lvT_ = 1.f;
        return;
    }
    const bool rising = level > level_;
    level_ = level;
    lvFrom_ = lv_;
    lvTo_ = (float)level;
    lvT_ = 0.f;
    lvDur_ = std::clamp(seconds, rising ? 1.5f : 3.f, 6.f);
}

void TidePoolWorld::drop(float strength) {
    dropMode_ = true;
    swell_ = std::max(swell_, 0.5f + 0.5f * strength);
}

void TidePoolWorld::refresh(float strength) { swell_ = std::max(swell_, 0.3f * strength); }

vec2 TidePoolWorld::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints TidePoolWorld::hints() const {
    const Palette p = paletteOf(variant_);
    TransitionHints h;
    h.background = lerp(p.deep, p.water, 0.45f);
    h.light = false;
    h.ink = p.ink;
    h.accent = p.glow;
    h.styles = TS_RIPPLE | TS_INK | TS_LUMA;
    return h;
}

double TidePoolWorld::zTarget(float lines) const { return zBase_ + lines * STEP + bonus_ + creep_ + breath_; }

// =====================================================================================================
// Game events
// =====================================================================================================

void TidePoolWorld::syncIds(const Game& g) {
    bool ok = true;
    for (int y = 0; y < Game::H && ok; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (ids_[y][x] != 0)) { ok = false; break; }
    if (ok) return;
    std::memset(ids_, 0, sizeof(ids_));
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            if (g.cell(x, y).type < 0 || ids_[y][x]) continue;
            const int id = nextId_++;
            int stack[8][2], sp = 0, count = 0;
            stack[sp][0] = x; stack[sp][1] = y; sp++;
            ids_[y][x] = id;
            while (sp > 0 && count < 4) {
                sp--;
                const int cx = stack[sp][0], cy = stack[sp][1];
                count++;
                const int dd[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (auto& e : dd) {
                    const int nx = cx + e[0], ny = cy + e[1];
                    if (nx < 0 || ny < 0 || nx >= Game::W || ny >= Game::H || ids_[ny][nx]) continue;
                    if (!g.samePiece(nx, ny, x, y) || sp >= 8 || count + sp >= 4) continue;
                    ids_[ny][nx] = id;
                    stack[sp][0] = nx; stack[sp][1] = ny; sp++;
                }
            }
        }
}

void TidePoolWorld::onEvent(const GameEvent& ev, const Game& game) {
    (void)game;
    switch (ev.type) {
    case GameEvent::Lock: {
        const int id = nextId_++;
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) ids_[c.y][c.x] = id;
        break;
    }
    case GameEvent::HardDrop: {
        // a puff of silt pushed out from under the piece
        float yLo = 99.f;
        for (auto& c : ev.cells) yLo = std::min(yLo, layout::cellPos((float)c.x, (float)c.y).y);
        for (auto& c : ev.cells) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            if (p.y > yLo + 0.01f || (int)motes_.size() >= MAX_MOTES) continue;
            for (int i = 0; i < 2; i++) {
                Mote m;
                m.p = V(p.x + rng_.range(-0.45f, 0.45f), p.y - 0.5f);
                m.v = V(rng_.range(-0.7f, 0.7f), rng_.range(0.05f, 0.35f));
                m.life = rng_.range(0.6f, 1.0f);
                m.size = rng_.range(0.12f, 0.2f);
                m.col = lerp(pal_.sand, pal_.piece[std::clamp(c.type, 0, 6)], 0.4f);
                m.type = std::clamp(c.type, 0, 6);
                m.own = 0.4f;
                m.drop = dropAt(c.x, c.y);
                m.alpha = 0.35f;
                m.kind = 0;
                m.seed = rng_.uniform();
                motes_.push_back(m);
            }
        }
        break;
    }
    case GameEvent::Clear: {
        bool rows[Game::H] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H) rows[c.y] = true;
        const int lines = std::max(1, ev.count);
        for (auto& cl : ev.cells) {
            if (cl.y < 0) continue;
            const vec3 p = layout::cellPos((float)cl.x, (float)cl.y);
            const int id = ids_[cl.y][cl.x];
            int m = 0;
            if (id) {
                const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
                for (int i = 0; i < 8; i++) {
                    const int nx = cl.x + dx[i], ny = cl.y + dy[i];
                    if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H || !rows[ny]) continue;
                    if (ids_[ny][nx] == id) m |= 1 << i;
                }
            }
            fading_.push_back({p.x, p.y, std::clamp(cl.type, 0, 6), m, 0.f, dropAt(cl.x, cl.y)});
            // the glass melts into a few bubbles that rise and are gone
            const int nb = lines >= 4 ? 3 : 2;
            for (int i = 0; i < nb && (int)motes_.size() < MAX_MOTES; i++) {
                Mote b;
                b.kind = 2;
                b.p = V(p.x + rng_.range(-0.35f, 0.35f), p.y + rng_.range(-0.3f, 0.3f));
                b.v = V(rng_.range(-0.3f, 0.3f), rng_.range(1.6f, 3.2f));
                b.life = rng_.range(0.45f, 0.8f);
                b.age = -rng_.range(0.f, 0.15f);
                b.size = rng_.range(0.09f, 0.2f) * (lines >= 4 ? 1.2f : 1.f);
                b.col = lerp(pal_.piece[std::clamp(cl.type, 0, 6)], vec3(1.f), 0.5f);
                b.type = std::clamp(cl.type, 0, 6);
                b.own = 0.5f;
                b.drop = dropAt(cl.x, cl.y);
                b.alpha = 0.9f;
                b.seed = rng_.uniform();
                motes_.push_back(b);
            }
        }
        {
            int nb[Game::H][Game::W] = {};
            int dst = Game::H - 1;
            for (int y = Game::H - 1; y >= 0; y--) {
                if (rows[y]) continue;
                std::memcpy(nb[dst], ids_[y], sizeof(ids_[y]));
                dst--;
            }
            std::memcpy(ids_, nb, sizeof(ids_));
        }
        // a quad: a plunge through a whole scale
        if (lines >= 4) {
            bonus_ += QUAD_EXTRA;
            if (std::getenv("REFALL_GPUTIME")) std::fprintf(stderr, "[tidepool] quad at %.1f s\n", time_);
        }
        break;
    }
    case GameEvent::TopOut: {
        overT_ = 0.f;
        overCells_.clear();
        bool full[Game::H][Game::W] = {};
        for (auto& c : ev.cells)
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) full[c.y][c.x] = true;
        for (auto& c : ev.cells) {
            if (c.y < 0 || c.x < 0 || c.x >= Game::W || c.y >= Game::H) continue;
            const int id = ids_[c.y][c.x];
            int m = 0;
            const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
            for (int i = 0; i < 8; i++) {
                const int nx = c.x + dx[i], ny = c.y + dy[i];
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H || !full[ny][nx]) continue;
                if (id && ids_[ny][nx] == id) m |= 1 << i;
            }
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            overCells_.push_back({p.x, p.y, std::clamp(c.type, 0, 6), m, (float)c.y, dropAt(c.x, c.y)});
        }
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// Pieces
// =====================================================================================================

void TidePoolWorld::cell(float x, float y, float half, int mask, const vec3& tint, float alpha, int mode, float erase) {
    if (alpha <= 0.003f) return;
    cells_.push_back({{x, y, half, (float)mask}, {tint.x, tint.y, tint.z, alpha}, {(float)mode, erase, 0.f, 0.f}});
}

void TidePoolWorld::buildBoard(const Game& g) {
    // (drop: how far it is to the drop's color; its silver a little over white, the glass's own shade taken off it)
    auto tintOf = [&](int t, float drop) { return blockColor(pal_.piece[std::clamp(t, 0, 6)], t, drop) * (1.f + 0.3f * drop); };
    auto maskOf = [&](int x, int y, auto same) {
        const int dx[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, dy[8] = {0, 0, 1, -1, 1, 1, -1, -1};
        int m = 0;
        for (int i = 0; i < 8; i++)
            if (same(x + dx[i], y + dy[i])) m |= 1 << i;
        return m;
    };
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const float off = g.rowOffset(y);
            auto same = [&](int nx, int ny) {
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) return false;
                // (still one piece while the rows close up, a little apart: the cells overlap over the gap, see
                // CELL_FS, so no dark line opens between its parts)
                if (std::fabs(g.rowOffset(ny) - off) > 0.12f) return false;
                if (ids_[y][x] && ids_[ny][nx]) return ids_[ny][nx] == ids_[y][x];
                return g.cell(nx, ny).type == c.type;
            };
            const vec3 p = layout::cellPos((float)x, y - off);
            cell(p.x, p.y, 0.5f, maskOf(x, y, same), tintOf(c.type, dropAt(x, y)), layout::shown(p.y), 0, 0.f);
        }
    // game over: the pebbles dull from the top down, left to dry
    if (overT_ >= 0.f)
        for (const Fading& o : overCells_) {
            const float rowFrac = (o.t - Game::HIDDEN) / (float)(Game::H - Game::HIDDEN);
            const float k = smoothstepf(rowFrac * 0.6f, rowFrac * 0.6f + 0.3f, over_);
            cell(o.x, o.y, 0.5f, o.mask, tintOf(o.type, o.drop), (1.f - 0.5f * smoothstepf(0.7f, 1.f, over_)) * layout::shown(o.y), 0, 0.f);
            cells_.back().c[3] = k;
        }
    for (Fading& f : fading_) cell(f.x, f.y, 0.5f, f.mask, tintOf(f.type, f.drop = thrownAt(f.drop)), 1.f, 0, saturate(f.t / CLEAR_T));
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            auto inGhost = [&](int x, int y) {
                for (auto& c : gc)
                    if (c[0] == x && c[1] == y) return true;
                return false;
            };
            for (auto& c : gc) {
                if (c[1] < 0) continue;
                const vec3 w = layout::cellPos((float)c[0], (float)c[1]);
                cell(w.x, w.y, 0.5f, maskOf(c[0], c[1], inGhost), tintOf(p.type, dropLoose()), 0.5f, 1, 0.f);
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (auto& c : cells) {
            if (c[1] < 0) continue;
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            cell(w.x, w.y, 0.5f, maskOf(c[0], c[1], inPiece), tintOf(p.type, dropLoose()), 1.f, 0, 0.f);
        }
    }
    auto preview = [&](int type, vec2 center, float sc, float alpha) {
        if (type < 0) return;
        Piece p{type, 0, 0, 0};
        int cells[4][2];
        g.pieceCells(p, cells);
        float minx = 9, maxx = -9, miny = 9, maxy = -9;
        for (auto& c : cells) {
            minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
            miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
        }
        auto inPiece = [&](int x, int y) {
            for (auto& c : cells)
                if (c[0] == x && c[1] == y) return true;
            return false;
        };
        for (auto& c : cells) {
            const float px = center.x + (c[0] - (minx + maxx) * 0.5f) * sc, py = center.y - (c[1] - (miny + maxy) * 0.5f) * sc;
            cell(px, py, 0.5f * sc, maskOf(c[0], c[1], inPiece), tintOf(type, dropLoose()), alpha, 0, 0.f);
        }
    };
    preview(g.holdType(), vec2{layout::HOLD_CENTER.x, layout::HOLD_CENTER.y}, layout::previewScale(0), g.holdUsed() ? 0.35f : 1.f);
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), vec2{c.x, c.y}, layout::previewScale(i), 1.f);
    }
}

void TidePoolWorld::sprite(vec2 p, float size, const vec3& col, float alpha, int mode) {
    if (alpha <= 0.004f || size <= 0.f) return;
    sprites_.push_back({{p.x, p.y, size, (float)mode}, {col.x, col.y, col.z, alpha}});
}

// =====================================================================================================
// Text
// =====================================================================================================

// The HUD's plates (its lettering: hudLine, the host's).
void TidePoolWorld::drawHud(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    std::vector<float> v;
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? ugl::toLinear(r.color) : r.accent ? pal_.accent : pal_.veil;
        const float a = std::min(1.f, r.alpha);
        const float qd[6][6] = {{r.x, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y + r.h, c.x, c.y, c.z, a},
                                {r.x, r.y, c.x, c.y, c.z, a}, {r.x + r.w, r.y + r.h, c.x, c.y, c.z, a}, {r.x, r.y + r.h, c.x, c.y, c.z, a}};
        for (auto& p : qd) v.insert(v.end(), p, p + 6);
    }
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 6));
}

// The HUD, lettered by the host (text.hpp): Instrument Serif capitals, widely spaced; the song and the notices in its
// italics; the numbers in DM Mono; all on a soft halo of the veil. The world's line ends with the scale of what
// is behind the well (a power of ten, in meters, its exponent raised) and the stage's name. (The palette is linear:
// the lettering, over the post now, takes it to sRGB.)
void TidePoolWorld::hudLine(const HudText& h, text::Line& out) {
    text::Font* caps = text::font(FONT_CAPS);
    text::Font* ital = text::font(FONT_ITAL);
    text::Font* mono = text::font(FONT_MONO);
    const float s = height_ / 1080.f;
    const float b = smoothstepf(0.3f, 0.95f, bridge_.amount);
    const vec3 ink = ugl::toSrgb(lerp(pal_.ink, bridge_.ink, b)), accent = ugl::toSrgb(lerp(pal_.accent, bridge_.ink, b));
    const float base = h.scale * 12.f, alpha = saturate(h.alpha);
    float halo = 0.7f;
    // a run: its size and letter spacing in pixels, moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, c, track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_WORLD: {
        std::string name, var;
        text::splitWorld(h.text, name, var);
        // the variant as a word: its first letter kept, the rest small
        if (!var.empty()) {
            size_t n = 1;
            while (n < var.size() && ((unsigned char)var[n] & 0xC0) == 0x80) n++;
            var = var.substr(0, n) + text::lower(var.substr(n));
        }
        const float sz = base, vsz = base * 1.35f, gap = base * 0.7f, a = saturate(0.35f + h.alpha * 1.6f);
        const float msz = base * 0.8f, esz = base * 0.58f;
        out.add(name, caps, sz, ink, 0.3f, a);
        // a run after a space of px (the run before's own tracking counts in it), its cap line y under the
        // capitals'
        auto then = [&](const std::string& t, text::Font* f, float size, const vec3& c, float al, float px, float y) {
            const float before = out.spans.back().track * out.spans.back().size;
            text::Span& sp = out.add(t, f, size, c, 0.f, al);
            sp.gap = (px - before) / size;
            sp.dy = y + text::capHeight(f) * size - text::capHeight(caps) * sz;
        };
        if (!var.empty()) then(var, ital, vsz, accent, a * 0.9f, gap, -sz * 0.2f);
        // the scale: "10" and its exponent raised, then the unit
        const bool one = scaleText_.empty() || scaleText_ == "0";
        then(one ? "1" : "10", mono, msz, ink, a * 0.75f, gap * 1.4f, sz * 0.1f);
        if (!one) then(scaleText_, mono, esz, ink, a * 0.75f, 1.f * s, -sz * 0.2f);
        then(" m", mono, msz, ink, a * 0.75f, one ? 0.f : -1.f * s, sz * 0.1f);
        // the stage's name
        if (!stageName_.empty()) then(stageName_, ital, vsz, ink, a * 0.7f, gap, -sz * 0.2f);
        break;
    }
    case HUD_SECTION: put(caps, h.text, base * 0.95f, base * 0.5f, ink, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(ital, h.text, base * 1.75f, base * 0.01f, ink, h.alpha * 1.3f, -base * 0.35f); break;
    case HUD_INFO: put(mono, h.text, base * 0.66f, base * 0.08f, ink, saturate(alpha * 1.3f) * 0.8f); break;
    case HUD_LABEL: put(caps, h.text, base * 0.82f, base * 0.45f, lerp(ink, accent, 0.45f), saturate(alpha * 1.2f) * 0.92f); break;
    case HUD_VALUE: put(mono, h.text, base * 1.0f, base * 0.02f, ink, alpha); break;
    case HUD_NOTICE: put(ital, h.text, base * 1.6f, base * 0.01f, accent, alpha); break;
    case HUD_KEY: put(mono, h.text, base * 0.75f, base * 0.05f, ink, alpha); break;
    case HUD_TOAST: put(caps, h.text, base * 1.35f, base * 0.5f, ink, alpha, -base * 0.2f); halo = 0.85f; break;
    case HUD_TOAST_SUB: put(ital, h.text, base * 1.4f, base * 0.01f, accent, alpha * 0.9f); halo = 0.85f; break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) put(caps, h.text, base * 1.2f, base * 0.25f, ink, alpha, -base * 0.1f);
        else put(caps, h.text, base * 0.85f, base * 0.14f, h.accent ? accent : ink, alpha);
        halo = 0.85f;
        break;
    default: put(caps, h.text, base * 0.85f, base * 0.12f, h.accent ? accent : ink, alpha); break;
    }
    // a line fading in or out as it did, blended in linear light over the dark (its translucent ink brighter there)
    const float li = ugl::luma(pal_.ink), lv = ugl::luma(pal_.veil);
    const float si = std::pow(li, 1.f / 2.2f), sv = std::pow(lv, 1.f / 2.2f);
    if (std::fabs(si - sv) > 0.05f)
        for (text::Span& sp : out.spans) sp.alpha = saturate((std::pow(lerpf(lv, li, sp.alpha), 1.f / 2.2f) - sv) / (si - sv));
    // the letters a touch bold, on a soft halo of the veil (bolder still when light on the dark: they were blended in
    // linear light, which thickened them)
    out.look.weight = ugl::luma(pal_.ink) > ugl::luma(pal_.veil) ? 0.02f : 0.0075f;
    out.look.halo = ugl::toSrgb(lerp(pal_.veil * 0.7f, bridge_.color, b));
    out.look.haloA = halo;
    out.look.haloW = 0.08f;
    out.look.haloSmooth = true;
    // the post's dim and fade in, which the lettering was under
    out.alpha = (1.f - dimT_ * 0.5f) * fade_;
}

// =====================================================================================================
// Frame
// =====================================================================================================

void TidePoolWorld::render(const Frame& f, GLuint fbo) {
    if (sceneRescaled()) resize(width_, height_); // (the scene's buffers at its share of the resolution)
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    // REFALL_GPUTIME: the GPU time of a frame, printed every 60 frames
    static const bool gpuTime = std::getenv("REFALL_GPUTIME") != nullptr;
    static GLuint gpuQ = 0;
    if (gpuTime && !gpuQ) glGenQueries(1, &gpuQ);
    if (gpuQ) glBeginQuery(GL_TIME_ELAPSED, gpuQ);
    if (!f.bare) syncIds(game); // (a break's blank board keeps the stack's ids)
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.5f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !f.bare) { // (a break's blank board is never over)
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    over_ = approach(over_, overT_ >= 0.f ? saturate(overT_ / 3.f) : 0.f, overT_ >= 0.f ? 10.f : 0.8f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.35f, slow_);
    time_ += wdt;

    // ---- Staging.
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    bool sectionKnown = false, sectionDrop = false;
    for (const HudText& h : f.hud)
        if (h.role == HUD_SECTION) {
            sectionKnown = true;
            sectionDrop = h.text == "DROP";
        }
    const bool isDrop = dropMode_ && overT_ < 0.f && (sectionKnown ? sectionDrop : !music.hasSong || music.speed > 1.26f);
    if (isDrop && !wasDrop_) {
        waveT_ = 0.f;
        waveK_ = 1.f;
        if (std::getenv("REFALL_GPUTIME")) std::fprintf(stderr, "[tidepool] drop at %.1f s\n", time_);
    }
    wasDrop_ = isDrop;
    waveT_ += wdt;
    // the drop is a jump into hyperspace: it builds up over a couple of seconds, and on every bar the dive surges on
    {
        hyperK_ = isDrop ? std::min(1.f, hyperK_ + dt / 2.f) : std::max(0.f, hyperK_ - dt / 2.f);
        const long bar = (long)std::floor((music.hasSong ? music.beat : time_ * 2.0) / 4.0);
        if (isDrop && bar != hyperBar_ && hyperBar_ >= 0) zPush_ += 1.2;
        hyperBar_ = bar;
    }
    dropAmt_ = approach(dropAmt_, isDrop ? 1.f : 0.f, isDrop ? 1.5f : 0.4f, dt);
    swell_ = approach(swell_, 0.f, 0.5f, dt);
    {
        const Palette target = paletteOf(variant_);
        if (!palSet_) { basePal_ = target; palSet_ = true; }
        else lerpPalette(basePal_, target, 1.f - std::exp(-dt * 1.0f));
        pal_ = basePal_;
    }

    // Test hook: REFALL_TIDEPOOL_QUAD=T plays a quad's plunge (and its four rows melting) T seconds in.
    {
        static const float tAt = std::getenv("REFALL_TIDEPOOL_QUAD") ? (float)std::atof(std::getenv("REFALL_TIDEPOOL_QUAD")) : -1.f;
        if (tAt >= 0.f && !f.bare && time_ >= tAt && time_ - wdt < tAt) {
            GameEvent ev{GameEvent::Clear};
            ev.count = 4;
            for (int y = Game::H - 4; y < Game::H; y++)
                for (int x = 0; x < Game::W; x++) ev.cells.push_back({x, y, std::max(0, (int)game.cell(x, y).type)});
            onEvent(ev, game);
        }
    }
    // ---- The beat grid: the tide swells once every two bars.
    double beat;
    if (music.hasSong) beat = music.beat;
    else {
        if (!f.paused) ownBeat_ += dt * 2.0;
        beat = ownBeat_;
    }
    // the tide: one slow swell every two bars, eased by the level
    const float tide = (float)std::sin(beat / 8.0 * TAU);
    const float tideAmp = 0.25f + 0.3f * wm + 0.3f * wp + 0.1f * dropAmt_;
    // the kicks (in a peak only), eased into soft swells: rising over a fifth of a second, fading over a second
    {
        const float k = std::max(music.kick, kickIn_) * wp;
        kickS_ = approach(kickS_, k, k > kickS_ ? 5.f : 1.2f, dt);
    }
    const float kick = kickS_;
    kickIn_ = approach(kickIn_, 0.f, 6.f, dt);

    // ---- The dive: the game's lines -> the depth (a new game starts again from the rock pool).
    {
        // (on the 50-line scale: the song's pace, paceLines; a break: the dive as it was)
        const float lines = f.bare ? lines_ : paceLines(game, (float)extraLines(time_));
        if (linesShown_ >= 0 && lines < lines_ && !game.over()) {
            // a new game: start from the universe the last one pulled back to
            zBase_ = std::floor(z_ / LOOP + 0.02) * LOOP;
            creep_ = bonus_ = 0.0;
        }
        lines_ = lines;
        if (!f.paused && overT_ < 0.f) creep_ += wdt * (0.004 + 0.002 * wm + 0.004 * wp);
        breath_ = 0.06 * std::sin(time_ * 0.11) * (0.5 + 0.5 * wm);
        double target = zTarget(lines) + zPush_;
        if (overT_ >= 0.f) { target = std::floor(z_ / LOOP + 0.02) * LOOP; zPush_ = 0.0; } // game over: all the way back out
        if (debugZ_ >= 0.0) target = debugZ_;
        if (!zSet_) { z_ = target; zVel_ = 0.0; zSet_ = true; }
        linesShown_ = lines;
        // a critically damped spring: each clear an eased step inward, a quad a plunge
        // the zoom's speed eases toward a speed set by the distance left (slowing down as it arrives), never
        // faster than a third of an octave a second (the far edge of the screen then moves a few pixels a frame), and
        // it changes smoothly: a clear is a soft push, a quad a long glide down through a whole scale
        const bool back = overT_ >= 0.f;
        // (at a third of an octave a second the strings take some 2.6 minutes at least: a song shorter than ~2:45
        // has a scene of fewer than 50 lines, and the cap rises with its pace, up to twice, so it can keep up)
        const double vmax = back ? 2.4 : (hyperK_ > 0.5f ? 1.6 : 0.36 * std::clamp((double)paceScale(), 1.0, 2.0));
        const double want = std::clamp((target - z_) * (back ? 1.2 : 0.9), -vmax, vmax);
        zVel_ += (want - zVel_) * (1.0 - std::exp(-2.2 * wdt));
        z_ += zVel_ * wdt;
        if (debugZ_ >= 0.0) { z_ = debugZ_; zVel_ = 0.0; }
    }
    // the scale shown in the HUD
    {
        const double zz = std::max(0.0, z_);
        const double loopN = std::floor(zz / LOOP);
        const double inLoop = zz - loopN * LOOP;
        const int st = std::min(STAGES - 1, (int)std::floor(inLoop / STAGE_OCT));
        const double u = (inLoop - st * STAGE_OCT) / STAGE_OCT;
        double lg = std::log10(STAGE_M[st]) * (1.0 - u) + std::log10(STAGE_M[st + 1]) * u;
        if (st == STAGES - 1 && u > 0.6) lg = std::log10(STAGE_M[0]);   // the smallest holds the largest
        const int e = (int)std::lround(lg);
        char buf[16];
        std::snprintf(buf, sizeof(buf), "%d", e);
        scaleText_ = buf;
        stageName_ = STAGE_NAME[u > 0.6 ? (st + 1) % STAGES : st];
    }

    // ---- Motes over the board.
    for (Mote& m : motes_) {
        m.drop = thrownAt(m.drop);
        m.age += dt;
        if (m.age < 0.f) continue;
        m.p = vec2{m.p.x + m.v.x * dt, m.p.y + m.v.y * dt};
        if (m.kind == 2) m.p.x += std::sin(m.age * 14.f + m.seed * 20.f) * 0.6f * dt;
        else m.v = vec2{m.v.x * std::exp(-2.5f * dt), m.v.y * std::exp(-2.5f * dt)};
    }
    motes_.erase(std::remove_if(motes_.begin(), motes_.end(), [](const Mote& m) { return m.age >= m.life; }), motes_.end());
    for (auto& fd : fading_) fd.t += dt * clearPace_;
    fading_.erase(std::remove_if(fading_.begin(), fading_.end(), [](const Fading& x) { return x.t > CLEAR_T; }), fading_.end());

    const float bridge = smoothstepf(0.f, 1.f, saturate(bridge_.amount));
    const float world = 1.f - smoothstepf(0.f, 0.7f, bridge);
    sprites_.clear();
    if (!f.bare) {
        for (const Mote& m : motes_) {
            if (m.age < 0.f) continue;
            const float t = m.age / m.life;
            const float a = smoothstepf(0.f, 0.1f, t) * (1.f - smoothstepf(0.55f, 1.f, t)) * m.alpha;
            sprite(m.p, m.size * (m.kind == 2 ? 1.f + 0.4f * t : 1.f + t), moteColor(m), a, m.kind);
        }
    }
    cells_.clear();
    if (!f.bare) buildBoard(game); // (a break: the world alone)

    split_.begin(sceneSplit(), f.time);
    // =========================================================== the world (full resolution, up to 1080 lines)
    {
        // the focus (left of the HUD's left column) wanders a little; the two stages' frames from the depth
        const vec2 F = V(focus_.x + 0.4f * std::sin(time_ * 0.031f), focus_.y + 0.5f * std::sin(time_ * 0.023f + 1.f));
        // the setup glides in from farther out, the teardown drifts back out (round the loop before the universe)
        const float in = 1.f - smoothstepf(0.f, 0.85f, f.setup), out = smoothstepf(0.f, 1.f, f.teardown);
        double zz = std::max(0.0, z_) - 1.5 * (in * in + out * out);
        if (zz < 0.0) zz += LOOP;
        const double a = std::floor(zz / STAGE_OCT);
        float layers[8];
        for (int i = 0; i < 2; i++) {
            const double l = a + i;
            const double u = zz - l * STAGE_OCT;
            const int st = (int)std::fmod(l, (double)STAGES);
            layers[i * 4 + 0] = (float)st;
            layers[i * 4 + 1] = (float)u;
            layers[i * 4 + 2] = (float)std::exp2(-u);
            layers[i * 4 + 3] = (float)(OMEGA * u);
        }
        // each stage's clock runs slower as the zoom goes into it: its things keep a calm pace on the screen
        float clocks[2];
        for (int i = 0; i < 2; i++) {
            const double u = zz - (a + i) * STAGE_OCT;
            const int st = (int)std::fmod(a + i, (double)STAGES);
            if (i == 0 || u > -STAGE_OCT) stageClock_[st] += wdt * (float)std::exp2(-0.75 * std::clamp(u, 0.0, STAGE_OCT));
            clocks[i] = std::fmod(stageClock_[st], 2000.f) + st * 37.f;
        }
        // the planet's clock (its surface is drawn by three stages, from orbit down to the shore) slows the same way
        {
            const double inLoop = zz - std::floor(zz / LOOP) * LOOP;
            earthClock_ = std::fmod(earthClock_ + wdt * (float)std::exp2(-0.75 * std::clamp(inLoop - PLANET_Z, 0.0, 12.0)), 4000.f);
        }
        const float tau = smoothstepf((float)STAGE_OCT - 1.6f, (float)STAGE_OCT - 0.1f, (float)(zz - a * STAGE_OCT));
        {
            float b[4] = {0, 0, 0, 0};
            for (int i = 0; i < NUM_BANDS; i++) b[std::min(3, i * 4 / NUM_BANDS)] += music.bandsFast[i] * (4.f / NUM_BANDS);
            const float tb[4] = {saturate(b[0]), saturate(b[1] * 1.3f), saturate(b[2] * 1.6f), saturate(b[3] * 2.f)};
            for (int i = 0; i < 4; i++) bandS_[i] = approach(bandS_[i], tb[i], 1.5f, dt);
        }
        auto worldUniforms = [&](GLuint p) {
            set2f(p, "uViewC", viewC_.x, viewC_.y);
            set2f(p, "uViewH", viewH_.x, viewH_.y);
            set2f(p, "uFocus", F.x, F.y);
            set1f(p, "uPxP", 2.f / worldT_.h);
            glUniform4fv(ugl::U(p, "uLayer"), 2, layers);
            set1f(p, "uTau", tau);
            set1f(p, "uLayerT0", clocks[0]);
            set1f(p, "uLayerT1", clocks[1]);
            set1f(p, "uTime", time_);
            set1f(p, "uTide", tide);
            set1f(p, "uTideAmp", tideAmp);
            set1f(p, "uLife", (float)std::fmod(beat, 4096.0));
            set1f(p, "uPeak", wp + 0.5f * dropAmt_);
            set1f(p, "uKick", kick);
            set1f(p, "uSlow", slow_);
            set4f(p, "uWave", waveT_, waveK_ * smoothstepf(0.f, 1.5f, waveT_) * (1.f - smoothstepf(7.f, 9.f, waveT_)), 0.f, 0.f); // (eased in and out)
            set3f(p, "uDeep", pal_.deep);
            set3f(p, "uWater", pal_.water);
            set3f(p, "uShallow", pal_.shallow);
            set3f(p, "uLight", pal_.light * (1.f + 0.08f * wp + 0.06f * swell_));
            set3f(p, "uRock", pal_.rock);
            set3f(p, "uSand", pal_.sand);
            set3f(p, "uWarm", pal_.warm);
            set3f(p, "uWarm2", pal_.warm2);
            set3f(p, "uWeed", pal_.weed);
            set3f(p, "uCool", pal_.cool);
            set3f(p, "uGlow", pal_.glow * (0.8f + 0.2f * wm + 0.3f * wp));
            set3f(p, "uBridgeCol", bridge_.color);
            set1f(p, "uWorldA", world);
            set1f(p, "uLum", pal_.lum);
            set1f(p, "uFever", pal_.fever);
            set1f(p, "uDepth", (float)std::fmod(zz, 1000.0));
            set1f(p, "uEarthT", earthClock_);
            set4f(p, "uBands", bandS_[0], bandS_[1], bandS_[2], bandS_[3]);
            set1f(p, "uLow", gfx::effectsLow() ? 1.f : 0.f);
        };
        glDisable(GL_BLEND);
        // the floor's limpets, a cell at a time (where the floor is the stage we are in or the next): the cells the
        // screen's corners reach, through the stage's turn and scale, with a margin
        int limpOrg[2][2] = {{0, 0}, {0, 0}}, limpN[2][2] = {{0, 0}, {0, 0}};
        for (int i = 0; i < 2; i++) {
            if ((int)layers[i * 4] != 7) continue;
            const float sc = layers[i * 4 + 2], an = layers[i * 4 + 3], ca = std::cos(an), sa = std::sin(an);
            float lo[2] = {1e30f, 1e30f}, hi[2] = {-1e30f, -1e30f};
            for (int k = 0; k < 4; k++) {
                const float bx = viewC_.x + (k & 1 ? 1.f : -1.f) * viewH_.x, by = viewC_.y + (k & 2 ? 1.f : -1.f) * viewH_.y;
                const float px = (bx - F.x) / viewH_.y * sc, py = (by - F.y) / viewH_.y * sc;
                const float qx = ca * px - sa * py, qy = sa * px + ca * py; // (the shader's rot(an) * p)
                lo[0] = std::min(lo[0], qx); hi[0] = std::max(hi[0], qx);
                lo[1] = std::min(lo[1], qy); hi[1] = std::max(hi[1], qy);
            }
            for (int a2 = 0; a2 < 2; a2++) {
                limpOrg[i][a2] = (int)std::floor(lo[a2] / 0.32f) - 2;
                limpN[i][a2] = std::min(1024, (int)std::floor(hi[a2] / 0.32f) + 3 - limpOrg[i][a2]);
            }
            if (limpW_[i] < limpN[i][0] || limpH_[i] < limpN[i][1]) {
                scenesplit::Direct direct; // (its texture remade: straight away, not recorded)
                limpW_[i] = std::max(limpW_[i], limpN[i][0]);
                limpH_[i] = std::max(limpH_[i], limpN[i][1]);
                if (!limpFbo_[i]) { glGenFramebuffers(1, &limpFbo_[i]); glGenTextures(1, &limpTex_[i]); }
                glBindTexture(GL_TEXTURE_2D, limpTex_[i]);
                glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, limpW_[i], limpH_[i], 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glBindFramebuffer(GL_FRAMEBUFFER, limpFbo_[i]);
                glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, limpTex_[i], 0);
            }
            glBindFramebuffer(GL_FRAMEBUFFER, limpFbo_[i]);
            glViewport(0, 0, limpN[i][0], limpN[i][1]);
            glUseProgram(progLimp_);
            glUniform2i(ugl::U(progLimp_, "uLimpOrg"), limpOrg[i][0], limpOrg[i][1]);
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, noiseTex_);
            glActiveTexture(GL_TEXTURE0);
            set1i(progLimp_, "uNoise", 3);
            ugl::drawFullscreen();
        }
        auto limpUniforms = [&](GLuint p) {
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, noiseTex_);
            set1i(p, "uNoise", 3);
            for (int i = 0; i < 2; i++) {
                glActiveTexture(GL_TEXTURE7 + i);
                glBindTexture(GL_TEXTURE_2D, limpTex_[i]);
                set1i(p, i ? "uLimp1" : "uLimp0", 7 + i);
                glUniform2i(ugl::U(p, i ? "uLimpOrg1" : "uLimpOrg0"), limpOrg[i][0], limpOrg[i][1]);
                glUniform2i(ugl::U(p, i ? "uLimpN1" : "uLimpN0"), limpN[i][0], limpN[i][1]);
            }
            glActiveTexture(GL_TEXTURE0);
        };
        // the next stage first, into its own targets, once anything of it shows (tiny at the focus, or crossfading)
        // (the coast and the rock pool draw no things of their own, their ground alone: as the next stage, nothing of
        // them shows before the crossfade)
        const int nextStage = (int)layers[4];
        {
            scenesplit::Direct direct;
            stagePrograms((int)layers[0]); // (built in init: nothing to do here)
            stagePrograms(nextStage);
        }
        const bool hasThings = nextStage != 4 && nextStage != 6;
        const bool haveNext = (hasThings && smoothstepf(-4.f, -3.3f, layers[5]) > 0.f) || tau > 0.f;
        if (haveNext) {
            glBindFramebuffer(GL_FRAMEBUFFER, nextFbo_);
            glViewport(0, 0, worldT_.w, worldT_.h);
            const GLuint pn = progWorld_[nextStage];
            glUseProgram(pn);
            worldUniforms(pn);
            limpUniforms(pn);
            set1f(pn, "uNextPass", 1.f);
            // (its first pass's own targets off the units the second pass reads them from: no feedback loop)
            glActiveTexture(GL_TEXTURE5);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE6);
            glBindTexture(GL_TEXTURE_2D, 0);
            glActiveTexture(GL_TEXTURE0);
            ugl::drawFullscreen();
        }
        // (into the world's target always: the composite adds the drop's hyperspace and the well's frosted glass)
        const bool direct = false;
        (direct ? sceneT_ : worldT_).bind();
        if (world2Fbo_ && !direct) glBindFramebuffer(GL_FRAMEBUFFER, world2Fbo_);
        const GLuint pw = progWorld_[(int)layers[0]];
        glUseProgram(pw);
        worldUniforms(pw);
        limpUniforms(pw);
        set1f(pw, "uDirect", direct ? 1.f : 0.f);
        set1f(pw, "uNextPass", 0.f);
        set1f(pw, "uHaveNext", haveNext ? 1.f : 0.f);
        glActiveTexture(GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D, nextTex_[0]);
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D, nextTex_[1]);
        glActiveTexture(GL_TEXTURE0);
        set1i(pw, "uNextObj", 5);
        set1i(pw, "uNextBg", 6);
        ugl::drawFullscreen();
        worldDirect_ = direct;
    }
    split_.end({&worldT_});

    // =========================================================== the scene (full resolution)
    sceneT_.bind();
    glUseProgram(progComp_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, ugl::fsrScene(split_.tex(worldT_), worldT_.w, worldT_.h, sceneT_.w, sceneT_.h)); // (FSR 1 where at a share of the resolution)
    set1i(progComp_, "uWorld", 0);
    // (sharpened only when upscaled, and FSR 1 not already: a texel of 0 leaves it as it is)
    const bool up = worldT_.h < height_ && !ugl::fsrOn();
    set2f(progComp_, "uTexel", up ? 1.f / worldT_.w : 0.f, up ? 1.f / worldT_.h : 0.f);
    {
        // the drop's hyperspace: the streaks' length grows with the dive's speed, a glow at the heart
        const float k = smoothstepf(0.f, 1.f, hyperK_);
        const vec2 fu = V((focus_.x - viewC_.x) / viewH_.x * 0.5f + 0.5f, (focus_.y - viewC_.y) / viewH_.y * 0.5f + 0.5f);
        const float sp = std::min(1.f, (float)std::fabs(zVel_) / 1.2f);
        set4f(progComp_, "uHyper", fu.x, fu.y, k * (0.04f + 0.22f * sp), k * (0.15f + 0.3f * sp));
        set1f(progComp_, "uAspect", viewH_.x / viewH_.y);
        // the well's ground glass: the world behind it lightly frosted (none in a break)
        auto u = [&](float x, float y) { return V((x - viewC_.x) / viewH_.x * 0.5f + 0.5f, (y - viewC_.y) / viewH_.y * 0.5f + 0.5f); };
        const vec2 a = u(-5.f, -10.f), b = u(5.f, 10.f);
        set4f(progComp_, "uWellUv", a.x, a.y, b.x, b.y);
        set1f(progComp_, "uFrost", f.bare ? 0.f : 0.006f);
    }
    ugl::drawFullscreen();

    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    if (!f.bare) {
        glUseProgram(progVeil_);
        set4f(progVeil_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
        set3f(progVeil_, "uVeil", lerp(pal_.veil, bridge_.color, bridge));
        set3f(progVeil_, "uRail", lerp(lerp(pal_.light, pal_.glow, 0.5f) * 0.45f, bridge_.ink * 0.4f, bridge));
        set1f(progVeil_, "uWellA", 0.93f);
        set1f(progVeil_, "uColA", 0.55f * world);
        set1f(progVeil_, "uRailA", 0.5f);
        set1f(progVeil_, "uPx", pxPerUnit_);
        set4f(progVeil_, "uColL", layout::LEFT_COLUMN[0], layout::LEFT_COLUMN[1], -5.f, layout::LEFT_COLUMN[3]);
        set4f(progVeil_, "uColR", 5.f, layout::RIGHT_COLUMN[1], layout::RIGHT_COLUMN[2], layout::RIGHT_COLUMN[3]);
        ugl::drawFullscreen();
    }
    if (!cells_.empty()) {
        glUseProgram(progCell_);
        setMat(progCell_, "uVP", vp_);
        set1f(progCell_, "uTime", time_);
        set3f(progCell_, "uLightC", lerp(pal_.light, vec3(1.f), 0.3f));
        set1f(progCell_, "uBridge", smoothstepf(0.2f, 0.9f, bridge));
        set3f(progCell_, "uBridgeInk", bridge_.ink);
        glBindVertexArray(cellVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellInst), cells_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
    }
    if (!sprites_.empty()) {
        glUseProgram(progSprite_);
        setMat(progSprite_, "uVP", vp_);
        set1f(progSprite_, "uPxPerUnit", pxPerUnit_);
        glBindVertexArray(spriteVao_);
        glBindBuffer(GL_ARRAY_BUFFER, spriteVbo_);
        glBufferData(GL_ARRAY_BUFFER, sprites_.size() * sizeof(SpriteInst), sprites_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)sprites_.size());
    }
    drawHud(f.panels);
    fade_ = saturate(f.fade);
    glDisable(GL_BLEND);
    if (gpuQ) {
        glEndQuery(GL_TIME_ELAPSED);
        GLuint64 ns = 0;
        glGetQueryObjectui64v(gpuQ, GL_QUERY_RESULT, &ns);
        static double acc = 0.0;
        static int n = 0;
        acc += ns * 1e-6;
        if (++n == 60) {
            std::fprintf(stderr, "[tidepool] gpu %.2f ms/frame (depth %.1f)\n", acc / n, z_);
            acc = 0.0;
            n = 0;
        }
    }

    // ---- Post.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progPost_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    set1i(progPost_, "uScene", 0);
    set1f(progPost_, "uFade", saturate(f.fade));
    set1f(progPost_, "uDim", dimT_);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const WorldEntry& world_tidepool() {
    static const WorldEntry e{
        "TIDE POOL", "the whole universe; every cleared line zooms deeper, one continuous dive into a galaxy, a star, a planet, its coast and a rock pool, then through anemones, plankton, a diatom, a cell, molecules, an atom and beyond",
        [] { return std::unique_ptr<World>(new TidePoolWorld()); },
        // Fits most songs; the calm, airy ones a little better.
        [](const SongLook& l) { return 0.85f + 0.15f * (1.f - l.density) + 0.15f * l.airWeight; },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
