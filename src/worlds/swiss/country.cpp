// SWISS POSTER's country drawn: its meshes, its inks, its light, what moves in it. See swiss.hpp.
#include "worlds/swiss/swiss.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "layout.hpp"
#include "worlds/swiss/shaders.hpp"

using namespace swiss;
namespace shaders = swiss_shaders;
using ugl::set1f;
using ugl::set1i;
using ugl::set3f;
using ugl::set4f;

namespace {

const vec3 LIGHT = normalize(vec3(-0.72f, 0.62f, 0.44f)); // from the west, a little before the posters

void upload(GLuint& vao, GLuint& vbo, GLuint& ibo, int& n, const Mesh& m) {
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glGenBuffers(1, &ibo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(m.v.size() * sizeof(Vtx)), m.v.data(), GL_STATIC_DRAW);
    static const int SIZE[4] = {3, 3, 4, 4}, AT[4] = {0, 3, 6, 10};
    for (int i = 0; i < 4; i++) {
        glEnableVertexAttribArray(i);
        glVertexAttribPointer(i, SIZE[i], GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)(sizeof(float) * AT[i]));
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(m.i.size() * sizeof(unsigned)), m.i.data(), GL_STATIC_DRAW);
    n = (int)m.i.size();
    glBindVertexArray(0);
}

void depthMap(GLuint& fbo, GLuint& tex, int n) {
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_DEPTH_COMPONENT24, n, n, 0, GL_DEPTH_COMPONENT, GL_UNSIGNED_INT, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_MODE, GL_COMPARE_REF_TO_TEXTURE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_COMPARE_FUNC, GL_LEQUAL);
    glGenFramebuffers(1, &fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, tex, 0);
    const GLenum none = GL_NONE;
    glDrawBuffers(1, &none);
    glReadBuffer(GL_NONE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

mat4 lightView(const vec3& at, float half, float depth) {
    return mat4::ortho(-half, half, -half, half, 0.f, 2.f * depth) * mat4::lookAt(at + LIGHT * depth, at, vec3(0, 1, 0));
}

} // namespace

