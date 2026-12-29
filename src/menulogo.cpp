// The game's logo (menulook.hpp): a banded blue planet, flat, and four pieces of the game going slowly round it and turning a
// little on themselves, two short pointed lines of its colour behind each. Everything stands apart: a gap round what is in
// front of something else, through which the menu's ground shows, and darker lines between the blocks of a piece. Modelled in
// 3D and seen straight on from a little above; all of it a function of the time alone.
// Nothing in it is guessed from pixels: a piece is its few visible faces, laid flat on the CPU (parallelograms, each knowing
// what its edges meet), and one pass on the screen works out the distances to them: every edge, gap and line is exact and
// smooth at any size and any moment.
#include <algorithm>
#include <cmath>

#include "menulook.hpp"

namespace {
// (units, at scale 1; the shader has some of these too)
constexpr float GLOBE = 158.f, WAY = 272.f, REACH = 345.f; // the planet; the pieces' way round it; all of it
constexpr float CELL = 37.f;                               // a block of a piece
constexpr float TILT = -0.28f, LEAN = 0.34f;               // turned in the picture; how much of the way's top is seen (radians)
constexpr float SPEED = 0.24f, SPIN = 0.30f;               // radians a second: round the planet; round themselves
constexpr float TRAIL = 1.1f;                              // how far behind a piece its lines go (radians)
constexpr float LINE = 6.f;                                // the lines between a piece's blocks
constexpr int FACES = 12;                                  // the most a piece shows

const char* LOGO_FS = R"(#version 330 core
out vec4 o;
uniform vec4 uAt;                      // a point's place: units from the middle, xy + p * zw (y down)
uniform vec4 uView;                    // cos, sin of the tilt, cos, sin of the lean
uniform vec4 uAxes[8];                 // each piece: half a block's three sides as seen (along, up; away, free)
uniform vec4 uFace[48];                // its faces, the nearest blocks' first: the middle, which one (0 up, 1 away, 2 along), its block's rank
uniform vec4 uEdge[48];                // what each of a face's sides meets (+a, -a, +b, -b): the line's half width there; < 0: its block ends there, the line's if another goes on behind
uniform vec4 uGo[4];                   // each piece: its place on the way (an angle), its lines' length, its share of full size, its faces
uniform vec4 uPiece[4];                // each piece: its middle, its depth, how far it reaches
uniform vec2 uCome;                    // the planet: its radius, how much of it
const float TAU = 6.2831853, WAY = 272.0, GAP = 10.0, LINE = 6.0; // (GAP: round what is in front)
float px;                              // a pixel, in units
vec3 toneOf(int i) { return i == 0 ? vec3(1.0, 0.72, 0.05) : i == 1 ? vec3(1.0, 0.30, 0.60) : i == 2 ? vec3(0.02, 0.76, 0.52) : vec3(0.68, 0.38, 1.0); }
float cover(float d) { return clamp(0.5 - d / px, 0.0, 1.0); } // (d: the distance to an edge, < 0 inside)
float cross2(vec2 a, vec2 b) { return a.x * b.y - a.y * b.x; }
float segment(vec2 p, vec2 a, vec2 b) { vec2 d = b - a, q = p - a; return length(q - d * clamp(dot(q, d) / max(dot(d, d), 1e-6), 0.0, 1.0)); }
void sides(int i, int f, out vec2 a, out vec2 b) {
    int w = int(uFace[f].z);
    vec2 x = uAxes[i * 2].xy, y = uAxes[i * 2].zw, z = uAxes[i * 2 + 1].xy;
    if (w == 0) { a = x; b = z; } else if (w == 1) { a = x; b = y; } else { a = y; b = z; }
}
// a piece at p: x the distance to it (outside; 0 within), y how much of the pixel it covers, z how much of that a line does
vec3 pieceAt(int i, vec2 p) {
    int n0 = i * 12, n = int(uGo[i].w + 0.5), front = -1;
    float away = 1e3, all = 0.0, near = 1e3;
    for (int k = 0; k < n; k++) {
        int f = n0 + k;
        vec2 a, b, q = p - uFace[f].xy;
        sides(i, f, a, b);
        float det = cross2(a, b), size = abs(det);
        if (size < 1e-4) continue;
        vec2 uv = vec2(cross2(q, b), cross2(a, q)) / det; // (-1 .. 1 across it)
        float in_ = min((1.0 - abs(uv.x)) * size / length(b), (1.0 - abs(uv.y)) * size / length(a)), d = -in_;
        if (in_ < 0.0) d = min(min(segment(q, a - b, a + b), segment(q, -a - b, b - a)), min(segment(q, b - a, a + b), segment(q, -a - b, a - b)));
        all += cover(d);
        away = min(away, max(d, 0.0));
        // the one seen there: the first it is in, else (on the piece's very edge) the nearest
        if (in_ >= 0.0 ? near > 0.0 : d < near) { front = f; near = in_ >= 0.0 ? 0.0 : d; }
    }
    if (front < 0 || all <= 0.0) return vec3(away, 0.0, 0.0);
    float line = 0.0, rank = uFace[front].w;
    for (int k = 0; k < n; k++) {
        int f = n0 + k;
        if (uFace[f].w > rank) break; // (behind it)
        bool own = f == front;
        if (!own && uFace[f].w == rank) continue;
        vec2 a, b, q = p - uFace[f].xy;
        sides(i, f, a, b);
        for (int e = 0; e < 4; e++) {
            float w = uEdge[f][e];
            if (w == 0.0 || (w > 0.0 && !own)) continue;
            vec2 u = e < 2 ? (e == 0 ? a : -a) : (e == 2 ? b : -b), v = e < 2 ? b : a; // the side's middle, half of it
            float d = segment(q, u - v, u + v);
            if (w < 0.0) {
                float edge = d;
                if (own) {
                    // (on the front one, only the share of the pixel its edge leaves to a block behind)
                    if (d > 0.5 * px) continue;
                    vec2 m = normalize(vec2(v.y, -v.x));
                    vec2 beyond = p + (dot(m, u) < 0.0 ? -m : m) * (d + 0.5 * px);
                    bool more = false;
                    for (int j = k + 1; j < n && !more; j++) {
                        int g = n0 + j;
                        if (uFace[g].w <= uFace[f].w) continue;
                        vec2 c, h, r = beyond - uFace[g].xy;
                        sides(i, g, c, h);
                        vec2 at = vec2(cross2(r, h), cross2(c, r)) / max(abs(cross2(c, h)), 1e-4);
                        more = max(abs(at.x), abs(at.y)) < 1.0;
                    }
                    if (more) line = max(line, min(cover(edge), -4.0 * w / px));
                    continue;
                }
                // a side its block ends at, before another of the piece's: the line is all on the one behind, the front one whole.
                // It turns the corner only where that block's outline does
                float along = dot(q - u, v) / dot(v, v), past = (abs(along) - 1.0) * length(v);
                int at = e < 2 ? (along > 0.0 ? 2 : 3) : (along > 0.0 ? 0 : 1);
                if (uEdge[f][at] >= 0.0) d = max(d, past - 2.0 * w); // (past the end: none; -2w: the width taken off below)
                w *= -2.0;
                line = max(line, min(min(cover(d - w), 2.0 * w / px), 0.5 + edge / px));
                continue;
            }
            line = max(line, min(cover(d - w), 2.0 * w / px));
        }
    }
    return vec3(away, min(all, 1.0), line);
}
void main() {
    vec2 q = uAt.xy + gl_FragCoord.xy * uAt.zw, p = vec2(q.x * uView.x + q.y * uView.y, q.y * uView.x - q.x * uView.y);
    px = abs(uAt.w);
    float ring = length(q) - uCome.x;  // to the planet's edge
    // the pieces; how far the nearest is, in gaps: behind the planet, before it
    vec4 under = vec4(0.0), over = vec4(0.0);
    float clear = 1.0, clearAll = 1.0; // what the pieces before it, and all of them, leave to the rest
    for (int i = 0; i < 4; i++) {      // (the nearest first)
        float gap = GAP * uGo[i].z;
        if (uGo[i].z <= 0.0 || length(p - uPiece[i].xy) > uPiece[i].w + gap + px) continue;
        vec3 s = pieceAt(i, p);
        bool before = uPiece[i].z > 0.0;
        float a = s.y * clearAll * (before ? 1.0 : cover(0.6 * GAP * uCome.y - ring));
        vec3 c = toneOf(int(uAxes[i * 2 + 1].z + 0.5)) * mix(vec3(1.0), vec3(0.50, 0.40, 0.55), s.z);
        if (before) over += vec4(c, 1.0) * a; else under += vec4(c, 1.0) * a;
        float left = cover(gap - s.x);
        clearAll *= left;
        if (before) clear *= left;
    }
    // the planet and its bands (they go round its own upright)
    float R = uCome.x, z = sqrt(max(R * R - dot(q, q), 0.0));
    float l = 0.13 + (p.y * uView.z - uView.w * z) / R, soft = max(fwidth(l), 1e-4);
    float band = clamp(0.5 - max(-(0.13 - abs(l + 0.30)), -1.0) / soft, 0.0, 1.0);
    band = max(band, max(clamp(0.5 + (0.075 - abs(l - 0.12)) / soft, 0.0, 1.0), clamp(0.5 + (0.12 - abs(l - 0.55)) / soft, 0.0, 1.0)));
    vec4 globe = vec4(mix(vec3(0.18, 0.30, 1.0), vec3(0.47, 0.62, 1.0), band), 1.0) * (cover(ring) * uCome.y * clear);
    // the pieces' lines, in the way's plane, always under the pieces: pointed, fading over what is behind
    float t = p.y * uView.z / uView.w;
    vec2 e = vec2(p.x, p.y * uView.w + uView.z * t);
    float r = length(e), an = atan(e.y, e.x);
    float across = length(vec2(e.x, e.y * uView.w)) / max(r, 1e-3); // (how the ring's width is seen there)
    bool before = t > 0.0;
    vec4 trails = vec4(0.0);
    if (abs(r - WAY) < 32.0)
        for (int i = 0; i < 4; i++) {
            float d = fract((uGo[i].x - an) / TAU) * TAU, k = 1.0 - d / max(uGo[i].y, 1e-3);
            if (k <= 0.0) continue;
            float a = smoothstep(0.0, 0.72, k) * cover((abs(abs(r - WAY) - 17.0) - 12.5 * pow(k, 0.75)) * across);
            trails = vec4(toneOf(int(uAxes[i * 2 + 1].z + 0.5)), 1.0) * a + trails * (1.0 - a);
        }
    trails *= clearAll * (before ? 1.0 : cover(0.6 * GAP * uCome.y - ring));
    vec4 c = before ? trails + globe * (1.0 - trails.a) : globe + trails * (1.0 - globe.a);
    o = under + over + c;
}
)";
} // namespace

