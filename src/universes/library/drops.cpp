// LIBRARY's drops (see drops.hpp).
#include "universes/library/drops.hpp"

#include <cstdlib>

#include "universes/library/drop_shaders.hpp"
#include "universes/library/world.hpp"

using namespace lib_world;
using ugl::set1f;
using ugl::set1i;
using ugl::set2f;
using ugl::set3f;
using ugl::set4f;
using ugl::setMat;

namespace {
const vec3 UP(0.f, 1.f, 0.f);
vec3 lin(unsigned v) { return ugl::toLinear({((v >> 16) & 255) / 255.f, ((v >> 8) & 255) / 255.f, (v & 255) / 255.f}); }

// PAPER SAILS' sea and sky in each variant: the water (deep, where the light comes through), the foam, the storm's sky
// (high, low) and its clouds (lit, shaded)
struct SeaPalette { unsigned deep, light, foam, skyA, skyB, cloud, cloudShade; };
constexpr SeaPalette SEA[4] = {{0x17708c, 0x4fc2b4, 0xfff6e2, 0x6fa8e0, 0xffc890, 0xfff2de, 0xe8a7a0},
                               {0x1f62cf, 0x55b4f5, 0xffffff, 0x3d8ef0, 0xc4e9ff, 0xffffff, 0xa9c8f2},
                               {0x2a8fae, 0x83dcd0, 0xfffaf0, 0x7cb4f4, 0xffd5e4, 0xffffff, 0xf0b4cc},
                               {0x1b2a7a, 0x4a66c8, 0xcdd8ff, 0x0f1748, 0x3f50a8, 0x6473c4, 0x35429a}};
constexpr float SEA_Y = -1.55f; // its level, under the ship's floor
} // namespace

LibraryUniverse::Drop::~Drop() {
    for (GLuint q : {progSheet, progSea, progSky}) if (q) glDeleteProgram(q);
    for (GLuint q : {sheetVao, seaVao}) if (q) glDeleteVertexArrays(1, &q);
    for (GLuint q : {sheetMesh, sheetIdx, sheetInst, seaMesh, seaIdx}) if (q) glDeleteBuffers(1, &q);
    for (int i = 0; i < B_COUNT; i++) {
        if (wellVao[i]) glDeleteVertexArrays(1, &wellVao[i]);
        if (wellVbo[i]) glDeleteBuffers(1, &wellVbo[i]);
    }
}

// a grid over -1 .. 1, indexed
void LibraryUniverse::Drop::grid(int nx, int ny, GLuint& vb, GLuint& ib, GLsizei& count) {
    std::vector<float> pos;
    std::vector<unsigned> idx;
    for (int j = 0; j <= ny; j++)
        for (int i = 0; i <= nx; i++) { pos.push_back(2.f * i / nx - 1.f); pos.push_back(2.f * j / ny - 1.f); }
    for (int j = 0; j < ny; j++)
        for (int i = 0; i < nx; i++) {
            const unsigned q = j * (nx + 1) + i;
            idx.insert(idx.end(), {q, q + 1, q + nx + 2, q, q + nx + 2, q + nx + 1});
        }
    glGenBuffers(1, &vb);
    glBindBuffer(GL_ARRAY_BUFFER, vb);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(pos.size() * sizeof(float)), pos.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glGenBuffers(1, &ib);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ib);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(idx.size() * sizeof(unsigned)), idx.data(), GL_STATIC_DRAW);
    count = (GLsizei)idx.size();
}

void LibraryUniverse::Drop::init() {
    using namespace library_drops;
    progSheet = ugl::program(SHEET_VS, withToon(SHEET_FS).c_str(), "library paper");
    progSea = ugl::program(with(SEA_VS, SEA_H).c_str(), withToon(SEA_FS, SEA_H).c_str(), "library sea");
    progSky = ugl::program(ugl::FULLSCREEN_VS, withToon(SKY_FS).c_str(), "library sky");
    glGenVertexArrays(1, &sheetVao);
    glBindVertexArray(sheetVao);
    grid(10, 6, sheetMesh, sheetIdx, sheetN);
    glGenBuffers(1, &sheetInst);
    glBindBuffer(GL_ARRAY_BUFFER, sheetInst);
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(2 + i);
        glVertexAttribPointer(2 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Sheet), (void*)(sizeof(float) * 4 * i));
        glVertexAttribDivisor(2 + i, 1);
    }
    glGenVertexArrays(1, &seaVao);
    glBindVertexArray(seaVao);
    grid(gfx::effectsLow() ? 120 : 220, gfx::effectsLow() ? 90 : 170, seaMesh, seaIdx, seaN);
    glBindVertexArray(0);
}

// =====================================================================================================
// The move
// =====================================================================================================

// Draws the next one, ahead: any but the last (test hook: REFALL_LIBRARY_DROP=1..2 keeps to one, in the order above).
void LibraryUniverse::Drop::pick() {
    static const int forced = std::getenv("REFALL_LIBRARY_DROP") ? std::atoi(std::getenv("REFALL_LIBRARY_DROP")) : 0;
    if (forced >= 1 && forced <= COUNT) which = forced - 1;
    else which = last < 0 ? draw.irange(0, COUNT - 1) : (last + draw.irange(1, COUNT - 1)) % COUNT;
}

void LibraryUniverse::Drop::song(uint64_t seed) {
    draw = Rng(seed);
    pick();
    how = AWAY;
    s = v = a = alive = hop = rise = riseV = big = 0.f;
    on = false;
    lastTo = -1.f;
    spray.clear();
    leaves.clear();
}

