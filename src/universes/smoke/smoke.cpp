// SMOKE: a dark stage, slow smoke and one hard spotlight.
//
// One world: a black studio. A single hard spotlight hangs out of frame and cuts one crisp cone of light through
// slow, curling smoke; everything outside the beam falls into deep black. The well is a slab of smoked black glass
// standing in the light (a hairline catches the lamp along its edge, it casts its own shadow into the smoke behind),
// the pieces satin blocks caught in the key light: their edges toward the lamp lit, a broad sheen across the face,
// a soft shadow on the glass. Dust motes glint where the beam is.
//
// The song drives the smoke and the light: calm is a thin haze and a few wisps hanging still, the beam narrow and
// dim; mid sets the smoke rolling with the tempo (a slow glide on each beat), the bass swirling it; peak fills the
// stage with smoke, the iris opens and more light cuts through (the beam wider and brighter, sharp shafts inside it
// where the smoke shades itself), the kicks surging the smoke. A lock breathes a little smoke out from under the
// piece; the blocks of a cleared row turn to smoke (each one eaten from its edges in, its body lifting off as smoke of its
// own color, the row rising as one billowing sheet through the beam);
// a quad blows the smoke outward and opens the light; slow motion is a pin
// spot (the lamp swings straight overhead, cold and narrow, the smoke hangs almost still); game over turns the lamp
// off (its filament cooling to orange), the stack going dark row by row while the smoke rises over it. A change of
// universe thickens the smoke until it fills the frame. Before a song the lamp warms up from its filament and its
// iris opens while the smoke rises in; after one the iris closes, the lamp cools back down and dies, the smoke thinning.
//
// Cost: the smoke (a slab of noise ray-marched through the beam, with a few steps toward the lamp for the shafts)
// is drawn at a reduced resolution (at most 540 lines); only the well, the blocks, the sprites and the text are
// drawn at full resolution.
//
// Layout contract: a flat orthographic view at the reference camera's scale on the board plane, so the well, the
// previews and the HUD anchors sit exactly where the layout puts them.
#include "universes/smoke/smoke.hpp"

#include <map>

#include "layout.hpp"
#include "universes/registry.hpp"
#include "universes/smoke/shaders.hpp"

