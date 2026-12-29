// The menu's flat nebula (menulook.hpp), under its stars and behind its planet: one great soft fold across the picture, from
// a corner to the opposite one, as wide as half of it: a smooth field cut into four plain tones close to the ground's, by
// long contours that run from edge to edge and move so slowly that one hardly sees it, a hundredth of the screen in half a
// minute. It fades on the way to the Voyage's galaxy.
// The field is worked out once, in a small texture: the fold at rest, how far along it is and two ways it can change; the
// shader adds these with weights that turn slowly, each at a pace of its own: one fetch a pixel, no loop.
#include <algorithm>
#include <cmath>
#include <vector>

#include "menulook.hpp"
#include "layout.hpp"

namespace {
const char* NEBULA_FS = R"(#version 330 core
out vec4 o;
uniform sampler2D uField;      // the fold at rest (r), how far along it is, for its colour (g), two ways it changes (b, a)
uniform vec4 uView;            // the texture's place of a pixel (from the top left): xy + p * zw
uniform vec2 uTurn;            // the changes' weights
uniform vec3 uGround, uA, uB;  // the ground, the tones' way from it on the left, on the right
uniform float uH, uStrong;     // the frame's height, how far its tones go from the ground
void main() {
    vec4 t = texture(uField, uView.xy + vec2(gl_FragCoord.x, uH - gl_FragCoord.y) * uView.zw);
    float f = t.r + dot(t.ba, uTurn), up = 0.0;
    float slope = max(length(vec2(dFdx(f), dFdy(f))), 1e-6);
    // (the contours, each smooth over a pixel)
    for (int i = 0; i < 4; i++) up += (0.7 + 0.2 * float(i)) * clamp((f + 0.92 - 0.225 * float(i)) / slope + 0.5, 0.0, 1.0);
    vec3 tint = mix(uA, uB, smoothstep(0.0, 1.0, t.g));
    float n = fract(52.9829189 * fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715)))); // (no steps along it)
    o = vec4(uGround + tint * up * uStrong + (n - 0.5) / 255.0 * step(0.001, up), 1.0);
}
)";

// ---- the field, on a plane: -1 .. 1 across the frame on the title, both ways
constexpr float REACH = 1.75f; // (what the texture holds of the plane: the camera goes about)
constexpr int LONG = 168, SHORT = 112, FINER = 4; // (worked out on so many points, then finer between them, as a smooth curve)

float lattice(int x, int y, float dx, float dy, uint32_t seed) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + seed * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    const float a = (float)((h ^ (h >> 16)) & 0xffffu) / 65536.f * TAU;
    return std::cos(a) * dx + std::sin(a) * dy;
}
float noise(float x, float y, uint32_t seed) { // -0.7 .. 0.7, its slope and its bend continuous
    const float fx = std::floor(x), fy = std::floor(y), u = x - fx, w = y - fy;
    const int i = (int)fx, j = (int)fy;
    const auto s = [](float t) { return t * t * t * (t * (t * 6.f - 15.f) + 10.f); };
    return lerpf(lerpf(lattice(i, j, u, w, seed), lattice(i + 1, j, u - 1, w, seed), s(u)),
                 lerpf(lattice(i, j + 1, u, w - 1, seed), lattice(i + 1, j + 1, u - 1, w - 1, seed), s(u)), s(w));
}

} // namespace