void MenuLook::makeLogo() {
    if (logoP_) return;
    p.beginCustom();
    logoP_ = ugl::program(ugl::FULLSCREEN_VS, LOGO_FS, "menu logo");
    p.endCustom();
}

// At (cx, cy) pixels: `opening`, the seconds since it began to come up (the planet, then the pieces with their lines).
void MenuLook::logo(float cx, float cy, float s, float opening) {
    const float k = s * U; // (pixels to a unit)
    const int W = (int)std::round(VW * U), H = (int)std::round(VH * U);
    // the box round it, on the screen
    const int x0 = std::max(0, (int)std::floor(cx - REACH * k)), x1 = std::min(W, (int)std::ceil(cx + REACH * k));
    const int y0 = std::max(0, (int)std::floor(cy - 0.68f * REACH * k)), y1 = std::min(H, (int)std::ceil(cy + 0.68f * REACH * k));
    if (x1 - x0 < 2 || y1 - y0 < 2) return;
    makeLogo();
    const float come = ss(0.5f, 1.7f, opening);
    // as seen: across, down the picture (before its tilt), toward us
    const float cl = std::cos(LEAN), sl = std::sin(LEAN);
    const vec3 V(0.f, cl, sl), DOWN(0.f, sl, -cl);
    auto flat = [&](const vec3& w) { return vec2{w.x, dot(w, DOWN)}; };
    static const vec2 BLOCKS[4][4] = {{{-1, -0.4f}, {0, -0.4f}, {1, -0.4f}, {0, 0.6f}}, {{-1, -0.4f}, {0, -0.4f}, {1, -0.4f}, {1, 0.6f}},
                                      {{-0.5f, -0.5f}, {0.5f, -0.5f}, {-0.5f, 0.5f}, {0.5f, 0.5f}}, {{-1, -0.5f}, {0, -0.5f}, {0, 0.5f}, {1, 0.5f}}}; // T, L, O, S
    struct Seen { float axes[8], face[FACES][4], edge[FACES][4], go[4], at[4]; } seen[4] = {};
    for (int i = 0; i < 4; i++) { // T, S, L, O one after the other on the way
        static const float TURN[4] = {0.f, 2.f, 3.f, 1.f};
        Seen& q = seen[i];
        const float after = TURN[i], grow = ss(1.5f + 0.3f * after, 2.7f + 0.3f * after, opening);
        const float a = v.t * SPEED + after * TAU / 4.f + 0.9f;
        // it turns slowly on itself, and nods a little
        const float turn = a + v.t * SPIN + (float)i * 1.3f, nod = 0.22f * std::sin(v.t * 0.45f + (float)i * 2.1f), cn = std::cos(nod), sn = std::sin(nod);
        const vec3 out(std::cos(turn), std::sin(turn), 0.f), z(0.f, 0.f, 1.f), at(std::cos(a) * WAY, std::sin(a) * WAY, 0.f);
        const vec3 m[3] = {z * cn + out * sn, out * cn - z * sn, vec3(std::sin(turn), -std::cos(turn), 0.f)}; // up, away, along
        const float s1 = CELL * grow, h = 0.5f * s1;
        const vec2 x = flat(m[2] * h), y = flat(m[0] * h), d = flat(m[1] * h), mid = flat(at);
        const float axes[8] = {x.x, x.y, y.x, y.y, d.x, d.y, (float)i, 0.f};
        std::copy(axes, axes + 8, q.axes);
        q.at[0] = mid.x; q.at[1] = mid.y; q.at[2] = dot(at, V); q.at[3] = 2.7f * s1;
        q.go[0] = std::fmod(a, TAU);
        q.go[1] = TRAIL * ss(1.7f + 0.3f * after, 3.6f + 0.3f * after, opening) * (grow > 0.f ? 1.f : 0.f);
        q.go[2] = grow;
        // the blocks, the nearest first; of each, the faces turned to us with nothing against them
        auto has = [&](const vec2& b, int gx, int gy) { // is there a block that many along, up from b
            for (const vec2& c : BLOCKS[i]) if (std::fabs(c.x - b.x - (float)gx) + std::fabs(c.y - b.y - (float)gy) < 0.1f) return true;
            return false;
        };
        float to[3]; // how much each way is toward us
        for (int k = 0; k < 3; k++) to[k] = dot(m[k], V);
        int order[4] = {0, 1, 2, 3};
        std::sort(order, order + 4, [&](int j, int k) { return BLOCKS[i][j].x * to[2] + BLOCKS[i][j].y * to[0] > BLOCKS[i][k].x * to[2] + BLOCKS[i][k].y * to[0]; });
        int n = 0;
        for (int rank = 0; rank < 4 && grow > 0.f; rank++) {
            const vec2 b = BLOCKS[i][order[rank]];
            for (int f = 0; f < 3; f++) { // 0 up, 1 away, 2 along
                const int sf = to[f] >= 0.f ? 1 : -1;
                int g[3] = {}; // (a step, in blocks: up, away, along)
                g[f] = sf;
                if (std::fabs(to[f]) < 1e-3f || (f != 1 && has(b, g[2], g[0]))) continue;
                const vec2 c = flat(at + m[2] * (b.x * s1) + m[0] * (b.y * s1) + m[f] * (h * (float)sf));
                const float face[4] = {c.x, c.y, (float)f + 0.5f, (float)rank};
                std::copy(face, face + 4, q.face[n]);
                static const int SIDES[3][2] = {{2, 1}, {2, 0}, {0, 1}}; // (the shader's a and b)
                for (int e = 0; e < 4; e++) {
                    const int k = SIDES[f][e / 2], sk = e % 2 ? -1 : 1;
                    int u[3] = {}, w[3] = {};
                    u[k] = sk;
                    for (int l = 0; l < 3; l++) w[l] = u[l] + g[l];
                    const bool beside = k != 1 && has(b, u[2], u[0]), over = k != 1 && f != 1 && has(b, w[2], w[0]);
                    const float faces = (float)sk * to[k]; // (> 0: that way is turned to us)
                    float other = 0.f, half = 0.f;         // how much the face met there is turned to us
                    if (beside && over) other = -faces;    // a wall standing on it
                    else if (beside) other = std::fabs(to[f]); // the same face of the next block
                    else if (faces > 0.f) other = faces;   // round its own block's corner
                    // (thinner as a face is seen from its side, none on a sliver; the same where its block ends, so that nothing
                    // jumps as that side comes round)
                    if (other > 0.f) half = std::min(other, std::fabs(to[f]));
                    else if (!beside && faces <= 0.f) half = -std::min(-faces, std::fabs(to[f]));
                    half = std::copysign(0.5f * LINE * grow * ss(0.10f, 0.42f, std::fabs(half)), half);
                    q.edge[n][e] = half;
                }
                n++;
            }
        }
        q.go[3] = (float)n;
    }
    std::sort(seen, seen + 4, [](const Seen& a, const Seen& b) { return a.at[2] > b.at[2]; }); // (the nearest first)
    float axes[32], face[4 * FACES * 4], edge[4 * FACES * 4], go[16], at[16];
    for (int i = 0; i < 4; i++) {
        const Seen& q = seen[i];
        std::copy(q.axes, q.axes + 8, axes + i * 8);
        std::copy(&q.face[0][0], &q.face[0][0] + FACES * 4, face + i * FACES * 4);
        std::copy(&q.edge[0][0], &q.edge[0][0] + FACES * 4, edge + i * FACES * 4);
        std::copy(q.go, q.go + 4, go + i * 4);
        std::copy(q.at, q.at + 4, at + i * 4);
    }

    p.beginCustom();
    glDisable(GL_SCISSOR_TEST);
    glViewport(x0, H - y1, x1 - x0, y1 - y0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(logoP_);
    // (gl_FragCoord is the window's)
    ugl::set4f(logoP_, "uAt", -cx / k, ((float)H - cy) / k, 1.f / k, -1.f / k);
    ugl::set4f(logoP_, "uView", std::cos(TILT), std::sin(TILT), cl, sl);
    glUniform4fv(ugl::U(logoP_, "uAxes"), 8, axes);
    glUniform4fv(ugl::U(logoP_, "uFace"), 4 * FACES, face);
    glUniform4fv(ugl::U(logoP_, "uEdge"), 4 * FACES, edge);
    glUniform4fv(ugl::U(logoP_, "uGo"), 4, go);
    glUniform4fv(ugl::U(logoP_, "uPiece"), 4, at);
    ugl::set2f(logoP_, "uCome", GLOBE * lerpf(0.92f, 1.f, come), come);
    ugl::drawFullscreen();
    p.endCustom();
}