bool SwissWorld::initCountry() {
    light_ = gfx::light();
    const Landscape& w = landscape();
    const std::string head = "#version 330 core\n", many = head + "#define INST\n", depth = head + "#define DEPTH\n", depthMany = many + "#define DEPTH\n";
    progWorld_ = ugl::program((head + shaders::WORLD_VS).c_str(), shaders::WORLD_FS, "swiss country");
    progMany_ = ugl::program((many + shaders::WORLD_VS).c_str(), shaders::WORLD_FS, "swiss train and firs");
    progDepth_ = ugl::program((depth + shaders::WORLD_VS).c_str(), shaders::DEPTH_FS, "swiss shadows");
    progDepthMany_ = ugl::program((depthMany + shaders::WORLD_VS).c_str(), shaders::DEPTH_FS, "swiss shadows (many)");
    progSky_ = ugl::program(ugl::FULLSCREEN_VS, shaders::SKY_FS, "swiss sky");
    progLake_ = ugl::program(shaders::LAKE_VS, shaders::LAKE_FS, "swiss lake");
    const Mesh* still[4] = {&w.land, &w.built, &w.tunnel, &w.clouds};
    Buf* bufs[4] = {&land_, &built_, &tunnel_, &clouds_};
    for (int k = 0; k < 4; k++) upload(bufs[k]->vao, bufs[k]->vbo, bufs[k]->ibo, bufs[k]->n, *still[k]);
    const Mesh* toys[TOYS] = {&w.fir, &w.loco, &w.coach, &w.balloon, &w.puff, &w.boat};
    static const int ROOM[TOYS] = {0, 2, 170, 10, 70, 6}; // (the most drawn at once)
    for (int k = 0; k < TOYS; k++) {
        Buf& b = toy_[k];
        upload(b.vao, b.vbo, b.ibo, b.n, *toys[k]);
        glGenBuffers(1, &toyVbo_[k]);
        glBindVertexArray(b.vao);
        glBindBuffer(GL_ARRAY_BUFFER, toyVbo_[k]);
        if (k == T_FIR) {
            many_[k] = w.firs;
            glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(w.firs.size() * sizeof(Inst)), w.firs.data(), GL_STATIC_DRAW);
        } else glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(ROOM[k] * sizeof(Inst)), nullptr, GL_DYNAMIC_DRAW);
        for (int i = 0; i < 3; i++) {
            glEnableVertexAttribArray(4 + i);
            glVertexAttribPointer(4 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Inst), (void*)(sizeof(vec4) * i));
            glVertexAttribDivisor(4 + i, 1);
        }
    }
    glGenVertexArrays(1, &glintVao_);
    glGenBuffers(1, &glintVbo_);
    glBindVertexArray(glintVao_);
    glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindBuffer(GL_ARRAY_BUFFER, glintVbo_);
    glints_ = (int)w.glints.size();
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(w.glints.size() * sizeof(vec3)), w.glints.data(), GL_STATIC_DRAW);
    glEnableVertexAttribArray(4);
    glVertexAttribPointer(4, 3, GL_FLOAT, GL_FALSE, sizeof(vec3), nullptr);
    glVertexAttribDivisor(4, 1);
    glBindVertexArray(0);

    if (std::getenv("REFALL_SWISS_LOG"))
        std::fprintf(stderr, "[swiss] triangles: land %d, built %d, tunnels %d, clouds %d, firs %d x %d, coach %d, balloon %d, puff %d\n", land_.n / 3, built_.n / 3, tunnel_.n / 3, clouds_.n / 3, (int)w.firs.size(), toy_[T_FIR].n / 3, toy_[T_COACH].n / 3, toy_[T_BALLOON].n / 3, toy_[T_PUFF].n / 3);
    shadowN_ = gfx::shadowSize(4096);
    trainN_ = 1024;
    depthMap(shadowFbo_, shadowTex_, shadowN_);
    depthMap(trainFbo_, trainTex_, trainN_);
    lightVP_ = lightView(vec3(-8.f, 10.f, 4.f), 150.f, 260.f);
    trainVP_ = lightView(vec3(0.f), 40.f, 80.f);
    return progWorld_ && progMany_ && progDepth_ && progDepthMany_ && progSky_ && progLake_;
}

void SwissWorld::freeCountry() {
    for (GLuint p : {progWorld_, progMany_, progDepth_, progDepthMany_, progSky_, progLake_}) glDeleteProgram(p);
    auto drop = [](Buf& b) { glDeleteVertexArrays(1, &b.vao); glDeleteBuffers(1, &b.vbo); glDeleteBuffers(1, &b.ibo); };
    for (Buf* b : {&land_, &built_, &tunnel_, &clouds_}) drop(*b);
    for (int k = 0; k < TOYS; k++) { drop(toy_[k]); glDeleteBuffers(1, &toyVbo_[k]); }
    glDeleteVertexArrays(1, &glintVao_);
    glDeleteBuffers(1, &glintVbo_);
    for (GLuint f : {shadowFbo_, trainFbo_}) glDeleteFramebuffers(1, &f);
    for (GLuint t : {shadowTex_, trainTex_}) glDeleteTextures(1, &t);
    worldMs_.destroy();
    worldT_.destroy();
}