void LibraryUniverse::Drop::course(float to, float T) {
    const float d = to - s, T2 = T * T, T3 = T2 * T;
    p[0] = s; p[1] = v; p[2] = 0.5f * a;
    p[3] = (20.f * d - 12.f * v * T - 3.f * a * T2) / (2.f * T3);
    p[4] = (-30.f * d + 16.f * v * T + 3.f * a * T2) / (2.f * T3 * T);
    p[5] = (12.f * d - 6.f * v * T - a * T2) / (2.f * T3 * T2);
    len = T;
    at = 0.f;
}
void LibraryUniverse::Drop::along(float t) {
    at = std::clamp(t, 0.f, len);
    const float t1 = at, t2 = t1 * t1, t3 = t2 * t1;
    s = p[0] + p[1] * t1 + p[2] * t2 + p[3] * t3 + p[4] * t2 * t2 + p[5] * t3 * t2;
    v = p[1] + 2.f * p[2] * t1 + 3.f * p[3] * t2 + 4.f * p[4] * t3 + 5.f * p[5] * t2 * t2;
    a = 2.f * p[2] + 6.f * p[3] * t1 + 12.f * p[4] * t2 + 20.f * p[5] * t3;
}
float LibraryUniverse::Drop::wayTime() const { return which == ENDLESS_SHELVES ? 5.f : 4.f; }
// (longer from high in the shelves)
float LibraryUniverse::Drop::backTime() const { return which == ENDLESS_SHELVES ? 6.6f + 0.35f * rise : 3.6f; }

void LibraryUniverse::Drop::update(const MusicState& m, bool playing, float step) {
    dt = step;
    buildWell(); // (ahead: once a variant)
    if (dt <= 0.f) return;
    const bool drop = m.inDrop && playing;
    const bool known = m.hasSong && m.toDrop >= 0.f && playing;
    const float to = known ? m.toDrop : -1.f;
    const bool jumped = known && lastTo >= 0.f && std::fabs(lastTo - to - dt * rate) > 0.25f;
    if (known && lastTo >= 0.f && !jumped) rate = approach(rate, std::clamp((lastTo - to) / dt, 0.1f, 2.f), 6.f, dt);
    lastTo = to;
    if (drop && !on) {
        b0 = std::round(m.beat);
        std::copy(std::begin(notch), std::end(notch), std::begin(turned));
        turning = 0.f;
    }
    on = drop;

    // (the way there takes whole pairs of beats)
    const float pair = 120.f / std::clamp(m.bpm, 40.f, 220.f), way = pair * std::max(1.f, std::round(wayTime() / pair));
    const float stay = way + backTime() + 0.4f; // (another one so close: no point in going back)
    const bool wanted = on || (known && to <= ((how == THERE || how == SPRING) ? stay : way + 0.01f));
    if (wanted) {
        if (how == AWAY || how == BACK || (how == COMING && jumped && !on)) {
            if (how == AWAY) {
                fresh = true;
                last = which;
                rise = riseV = big = turning = 0.f;
                lastBeat = -1;
                std::fill(std::begin(notch), std::end(notch), 0.f);
                std::fill(std::begin(turned), std::end(turned), 0.f);
            }
            if (how != COMING) { v /= rate; a /= rate * rate; }
            if (!on && to >= 1.6f) { course(1.f, to + dt * rate); how = COMING; } // (from where it was a frame ago)
            else { v *= rate; how = SPRING; }
        }
    } else if (how != AWAY && how != BACK) {
        if (how == COMING) { v *= rate; a *= rate * rate; }
        course(0.f, std::max(1.6f, backTime() * std::sqrt(std::max(s, 0.f))));
        how = BACK;
    }
    if (how == COMING) {
        if (on) { s = 1.f; v = a = 0.f; how = THERE; } // (the song's clock has brought it there)
        else along(len - to);
    } else if (how == BACK) {
        along(at + dt);
        if (at >= len) { s = v = a = rise = riseV = 0.f; how = AWAY; pick(); }
    } else if (how == SPRING) {
        const int n = std::max(1, (int)std::ceil(dt / 0.004f));
        for (int i = 0; i < n; i++) {
            a = 2.6f * 2.6f * (1.f - s) - 2.f * 2.6f * v;
            v += a * dt / n;
            s += v * dt / n;
        }
        if (s > 0.9995f) { s = 1.f; v = a = 0.f; how = THERE; }
    }
    s = std::clamp(s, 0.f, 1.f);
    if (how == AWAY) { alive = 0.f; spray.clear(); leaves.clear(); return; }

    alive = approach(alive, on ? 1.f : 0.f, on ? 9.f : 2.2f, dt);
    const float was = beat, inc = m.bpm / 60.f * dt;
    if (on || how == BACK) beat = (float)(m.beat - b0);
    else if (how == COMING || how == THERE || how == SPRING) beat = known ? -to * m.bpm / 60.f : beat + dt * m.bpm / 60.f;
    swell += std::fabs(beat - was - inc) < 0.25f ? beat - was : inc;
    if (fresh) { swell = beat; fresh = false; }
    turning = on ? std::max(0.f, beat) : turning <= 0.f ? 0.f : std::min(turning + inc, std::floor(turning) + 0.999f);
    const float ph = beat - std::floor(beat);
    hop = approach(hop, (1.f - std::exp(-ph * 26.f)) * std::exp(-ph * 3.2f) * alive, 40.f, dt);
    // the eye rises in the shelves, a pull on every beat (its place there forgotten six floors at a time: they are the same)
    riseV = approach(riseV, on ? 1.f : 0.f, on ? 3.f : 4.f, dt);
    rise += dt * m.bpm / 60.f * 0.23f * riseV * (0.62f + 1.5f * hop);
    if (rise > 9.f && s >= 1.f) rise -= HUES;
}