namespace {

// Yrsa Light Italic (the song, the section, the celebrations) and Lato Light (labels and numbers), SIL Open Font
// License, see OFL-*.txt beside this file.
const unsigned char FONT_SERIF[] = {
#include "universes/smoke/Yrsa-LightItalic.ttf.inc"
};
const unsigned char FONT_SANS[] = {
#include "universes/smoke/Lato-Light.ttf.inc"
};

namespace shaders = smoke_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

GLuint compile(const char* vs, const char* fs, const char* name) {
    std::string f(fs);
    f.insert(f.find('\n') + 1, shaders::COMMON_GLSL);
    return ugl::program(vs, f.c_str(), name);
}

constexpr float WELL_X = 5.2f, WELL_Y = 10.2f; // the glass slab of the well (half extents, board)

vec2 v2(float x, float y) { return vec2{x, y}; }
vec2 operator+(vec2 a, vec2 b) { return {a.x + b.x, a.y + b.y}; }
vec2 operator*(vec2 a, float k) { return {a.x * k, a.y * k}; }

vec3 hex(unsigned v) { return {((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}; }

// The variants: each a lighting setup (sRGB here, linear once loaded). Colors: the lamp (its gel), the smoke's own
// tint, the fill in the shadows, the well's glass, its hairline, the HUD's ink and accent; the seven satin blocks
// (I O T S Z J L). Then the lamp's position and where it points (board space, z toward the viewer), its strength, the
// cone (tan of its half angle), the haze and the smoke.
struct VariantDef {
    const char* name;
    unsigned light, smoke, fill, panel, rim, ink, accent;
    unsigned piece[7];
    float lx, ly, lz, ax, ay, az, gain, cone, haze, smokeAmt;
};
const VariantDef VARIANTS[] = {
    {"TUNGSTEN", 0xffb36a, 0xfff2e2, 0x0d1220, 0x0d0d10, 0xffcf9c, 0xf1e5d3, 0xffb36a,
     {0x4fb5c6, 0xe8b84a, 0xa268c6, 0x76b06a, 0xd85a48, 0x4c70d2, 0xee8d46},
     -13.f, 19.f, 8.f, 4.f, -14.f, -7.f, 1.0f, 0.2f, 1.f, 1.f},
    {"DAYLIGHT", 0xdfe9ff, 0xf4f8ff, 0x0c0e12, 0x0c0d10, 0xeef4ff, 0xe9eef6, 0xbcd4ff,
     {0x5cc8f0, 0xf3d55b, 0xb98cf0, 0x57d39a, 0xf2637a, 0x6b8af5, 0xff9f5a},
     13.f, 19.f, 8.f, -4.f, -14.f, -7.f, 0.85f, 0.18f, 1.f, 0.9f},
    {"RED GEL", 0xff3b2a, 0xffe6e0, 0x061614, 0x0e0b0b, 0xff8e7a, 0xf3dcd4, 0xff6a52,
     {0xf3e7d3, 0xffb347, 0xc94b7d, 0x74c7b5, 0xff5a43, 0x7465c8, 0xf2937a},
     -31.f, 9.f, 8.f, 10.f, -6.f, -7.f, 1.0f, 0.14f, 1.f, 1.1f},
    {"TEAL GEL", 0x33cfc6, 0xe6fffc, 0x1a0e0a, 0x0b0e0e, 0x8ff0e8, 0xdff3f0, 0x5fe0d6,
     {0xc8f2ec, 0xf4c65e, 0x8a72e6, 0x3cc493, 0xf0706a, 0x3d8ee0, 0xf5a35e},
     10.f, 20.f, 8.f, -6.f, -14.f, -7.f, 1.05f, 0.18f, 1.f, 1.f},
    {"VIOLET", 0x8e6bff, 0xf0eaff, 0x0c0814, 0x0d0b12, 0xc8b4ff, 0xebe4ff, 0xb39cff,
     {0x6fe3ff, 0xffd56e, 0xd98bff, 0x7af2b4, 0xff6fa6, 0x7487ff, 0xffa877},
     0.f, 21.f, 7.f, 1.f, -14.f, -7.f, 1.2f, 0.19f, 1.f, 1.f},
    {"SODIUM", 0xd2dc58, 0xfcffe8, 0x120a1a, 0x0d0e0b, 0xe8eea0, 0xeef0d8, 0xd8e070,
     {0x6fd3c6, 0xf0e27a, 0xc17fd8, 0x96d468, 0xe8644e, 0x5b7ed0, 0xf2a446},
     -9.f, 20.f, 8.f, 9.f, -14.f, -7.f, 0.95f, 0.18f, 1.f, 1.f},
    {"WHITE NOIR", 0xffffff, 0xffffff, 0x060606, 0x0b0b0b, 0xffffff, 0xeeeeee, 0xd8d8d8,
     {0xa4cdd6, 0xe6d49c, 0xbba3d0, 0xa9cfa2, 0xe0a49c, 0x919fcf, 0xdcb58a},
     31.f, 8.f, 8.f, -10.f, -8.f, -7.f, 0.55f, 0.12f, 1.f, 1.1f},
    {"ROSE", 0xff7aa2, 0xfff0f4, 0x0e0a14, 0x0e0c0f, 0xffc0d2, 0xf5e4ea, 0xff9ab8,
     {0x78d9e8, 0xffdc96, 0xb871dc, 0x8edaa9, 0xff5778, 0x6c84e6, 0xffab7f},
     -16.f, 18.f, 8.f, 6.f, -14.f, -7.f, 1.05f, 0.17f, 1.f, 1.f},
};
constexpr int VARIANT_COUNT = (int)(sizeof(VARIANTS) / sizeof(VARIANTS[0]));

using Palette = SmokeUniverse::Palette;
static_assert(sizeof(Palette) % sizeof(float) == 0, "a palette is floats only");
constexpr int PAL_FLOATS = (int)(sizeof(Palette) / sizeof(float));

vec3 lin(unsigned c) { return ugl::toLinear(hex(c)); }

Palette paletteOf(int v) {
    const VariantDef& d = VARIANTS[((v % VARIANT_COUNT) + VARIANT_COUNT) % VARIANT_COUNT];
    Palette p;
    p.light = lin(d.light); p.smoke = lin(d.smoke); p.fill = lin(d.fill); p.panel = lin(d.panel); p.rim = lin(d.rim);
    p.ink = lin(d.ink); p.accent = lin(d.accent);
    for (int i = 0; i < 7; i++) p.piece[i] = lin(d.piece[i]);
    p.lpos = vec3(d.lx, d.ly, d.lz);
    p.aim = vec3(d.ax, d.ay, d.az);
    p.gain = d.gain; p.cone = d.cone; p.haze = d.haze; p.smokeAmt = d.smokeAmt;
    return p;
}

// Slow motion: a pin spot. The lamp swings straight overhead, cold and narrow; the blocks keep their colors.
Palette pinOf(const Palette& d) {
    Palette p = d;
    p.light = lin(0xc9d6ff);
    p.smoke = lin(0xf0f4ff);
    p.fill = d.fill * 0.5f;
    p.rim = lin(0xdde6ff);
    p.lpos = vec3(0.f, 22.f, 6.f);
    p.aim = vec3(0.f, -14.f, -10.f);
    p.cone = 0.11f;
    p.gain = 1.5f;
    p.haze = 0.8f;
    p.smokeAmt = 0.8f;
    return p;
}

void lerpPalette(Palette& a, const Palette& b, float k) {
    float* pa = reinterpret_cast<float*>(&a);
    const float* pb = reinterpret_cast<const float*>(&b);
    for (int i = 0; i < PAL_FLOATS; i++) pa[i] += (pb[i] - pa[i]) * k;
}

// The alternative block looks: a piece's seed (from its serial), a prop's height (style 1, quantized down as the
// stack's height texture holds it, so a block never shadows itself), and the links of a piece's cells to each other
// (L R U D UL UR DL DR) with each cell's place in the piece (from its leftmost column and its top row), packed as the
// tile shader reads them (+ BOARD_BIT on the board).
constexpr int BOARD_BIT = 4096;
float pieceSeedOf(int serial) { return (float)((splitmix64((uint64_t)serial * 0x9E3779B1ull + 0x5313ull) >> 40) * (1.0 / 16777216.0)); }
float propHeight(float ps) { return std::floor((0.2f + 0.6f * ps) * 255.f) / 255.f; }
const int LDX[8] = {-1, 1, 0, 0, -1, 1, -1, 1}, LDY[8] = {0, 0, -1, 1, -1, -1, 1, 1};
void pieceLinks(const int cells[4][2], int pack[4]) {
    int mx = 99, my = 99;
    for (int i = 0; i < 4; i++) { mx = std::min(mx, cells[i][0]); my = std::min(my, cells[i][1]); }
    for (int i = 0; i < 4; i++) {
        int m = 0;
        for (int d = 0; d < 8; d++)
            for (int j = 0; j < 4; j++)
                if (cells[j][0] == cells[i][0] + LDX[d] && cells[j][1] == cells[i][1] + LDY[d]) m |= 1 << d;
        pack[i] = m + 256 * (std::min(cells[i][0] - mx, 3) + 4 * std::min(cells[i][1] - my, 3));
    }
}

} // namespace

// =====================================================================================================
// Setup
// =====================================================================================================

bool SmokeUniverse::init(int width, int height) {
    progSmoke_ = compile(ugl::FULLSCREEN_VS, shaders::SMOKE_FS, "smoke smoke");
    progComp_ = compile(ugl::FULLSCREEN_VS, shaders::COMPOSITE_FS, "smoke composite");
    progShape_ = compile(shaders::SHAPE_VS, shaders::SHAPE_FS, "smoke shape");
    progTile_ = compile(shaders::TILE_VS, shaders::TILE_FS, "smoke tile");
    progSprite_ = compile(shaders::SPRITE_VS, shaders::SPRITE_FS, "smoke sprite");
    progDown_ = compile(ugl::FULLSCREEN_VS, shaders::DOWN_FS, "smoke down");
    progUp_ = compile(ugl::FULLSCREEN_VS, shaders::UP_FS, "smoke up");
    progPost_ = compile(ugl::FULLSCREEN_VS, shaders::POST_FS, "smoke post");

    const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    glGenBuffers(1, &quadVbo_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    auto instanced = [&](GLuint& vao, GLuint& vbo, int vec4s, size_t stride) {
        glGenVertexArrays(1, &vao);
        glGenBuffers(1, &vbo);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        glBindBuffer(GL_ARRAY_BUFFER, vbo);
        for (int i = 0; i < vec4s; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, (GLsizei)stride, (void*)(sizeof(float) * 4 * i));
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(tileVao_, tileVbo_, 4, sizeof(Tile));
    instanced(spriteVao_, spriteVbo_, 3, sizeof(Sprite));

    glGenVertexArrays(1, &shapeVao_);
    glGenBuffers(1, &shapeVbo_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), nullptr);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)(sizeof(float) * 2));

    glBindVertexArray(0);

    buildNoise();
    if (!organ_.init()) return false;
    if (const char* b = std::getenv("REFALL_SMOKE_BLOCK")) blockStyle_ = std::clamp(std::atoi(b), 0, 6);
    glGenTextures(1, &occTex_);
    glBindTexture(GL_TEXTURE_2D, occTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, Game::W, Game::H, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glBindTexture(GL_TEXTURE_2D, 0);
    pal_ = cur_ = paletteOf(0);
    // the dust in the air: motes scattered through the front of the smoke
    Rng r(0x5E0Cull);
    for (int i = 0; i < 90; i++)
        moteList_.push_back({vec3(r.range(-22.f, 22.f), r.range(-13.f, 13.f), r.range(-8.f, 2.f)), r.range(0.f, TAU), r.range(0.5f, 1.f)});
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

// The noise: a tileable 64^3 volume for the smoke (r an fbm, g a finer noise whose ridges make the curling sheets,
// b and a two warp fields) and a tileable 256^2 texture for the sprites and the fog fronts.
void SmokeUniverse::buildNoise() {
    auto hash3 = [](int x, int y, int z, int s) {
        uint64_t h = splitmix64((uint64_t)(uint32_t)x * 73856093ull ^ (uint64_t)(uint32_t)y * 19349663ull ^
                                (uint64_t)(uint32_t)z * 83492791ull ^ (uint64_t)s * 2654435761ull);
        return h;
    };
    // gradient noise with a period (tileable); a lattice's unit vectors worked out once, not at each of the 8 corners of
    // each sample (a quarter of a second in a browser)
    std::map<std::pair<int, int>, std::vector<vec3>> lattices;
    auto lattice = [&](int period, int seed) -> const vec3* {
        std::vector<vec3>& g = lattices[{period, seed}];
        if (g.empty()) {
            g.resize((size_t)period * period * period);
            for (int z = 0; z < period; z++)
                for (int y = 0; y < period; y++)
                    for (int x = 0; x < period; x++) {
                        const uint64_t h = hash3(x, y, z, seed);
                        const float u = (h >> 40) * (1.0f / 16777216.0f) * 2.f - 1.f;
                        const float a = ((h >> 8) & 0xFFFF) * (TAU / 65536.f);
                        const float s = std::sqrt(std::max(0.f, 1.f - u * u));
                        g[((size_t)z * period + y) * period + x] = {s * std::cos(a), s * std::sin(a), u};
                    }
        }
        return g.data();
    };
    auto perlin3 = [&](float x, float y, float z, int period, const vec3* lat) {
        const int x0 = (int)std::floor(x), y0 = (int)std::floor(y), z0 = (int)std::floor(z);
        const float fx = x - x0, fy = y - y0, fz = z - z0;
        auto grad = [&](int ix, int iy, int iz, float dx, float dy, float dz) {
            const vec3& g = lat[((size_t)(((iz % period) + period) % period) * period + ((iy % period) + period) % period) * period + ((ix % period) + period) % period];
            return g.x * dx + g.y * dy + g.z * dz;
        };
        auto fade = [](float t) { return t * t * t * (t * (t * 6 - 15) + 10); };
        const float u = fade(fx), v = fade(fy), w = fade(fz);
        const float x00 = lerpf(grad(x0, y0, z0, fx, fy, fz), grad(x0 + 1, y0, z0, fx - 1, fy, fz), u);
        const float x10 = lerpf(grad(x0, y0 + 1, z0, fx, fy - 1, fz), grad(x0 + 1, y0 + 1, z0, fx - 1, fy - 1, fz), u);
        const float x01 = lerpf(grad(x0, y0, z0 + 1, fx, fy, fz - 1), grad(x0 + 1, y0, z0 + 1, fx - 1, fy, fz - 1), u);
        const float x11 = lerpf(grad(x0, y0 + 1, z0 + 1, fx, fy - 1, fz - 1), grad(x0 + 1, y0 + 1, z0 + 1, fx - 1, fy - 1, fz - 1), u);
        return lerpf(lerpf(x00, x10, v), lerpf(x01, x11, v), w);
    };
    const vec3 *L1 = lattice(4, 1), *L2 = lattice(8, 2), *L3 = lattice(16, 3), *L4 = lattice(8, 4),
               *L5 = lattice(16, 5), *L6 = lattice(4, 6), *L7 = lattice(4, 7), *L11 = lattice(8, 11),
               *L12 = lattice(16, 12), *L13 = lattice(4, 13), *L14 = lattice(8, 14), *L15 = lattice(16, 15), *L16 = lattice(32, 16);
    const int N = 64;
    std::vector<unsigned char> vol((size_t)N * N * N * 4);
    auto q8 = [](float v) { return (unsigned char)std::clamp((int)(v * 255.f + 0.5f), 0, 255); };
    for (int z = 0; z < N; z++)
        for (int y = 0; y < N; y++)
            for (int x = 0; x < N; x++) {
                const float u = (x + 0.5f) / N, v = (y + 0.5f) / N, w = (z + 0.5f) / N;
                const float r = 0.5f + 0.62f * (perlin3(u * 4, v * 4, w * 4, 4, L1) * 0.6f + perlin3(u * 8, v * 8, w * 8, 8, L2) * 0.28f +
                                                perlin3(u * 16, v * 16, w * 16, 16, L3) * 0.12f);
                const float g = 0.5f + 0.75f * (perlin3(u * 8, v * 8, w * 8, 8, L4) * 0.75f + perlin3(u * 16, v * 16, w * 16, 16, L5) * 0.25f);
                const float b = 0.5f + 0.7f * perlin3(u * 4, v * 4, w * 4, 4, L6);
                const float a = 0.5f + 0.7f * perlin3(u * 4, v * 4, w * 4, 4, L7);
                unsigned char* p = &vol[(((size_t)z * N + y) * N + x) * 4];
                p[0] = q8(r); p[1] = q8(g); p[2] = q8(b); p[3] = q8(a);
            }
    glGenTextures(1, &volTex_);
    glBindTexture(GL_TEXTURE_3D, volTex_);
    glTexImage3D(GL_TEXTURE_3D, 0, GL_RGBA8, N, N, N, 0, GL_RGBA, GL_UNSIGNED_BYTE, vol.data());
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_3D, GL_TEXTURE_WRAP_R, GL_REPEAT);
    glBindTexture(GL_TEXTURE_3D, 0);

    const int M = 256;
    std::vector<unsigned char> px((size_t)M * M * 4);
    for (int y = 0; y < M; y++)
        for (int x = 0; x < M; x++) {
            const float u = (x + 0.5f) / M, v = (y + 0.5f) / M;
            const float r = 0.5f + 0.6f * (perlin3(u * 8, v * 8, 0.3f, 8, L11) * 0.7f + perlin3(u * 16, v * 16, 0.3f, 16, L12) * 0.35f);
            const float g = 0.5f + 0.6f * (perlin3(u * 4, v * 4, 0.6f, 4, L13) * 0.65f + perlin3(u * 8, v * 8, 0.6f, 8, L14) * 0.35f);
            const float b = 0.5f + 0.6f * (perlin3(u * 16, v * 16, 0.9f, 16, L15) * 0.7f + perlin3(u * 32, v * 32, 0.9f, 32, L16) * 0.35f);
            unsigned char* p = &px[((size_t)y * M + x) * 4];
            p[0] = q8(r); p[1] = q8(g); p[2] = q8(b); p[3] = 255;
        }
    glGenTextures(1, &noiseTex_);
    glBindTexture(GL_TEXTURE_2D, noiseTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, M, M, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
}

void SmokeUniverse::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    const float aspect = (float)width_ / height_;
    const layout::Camera cam = layout::camera(width_, height_);
    const float hh = cam.dist * std::tan(cam.fovDeg * 0.5f * PI / 180.f), hw = hh * aspect;
    viewH_ = v2(hw, hh);
    viewC_ = v2(cam.target.x, cam.target.y);
    camDist_ = cam.dist;
    vp_ = mat4::ortho(viewC_.x - hw, viewC_.x + hw, viewC_.y - hh, viewC_.y + hh, -1.f, 1.f);
    px_ = 2.f * hh / height_;
    createTargets();
}

void SmokeUniverse::createTargets() {
    // The smoke at most 540 lines (soft; the beam's edge stays crisp enough once upsampled; at 400 its grain showed
    // as small squares on a big screen).
    const int sh = std::max(90, std::min(540, height_ / 2));
    const int sw = std::max(160, (int)std::lround((float)sh * width_ / height_));
    smokeT_.create(sw, sh, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    organ_.resize(sw, sh);
    sceneT_.create(width_, height_, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    int w = width_, h = height_;
    for (int i = 0; i < BLOOM_MIPS; i++) {
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
        bloomT_[i].create(w, h, GL_RGBA16F, GL_RGBA, GL_HALF_FLOAT);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

SmokeUniverse::~SmokeUniverse() {
    smokeT_.destroy();
    sceneT_.destroy();
    for (auto& t : bloomT_) t.destroy();
    for (GLuint p : {progSmoke_, progComp_, progShape_, progTile_, progSprite_, progDown_, progUp_, progPost_})
        glDeleteProgram(p);
    for (GLuint v : {tileVao_, spriteVao_, shapeVao_}) glDeleteVertexArrays(1, &v);
    for (GLuint b : {quadVbo_, tileVbo_, spriteVbo_, shapeVbo_}) glDeleteBuffers(1, &b);
    organ_.destroy();
    if (volTex_) glDeleteTextures(1, &volTex_);
    if (noiseTex_) glDeleteTextures(1, &noiseTex_);
    if (occTex_) glDeleteTextures(1, &occTex_);
}

// =====================================================================================================
// Song, level, bonus
// =====================================================================================================

// The light from the song: dark minor songs get the colored gels and the noir, bright major ones the white lights;
// the key's hue picks among them.
int SmokeUniverse::pickVariant(const SongLook& t) const {
    float h = std::fmod(t.hue / TAU, 1.f);
    if (h < 0) h += 1.f;
    const bool dark = t.hasSong && t.minor && t.brightness < 0.45f;
    const bool bright = t.hasSong && !t.minor && t.brightness > 0.55f;
    int v;
    if (dark) v = h < 0.25f ? 2 : (h < 0.5f ? 4 : (h < 0.75f ? 6 : 3));
    else if (bright) v = h < 0.33f ? 0 : (h < 0.66f ? 1 : 7);
    else if (h < 0.125f) v = 2;
    else if (h < 0.25f) v = 0;
    else if (h < 0.375f) v = 5;
    else if (h < 0.5f) v = 3;
    else if (h < 0.625f) v = 1;
    else if (h < 0.75f) v = 4;
    else if (h < 0.875f) v = 7;
    else v = t.minor ? 6 : 0;
    if (v == t.avoidVariant) v = (v + 1 + (int)(t.seed % 3)) % VARIANT_COUNT;
    return v;
}

void SmokeUniverse::setSong(const SongLook& look, float seconds) {
    variant_ = look.variant >= 0 ? look.variant % VARIANT_COUNT : pickVariant(look);
    seed_ = look.seed;
    seedF_ = (float)(look.seed % 1000) * 0.137f;
    rng_ = Rng(look.seed ^ 0x5300ull);
    flow_ = vec3(rng_.range(0.f, 1.f), rng_.range(0.f, 1.f), rng_.range(0.f, 1.f));
    if (seconds <= 0.f) palSet_ = false; // snap on the first frame
    else swell_ = std::max(swell_, 0.4f);
}

void SmokeUniverse::setLevel(int level, float energy, float seconds, float impact) {
    level = std::clamp(level, 0, 2);
    energy_ = energy;
    if (!hasLevel_ || seconds < 0.1f) {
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
    lvDur_ = std::clamp(seconds, rising ? 1.0f : 2.0f, 6.f);
    if (rising) swell_ = std::max(swell_, 0.25f + 0.5f * impact);
}

void SmokeUniverse::refresh(float strength) { swell_ = std::max(swell_, 0.3f * strength); }

void SmokeUniverse::setBonus(bool on) { slowOn_ = on; }

void SmokeUniverse::levelUp() { swell_ = std::max(swell_, 0.5f); }

vec2 SmokeUniverse::project(const vec3& p) const { return layout::project(vp_, p, width_, height_); }

TransitionHints SmokeUniverse::hints() const {
    const Palette p = paletteOf(variant_);
    TransitionHints h;
    h.background = p.fill * 0.6f + p.light * 0.025f;
    h.light = false;
    h.ink = lerp(p.ink, p.light, 0.25f) * 0.85f;
    h.accent = p.light;
    h.styles = TS_INK | TS_LUMA | TS_CURTAIN; // smoke dissolving, darks first, the stage curtain
    return h;
}

vec3 SmokeUniverse::lampPos() const { return cur_.lpos; }
vec3 SmokeUniverse::lampAxis() const { return normalize(cur_.aim - cur_.lpos); }

// The same cone as the shaders' spot() (soft edge), for what the CPU lights: the motes, the puffs.
float SmokeUniverse::spotAt(const vec3& p) const {
    const vec3 lp = lampPos(), ax = lampAxis();
    const vec3 v = p - lp;
    const float a = dot(v, ax);
    if (a <= 0.5f) return 0.f;
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    const float cone = cur_.cone * stageIris_ * (1.f + 0.08f * wm + 0.3f * wp + iris_);
    const float r = length(v - ax * a) / (a * cone);
    const float edge = 1.f - smoothstepf(0.85f, 1.05f, r);
    return edge * lerpf(1.f, 0.7f, r * r) / (1.f + a * a * 0.0004f);
}

void SmokeUniverse::puff(vec2 p, vec2 v, float r, float grow, float life, float alpha, float delay, float stretch, int kind) {
    Puff q;
    q.p = p; q.v = v; q.r = r; q.grow = grow; q.t = 0.f; q.life = life; q.alpha = alpha; q.delay = delay;
    q.stretch = stretch; q.kind = kind;
    q.seed = rng_.uniform();
    puffs_.push_back(q);
}

// =====================================================================================================
// Game events
// =====================================================================================================

// Dust kicked up by a hard drop's impact: it shoots up from the ends of the contact under the piece (only where a
// block or the floor is right under it, and only toward open air: a bar resting on its left end puffs on the left
// alone), quickly, then the air brakes it and it sags back down a little as it thins out.
void SmokeUniverse::landDust(const Game& game) {
    auto inPiece = [&](int x, int y) {
        for (auto& q : landed_)
            if (q.x == x && q.y == y) return true;
        return false;
    };
    auto isFull = [&](int y) { return std::find(landedFull_.begin(), landedFull_.end(), y) != landedFull_.end(); };
    // the board is already compacted when the lock cleared rows: a surviving row moved down by the cleared ones
    // under it
    auto filled = [&](int x, int y) {
        if (y >= Game::H) return true; // the floor
        if (isFull(y)) return true;
        int shift = 0;
        for (int r : landedFull_) shift += r > y;
        return game.cell(x, y + shift).type >= 0;
    };
    int lo = -1, hi = -1; // the contact's leftmost and rightmost resting cells
    for (size_t i = 0; i < landed_.size(); i++) {
        const auto& q = landed_[i];
        if (inPiece(q.x, q.y + 1) || !filled(q.x, q.y + 1)) continue;
        if (lo < 0 || q.x < landed_[lo].x || (q.x == landed_[lo].x && q.y > landed_[lo].y)) lo = (int)i;
        if (hi < 0 || q.x > landed_[hi].x || (q.x == landed_[hi].x && q.y > landed_[hi].y)) hi = (int)i;
    }
    const float hard = landedDrop_ >= 2 ? 1.f : 0.f;
    for (int s = -1; s <= 1 && lo >= 0; s += 2) {
        const auto& q = landed_[s < 0 ? lo : hi];
        if (inPiece(q.x + s, q.y)) continue; // the piece goes on that way: the contact's end is under it, closed
        const vec3 p = layout::cellPos((float)q.x, (float)q.y);
        puff(v2(p.x + 0.45f * s, p.y - 0.35f), v2(0.6f * s, 3.f + 0.8f * hard), 0.3f, 1.5f + 0.5f * hard, 1.4f,
             0.26f + 0.1f * hard, 0.f, 1.25f);
        puffs_.back().drag = 2.6f; // braked hard by the air...
        puffs_.back().fall = 1.9f; // ...then pulled back down while it fades
        puffs_.back().minGlow = 0.45f; // caught in the stray light, even outside the beam
        puffs_.back().tint = std::clamp(q.type, 0, 6); // dust of the piece's own color
    }
    landed_.clear();
    landedFull_.clear();
}

void SmokeUniverse::onEvent(const GameEvent& ev, const Game&) {
    switch (ev.type) {
    case GameEvent::Lock:
        if (blockStyle_ && ev.cells.size() == 4) {
            // the piece keeps the look it had falling: its serial, its links, its place in it, its seed
            int cells[4][2], pack[4];
            for (int i = 0; i < 4; i++) { cells[i][0] = ev.cells[i].x; cells[i][1] = ev.cells[i].y; }
            pieceLinks(cells, pack);
            for (int i = 0; i < 4; i++) {
                const int x = cells[i][0], y = cells[i][1];
                if (y < 0 || y >= Game::H || x < 0 || x >= Game::W) continue;
                ids_[y][x] = serial_;
                links_[y][x] = (unsigned char)(pack[i] & 255);
                rel_[y][x] = (unsigned char)(pack[i] >> 8);
                pseed_[y][x] = pieceSeedOf(serial_);
            }
        }
        // only a hard drop kicks up dust (a piece set down slowly makes none); thrown when the frame starts
        if (lastDrop_ >= 0 && !ev.cells.empty()) {
            landed_ = ev.cells;
            landedFull_.clear();
            landedDrop_ = lastDrop_;
        }
        lastDrop_ = -1;
        break;
    case GameEvent::HardDrop:
        lastDrop_ = ev.count; // the lock that follows pushes the smoke
        break;
    case GameEvent::Spawn: serial_++; break;
    case GameEvent::Clear: {
        for (auto& c : ev.cells)
            if (std::find(landedFull_.begin(), landedFull_.end(), c.y) == landedFull_.end()) landedFull_.push_back(c.y);
        const bool quadClear = ev.count >= 4;
        // the blocks themselves turn to smoke: each one erodes from its edges in, its body lifting off as smoke of
        // its own color; the smoke of a row shares one field, so the row rises as one sheet (a quad, a plume)
        const float rowSeed = rng_.uniform();
        for (auto& c : ev.cells) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            Dying d;
            d.x = p.x; d.y = p.y; d.t = 0.f; d.type = std::clamp(c.type, 0, 6); d.over = false;
            d.delay = std::fabs(c.x - 4.5f) * 0.02f; // from the middle of the row outward
            d.seed = rowSeed;
            d.big = quadClear ? 1.6f : 1.f + 0.1f * (ev.count - 1);
            d.cx = layout::cellPos(4.5f, (float)c.y).x;
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) {
                d.pack = links_[c.y][c.x] + 256 * rel_[c.y][c.x] + BOARD_BIT;
                d.pseed = pseed_[c.y][c.x];
            }
            dying_.push_back(d);
        }
        if (blockStyle_) {
            // the rows above step down (the pieces' links across a cleared row cut)
            bool cleared[Game::H] = {};
            for (auto& c : ev.cells)
                if (c.y >= 0 && c.y < Game::H) cleared[c.y] = true;
            for (int y = 0; y < Game::H; y++) {
                if (!cleared[y]) continue;
                for (int x = 0; x < Game::W; x++) {
                    if (y > 0) links_[y - 1][x] &= (unsigned char)~(8 | 64 | 128);
                    if (y + 1 < Game::H) links_[y + 1][x] &= (unsigned char)~(4 | 16 | 32);
                }
            }
            int dst = Game::H - 1;
            for (int y = Game::H - 1; y >= 0; y--) {
                if (cleared[y]) continue;
                for (int x = 0; x < Game::W; x++) {
                    ids_[dst][x] = ids_[y][x];
                    links_[dst][x] = links_[y][x];
                    rel_[dst][x] = rel_[y][x];
                    pseed_[dst][x] = pseed_[y][x];
                }
                dst--;
            }
            for (; dst >= 0; dst--)
                for (int x = 0; x < Game::W; x++) { ids_[dst][x] = 0; links_[dst][x] = 0; rel_[dst][x] = 0; pseed_[dst][x] = 0.f; }
        }
        if (quadClear) {
            // the smoke is blown outward, the light opens
            blastT_ = 0.f;
            swell_ = std::max(swell_, 1.3f);
        } else {
            swell_ = std::max(swell_, 0.12f * ev.count);
        }
        break;
    }
    case GameEvent::TopOut: {
        // The lamp goes out: the stack goes dark row by row from the top, the smoke rises over it.
        int top = Game::H;
        for (auto& c : ev.cells) top = std::min(top, c.y);
        for (auto& c : ev.cells) {
            const vec3 p = layout::cellPos((float)c.x, (float)c.y);
            Dying d;
            d.x = p.x; d.y = p.y; d.t = 0.f; d.type = std::clamp(c.type, 0, 6); d.over = true;
            d.delay = (c.y - top) * 0.09f + rng_.range(0.f, 0.05f);
            d.seed = rng_.uniform();
            if (c.y >= 0 && c.y < Game::H && c.x >= 0 && c.x < Game::W) {
                d.pack = links_[c.y][c.x] + 256 * rel_[c.y][c.x] + BOARD_BIT;
                d.pseed = pseed_[c.y][c.x];
            }
            dying_.push_back(d);
        }
        overT_ = 0.f;
        break;
    }
    default: break;
    }
}

// =====================================================================================================
// Simulation
// =====================================================================================================

void SmokeUniverse::simulate(const Game& game, const MusicState& music, float dt, float wdt) {
    worldTime_ += wdt;
    if (lvT_ < 1.f) {
        lvT_ = std::min(1.f, lvT_ + dt / lvDur_);
        lv_ = lerpf(lvFrom_, lvTo_, smoothstepf(0.f, 1.f, lvT_));
    }
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);

    // The smoke rises and rolls: a slow glide every two beats (mid, peak; on every beat it is tiring to watch),
    // barely drifting when calm.
    {
        const double b2 = music.beat / 2.0;
        const float ph = (float)(b2 - std::floor(b2));
        if (ph < lastBeatPhase_ - 0.5f) beats_ += 1.f;
        lastBeatPhase_ = ph;
        const float e = 1.f - std::pow(1.f - ph, 2.4f);
        const float eased = beats_ + lerpf(ph, e, wm * 0.85f);
        float d = lastEased_ < 0.f ? 0.f : eased - lastEased_;
        if (d < 0.f || d > 2.f) d = 0.f;
        lastEased_ = eased;
        const float perBeat = 2.f * (0.004f + 0.007f * wm + 0.007f * wp); // noise units per two beats
        const float speed = music.hasSong ? d * perBeat * (wdt / std::max(dt, 1e-4f)) : wdt * 0.008f;
        const float calm = wdt * 0.003f;
        flow_.y -= speed + calm;
        flow_.x += (speed + calm) * 0.35f;
        flow_.z += (speed + calm) * 0.25f;
    }
    // The bass swirls it (mid, peak); the kicks stir it (peak: its swirl, never its light).
    {
        float b = music.hasSong ? (music.bandsFast[0] + music.bandsFast[1] + music.bandsFast[2]) / 3.f : 0.f;
        b = std::max(b, music.audio.bass);
        bass_ = approach(bass_, saturate(b) * (0.3f + 0.7f * wm), 3.f, dt);
        swirl_ += wdt * (0.03f + 0.25f * bass_ * (0.4f + 0.6f * wp));
    }
    sinceKick_ += dt;
    const float kick = std::max(music.kick, kickIn_);
    kickIn_ = approach(kickIn_, 0.f, 6.f, dt);
    if (kick > 0.55f && prevKick_ <= 0.55f && sinceKick_ > 0.18f) {
        sinceKick_ = 0.f;
        surgeIn_ = std::max(surgeIn_, 0.15f * wm + 0.5f * wp);
    }
    prevKick_ = kick;
    // a kick's stir eases in (a step in the warp would jump the whole smoke in one frame)
    surgeIn_ = approach(surgeIn_, 0.f, 1.3f, dt);
    surge_ = approach(surge_, surgeIn_, 6.f, dt);
    swell_ = approach(swell_, 0.f, 0.55f, dt);
    organ_.step(music, wdt);
    blastT_ += dt;
    const float blast = blastT_ < 4.f ? (1.f - smoothstepf(0.6f, 4.f, blastT_)) : 0.f;
    iris_ = approach(iris_, 0.25f * blast, 2.f, dt);

    // The dust drifts slowly in the air.
    for (Mote& m : moteList_) {
        m.phase += wdt * 0.3f;
        m.p.x += wdt * (0.12f * std::sin(m.phase * 0.7f + m.p.y * 0.2f) + 0.05f);
        m.p.y += wdt * (0.1f * std::cos(m.phase * 0.5f + m.p.x * 0.15f) + 0.06f);
        if (m.p.y > 13.5f) m.p.y -= 27.f;
        if (m.p.x > 22.5f) m.p.x -= 45.f;
    }

    // Effects age (slowed by the slow motion like the world).
    for (auto& p : puffs_) {
        p.t += wdt;
        if (p.t < p.delay) continue;
        p.p = p.p + p.v * wdt;
        p.v = p.v * std::exp(-(p.drag >= 0.f ? p.drag : 0.7f) * wdt);
        p.v.y -= p.fall * wdt;
        if (p.kind == 0) p.v.x += std::sin(p.t * 1.7f + p.seed * 9.f) * 0.35f * wdt; // a curl as it rises
    }
    puffs_.erase(std::remove_if(puffs_.begin(), puffs_.end(), [](const Puff& p) { return p.t > p.delay + p.life; }), puffs_.end());
    // a line clear runs at the real speed, even in slow motion (the row must not hide the stack for long)
    for (auto& d : dying_) d.t += dt;
    dying_.erase(std::remove_if(dying_.begin(), dying_.end(), [](const Dying& d) { return d.t > d.delay + (d.over ? 9.f : 1.5f); }), dying_.end());
    for (auto& s : sweeps_) s.t += wdt;
    sweeps_.erase(std::remove_if(sweeps_.begin(), sweeps_.end(), [](const Sweep& s) { return s.t > 0.6f; }), sweeps_.end());

}

// =====================================================================================================
// Geometry
// =====================================================================================================

void SmokeUniverse::tile(float x, float y, float hw, float hh, const vec3& c, float alpha, int kind, float e0, float e1,
                         float e2, float e3, float angle, float age) {
    tiles_.push_back({{x, y, hw, hh}, {c.x, c.y, c.z, alpha}, {(float)kind, age, angle, 0.f}, {e0, e1, e2, e3}});
}

// The pieces of the stack when the board was set without a lock (a test fill, a restart): cells of a type grouped
// by four, linked to each other.
void SmokeUniverse::syncIds(const Game& g) {
    int wrong = 0;
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            if ((g.cell(x, y).type >= 0) != (ids_[y][x] != 0)) wrong++;
    if (!wrong) return;
    // (all of it again: a cell kept from before could hold links to cells that are gone)
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) { ids_[y][x] = 0; links_[y][x] = 0; rel_[y][x] = 0; }
    for (int y = Game::H - 1; y >= 0; y--)
        for (int x = 0; x < Game::W; x++) {
            if (g.cell(x, y).type < 0 || ids_[y][x]) continue;
            const int id = nextId_++, type = g.cell(x, y).type;
            int group[4][2], n = 0;
            group[n][0] = x; group[n][1] = y; n++;
            ids_[y][x] = id;
            // from the bottom up, a square of four on a pair of columns first (the test fill's blobs), else the first
            // four reached
            auto freeOf = [&](int cx, int cy) { return cx < Game::W && cy >= 0 && !ids_[cy][cx] && g.samePiece(cx, cy, x, y); };
            if (x % 2 == 0 && freeOf(x + 1, y) && freeOf(x, y - 1) && freeOf(x + 1, y - 1))
                for (int k = 1; k < 4; k++) {
                    group[n][0] = x + (k & 1); group[n][1] = y - (k >> 1); n++;
                    ids_[y - (k >> 1)][x + (k & 1)] = id;
                }
            for (int i = 0; i < n && n < 4; i++)
                for (int d = 0; d < 4 && n < 4; d++) {
                    const int nx = group[i][0] + LDX[d], ny = group[i][1] + LDY[d];
                    if (nx < 0 || ny < 0 || nx >= Game::W || ny >= Game::H || ids_[ny][nx] || !g.samePiece(nx, ny, x, y)) continue;
                    ids_[ny][nx] = id;
                    group[n][0] = nx; group[n][1] = ny; n++;
                }
            int cells[4][2], pack[4];
            for (int i = 0; i < 4; i++) { cells[i][0] = group[i % n][0]; cells[i][1] = group[i % n][1]; }
            pieceLinks(cells, pack);
            for (int i = 0; i < n; i++) {
                const int cx = group[i][0], cy = group[i][1];
                links_[cy][cx] = (unsigned char)(pack[i] & 255);
                rel_[cy][cx] = (unsigned char)(pack[i] >> 8);
                pseed_[cy][cx] = pieceSeedOf(id);
            }
        }
}

void SmokeUniverse::buildBoard(const Game& g) {
    // The shadows the blocks cast on the glass, away from the lamp (drawn first, under every block).
    std::vector<Tile> blocks;
    fallN_ = 0;
    const vec3 lp = lampPos();
    auto shadowOff = [&](float x, float y) {
        vec2 d = v2(x - lp.x, y - lp.y);
        const float l = std::max(1e-3f, std::sqrt(d.x * d.x + d.y * d.y));
        return d * (0.2f / l);
    };
    // pack: the cell's links and place in its piece (+ BOARD_BIT on the board), ps its piece's seed (the block looks)
    auto block = [&](float x, float y, float s, const vec3& c, float alpha, float light, float age, bool shadow, int pack = 0,
                     float ps = 0.f) {
        if (shadow && blockStyle_ == 1) {
            // a prop's hard shadow on the glass: its column cast away from the lamp (the tile covers its whole length)
            const float h = propHeight(ps), lz = std::max(lp.z, h + 0.5f);
            vec2 d = v2(x - lp.x, y - lp.y);
            const float l = std::max(1e-3f, std::sqrt(d.x * d.x + d.y * d.y));
            const vec2 o = d * ((l + 0.75f) * h / (lz - h) / l);
            tile(x + 0.5f * o.x, y + 0.5f * o.y, 0.5f * s + 0.5f * std::fabs(o.x) + 0.05f, 0.5f * s + 0.5f * std::fabs(o.y) + 0.05f,
                 vec3(0.f), alpha, 3, s, h, x, y);
        } else if (shadow && blockStyle_ != 3 && blockStyle_ != 5) {
            const vec2 o = shadowOff(x, y);
            tile(x + o.x, y + o.y, 0.62f * s, 0.62f * s, vec3(0.f), alpha, 3, s);
        }
        blocks.push_back({{x, y, 0.5f * s, 0.5f * s}, {c.x, c.y, c.z, alpha}, {0.f, -1.f, 0.f, (float)pack}, {s, light, age, ps}});
    };
    auto cellPack = [&](int x, int y) { return links_[y][x] + 256 * rel_[y][x] + BOARD_BIT; };
    if (blockStyle_) syncIds(g);
    for (int y = Game::HIDDEN; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            const vec3 p = layout::cellPos((float)x, y - g.rowOffset(y));
            const float age = c.flash > 0.f ? (1.f - c.flash) * Game::LOCK_FX_SECONDS : -1.f;
            block(p.x, p.y, 1.f, cur_.piece[c.type], 1.f, 1.f, age, true, cellPack(x, y), pseed_[y][x]);
        }
    // Cleared blocks burning off into smoke; a topped-out stack going dark.
    for (const Dying& d : dying_) {
        const float t = d.t - d.delay;
        if (d.over) {
            const float k = smoothstepf(0.f, 0.7f, t);
            const float a = 1.f - smoothstepf(5.f, 8.f, d.t);
            block(d.x, d.y, 1.f, cur_.piece[d.type], a, lerpf(1.f, 0.1f, k), -1.f, true, d.pack, d.pseed);
            continue;
        }
        if (t < 0.f) {
            block(d.x, d.y, 1.f, cur_.piece[d.type], 1.f, 1.f, -1.f, true, d.pack, d.pseed);
            continue;
        }
        // the block turns to smoke: eaten from its edges inward by the noise, lifting a hair as it goes (its smoke is
        // drawn in buildFx)
        const float k = saturate(t / 0.42f);
        if (k >= 1.f) continue;
        const vec3 c = cur_.piece[d.type];
        blocks.push_back({{d.x, d.y + 0.08f * k, 0.5f, 0.5f}, {c.x, c.y, c.z, 1.f}, {2.f, -1.f, 0.f, (float)d.pack},
                          {1.f, k, d.seed * 7.f + d.x * 0.37f, d.pseed}});
    }
    // The falling piece and its ghost.
    if (g.hasPiece()) {
        const Piece& p = g.piece();
        int cells[4][2];
        g.pieceCells(p, cells);
        const vec3 col = cur_.piece[p.type];
        int pack[4];
        pieceLinks(cells, pack);
        const float ps = pieceSeedOf(serial_);
        Piece gp = p;
        gp.y = g.ghostY();
        if (gp.y > p.y) {
            int gc[4][2];
            g.pieceCells(gp, gc);
            for (int i = 0; i < 4; i++) {
                const int* c = gc[i];
                if (c[1] < Game::HIDDEN) continue;
                const vec3 w = layout::cellPos((float)c[0], (float)c[1]);
                blocks.push_back({{w.x, w.y, 0.5f, 0.5f}, {col.x, col.y, col.z, 0.9f}, {1.f, -1.f, 0.f, (float)pack[i]}, {1.f, 0.f, 0.f, ps}});
            }
        }
        const float dx = g.pieceVisualX() - p.x, dy = g.pieceVisualY() - p.y;
        for (int i = 0; i < 4; i++) {
            const int* c = cells[i];
            if (c[1] < Game::HIDDEN - 1) continue;
            const vec3 w = layout::cellPos(c[0] + dx, c[1] + dy);
            fall_[fallN_++] = vec3(w.x, w.y, propHeight(ps));
            block(w.x, w.y, 1.f, col, 1.f, 1.f, -1.f, true, pack[i] + BOARD_BIT, ps);
        }
    }
    // Previews.
    auto preview = [&](int type, vec2 center, float sc, float alpha, float ps) {
        if (type < 0) return;
        Piece p{type, 0, 0, 0};
        int cells[4][2], pack[4];
        g.pieceCells(p, cells);
        pieceLinks(cells, pack);
        float minx = 9, maxx = -9, miny = 9, maxy = -9;
        for (auto& c : cells) {
            minx = std::min(minx, (float)c[0]); maxx = std::max(maxx, (float)c[0]);
            miny = std::min(miny, (float)c[1]); maxy = std::max(maxy, (float)c[1]);
        }
        for (int i = 0; i < 4; i++) {
            const int* c = cells[i];
            const vec2 pos = v2(center.x + (c[0] - (minx + maxx) * 0.5f) * sc, center.y - (c[1] - (miny + maxy) * 0.5f) * sc);
            block(pos.x, pos.y, sc, cur_.piece[type], alpha, 1.f, -1.f, false, pack[i], ps);
        }
    };
    // (the next pieces with the seeds they will have once spawned)
    preview(g.holdType(), v2(layout::HOLD_CENTER.x, layout::HOLD_CENTER.y), layout::previewScale(0), g.holdUsed() ? 0.4f : 1.f,
            0.13f + 0.11f * std::max(0, g.holdType()));
    for (int i = 0; i < 3; i++) {
        const vec3 c = layout::nextCenter(i);
        if (g.next(i) >= 0) preview(g.next(i), v2(c.x, c.y), layout::previewScale(i), 1.f, pieceSeedOf(serial_ + 1 + i));
    }
    tiles_.insert(tiles_.end(), blocks.begin(), blocks.end());
}

void SmokeUniverse::buildFx() {
    sprites_.clear();
    blades_.clear();
    motes_.clear();
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    const float lightOn = lamp_;
    const float gain = cur_.gain * lightOn;
    wisps_.clear();
    // the smoke puffs, lit by the beam where they drift into it (all kicked up by the game: none in a break)
    for (const Puff& p : puffs_) {
        if (p.t < p.delay || bare_) continue;
        const float k = (p.t - p.delay) / p.life;
        const float r = p.r * (1.f + p.grow * (1.f - (1.f - k) * (1.f - k)));
        const float lit = spotAt(vec3(p.p.x, p.p.y, 0.6f));
        const float glow = std::max(p.kind == 1 ? std::max(lit, 0.55f) : lit, p.minGlow);
        const vec3 c = p.tint >= 0 ? cur_.piece[p.tint] * (0.25f + 0.9f * glow) * (0.4f + 0.6f * lightOn)
                                   : cur_.light * cur_.smoke * (0.12f + 1.1f * glow) * gain + cur_.fill * 2.f;
        float a = p.alpha * smoothstepf(0.f, 0.1f, k) * (1.f - smoothstepf(0.3f, 1.f, k));
        if (p.fall > 0.f) a = p.alpha * smoothstepf(0.f, 0.05f, k) * (1.f - smoothstepf(0.25f, 1.f, k)); // fades as it sags
        if (p.kind == 1) a = p.alpha * smoothstepf(0.f, 0.08f, k) * (1.f - smoothstepf(0.45f, 1.f, k));
        (p.kind == 1 ? blades_ : sprites_).push_back({{p.p.x, p.p.y, r, p.stretch}, {c.x, c.y, c.z, a},
                            {(float)p.kind, p.seed * 11.f, k, (p.seed - 0.5f) * 3.f}});
    }
    // cleared blocks turned to smoke: while a block erodes, its body streams up out of it as smoke of its own color, in
    // thin curling tendrils that rise fast, spread and thin out; one column per block, in a smoke field shared by the
    // row (the columns merge, the row rises as one sheet), lit by the beam
    for (const Dying& d : dying_) {
        if (d.over || bare_) continue;
        const float t = d.t - d.delay;
        if (t <= 0.f) continue;
        const float B = d.big;
        const float V = 3.6f * B;                // how fast the smoke streams up (board units per second)
        const float H = V * 1.5f;                // the column's height
        const float bottom = d.y - 1.f, top = d.y + H; // (the shader fades its foot out above the bottom)
        const float lit = spotAt(vec3(d.x, d.y + 1.5f, 0.6f));
        const float glow = std::max(lit, 0.4f);
        const vec3 pc = cur_.piece[d.type];
        const vec3 c = pc * (0.35f + 0.95f * glow) * (0.4f + 0.6f * lightOn);
        const float a = 0.44f / (0.6f + 0.4f * B) * (1.f - smoothstepf(0.6f, 1.45f, t)); // a quad: bigger, not denser
        wisps_.push_back({{d.x, 0.5f * (bottom + top), 1.6f, 0.5f * (top - bottom) / 1.6f}, {c.x, c.y, c.z, a},
                          {4.f, d.seed * 13.f, V, t}});
    }
    // a blade of light along each cleared row
    for (const Sweep& s : sweeps_) {
        if (s.t < 0.f || bare_) continue;
        const float k = s.t / 0.6f;
        const float a = std::sin(PI * saturate(k)) * 1.6f;
        const vec3 c = lerp(cur_.light, vec3(1.f), 0.5f) * (1.2f + gain);
        blades_.push_back({{s.dir * (-5.f + 10.f * smoothstepf(0.f, 0.7f, k)) * 0.3f, s.y, 5.6f, 0.5f}, {c.x, c.y, c.z, a}, {3.f, 0.f, k, 0.f}});
    }
    // dust motes, seen only where the beam is
    const float vis = (0.25f + 0.45f * wm + 0.5f * wp) * lightOn * (1.f - 0.5f * slow_);
    const float beat = beats_ + lastBeatPhase_;
    for (const Mote& m : moteList_) {
        if (!bare_ && std::fabs(m.p.x) < WELL_X + 0.3f && std::fabs(m.p.y) < WELL_Y + 0.3f) continue;
        const float lit = spotAt(m.p);
        if (lit < 0.02f) continue;
        const float tw = 0.55f + 0.45f * std::sin(m.phase * 3.1f + beat * 0.5f);
        const vec3 c = cur_.light * cur_.gain * lit * tw * vis * 2.2f;
        const float s = 0.05f + 0.06f * m.size;
        motes_.push_back({{m.p.x, m.p.y, s, 1.f}, {c.x, c.y, c.z, 1.f}, {2.f, 0.f, 0.f, 0.f}});
    }
}

// =====================================================================================================
// The HUD
// =====================================================================================================

// The panels under the HUD text (the text itself: hudLine, lettered by the host).
void SmokeUniverse::drawPanels(const std::vector<HudRect>& panels) {
    if (panels.empty()) return;
    std::vector<Vert> v;
    auto quad = [&](float x0, float y0, float x1, float y1, const vec3& c, float a) {
        const Vert q[6] = {{x0, y0, c.x, c.y, c.z, a}, {x1, y0, c.x, c.y, c.z, a}, {x1, y1, c.x, c.y, c.z, a},
                           {x0, y0, c.x, c.y, c.z, a}, {x1, y1, c.x, c.y, c.z, a}, {x0, y1, c.x, c.y, c.z, a}};
        v.insert(v.end(), q, q + 6);
    };
    for (const HudRect& r : panels) {
        const vec3 c = r.custom ? ugl::toLinear(r.color) : r.accent ? cur_.accent : cur_.panel * 0.6f;
        quad(r.x, r.y, r.x + r.w, r.y + r.h, c, r.accent || r.custom ? r.alpha : std::min(1.f, r.alpha * 1.1f));
    }
    glUseProgram(progShape_);
    set2f(progShape_, "uRes", (float)width_, (float)height_);
    glBindVertexArray(shapeVao_);
    glBindBuffer(GL_ARRAY_BUFFER, shapeVbo_);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vert), v.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)v.size());
}