// The poster's inks: three flat tones of each material.
void SwissWorld::mix() {
    const Poster& P = poster();
    auto set = [&](int m, const vec3& lit, const vec3& mid, const vec3& sh) { tones_[m * 3] = lit; tones_[m * 3 + 1] = mid; tones_[m * 3 + 2] = sh; };
    auto two = [&](int m, unsigned a, unsigned b) { set(m, hex(a), lerp(hex(a), hex(b), 0.55f), hex(b)); };
    const vec3 ink = hex(P.ink), white(1.f);
    for (int m = 0; m < MAT_COUNT; m++) set(m, white, white, white);
    set(M_GROUND, hex(P.meadowLit), hex(P.meadow), hex(P.meadowDk));
    two(M_STONE, P.stone, P.stoneSh);
    two(M_WALL, P.wall, P.wallSh);
    two(M_ROOF, P.roof, P.roofSh);
    two(M_TIMBER, P.timber, P.timber);
    set(M_TIMBER, hex(P.timber), hex(P.timber) * 0.82f, hex(P.timber) * 0.68f);
    two(M_WINDOW, P.window, P.window);
    two(M_FIR, P.treeLit, P.tree);
    two(M_LARCH, P.larchLit, P.larch);
    set(M_BED, lerp(hex(P.stone), hex(P.rock), 0.22f), lerp(hex(P.timber), hex(P.stoneSh), 0.3f), lerp(hex(P.stoneSh), hex(P.rockSh), 0.35f));
    const vec3 deep = hex(P.tunnel);
    set(M_TUNNEL, lerp(deep, hex(P.stoneSh), 0.62f), lerp(deep, hex(P.stoneSh), 0.24f), deep);
    set(M_CLOUD, hex(P.cloud), hex(P.cloudSh), hex(P.cloudSh));
    two(M_PATH, P.shore, P.stoneSh);
    set(M_WATER, hex(P.lakeLit), lerp(hex(P.lake), hex(P.lakeLit), 0.35f), hex(P.lake));
    set(M_DARK, lerp(ink, deep, 0.4f), lerp(ink, deep, 0.4f), lerp(ink, deep, 0.4f));
    set(M_LIVERY, hex(P.accent), hex(P.accent) * 0.86f, lerp(hex(P.accent), ink, 0.42f));
    set(M_CREAM, hex(P.paper), lerp(hex(P.paper), hex(P.wallSh), 0.35f), lerp(hex(P.paper), hex(P.wallSh), 0.75f));
    set(M_PUFF, hex(P.cloud), lerp(hex(P.cloud), hex(P.cloudSh), 0.55f), hex(P.cloudSh));
    set(M_FIELD, lerp(hex(P.meadowLit), hex(P.shore), 0.55f), lerp(hex(P.meadow), hex(P.shore), 0.2f), hex(P.meadowDk));
    set(M_LAMP, hex(P.sun), hex(P.sun), hex(P.sun));
    set(M_SAIL, hex(P.paper), hex(P.paper), lerp(hex(P.paper), hex(P.wallSh), 0.45f));
}

void SwissWorld::drawMany(int k) {
    if (many_[k].empty()) return;
    glBindVertexArray(toy_[k].vao);
    glDrawElementsInstanced(GL_TRIANGLES, toy_[k].n, GL_UNSIGNED_INT, nullptr, (GLsizei)many_[k].size());
}

// The country's own shadows, cast once for all: neither it nor the light moves.
void SwissWorld::layShadows() {
    glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    glViewport(0, 0, shadowN_, shadowN_);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glClear(GL_DEPTH_BUFFER_BIT);
    glDisable(GL_CULL_FACE);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.f);
    const float none[5] = {};
    for (GLuint p : {progDepth_, progDepthMany_}) {
        glUseProgram(p);
        ugl::setMat(p, "uVP", lightVP_);
        glUniform1fv(ugl::U(p, "uSink"), 5, none);
        set1f(p, "uWind", 0.f);
        set1f(p, "uTime", 0.f);
        if (p == progDepth_)
            for (const Buf* b : {&land_, &built_}) {
                glBindVertexArray(b->vao);
                glDrawElements(GL_TRIANGLES, b->n, GL_UNSIGNED_INT, nullptr);
            }
        else drawMany(T_FIR);
    }
    glDisable(GL_POLYGON_OFFSET_FILL);
    shadowLaid_ = true;
}