void MenuLook::nebulaField() {
    if (!nebulaTex_) glGenTextures(1, &nebulaTex_);
    const int up = v.portrait ? 1 : 0, w = up ? SHORT : LONG, h = up ? LONG : SHORT;
    const float ax = up ? 1.f : 16.f / 9.f, ay = up ? 16.f / 9.f : 1.f; // (as large both ways: halves of the frame's short side)
    // its crest, a slightly bent line through the planet: y = c + b x + a x x; how wide it is above it and below
    const float c = up ? -0.90f : -0.34f, b = up ? 1.25f : 0.42f, a = up ? 0.42f : 0.045f, above = up ? 0.95f : 1.05f, below = up ? 0.75f : 0.80f;
    std::vector<float> px((size_t)(w * h) * 4);
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            const float x = (((float)i + 0.5f) / (float)w * 2.f - 1.f) * REACH * ax, y = (((float)j + 0.5f) / (float)h * 2.f - 1.f) * REACH * ay;
            const float X = std::clamp(x, -2.4f, 2.4f), d = (y - c - b * X - a * X * X) / std::hypot(1.f, b + 2.f * a * X);
            const float side = lerpf(above, below, smoothstepf(-0.35f, 0.35f, d)), u = d / (side * (1.f + 0.30f * noise(x * 0.55f + 3.1f, y * 0.55f, 21)));
            float* t = &px[(size_t)(j * w + i) * 4];
            t[0] = 0.15f - std::sqrt(u * u + 0.0225f) + 0.16f * noise(x * 0.62f + 7.3f, y * 0.62f + 2.9f, 22); // (0 on the crest, 1 lower at its edges)
            t[1] = 0.5f + 0.42f * x / ax + (up ? 0.15f * y : 0.f);
            t[2] = noise(x * 0.7f + 1.7f, y * 0.7f + 5.3f, 23);
            t[3] = noise(x * 0.7f + 4.1f, y * 0.7f + 8.9f, 24);
        }
    // finer, by a cubic B-spline, across then down: contours without corners however large the frame
    const auto finer = [](const std::vector<float>& from, int n, int rows, bool down) { // (lines of n points)
        std::vector<float> to(from.size() * FINER);
        const size_t step = down ? (size_t)rows * 4 : 4, line = down ? 4 : (size_t)n * 4, wide = down ? 4 : line * FINER;
        for (int i = 0; i < n * FINER; i++) {
            const float at = ((float)i + 0.5f) / (float)FINER - 0.5f, u = at - std::floor(at), c = 1.f - u;
            const float k[4] = {c * c * c / 6.f, (4.f - 6.f * u * u + 3.f * u * u * u) / 6.f, (4.f - 6.f * c * c + 3.f * c * c * c) / 6.f, u * u * u / 6.f};
            size_t p[4];
            for (int j = 0; j < 4; j++) p[j] = (size_t)std::clamp((int)std::floor(at) - 1 + j, 0, n - 1) * step;
            for (int r = 0; r < rows; r++)
                for (size_t q = 0; q < 4; q++) {
                    const float* f = &from[(size_t)r * line + q];
                    to[(size_t)r * wide + (size_t)i * step + q] = k[0] * f[p[0]] + k[1] * f[p[1]] + k[2] * f[p[2]] + k[3] * f[p[3]];
                }
        }
        return to;
    };
    px = finer(finer(px, w, h, false), h, w * FINER, true);
    glBindTexture(GL_TEXTURE_2D, nebulaTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w * FINER, h * FINER, 0, GL_RGBA, GL_FLOAT, px.data());
    for (GLenum e : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, e, GL_LINEAR);
    for (GLenum e : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, e, GL_CLAMP_TO_EDGE);
    nebulaUp_ = up;
}

void MenuLook::nebula() {
    const float gone = there(Menu::CAMPAIGN);
    if (gone >= 1.f) return; // (the galaxy has its screen to itself)
    p.beginCustom();
    if (!nebulaP_) nebulaP_ = ugl::program(ugl::FULLSCREEN_VS, NEBULA_FS, "menu nebula");
    glActiveTexture(GL_TEXTURE0);
    if (nebulaUp_ != (v.portrait ? 1 : 0)) nebulaField();
    // far behind the planet: the camera's travel moves it less
    const Pose home = rest(Menu::TITLE), &at = cam_.now;
    const float far = 0.24f, z = std::pow(at.s / home.s, 0.22f), mx = at.x - home.x + 12.f * drift_, my = at.y - home.y;
    const float cy = home.y - (v.portrait ? 0.24f * layout::areaH(1.f) : 0.3194f) * VH; // (its place goes with the logo's)
    const float sx = 1.f / (across() * REACH * z), sy = 1.f / (VH * REACH * z * U); // (the texture's, for a pixel)
    const float lists = 1.f - there(Menu::TITLE); // (it slides aside from the lists of the other screens; the title's stand beside its crest)
    glUseProgram(nebulaP_);
    ugl::set1i(nebulaP_, "uField", 0);
    ugl::set4f(nebulaP_, "uView", 0.5f - (0.5f * across() + (far * mx + (v.portrait ? 330.f : 170.f) * lists) * U) * sx, 0.5f - (VH * 0.5f + cy + far * my - (v.portrait ? 330.f : 270.f) * lists) * U * sy, sx, sy);
    const auto turn = [&](float seconds, float from) { return 0.17f * std::sin(v.t * TAU / seconds + from); };
    ugl::set2f(nebulaP_, "uTurn", turn(83.f, 0.3f), turn(107.f, 1.9f));
    ugl::set1f(nebulaP_, "uStrong", 0.62f * lerpf(1.f, 0.75f, lists) * (1.f - gone)); // (calmer yet there)
    ugl::set3f(nebulaP_, "uGround", lerp(vec3(0.0196f, 0.0157f, 0.0510f), vec3(0.9647f, 0.9608f, 0.9843f), menuLight));
    ugl::set3f(nebulaP_, "uA", lerp(vec3(0.018f, 0.020f, 0.050f), vec3(-0.056f, -0.050f, -0.006f), menuLight)); // (blue violet, to plum; on the light one a pale blue, to a pale pink)
    ugl::set3f(nebulaP_, "uB", lerp(vec3(0.040f, 0.012f, 0.036f), vec3(-0.018f, -0.058f, -0.020f), menuLight));
    ugl::set1f(nebulaP_, "uH", std::round(VH * U));
    glBindTexture(GL_TEXTURE_2D, nebulaTex_);
    ugl::drawFullscreen();
    p.endCustom();
}