// =====================================================================================================
// What both use
// =====================================================================================================

void LibraryUniverse::Drop::sheet(const vec3& c, const vec3& X, const vec3& Y, float bend, float sag, const vec3& col, float lines, float seed) {
    sheets.push_back({{c.x, c.y, c.z, lines}, {X.x, X.y, X.z, bend}, {Y.x, Y.y, Y.z, sag}, {col.x, col.y, col.z, seed}});
}

LibraryUniverse::Inst LibraryUniverse::Drop::solid(const vec3& c, const vec3& X, const vec3& Y, const vec3& Z, const vec3& col, int mat, float p0) {
    Inst in{};
    in.c[0] = c.x; in.c[1] = c.y; in.c[2] = c.z; in.c[3] = (float)mat;
    in.x[0] = X.x; in.x[1] = X.y; in.x[2] = X.z; in.x[3] = p0;
    in.y[0] = Y.x; in.y[1] = Y.y; in.y[2] = Y.z;
    in.z[0] = Z.x; in.z[1] = Z.y; in.z[2] = Z.z;
    in.col[0] = col.x; in.col[1] = col.y; in.col[2] = col.z; in.col[3] = 0.3f;
    in.e[0] = -100.f; in.e[1] = -1.f; in.e[2] = -1.f; in.e[3] = -10.f;
    return in;
}

void LibraryUniverse::Drop::toon(GLuint prog) const {
    set3f(prog, "uAmb", u.pal_.ambSky * 0.9f);
    set3f(prog, "uKeyDir", u.pal_.keyDir);
    set3f(prog, "uKeyCol", u.pal_.key * (1.f - 0.4f * u.slow_));
    set3f(prog, "uLineCol", u.pal_.line);
}

void LibraryUniverse::Drop::camera() {
    if (how == AWAY) return;
    if (which == PAPER_SAILS) sailsCamera();
    else shelvesCamera();
}

void LibraryUniverse::Drop::props() {
    sheets.clear();
    if (sails()) ship();
}

float LibraryUniverse::Drop::faint(const vec3& q) const {
    if (!shelves()) return 1.f;
    return (1.f - smoothstepf(0.35f, 0.75f, s)) * smoothstepf(1.f, 8.f, dot(q - u.eyeW_, u.fwdW_));
}

void LibraryUniverse::Drop::sky() {
    if (how == AWAY) return;
    const Palette& P = u.pal_;
    const SeaPalette& C = SEA[u.variant_ & 3];
    const vec3 slowTint = lerp(vec3(1.f), vec3(0.72f, 0.84f, 1.18f) * 0.5f, u.slow_);
    const vec3 E = sails() ? eyeS : u.eyeW_, F = sails() ? fwdS : u.fwdW_, R = sails() ? rightS : u.rightW_, U = sails() ? upS : u.upW_;
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glUseProgram(progSky);
    set1f(progSky, "uHor", -std::tan(std::asin(clampf(F.y, -0.99f, 0.99f))) / u.tanW_);
    set1f(progSky, "uAsp", u.aspect_);
    set1f(progSky, "uT", u.worldTime_ * 0.7f);
    set1f(progSky, "uNight", P.night);
    set1f(progSky, "uStorm", sails() ? smoothstepf(0.2f, 0.95f, s) : 0.f);
    set1f(progSky, "uTopK", shelves() ? smoothstepf(0.4f, 0.95f, s) : 0.f);
    set3f(progSky, "uTop", wellFog());
    set3f(progSky, "uRoomA", lerp(P.skyA, P.skyA * vec3(0.72f, 0.84f, 1.18f) * 0.45f, u.slow_));
    set3f(progSky, "uRoomB", lerp(P.skyB, P.skyB * vec3(0.72f, 0.84f, 1.18f) * 0.5f, u.slow_));
    set3f(progSky, "uSkyA", lin(C.skyA) * slowTint);
    set3f(progSky, "uSkyB", lin(C.skyB) * slowTint);
    set3f(progSky, "uCloud", lin(C.cloud) * slowTint);
    set3f(progSky, "uCloudS", lin(C.cloudShade) * slowTint);
    set3f(progSky, "uEye", E);
    set3f(progSky, "uF", F);
    set3f(progSky, "uR", R * (u.tanW_ * u.aspect_));
    set3f(progSky, "uU", U * u.tanW_);
    ugl::drawFullscreen();
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

void LibraryUniverse::Drop::world() {
    if (how == AWAY) return;
    if (which == ENDLESS_SHELVES) { well(); return; }
    if (!sheets.empty()) {
        glUseProgram(progSheet);
        toon(progSheet);
        setMat(progSheet, "uVP", u.vpW_);
        set3f(progSheet, "uOrigin", u.eyeW_);
        set1f(progSheet, "uLineW", std::max(1.f, 1.6f * u.height_ / 1080.f));
        glBindVertexArray(sheetVao);
        glBindBuffer(GL_ARRAY_BUFFER, sheetInst);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(sheets.size() * sizeof(Sheet)), sheets.data(), GL_STREAM_DRAW);
        glDrawElementsInstanced(GL_TRIANGLES, sheetN, GL_UNSIGNED_INT, nullptr, (GLsizei)sheets.size());
    }
    sea();
}

// =====================================================================================================
// PAPER SAILS
// =====================================================================================================