// The HUD in SMOKE's typography, like a theatre programme: Yrsa Light Italic for the song, the section and the
// celebrations, Lato Light in small spaced capitals for the labels; each line on a soft pool of darkness (readable
// when the smoke drifts behind it), the light's color for the accents.
void SmokeUniverse::hudLine(const HudText& h, text::Line& out) {
    text::Font* serif = text::font(FONT_SERIF);
    text::Font* sans = text::font(FONT_SANS);
    const float s = height_ / 1080.f, base = h.scale * 12.f, alpha = saturate(h.alpha);
    const float br = smoothstepf(0.3f, 0.95f, bridge_.amount);
    // a scene color as the post shows it (its soft shoulder, none at the bridge), the bridge's ink taking over
    auto ink = [&](const vec3& c0) {
        const vec3 raw = lerp(c0, bridge_.ink, br);
        const float over = std::max(raw.x - 1.f, 0.f) + std::max(raw.y - 1.f, 0.f) + std::max(raw.z - 1.f, 0.f);
        const vec3 c = raw + vec3(over * 0.1f);
        const float K = 0.6f;
        auto tone = [&](float x) { return x < K ? x : K + (1.f - K) * (1.f - std::exp(-(x - K) / (1.f - K))); };
        return ugl::toSrgb(lerp(vec3(tone(c.x), tone(c.y), tone(c.z)), raw, saturate(bridge_.amount)));
    };
    const vec3 inkC = cur_.ink * 0.92f, dim = cur_.ink * 0.55f, accent = cur_.accent * 1.1f;
    float halo = 0.5f, bias = 0.05f;
    // a run: its size and letter spacing in pixels, moved down by dy
    auto put = [&](text::Font* f, const std::string& t, float size, float track, const vec3& c, float a, float dy = 0.f) {
        out.add(t, f, size, ink(c), track / size, saturate(a));
        out.dy = dy;
    };
    switch (h.role) {
    case HUD_UNIVERSE: {
        // "Smoke" in the italic serif, the light's name in small spaced capitals after it
        std::string name, var;
        text::splitUniverse(h.text, name, var);
        const float sz = base * 1.5f, vsz = base * 0.62f, a = 0.35f + h.alpha * 1.6f;
        put(serif, text::titleCase(name), sz, 0.f, inkC, a, -base * 0.12f);
        if (!var.empty()) {
            text::Span& v = out.add(var, sans, vsz, ink(accent), 0.42f, saturate(a));
            v.gap = (base * 0.8f) / vsz; // the gap
            v.dy = base * 0.4f + 0.59f * vsz - 0.568f * sz; // its own cap line, lower
        }
        break;
    }
    case HUD_SECTION: put(serif, text::titleCase(h.text), base * 1.4f, 0.f, accent, 0.2f + h.alpha * 1.9f); break;
    case HUD_TITLE: put(serif, h.text, base * 1.3f, 0.f, inkC, h.alpha * 1.3f, -base * 0.14f); break;
    case HUD_INFO: put(sans, text::upper(h.text), base * 0.66f, base * 0.32f, dim, alpha * 1.4f); bias = 0.06f; break;
    case HUD_LABEL: put(sans, h.text, base * 0.7f, base * 0.42f, dim, alpha * 1.3f); bias = 0.06f; break;
    case HUD_VALUE: put(sans, h.text, base * 1.12f, base * 0.06f, inkC, alpha); bias = 0.04f; break;
    case HUD_NOTICE: put(serif, h.text, base * 1.2f, 0.f, accent, alpha); bias = 0.04f; break;
    case HUD_KEY: put(sans, h.text, base * 0.85f, base * 0.1f, inkC, alpha); break;
    case HUD_TOAST: put(serif, text::titleCase(h.text), base * 1.55f, 0.f, inkC, alpha, -base * 0.15f); halo = 0.6f; break;
    case HUD_TOAST_SUB: put(sans, h.text, base * 0.8f, base * 0.3f, accent, alpha * 0.9f); break;
    case HUD_DIALOG:
        if (h.scale >= 3.5f * s) {
            put(serif, text::titleCase(h.text), base * 1.35f, 0.f, inkC, alpha, -base * 0.1f);
            halo = 0.6f;
        } else put(sans, h.text, base * 0.82f, base * 0.16f, h.accent ? accent : inkC, alpha);
        break;
    default: put(sans, h.text, base * 0.8f, base * 0.12f, h.accent ? accent : inkC, alpha); break;
    }
    // (the old field: 10 px of distance at 64 px, one unit of it 0.31 em; its halo from 0.1, squared; its wide
    // edge left the small letters a little heavier)
    text::Look& k = out.look;
    k.weight = bias * 0.31f + 0.2f / std::max(1.f, out.spans[0].size);
    k.halo = vec3(0.f);
    k.haloA = halo * (1.f - br);
    k.haloW = 0.125f;
    k.haloPow = 2.f;
    // the bright lines caught the bloom: a faint light of their own (the section's, in the light's color, more)
    const bool bright = h.role != HUD_INFO && h.role != HUD_LABEL;
    k.glow = out.spans[0].ink;
    k.glowA = (h.role == HUD_SECTION ? 0.3f : bright ? 0.12f : 0.f) * (1.f - br);
    k.glowW = 0.14f;
    // the opacities as they were, blended in the scene's linear light (a lighter veil than over sRGB)
    for (text::Span& sp : out.spans) sp.alpha = std::pow(saturate(sp.alpha), 1.f / 2.2f);
}