// The train, what flies to it, the balloons, the steam, the boats, where they are now.
void SwissWorld::fillTrain() {
    const Track& t = landscape().track;
    for (int k = 1; k < TOYS; k++) many_[k].clear();
    const Track::At cam = t.at(s_ - 9.f);
    const int side = ride_ > 0.5f && cam.out < 0.f ? cam.side : -1; // (the tunnel the camera is in)
    const bool rideHeld = std::getenv("REFALL_SWISS_RIDE") != nullptr;
    const int pref = rideHeld && cam.out < 0.f ? cam.side : side;
    // on the beats a hop runs down the train, stronger in a drop
    const float amp = (inDrop_ ? 0.16f : 0.05f) * (1.f - slow_);
    const double b2 = beat_ * 0.5;
    auto hopAt = [&](float off) {
        const float ph = (float)(b2 - std::floor(b2)) - off * 0.012f, x = ph - std::floor(ph);
        return amp * std::sin(PI * saturate(x / 0.3f)) * std::sin(PI * saturate(x / 0.3f));
    };
    auto fold = [&](float k) { // the train taken elsewhere: it folds away from its tail, comes out from its head
        if (hop_ < 0.f) return 1.f;
        return hop_ < 0.45f ? 1.f - smoothstepf(0.25f * (1.f - k), 0.2f + 0.25f * (1.f - k), hop_) : smoothstepf(0.45f + 0.3f * k, 0.65f + 0.3f * k, hop_);
    };
    auto seen = [&](const Track::At& a) { return a.out > -9.f || pref >= 0; };
    {
        const Track::At a = t.at(s_, pref);
        const float k = fold(0.f);
        if (seen(a) && k > 0.01f) many_[T_LOCO].push_back({vec4(a.pos + vec3(0, hopAt(0.f) * 0.5f, 0), k), vec4(a.fwd, 1.f), vec4(0, 0, 0, 1.f)});
    }
    // a coach on its way: from behind the well's paper, the row's size and shape, then a real coach, smaller and smaller, to its place
    const vec3 f = normalize(shown_.look - shown_.eye), r = normalize(cross(f, vec3(0, 1, 0))), u = cross(r, f);
    const float th = std::tan(shown_.fov * PI / 360.f);
    auto at = [&](float bx, float by, float D) { return shown_.eye + f * D + r * (bx / viewH_.y * D * th) + u * ((by - viewC_.y) / viewH_.y * D * th); };
    const int n = (int)coaches_.size();
    for (int i = 0; i < n && many_[T_COACH].size() < 168; i++) {
        const Coach& c = coaches_[i];
        const Track::At a = t.at(s_ - c.off, pref);
        const float k = fold((i + 1.f) / (n + 1.f));
        if (c.join < JOIN_S) {
            if (c.join <= 0.f) continue;
            const float x = c.join / JOIN_S, e = lerpf(x, x * x * (3.f - 2.f * x), 0.55f), D0 = 2.3f * viewH_.y / (8.f * th);
            const vec3 p0 = at(c.side * 1.f, c.y, D0), p1 = at(c.side * (layout::compact ? 7.5f : 17.5f), c.y + 3.f, D0 * 1.5f), p3 = a.pos, p2 = p3 + vec3(0, std::min(7.f, 0.16f * length(p3 - shown_.eye)), 0);
            const float m = 1.f - e;
            const vec3 p = p0 * (m * m * m) + p1 * (3.f * m * m * e) + p2 * (3.f * m * e * e) + p3 * (e * e * e);
            const vec3 fw = normalize(lerp(r * (dot(r, a.fwd) < 0.f ? -1.f : 1.f), a.fwd, smoothstepf(0.35f, 0.95f, x)));
            many_[T_COACH].push_back({vec4(p, 1.f), vec4(fw, lerpf(0.42f, 1.f, smoothstepf(0.05f, 0.5f, x))), vec4(c.a, c.b, c.drop, 1.f)});
            continue;
        }
        if (!seen(a) || k < 0.01f) continue;
        // (landed: it settles on its springs)
        const float x = c.join - JOIN_S, sq = 1.f - 0.3f * std::exp(-7.f * x) * std::cos(15.f * x);
        many_[T_COACH].push_back({vec4(a.pos + vec3(0, hopAt(c.off), 0), k), vec4(a.fwd, sq), vec4(c.a, c.b, c.drop, 1.f)});
    }
    for (size_t i = 0; i < balloons_.size() && many_[T_BALLOON].size() < 10; i++) {
        const Balloon& b = balloons_[i];
        if (b.t <= 0.f) continue;
        const float x = 1.f - std::exp(-0.75f * b.t), ph = (float)i * 2.1f;
        const vec3 foot(b.at.x, std::max(0.5f, landscape().ground(b.at.x, b.at.z)), b.at.z);
        vec3 p = lerp(foot, b.at, x);
        p += vec3(0.8f * std::sin(sceneT_ * 0.16f + ph), 0.6f * std::sin(sceneT_ * 0.27f + ph), 0.5f * std::cos(sceneT_ * 0.13f + ph)) * x;
        many_[T_BALLOON].push_back({vec4(p, 3.1f * smoothstepf(0.f, 0.9f, b.t)), vec4(std::cos(0.05f * sceneT_ + ph), 0.f, std::sin(0.05f * sceneT_ + ph), 1.f), vec4(b.a, b.b, b.drop, 1.f)});
    }
    for (const Puff& p : puffs_)
        if (p.t > 0.f && many_[T_PUFF].size() < 70) {
            const float x = p.t / 3.4f, k = p.size * (0.22f + 0.95f * std::sqrt(x)) * (1.f - smoothstepf(0.5f, 1.f, x)) * smoothstepf(3.f, 10.f, length(p.p - shown_.eye)); // (none in the camera's face)
            many_[T_PUFF].push_back({vec4(p.p, std::max(k, 0.01f)), vec4(1, 0, 0, 0.88f), vec4(0, 0, 0, 1.f)});
        }
    static const vec4 BOATS[] = {{-26.f, 42.f, 0.3f, 1.35f}, {28.f, 50.f, 3.4f, 1.25f}, {44.f, 31.f, -0.4f, 1.f}, {-58.f, 34.f, 2.7f, 1.1f}};
    for (const vec4& b : BOATS) {
        const float w = sceneT_ * 0.018f + b.z * 3.f, an = b.z + 0.35f * std::sin(w);
        many_[T_BOAT].push_back({vec4(b.x + 5.f * std::sin(w), 0.05f + 0.05f * std::sin(sceneT_ * 0.9f + b.x), b.y + 1.6f * std::cos(w), b.w * 1.25f), vec4(std::cos(an), 0.03f * std::sin(sceneT_ * 0.7f + b.y), std::sin(an), 1.f), vec4(0, 0, 0, 1.f)});
    }
    for (int k = 1; k < TOYS; k++) {
        if (many_[k].empty()) continue;
        glBindBuffer(GL_ARRAY_BUFFER, toyVbo_[k]);
        glBufferSubData(GL_ARRAY_BUFFER, 0, (GLsizeiptr)(many_[k].size() * sizeof(Inst)), many_[k].data());
    }
}