void LibraryUniverse::Drop::sailsCamera() {
    seaK = smoothstepf(0.25f, 1.f, s);
    // (the water comes up from far below, out of a haze that draws back)
    seaY = SEA_Y - 8.f * (1.f - smoothstepf(0.f, 0.72f, s));
    seaReach = lerpf(34.f, 150.f, smoothstepf(0.02f, 0.7f, s));
    // the great wave: it climbs beside her through a bar's last two beats and breaks on the next one's first
    const float bars = std::floor(beat / 4.f), inBar = beat - 4.f * bars;
    const long nb = (long)bars + (inBar > 2.f ? 1 : 0);
    const float side = (nb & 1) ? 1.f : -1.f, reach = 10.4f + u.spread_;
    const float climb = smoothstepf(2.1f, 3.95f, inBar), fall = 1.f - smoothstepf(0.f, 1.3f, inBar);
    const bool coming = beat > -2.f && how != BACK;
    const float want = coming ? (inBar > 2.f ? climb * climb : beat >= 0.f ? fall : 0.f) * 4.1f : 0.f;
    big = how == BACK ? approach(big, 0.f, 3.f, dt) : want * seaK;
    if (coming) bigX = side * (inBar > 2.f ? lerpf(reach + 7.f, reach + 1.8f, climb) : reach + 1.8f - 2.f * inBar);
    // the ship on the swell
    roll = seaK * (0.042f * std::sin(swell * PI + 0.4f) + 0.028f * std::sin(swell * PI * 0.5f) + 0.009f * big * (bigX < 0.f ? -1.f : 1.f));
    pitch = seaK * 0.030f * std::sin(swell * PI * 0.5f + 1.f);
    heave = seaK * (0.32f * std::sin(swell * PI - 0.9f) + 0.15f);
    // the eye: down near the water, the horizon behind the shelves
    const float lift = smoothstepf(0.f, 1.f, u.camLift_), el = 0.115f;
    const vec3 T(0.f, 3.5f + 4.7f * lift, -1.f);
    const vec3 E = T + vec3(0.6f * std::sin(u.worldTime_ * 0.4f), std::sin(el), std::cos(el)) * (31.5f + 11.f * lift);
    const float d0 = length(u.targetW_ - u.eyeW_);
    const vec3 T0 = u.eyeW_ + u.fwdW_ * d0;
    u.eyeW_ = lerp(u.eyeW_, E, s);
    u.fwdW_ = normalize(lerp(T0, T, s) - u.eyeW_);
    u.rightW_ = normalize(cross(u.fwdW_, UP));
    u.upW_ = cross(u.rightW_, u.fwdW_);
    const mat4 proj = mat4::perspective(2.f * std::atan(u.tanW_), u.aspect_, 0.1f, 200.f);
    eyeS = u.eyeW_; fwdS = u.fwdW_; rightS = u.rightW_; upS = u.upW_;
    vpS = proj * mat4::lookAt(vec3(0.f), fwdS, UP);
    // the ship's motion: the room held still, the eye moved the other way (the room's light and shadows go with it)
    const vec3 c(0.f, SEA_Y, -0.8f);
    const float cr = std::cos(-roll), sr = std::sin(-roll), cp = std::cos(-pitch), sp = std::sin(-pitch);
    auto inv = [&](const vec3& q) {
        const vec3 w(q.x * cr - q.y * sr, q.x * sr + q.y * cr, q.z);
        return vec3(w.x, w.y * cp - w.z * sp, w.y * sp + w.z * cp);
    };
    u.eyeW_ = inv(u.eyeW_ - c - vec3(0.f, heave, 0.f)) + c;
    u.fwdW_ = inv(u.fwdW_);
    u.rightW_ = inv(u.rightW_);
    u.upW_ = inv(u.upW_);
    u.vpW_ = proj * mat4::lookAt(vec3(0.f), u.fwdW_, u.upW_);
    shipAx[0] = inv(vec3(1, 0, 0)); shipAx[1] = inv(vec3(0, 1, 0)); shipAx[2] = inv(vec3(0, 0, 1));
}
// from the sea's space to the ship's (the room's)
vec3 LibraryUniverse::Drop::toShip(const vec3& q) const {
    const vec3 c(0.f, SEA_Y, -0.8f), w = q - c - vec3(0.f, heave, 0.f);
    return shipAx[0] * w.x + shipAx[1] * w.y + shipAx[2] * w.z + c;
}
// a place to be kept where it is by the shader's widening of the room
vec3 LibraryUniverse::Drop::unspread(const vec3& q) const {
    if (u.spread_ <= 0.f) return q;
    const float ax = std::fabs(q.x), sx = q.x < 0.f ? -1.f : 1.f;
    return vec3(sx * (ax <= 2.f + u.spread_ ? ax / (1.f + u.spread_ * 0.5f) : ax - u.spread_), q.y, q.z);
}