// =====================================================================================================
// Frame
// =====================================================================================================

// The well's flag of black glass (a break: none, the beam and the far wall run on through its place).
void SmokeUniverse::setWell(GLuint p) const {
    if (bare_) set4f(p, "uWell", 1e4f, 1e4f, 1e4f + 1.f, 1e4f + 1.f);
    else set4f(p, "uWell", -WELL_X, -WELL_Y, WELL_X, WELL_Y);
}

void SmokeUniverse::drawSmoke() {
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    const float thick = smoothstepf(0.0f, 0.85f, bridge_.amount);
    const float blast = blastT_ < 4.f ? smoothstepf(0.f, 0.25f, blastT_) * (1.f - smoothstepf(1.f, 4.f, blastT_)) : 0.f;
    const vec3 ax = lampAxis();
    const float lightOn = lamp_;
    // (the light never pulses with the beat or the kicks: the section sets it)
    const float gain = cur_.gain * (0.95f + 0.15f * wm + 0.5f * wp + 0.6f * swell_) *
                       lightOn * (1.f - 0.6f * thick) * organ_.lamp();

    glBindFramebuffer(GL_FRAMEBUFFER, smokeT_.fbo);
    glViewport(0, 0, smokeT_.w, smokeT_.h);
    glUseProgram(progSmoke_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_3D, volTex_);
    set1i(progSmoke_, "uVol", 0);
    set4f(progSmoke_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
    set3f(progSmoke_, "uLPos", lampPos());
    set3f(progSmoke_, "uLAxis", ax);
    set1f(progSmoke_, "uCone", cur_.cone * stageIris_ * (1.f + 0.08f * wm + 0.3f * wp + iris_ + 0.4f * thick));
    set3f(progSmoke_, "uLCol", cur_.light * cur_.smoke);
    set3f(progSmoke_, "uFill", cur_.fill * (0.3f + 1.2f * thick));
    set1f(progSmoke_, "uGain", gain);
    set1f(progSmoke_, "uHaze", 0.009f * cur_.haze * (1.f + 0.2f * wm + 0.4f * wp));
    set1f(progSmoke_, "uSmoke", 0.06f * cur_.smokeAmt * stageSmoke_ * (1.f + 1.6f * wm + 3.0f * wp));
    set1f(progSmoke_, "uWarp", 1.1f + 0.6f * bass_ + 0.4f * surge_);
    set1f(progSmoke_, "uCov", 0.56f - 0.04f * wm - 0.06f * wp);
    set1f(progSmoke_, "uExt", 1.0f);
    set1f(progSmoke_, "uShadowK", 1.6f);
    set3f(progSmoke_, "uFlow", flow_ + vec3(0.f, stageRise_, 0.f));
    set1f(progSmoke_, "uSwirl", swirl_);
    setWell(progSmoke_);
    set1f(progSmoke_, "uBlast", 2.f + 22.f * smoothstepf(0.f, 3.f, blastT_));
    set1f(progSmoke_, "uBlastA", blast * 0.9f);
    set1f(progSmoke_, "uThick", thick * 1.0f + overFog_ * 0.3f);
    set1f(progSmoke_, "uSeed", seedF_);
    glDisable(GL_BLEND);
    ugl::drawFullscreen();
}

void SmokeUniverse::render(const Frame& f, GLuint fbo) {
    const Game& game = f.game;
    const MusicState& music = f.music;
    const float dt = f.dt;
    bare_ = f.bare;
    if (!landed_.empty() && !bare_) landDust(game);
    {
        const Palette target = paletteOf(variant_);
        if (!palSet_) { pal_ = target; palSet_ = true; }
        else lerpPalette(pal_, target, 1.f - std::exp(-dt * 1.2f));
    }
    slow_ = approach(slow_, slowOn_ ? 1.f : 0.f, 1.2f, dt);
    cur_ = pal_;
    if (slow_ > 0.001f) lerpPalette(cur_, pinOf(pal_), smoothstepf(0.f, 1.f, slow_));
    dimT_ = approach(dimT_, f.paused ? 1.f : (f.dim ? 0.55f : 0.f), 3.f, dt);
    if (overT_ >= 0.f && !bare_) {
        if (!game.over()) overT_ = -1.f;
        else overT_ += dt;
    }
    // game over: the lamp dies (its filament cooling to orange), then the smoke rises
    over_ = overT_ >= 0.f ? smoothstepf(0.6f, 3.2f, overT_) * 0.85f : approach(over_, 0.f, 1.5f, dt);
    // the setup: the lamp warms up from its filament and the iris opens while the smoke rises in; the teardown: the
    // iris closes, the lamp cools back to its filament and dies, the smoke thinning out
    const float off = std::max(1.f - smoothstepf(0.05f, 0.75f, f.setup), smoothstepf(0.25f, 0.95f, f.teardown));
    lamp_ = (1.f - over_) * (1.f - off);
    stageIris_ = lerpf(0.3f, 1.f, 1.f - std::max(1.f - smoothstepf(0.2f, 0.9f, f.setup), smoothstepf(0.f, 0.8f, f.teardown)));
    stageSmoke_ = lerpf(0.15f, 1.f, smoothstepf(0.f, 0.85f, f.setup) * (1.f - 0.7f * smoothstepf(0.3f, 1.f, f.teardown)));
    stageRise_ = 2.5f * (1.f - smoothstepf(0.f, 0.95f, f.setup)) - 1.5f * smoothstepf(0.f, 1.f, f.teardown);
    const float cool = std::max(over_, off);
    if (cool > 0.001f) cur_.light = lerp(cur_.light, lin(0xff6a24), smoothstepf(0.f, 0.6f, cool));
    overFog_ = approach(overFog_, overT_ > 1.5f ? 0.55f : 0.f, overT_ >= 0.f ? 0.12f : 1.5f, dt);
    const float wdt = f.paused ? 0.f : dt * lerpf(1.f, 0.2f, slow_);
    // (a break's bare frame drawn beside the whole one passes no time: the whole one moves the smoke on, and must
    // see the beat's progress itself)
    if (!f.paused && !(bare_ && dt <= 0.f)) simulate(game, music, dt, wdt);
    const float world = 1.f - saturate(bridge_.amount);
    const float wm = smoothstepf(0.2f, 1.f, lv_), wp = smoothstepf(1.1f, 2.f, lv_);
    (void)wm;
    (void)wp;

    // ---- The smoke (reduced resolution).
    drawSmoke();

    // ---- Geometry.
    tiles_.clear();
    if (!bare_) buildBoard(game);
    buildFx();

    const vec3 lp = lampPos(), ax = lampAxis();
    const float cone = cur_.cone * stageIris_ * (1.f + 0.08f * wm + 0.3f * wp + iris_);
    const float lightOn = lamp_;

    // ---- The stage at full resolution.
    glBindFramebuffer(GL_FRAMEBUFFER, sceneT_.fbo);
    glViewport(0, 0, width_, height_);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    {
        glUseProgram(progComp_);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, smokeT_.tex);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, noiseTex_);
        set1i(progComp_, "uSmokeT", 0);
        set1i(progComp_, "uNoise", 1);
        set2f(progComp_, "uSmokeTexel", 1.f / smokeT_.w, 1.f / smokeT_.h);
        set4f(progComp_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
        set1f(progComp_, "uPx", px_);
        set1f(progComp_, "uTime", worldTime_);
        setWell(progComp_);
        set3f(progComp_, "uLPos", lp);
        set3f(progComp_, "uLAxis", ax);
        set1f(progComp_, "uCone", cone);
        set3f(progComp_, "uPanel", cur_.panel);
        set3f(progComp_, "uRim", cur_.rim * lightOn);
        set3f(progComp_, "uFill", cur_.fill);
        set3f(progComp_, "uLCol", cur_.light);
        set3f(progComp_, "uWallCol", cur_.smoke);
        set1f(progComp_, "uGain", cur_.gain * lightOn * (0.8f + 0.4f * wp + 0.5f * swell_));
        set1f(progComp_, "uWall", 0.05f);
        set1f(progComp_, "uPanelAlpha", 0.96f);
        set1f(progComp_, "uOverFog", overFog_);
        set3f(progComp_, "uMist", cur_.fill * 1.5f + cur_.light * 0.01f);
        set1f(progComp_, "uBridge", saturate(bridge_.amount));
        set3f(progComp_, "uBridgeCol", bridge_.color);
        set1f(progComp_, "uWorld", world);
        ugl::drawFullscreen();
        glActiveTexture(GL_TEXTURE0);
    }
    {
        smoke_organ::Look l;
        for (int i = 0; i < 7; i++) l.piece[i] = cur_.piece[i];
        l.on = lightOn * (1.f - smoothstepf(0.f, 0.85f, bridge_.amount));
        l.viewC = viewC_; l.viewH = viewH_; l.eye = camDist_;
        l.well = bare_ ? vec4(1e4f, 1e4f, 1e4f + 1.f, 1e4f + 1.f) : vec4(-WELL_X, -WELL_Y, WELL_X, WELL_Y);
        l.seed = seedF_;
        organ_.draw(l, game, bare_, volTex_, sceneT_.fbo, width_, height_);
    }
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    auto drawSprites = [&](const std::vector<Sprite>& v) {
        if (v.empty()) return;
        glUseProgram(progSprite_);
        glBindTexture(GL_TEXTURE_2D, noiseTex_);
        set1i(progSprite_, "uNoise", 0);
        setMat(progSprite_, "uVP", vp_);
        set1f(progSprite_, "uBridge", saturate(bridge_.amount));
        glBindVertexArray(spriteVao_);
        glBindBuffer(GL_ARRAY_BUFFER, spriteVbo_);
        glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Sprite), v.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)v.size());
    };
    drawSprites(motes_);
    drawSprites(sprites_); // the smoke behind the blocks
    drawSprites(wisps_);   // cleared blocks turned to smoke: seen where they erode, never over the stack
    if (!tiles_.empty()) {
        glUseProgram(progTile_);
        glBindTexture(GL_TEXTURE_2D, noiseTex_);
        set1i(progTile_, "uNoise", 0);
        setMat(progTile_, "uVP", vp_);
        set1f(progTile_, "uPx", px_);
        set3f(progTile_, "uLPos", lp);
        set3f(progTile_, "uLAxis", ax);
        set1f(progTile_, "uCone", cone * 1.15f);
        // the blocks take a touch of the lamp's color, normalized so the colors stay true
        auto tint = [](const vec3& c, float sat) {
            const float m = std::max(1e-3f, std::max(c.x, std::max(c.y, c.z)));
            return lerp(vec3(1.f), c / m, sat);
        };
        const float keyOn = lerpf(0.25f, 1.f, lightOn);
        set3f(progTile_, "uTint", tint(cur_.light, 0.18f) * 1.05f);
        set3f(progTile_, "uKey", lerp(cur_.light, vec3(1.f), 0.45f));
        set1f(progTile_, "uKeyGain", keyOn);
        set3f(progTile_, "uFill", cur_.fill);
        set1f(progTile_, "uSlow", slow_);
        set1f(progTile_, "uBridge", saturate(bridge_.amount));
        set3f(progTile_, "uBridgeInk", bridge_.ink);
        set1i(progTile_, "uBlock", blockStyle_);
        // (the samplers on their own units even unused: a 3D and a 2D one on the same unit fail the draw)
        set1i(progTile_, "uSmokeT", 1);
        set1i(progTile_, "uOcc", 2);
        set1i(progTile_, "uVol", 3);
        if (blockStyle_) {
            set1f(progTile_, "uTime", worldTime_);
            set1f(progTile_, "uConeTrue", cone);
            set1f(progTile_, "uLampOn", lightOn);
            set3f(progTile_, "uEye", vec3(viewC_.x, viewC_.y, camDist_));
            set4f(progTile_, "uView", viewC_.x, viewC_.y, viewH_.x, viewH_.y);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, smokeT_.tex);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, occTex_);
            if (blockStyle_ == 1) {
                // the stack's heights, for the shadows the props cast on each other
                unsigned char occ[Game::H][Game::W];
                for (int y = 0; y < Game::H; y++)
                    for (int x = 0; x < Game::W; x++)
                        occ[y][x] = game.cell(x, y).type >= 0 && !bare_ ? (unsigned char)std::lround(propHeight(pseed_[y][x]) * 255.f) : 0;
                glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, Game::W, Game::H, GL_RED, GL_UNSIGNED_BYTE, occ);
                glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
                float fl[12] = {};
                for (int i = 0; i < fallN_; i++) { fl[i * 3] = fall_[i].x; fl[i * 3 + 1] = fall_[i].y; fl[i * 3 + 2] = fall_[i].z; }
                glUniform3fv(glGetUniformLocation(progTile_, "uFall"), 4, fl);
                set1i(progTile_, "uFallN", bare_ ? 0 : fallN_);
            }
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_3D, volTex_);
            glActiveTexture(GL_TEXTURE0);
        }
        glBindVertexArray(tileVao_);
        glBindBuffer(GL_ARRAY_BUFFER, tileVbo_);
        glBufferData(GL_ARRAY_BUFFER, tiles_.size() * sizeof(Tile), tiles_.data(), GL_STREAM_DRAW);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)tiles_.size());
    }
    drawSprites(blades_);
    drawPanels(f.panels);
    glDisable(GL_BLEND);

    // ---- Bloom: the beam's core, the rims, the blades of light.
    glUseProgram(progDown_);
    set1i(progDown_, "uTex", 0);
    glActiveTexture(GL_TEXTURE0);
    GLuint src = sceneT_.tex;
    int sw = width_, sh = height_;
    for (int i = 0; i < BLOOM_MIPS; i++) {
        bloomT_[i].bind();
        glBindTexture(GL_TEXTURE_2D, src);
        set2f(progDown_, "uTexel", 0.5f / sw, 0.5f / sh);
        set1f(progDown_, "uThreshold", i == 0 ? 0.7f : 0.f);
        ugl::drawFullscreen();
        src = bloomT_[i].tex;
        sw = bloomT_[i].w;
        sh = bloomT_[i].h;
    }
    glUseProgram(progUp_);
    set1i(progUp_, "uTex", 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    for (int i = BLOOM_MIPS - 1; i > 0; i--) {
        bloomT_[i - 1].bind();
        glBindTexture(GL_TEXTURE_2D, bloomT_[i].tex);
        set2f(progUp_, "uTexel", 1.f / bloomT_[i].w, 1.f / bloomT_[i].h);
        ugl::drawFullscreen();
    }
    glDisable(GL_BLEND);

    // ---- Post.
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(progPost_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, sceneT_.tex);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bloomT_[0].tex);
    glActiveTexture(GL_TEXTURE0);
    set1i(progPost_, "uScene", 0);
    set1i(progPost_, "uBloom", 1);
    set2f(progPost_, "uRes", (float)width_, (float)height_);
    set1f(progPost_, "uTime", (float)f.time);
    set1f(progPost_, "uFade", saturate(f.fade));
    set1f(progPost_, "uDim", dimT_);
    set1f(progPost_, "uBridge", saturate(bridge_.amount));
    set1f(progPost_, "uBloomAmt", 0.5f * world);
    set1f(progPost_, "uExposure", 1.f);
    set1f(progPost_, "uGrain", 0.018f);
    set3f(progPost_, "uToe", cur_.fill * 0.0f);
    ugl::drawFullscreen();
}

// =====================================================================================================
// Registry
// =====================================================================================================

const UniverseEntry& universe_smoke() {
    static const UniverseEntry e{
        "SMOKE", "a dark stage, slow smoke and one hard spotlight", [] { return std::unique_ptr<Universe>(new SmokeUniverse()); },
        // Dark, heavy songs suit the stage best (bass in the mix, a dark timbre, slow or mid tempo); everything still plays.
        [](const SongLook& l) {
            return 0.6f + 0.35f * l.bassWeight + 0.3f * (1.f - l.brightness) + 0.15f * (1.f - smoothstepf(110.f, 160.f, l.bpm));
        },
        [] {
            std::vector<std::string> v;
            for (const VariantDef& x : VARIANTS) v.push_back(x.name);
            return v;
        }()};
    return e;
}