// The train's shadow, round what the camera looks at.
void SwissWorld::trainShadow() {
    const Track::At a = landscape().track.at(s_ - 12.f);
    const float half = ride_ > 0.5f ? 34.f : 60.f;
    // (held to the map's own texels, so the shadow does not crawl)
    vec3 at = a.pos;
    const vec3 z = LIGHT, x = normalize(cross(vec3(0, 1, 0), z)), y = cross(z, x);
    const float tx = 2.f * half / trainN_;
    const float du = dot(at, x), dv = dot(at, y);
    at += x * (std::floor(du / tx) * tx - du) + y * (std::floor(dv / tx) * tx - dv);
    trainVP_ = lightView(at, half, 90.f);
    glBindFramebuffer(GL_FRAMEBUFFER, trainFbo_);
    glViewport(0, 0, trainN_, trainN_);
    glClear(GL_DEPTH_BUFFER_BIT);
    glEnable(GL_POLYGON_OFFSET_FILL);
    glPolygonOffset(1.5f, 2.f);
    const GLuint p = progDepthMany_;
    const float none[5] = {};
    glUseProgram(p);
    ugl::setMat(p, "uVP", trainVP_);
    glUniform1fv(ugl::U(p, "uSink"), 5, none);
    set1f(p, "uWind", 0.f);
    drawMany(T_LOCO);
    drawMany(T_COACH);
    glDisable(GL_POLYGON_OFFSET_FILL);
}