void LibraryUniverse::Drop::ship() {
    auto& box = u.dyn_[MESH_BOX];
    const Palette& P = u.pal_;
    const float wallH = WALL_FULL * u.featGrow_[F_RISE];
    // ---- the hull: strakes sliding out of the floor's slab, one from under the other; the first a rail of her color
    const float hull = smoothstepf(0.08f, 0.6f, s);
    for (int k = 0; k < 4; k++) {
        const float y = lerpf(-0.36f, -0.2f - 0.42f * k, hull), in = 0.1f * k * k;
        const float off = lerpf(-0.6f, 0.f, hull), hw = 10.75f - in + off;
        const vec3 col = k == 0 ? P.rug : P.oak * (0.95f - 0.09f * k);
        box.push_back(solid(vec3(0.f, y, BASE_FRONT + 0.22f - in * 0.6f + off), vec3(hw, 0, 0), vec3(0, 0.2f, 0), vec3(0, 0, 0.14f), col, M_WOOD));
        for (int e = -1; e <= 1; e += 2)
            box.push_back(solid(vec3(e * hw, y, -0.9f), vec3(0.14f, 0, 0), vec3(0, 0.2f, 0), vec3(0, 0, lerpf(4.1f, 4.3f, hull)), col, M_WOOD));
    }
    // ---- the masts rising behind the walls, their yards; the sails, pages let down from them, slack until the hit fills
    // them, fuller on each beat
    const float mast = smoothstepf(0.12f, 0.7f, s), let = smoothstepf(0.5f, 0.95f, s);
    const float wind = 0.22f + 0.05f * std::sin(u.worldTime_ * 2.1f) + alive * (0.42f + 0.42f * hop);
    for (int e = -1; e <= 1; e += 2) {
        const float x = e * 8.2f, z = -1.7f, top = (wallH + 4.9f) * mast, y0 = wallH + 0.55f, y1 = wallH + 4.2f;
        if (mast <= 0.001f) break;
        u.dyn_[MESH_CYL].push_back(solid(vec3(x, top * 0.5f, z), vec3(0.17f, 0, 0), vec3(0, top * 0.5f, 0), vec3(0, 0, 0.17f), P.oak * 0.9f, M_WOOD));
        // the stays, from her sides
        const vec3 q(x, top * 0.98f, z), r(e * 10.2f, 0.2f, BASE_FRONT), d = r - q, dn = normalize(d), w = normalize(cross(dn, u.fwdW_));
        box.push_back(solid((q + r) * 0.5f, w * 0.025f, d * 0.5f, cross(dn, w) * 0.025f, P.cut, M_PLASTER));
        // (the yards spread once clear of the walls)
        const float yu = y1 * mast, wide = smoothstepf(0.f, 1.f, (yu - wallH - 0.5f) / 3.2f), yl = lerpf(yu - 0.25f, y0, let);
        if (wide <= 0.001f) continue;
        box.push_back(solid(vec3(x, yu, z + 0.2f), vec3(2.7f * wide, 0, 0), vec3(0, 0.08f, 0), vec3(0, 0, 0.08f), P.oak, M_WOOD));
        box.push_back(solid(vec3(x, yl, z + 0.2f), vec3((2.7f + 0.4f * let) * wide, 0, 0), vec3(0, 0.08f, 0), vec3(0, 0, 0.08f), P.oak, M_WOOD));
        const float hh = (yu - yl) * 0.48f;
        sheet(vec3(x, (yu + yl) * 0.5f, z + 0.35f), vec3(2.75f * wide, 0, 0), vec3(0, hh, 0), 0.35f * wind * let, 1.15f * wind * let, P.paper, 16.f, 0.3f + 0.2f * e);
        // a pennant at the masthead
        const float fl = std::sin(u.worldTime_ * 6.f + e) * (0.4f + 0.6f * alive);
        sheet(vec3(x + 0.05f + 0.9f * wide, top + 0.1f, z), vec3(0.9f * wide, 0.12f * fl, 0.25f * fl), vec3(0, 0.26f, 0), 0.18f * fl, 0.f, e < 0 ? ugl::toLinear(P.accent) : P.rug, 0.f, 0.f);
    }
    // ---- the spray where the great wave breaks, a leaf or two blown off with it; a smaller splash along her on the beats
    const float bars = std::floor(beat / 4.f), inBar = beat - 4.f * bars, reach = 10.4f + u.spread_;
    const float k = 1.f + 0.4f * smoothstepf(0.f, 1.f, u.camLift_);
    if (on && s > 0.8f && dt > 0.f) {
        if (inBar < 0.4f) {
            const float side = ((long)bars & 1) ? 1.f : -1.f;
            for (int i = (int)(dt * 430.f + rng.uniform()); i > 0; i--) {
                const vec3 q(side * (reach + rng.range(-1.f, 1.6f)), SEA_Y + rng.range(0.5f, 3.f), rng.range(-2.f, 6.5f));
                spray.push_back({q, vec3(side * rng.range(-3.6f, 3.f), rng.range(5.f, 12.f) * k, rng.range(-1.f, 4.f)),
                                 (0.035f + 0.13f * std::pow(rng.uniform(), 3.f)) * k, 0.f});
            }
            if (rng.uniform() < dt * 9.f)
                leaves.push_back({toShip(vec3(side * reach, 3.f, 2.f)), vec3(-side * rng.range(1.f, 5.f), rng.range(5.f, 10.f), rng.range(0.f, 4.f)),
                                  normalize(vec3(rng.range(-1, 1), rng.range(-1, 1), rng.range(-1, 1))), rng.range(0.f, TAU), rng.range(2.f, 5.f), rng.range(0.3f, 0.5f), 0.f, rng.uniform()});
        }
        const int ib = (int)std::floor(beat);
        if (ib != lastBeat && ib >= 0) {
            lastBeat = ib;
            for (int i = 0; i < 14; i++) {
                const float x = rng.range(-1.f, 1.f) * (reach + 0.4f);
                spray.push_back({vec3(x, SEA_Y + 0.6f, BASE_FRONT + 0.8f), vec3(rng.range(-1.f, 1.f) + x * 0.12f, rng.range(2.5f, 5.5f), rng.range(0.f, 2.f)), rng.range(0.04f, 0.11f), 0.f});
            }
        }
    }
    const vec3 foam = lin(SEA[u.variant_ & 3].foam) * (1.f - 0.5f * u.slow_);
    // (behind the HUD's cards the drops are few and small: the score and the pieces to come stay clear)
    auto card = [&](const vec3& q) {
        const vec3 w = q - u.eyeW_;
        const float z = dot(w, u.fwdW_) * u.tanW_, x = std::fabs(dot(w, u.rightW_) / z), y = dot(w, u.upW_) / z;
        return smoothstepf(0.44f, 0.47f, x) * (1.f - smoothstepf(0.87f, 0.90f, x)) * smoothstepf(-0.62f, -0.58f, y);
    };
    for (auto it = spray.begin(); it != spray.end();) {
        it->t += dt;
        it->v.y -= 17.f * dt;
        it->p += it->v * dt;
        if (it->t > 2.4f || it->p.y < seaY - 1.f) { it = spray.erase(it); continue; }
        const vec3 q = toShip(it->p);
        const float r = it->r * (1.f - 0.4f * it->t / 2.4f) * (1.f - 0.85f * card(q)), st = std::min(2.2f, 1.f + 0.09f * length(it->v));
        const vec3 D = normalize(it->v), A = normalize(cross(D, vec3(0.1f, 0.2f, 1.f))), B = cross(D, A), c = unspread(q);
        for (int e = -1; e <= 1; e += 2) u.dyn_[MESH_DOME].push_back(solid(c, A * r, D * (e * st * r), B * r, foam, M_EMIT, 0.98f));
        ++it;
    }
    for (auto it = leaves.begin(); it != leaves.end();) {
        it->t += dt;
        if (it->t > 2.4f) { it = leaves.erase(it); continue; }
        it->v = it->v * std::exp(-0.8f * dt) + vec3(0.f, -4.f * dt, 0.f);
        it->p += it->v * dt;
        it->a += it->w * dt;
        const float z = it->size * smoothstepf(0.f, 0.15f, it->t) * (1.f - smoothstepf(2.f, 2.4f, it->t)) * (1.f - 0.6f * card(it->p));
        const vec3 A = it->axis, B = normalize(cross(A, std::fabs(A.y) < 0.9f ? UP : vec3(1, 0, 0))), C = cross(A, B), Y = B * std::cos(it->a) + C * std::sin(it->a);
        sheet(it->p, A * (0.72f * z), Y * z, 0.25f * z * std::sin(it->a * 1.3f), 0.18f * z, P.paper, 9.f, it->seed);
        ++it;
    }
    for (Sheet& q : sheets)
        if (q.c[3] > 10.f || q.c[3] < 1.f) q.c[0] += u.spread_ * (q.c[0] < 0.f ? -1.f : 1.f);   // (hers go with her sides)
}

void LibraryUniverse::Drop::sea() {
    const SeaPalette& C = SEA[u.variant_ & 3];
    const vec3 t = lerp(vec3(1.f), vec3(0.72f, 0.84f, 1.18f) * 0.6f, u.slow_);
    const GLuint q = progSea;
    glUseProgram(q);
    toon(q);
    setMat(q, "uVP", vpS);
    set3f(q, "uOrigin", eyeS);
    set3f(q, "uEye", eyeS);
    set1f(q, "uPh", swell);
    set1f(q, "uAmp", seaK);
    set1f(q, "uSpreadX", u.spread_);
    set4f(q, "uBig", bigX, seaK > 0.01f ? big / seaK : 0.f, 4.f, 0.f);
    set1f(q, "uY", seaY);
    set1f(q, "uReach", seaReach);
    set4f(q, "uGrid", 14.f, 70.f, eyeS.z - 5.f, -95.f);
    set3f(q, "uDeep", lin(C.deep) * t);
    set3f(q, "uLight", lin(C.light) * t);
    set3f(q, "uFoam", lin(C.foam) * t);
    set3f(q, "uSkyB", lin(C.skyB) * t);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(seaVao);
    glDrawElements(GL_TRIANGLES, seaN, GL_UNSIGNED_INT, nullptr);
    glDisable(GL_BLEND);
}

// =====================================================================================================
// ENDLESS SHELVES
// =====================================================================================================

float LibraryUniverse::Drop::wellBase() const { return WALL_FULL * u.featGrow_[F_RISE] + 0.5f; }
vec3 LibraryUniverse::Drop::wellFog() const {
    const Palette& P = u.pal_;
    return (P.light ? lerp(P.skyB, vec3(1.f), 0.35f) : lerp(P.skyB, P.led, 0.15f) * 1.2f) * lerp(vec3(1.f), vec3(0.6f, 0.7f, 1.f), u.slow_);
}

// The camera: in over the floor in a low arc, tipping up on the way, to the foot of the shaft; then up it.
void LibraryUniverse::Drop::shelvesCamera() {
    const vec3 E0 = u.eyeW_, E2(0.f, wellBase() - 3.9f, WELL_Z), E1(0.f, E2.y + 0.6f, lerpf(E0.z, E2.z, 0.92f));
    const float e = s * (1.6f - 0.6f * s), n = 1.f - e;   // (in under the walls' top before the shelves close in front)
    u.eyeW_ = E0 * (n * n) + E1 * (2.f * n * e) + E2 * (e * e);
    u.eyeW_.y += rise * FLOOR_H * smoothstepf(0.15f, 1.f, s);
    const float yaw0 = std::atan2(u.fwdW_.x, -u.fwdW_.z), pit0 = std::asin(clampf(u.fwdW_.y, -1.f, 1.f));
    const float yaw = yaw0 * n, tip = smoothstepf(0.1f, 1.f, s);
    const float pit = lerpf(pit0, PI * 0.5f, tip);
    const float w = smoothstepf(0.7f, 1.f, s), wt = u.worldTime_;
    const vec3 f0(std::sin(yaw) * std::cos(pit), std::sin(pit), -std::cos(yaw) * std::cos(pit));
    const vec3 up0(-std::sin(yaw) * std::sin(pit), std::cos(pit), std::cos(yaw) * std::sin(pit));
    // (there, a slow sway and turn)
    const vec3 r0 = cross(f0, up0);
    u.fwdW_ = normalize(f0 + r0 * (0.09f * w * std::sin(wt * 0.8f)) + up0 * (0.06f * w * std::cos(wt * 0.63f)));
    const float turn = 0.08f * w * std::sin(wt * 0.4f);
    const vec3 up1 = up0 * std::cos(turn) + r0 * std::sin(turn);
    u.rightW_ = normalize(cross(u.fwdW_, up1));
    u.upW_ = cross(u.rightW_, u.fwdW_);
    u.tanW_ = lerpf(u.tanW_, 0.81f, smoothstepf(0.05f, 1.f, s));
    u.vpW_ = mat4::perspective(2.f * std::atan(u.tanW_), u.aspect_, 0.1f, 200.f) * mat4::lookAt(vec3(0.f), u.fwdW_, u.upW_);
}