void SwissWorld::dress(GLuint p, const mat4& vp, bool mirror) {
    const Poster& P = poster();
    glUseProgram(p);
    ugl::setMat(p, "uVP", vp);
    ugl::setMat(p, "uLightVP", lightVP_);
    ugl::setMat(p, "uTrainVP", trainVP_);
    glUniform1fv(ugl::U(p, "uSink"), 5, sink_);
    set1f(p, "uTime", sceneT_);
    set1f(p, "uWind", 0.6f + 0.4f * lv_);
    set1f(p, "uMirror", mirror ? 1.f : 0.f);
    set3f(p, "uEye", shown_.eye);
    set3f(p, "uL", LIGHT);
    set4f(p, "uHaze", P.haze0, P.hazeReach, P.hazeMost, P.larches);
    glUniform3fv(ugl::U(p, "uTone"), MAT_COUNT * 3, &tones_[0].x);
    vec3 paint[8];
    for (int i = 0; i < 7; i++) paint[i] = hex(P.pieces[i]);
    paint[7] = hex(P.accent);
    glUniform3fv(ugl::U(p, "uPaint"), 8, &paint[0].x);
    for (int i = 0; i < 7; i++) paint[i] = pieceColor(i, 1.f);
    glUniform3fv(ugl::U(p, "uPaintDrop"), 8, &paint[0].x);
    const vec3 sn = hex(P.snow), ss = hex(P.snowSh), rk = hex(P.rock), rs = hex(P.rockSh);
    const vec3 rock[3] = {lerp(rk, sn, 0.3f), rk, rs}, snow[3] = {sn, lerp(sn, ss, 0.5f), ss}, alp[3] = {hex(P.alpLit), hex(P.alp), hex(P.alpSh)};
    // (the cliffs in the meadows: the masonry's own stone, greyer)
    const vec3 st = hex(P.stone), sh = hex(P.stoneSh), cliff[3] = {lerp(st, sh, 0.5f), lerp(sh, rk, 0.12f), lerp(sh, hex(P.ink), 0.3f)};
    glUniform3fv(ugl::U(p, "uCliff"), 3, &cliff[0].x);
    glUniform3fv(ugl::U(p, "uRock"), 3, &rock[0].x);
    glUniform3fv(ugl::U(p, "uSnowC"), 3, &snow[0].x);
    glUniform3fv(ugl::U(p, "uAlp"), 3, &alp[0].x);
    set3f(p, "uShore", hex(P.shore));
    set3f(p, "uHazeC", hex(P.haze));
    set3f(p, "uTunnel", hex(P.tunnel));
    set4f(p, "uLand", P.snowLine, 9.f, P.greenTop, 0.f);
    set1f(p, "uTrainShade", light_ ? 0.f : 1.f);
    set1f(p, "uCool", smoothstepf(0.f, 1.f, slow_));
    set1i(p, "uShadow", 1);
    set1i(p, "uShadowT", 2);
}