void LibraryUniverse::Drop::buildWell() {
    if (wellVariant == u.variant_) return;
    wellVariant = u.variant_;
    std::vector<Inst> parts[B_COUNT];
    for (int h = 0; h < HUES; h++) buildFloor(HUE[h], parts[h], h ? nullptr : &parts[B_CYL], h ? nullptr : &parts[B_DOME]);
    for (int i = 0; i < B_COUNT; i++) {
        if (!wellVao[i]) {
            glGenVertexArrays(1, &wellVao[i]);
            glGenBuffers(1, &wellVbo[i]);
            u.setupInstVao(wellVao[i], wellVbo[i], i < HUES ? MESH_BOX : i == B_CYL ? MESH_CYL : MESH_DOME);
        }
        glBindBuffer(GL_ARRAY_BUFFER, wellVbo[i]);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(parts[i].size() * sizeof(Inst)), parts[i].data(), GL_STATIC_DRAW);
        wellN[i] = parts[i].size();
    }
}

// A floor of the well, round its axis: bookcases in the room's wood, their books in one color, a round window in place of
// two of them, lamps on the posts, a gallery with its rail.
void LibraryUniverse::Drop::buildFloor(int hue, std::vector<Inst>& boxes, std::vector<Inst>* cyls, std::vector<Inst>* domes) {
    const Palette& P = u.pal_;
    Rng r(0x70BE);
    const float half = PI / CASES, W = WELL_R * std::tan(half);   // a case's half angle, its half width at the front
    for (int b = 0; b < CASES; b++) {
        const float an = TAU * b / CASES;
        const vec3 out(-std::cos(an), 0.f, -std::sin(an)), X = cross(UP, out), base = out * -WELL_R; // (out: into the shaft)
        // (e[0]: the case it grows with, see the shader)
        auto add = [&](std::vector<Inst>* to, Inst in, float level) {
            in.e[0] = 20.f + b;
            in.e[2] = level;
            if (to) to->push_back(in);
        };
        auto bx = [&](const vec3& c, const vec3& h, const vec3& col, int mat) { add(&boxes, solid(c, X * h.x, UP * h.y, out * h.z, col, mat), 0.f); };
        const float D = 0.5f, W2 = W * 1.08f, H = FLOOR_H;
        bx(base - out * (D + 0.03f) + UP * (H * 0.5f), vec3(W2, H * 0.5f, 0.03f), P.bay, M_PLASTER);
        {
            const vec3 o2(-std::cos(an + half), 0.f, -std::sin(an + half)), x2 = cross(UP, o2);
            add(&boxes, solid(o2 * -(WELL_R / std::cos(half) + 0.12f) + UP * (H * 0.5f), x2 * 0.13f, UP * (H * 0.5f), o2 * 0.34f, P.oak, M_WOOD), -1.f);
            if (b % 2 == 0) {
                const vec3 lp = o2 * -(WELL_R - 0.55f) + UP * 2.15f;
                add(&boxes, solid(lp + o2 * -0.2f - UP * 0.12f, x2 * 0.03f, UP * 0.03f, o2 * 0.22f, P.steel, M_STEEL), -1.f);
                for (int e = -1; e <= 1; e += 2) add(domes, solid(lp, x2 * 0.13f, UP * (0.13f * e), o2 * 0.13f, P.led, M_TOY, 1.05f), -1.f);
            }
        }
        if (b % 7 == 3) {
            add(cyls, solid(base - out * 0.4f + UP * 1.65f, X * 1.05f, out * 0.05f, UP * 1.05f, P.oak, M_TOY), -1.f);
            add(cyls, solid(base - out * 0.36f + UP * 1.65f, X * 0.9f, out * 0.05f, UP * 0.9f, P.oak * 0.9f, M_ROUNDWIN), -1.f);
        } else {
            for (int j = 0; j <= 3; j++) bx(base - out * (D * 0.5f) + UP * (0.1f + j * 0.98f), vec3(W2, 0.045f, D * 0.5f), P.oak, M_WOOD);
            for (int j = 0; j < 3; j++)
                for (float x = -W + 0.06f; x < W - 0.2f;) {
                    Group g;
                    g.type = hue;
                    g.seed = (uint32_t)r.next();
                    const float th = r.range(0.2f, 0.34f), h = r.range(0.6f, 0.84f), d = r.range(0.36f, 0.44f);
                    if (r.chance(0.05f)) { x += th; continue; }
                    g.hx = th * 0.5f - 0.005f; g.hy = h * 0.5f; g.hd = d * 0.5f;
                    g.style = r.irange(0, 4);
                    g.tone = r.range(0.72f, 1.12f);
                    std::vector<Inst> one;
                    u.pushBook(one, g, base - out * (d * 0.5f + 0.04f) + X * (x + th * 0.5f) + UP * (0.145f + j * 0.98f + h * 0.5f), X, out, 1.f, 1.f, 0.f, -100, 0.5f);
                    if (!one.empty()) add(&boxes, one[0], 0.f);
                    x += th + 0.008f;
                }
        }
        const float G = 1.15f, gw = (WELL_R - G * 0.4f) * std::tan(half), rw = (WELL_R - G) * std::tan(half);
        bx(base + out * (G * 0.5f - 0.45f) - UP * 0.08f, vec3(gw * 1.03f, 0.08f, G * 0.5f + 0.1f), P.oak * 0.92f, M_WOOD);
        bx(base + out * (G * 0.5f - 0.45f) - UP * 0.17f, vec3(gw, 0.02f, G * 0.38f), P.wall, M_PLASTER);
        bx(base + out * (G - 0.42f) + UP * 0.72f, vec3(rw * 1.06f, 0.045f, 0.05f), P.oak, M_WOOD);
        for (int e = 0; e < 4; e++) bx(base + out * (G - 0.42f) + UP * 0.34f + X * (((e + 0.5f) / 4.f - 0.5f) * 2.f * rw), vec3(0.03f, 0.36f, 0.03f), P.oak, M_WOOD);
    }
}

void LibraryUniverse::Drop::well() {
    if (!wellN[0]) return;
    const GLuint q = u.progSolid_;
    const Palette& P = u.pal_;
    glUseProgram(q);
    set1i(q, "uNL", 0);
    set1f(q, "uShadowOn", 0.f);
    set1f(q, "uSpread", 0.f);
    set1f(q, "uDropK", 0.f);
    set3f(q, "uFogCol", wellFog());
    set1f(q, "uFogStart", 8.f);
    set1f(q, "uFogD", 0.032f * smoothstepf(0.35f, 0.95f, s));
    const vec3 tint = lerp(vec3(1.f), vec3(0.72f, 0.84f, 1.18f) * 0.8f, u.slow_);
    set3f(q, "uAmbSky", P.ambSky * (P.light ? 1.05f : 1.25f) * tint);
    set3f(q, "uAmbGround", lerp(P.ambGround, P.led, 0.3f) * (P.light ? 0.95f : 1.1f) * tint);
    set3f(q, "uKeyCol", lerp(P.key, P.led * 0.5f, P.light ? 0.f : 0.6f) * tint);
    const float y0 = wellBase();
    const int first = std::max(0, (int)std::floor((u.eyeW_.y - y0) / FLOOR_H) - (s < 1.f ? 1 : 0));
    const vec3 kd = normalize(vec3(0.35f, 0.75f, 0.45f));
    // (a light machine: every floor's depth first, then only what shows is lit)
    for (const bool depthFirst : {true, false}) {
    if (depthFirst) {
        if (!u.progFirst_) continue;
        glUseProgram(u.progFirst_);
        set1f(u.progFirst_, "uSpread", 0.f);
        set1f(u.progFirst_, "uNoSky", 1.f);
        set1i(u.progFirst_, "uNL", 0);
    } else if (u.progFirst_) {
        glUseProgram(q);
        glDepthFunc(GL_LEQUAL);
    }
    GLboolean color[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, color);
    if (depthFirst) glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
    for (int fl = first; fl < first + FLOORS; fl++) {
        // the floors grow one over the other, each from the back wall round both sides, its front closed once the eye is
        // in; and go the same way
        const float grow = s - 0.15f - 0.27f * (1.f - std::exp(-0.4f * fl));
        if (grow <= 0.f) break;
        // each floor turns half a case on a beat, its neighbours the other way, one floor after another up the shaft
        const float b = std::max(0.f, turning - 0.05f * std::max(0, fl - first - 1));
        const float ph = b - std::floor(b), e = saturate(ph / 0.55f);
        notch[fl % (HUES * 2)] = turned[fl % (HUES * 2)] + std::floor(b) + smoothstepf(0.f, 1.f, e);
        const float ang = (((fl & 1) ? 0.5f : -0.5f) * notch[fl % (HUES * 2)] + 3.f * (fl % HUES)) * TAU / CASES;
        const float ca = std::cos(ang), sa = std::sin(ang);
        mat4 rot = mat4::identity();
        rot.at(0, 0) = ca; rot.at(0, 2) = sa; rot.at(2, 0) = -sa; rot.at(2, 2) = ca;
        const mat4 vp = u.vpW_ * rot;
        // (the eye in the floor's own space)
        const vec3 ew = u.eyeW_ - vec3(0.f, y0 + fl * FLOOR_H, WELL_Z), el(ca * ew.x - sa * ew.z, ew.y, sa * ew.x + ca * ew.z);
        const auto draw = [&](GLuint p) {
            setMat(p, "uVP", vp);
            set3f(p, "uOrigin", el);
            set1f(p, "uGrow", grow);
            set1f(p, "uGrowFrom", ang / TAU * CASES - CASES * 0.25f);
            for (int i : {fl % HUES, (int)B_CYL, (int)B_DOME}) {
                const int mesh = i < HUES ? MESH_BOX : i == B_CYL ? MESH_CYL : MESH_DOME;
                glBindVertexArray(wellVao[i]);
                if (p == q) glUniform1i(ugl::U(q, "uMesh"), mesh);
                glDrawElementsInstanced(GL_TRIANGLES, u.meshN_[mesh], GL_UNSIGNED_INT, nullptr, (GLsizei)wellN[i]);
            }
        };
        if (depthFirst) { draw(u.progFirst_); continue; }
        set3f(q, "uEye", el);
        set3f(q, "uKeyDir", vec3(ca * kd.x - sa * kd.z, kd.y, sa * kd.x + ca * kd.z));
        draw(q);
    }
    glColorMask(color[0], color[1], color[2], color[3]);
    }
    glDepthFunc(GL_LESS);
}