void SwissWorld::drawCountry(GLuint fbo) {
    const Poster& P = poster();
    if (!shadowLaid_) layShadows();
    fillTrain();
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glDisable(GL_BLEND);
    glDisable(GL_CULL_FACE);
    if (!light_) trainShadow();
    worldMs_.bind();
    glClear(GL_DEPTH_BUFFER_BIT);

    const vec3 f = normalize(shown_.look - shown_.eye), r = normalize(cross(f, vec3(0, 1, 0))), u = cross(r, f);
    const float th = std::tan(shown_.fov * PI / 360.f), aspect = (float)width_ / height_;
    const float az = P.sunAz * PI / 180.f, el = P.sunEl * PI / 180.f;
    const vec3 sun(std::sin(az) * std::cos(el), std::sin(el), -std::cos(az) * std::cos(el));
    glDisable(GL_DEPTH_TEST);
    glUseProgram(progSky_);
    set3f(progSky_, "uRight", r * (th * aspect));
    set3f(progSky_, "uUp", u * th);
    set3f(progSky_, "uFwd", f);
    set3f(progSky_, "uTop", hex(P.skyTop));
    set3f(progSky_, "uMid", hex(P.skyMid));
    set3f(progSky_, "uLow", hex(P.skyBot));
    set3f(progSky_, "uSunC", hex(P.sun));
    set3f(progSky_, "uSun", sun);
    set1f(progSky_, "uSunR", P.sunR);
    set1f(progSky_, "uCool", smoothstepf(0.f, 1.f, slow_));
    set1f(progSky_, "uDusk", 0.f);
    ugl::drawFullscreen();
    glEnable(GL_DEPTH_TEST);

    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, shadowTex_);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, trainTex_);
    glActiveTexture(GL_TEXTURE0);
    dress(progWorld_, worldVP_, false);
    glBindVertexArray(clouds_.vao);
    glDrawElements(GL_TRIANGLES, clouds_.n, GL_UNSIGNED_INT, nullptr);

    {
        // the country in the lake, the lake over it
        set1f(progWorld_, "uMirror", 1.f);
        for (const Buf* b : {&land_, &built_}) {
            glBindVertexArray(b->vao);
            glDrawElements(GL_TRIANGLES, b->n, GL_UNSIGNED_INT, nullptr);
        }
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
        const GLuint p = progLake_;
        glUseProgram(p);
        ugl::setMat(p, "uVP", worldVP_);
        set3f(p, "uRightDir", normalize(vec3(r.x, 0.f, r.z)));
        set3f(p, "uEye", shown_.eye);
        set1f(p, "uTime", sceneT_);
        const float sl = std::hypot(sun.x, sun.z);
        set4f(p, "uSunPath", sun.x / sl, sun.z / sl, P.sunPath, 0.f);
        set3f(p, "uLake", hex(P.lake));
        set3f(p, "uLakeLit", hex(P.lakeLit));
        set1f(p, "uCool", smoothstepf(0.f, 1.f, slow_));
        set1f(p, "uClear", 0.72f);
        set1f(p, "uGlint", 0.f);
        glBindVertexArray(glintVao_);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, 1);
        set1f(p, "uGlint", 1.f);
        glDepthMask(GL_FALSE);
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, glints_);
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glUseProgram(progWorld_);
        set1f(progWorld_, "uMirror", 0.f);
    }
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    dress(progMany_, worldVP_, false);
    for (int k : {T_LOCO, T_COACH, T_BALLOON, T_BOAT, T_PUFF}) drawMany(k);
    glUseProgram(progWorld_);
    for (const Buf* b : {&built_, &land_, &tunnel_}) {
        glBindVertexArray(b->vao);
        glDrawElements(GL_TRIANGLES, b->n, GL_UNSIGNED_INT, nullptr);
    }
    glUseProgram(progMany_);
    drawMany(T_FIR);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glBindVertexArray(0);

    worldMs_.resolve(worldT_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    ugl::drawTexture(worldT_.tex);
}
