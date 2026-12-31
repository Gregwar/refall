// VECTOR: a color tube, and a butterfly drawn by nothing but beams following a strange attractor (butterfly.cpp).
//
// This file is the tube: the beams of any color, the phosphor that keeps them a little, the glow, the glass; the board
// (each piece one lit shape with a beam running along its contour), its clears, and the clocks the music gives. The board
// and the picture ignore each other: a cleared row folds up and goes out inside the well, and the butterfly follows the
// song alone.
#include "worlds/vector/vector.hpp"

#include "layout.hpp"
#include "ugl.hpp"
#include "worlds/registry.hpp"

#include <algorithm>
#include <cmath>

#include "worlds/vector/shaders.hpp"

using namespace ugl;

namespace {
// The variants: the well's and the HUD's light (linear), the pieces' seven colors (I O T S Z J L), then the picture's:
// the wings' rim and the oldest afterglow, the dust, the wings' eye, their body.
const VectorVariant VARIANTS[4] = {
    {"MORPHO", {0.45f, 0.80f, 1.00f}, {0x4FF0FF, 0xFFE84F, 0xC77BFF, 0x4FF09A, 0xFF5C8A, 0x4F86FF, 0xFFA04F}, {0x2B3CE0, 0x86B8FF, 0xFFD84A, 0x0A96FF}},
    {"MONARCH", {1.00f, 0.55f, 0.16f}, {0xFFF1C4, 0xFFC928, 0xFF6F9E, 0xB4E650, 0xFF4A2E, 0x5FB4E8, 0xFF8C1F}, {0xB02A18, 0xFFC890, 0xFFF2B0, 0xFF8A14}},
    {"LUNA", {0.62f, 1.00f, 0.70f}, {0x7CFFF0, 0xF6FF6A, 0xD9A6FF, 0x5CEE6C, 0xFF7488, 0x5C94FF, 0xFFB04E}, {0x149C80, 0xC8FFD8, 0xFF9AC0, 0x4CF05A}},
    {"PEACOCK", {0.95f, 0.45f, 0.90f}, {0x3FE8E0, 0xFFD94A, 0xFF5FD2, 0x7DEB5A, 0xFF5A5A, 0x7A6BFF, 0xFF9E50}, {0x6A28D8, 0xF0B8FF, 0x39F0D0, 0xFF4FC4}},
};

constexpr float WELL_X = 5.12f, WELL_BOT = -10.12f, WELL_TOP = 10.05f, WELL_DEPTH = 1.6f;
vec3 hexLin(unsigned h) { return toLinear(vec3((h >> 16 & 255) / 255.f, (h >> 8 & 255) / 255.f, (h & 255) / 255.f)); }
const int NX[8] = {1, -1, 0, 0, 1, -1, 1, -1}, NY[8] = {0, 0, -1, 1, -1, -1, 1, 1}; // (game rows go down)
} // namespace

const VectorVariant& VectorWorld::pal() const { return VARIANTS[var_]; }

// The variant's colors, linear (a phosphor's is purer than a screen's: the pieces a little over their table's saturation).
void VectorWorld::colors() {
    for (int i = 0; i < 7; i++) {
        const vec3 c = hexLin(pal().piece[i]), g(luminance(c)), v = g + (c - g) * 1.28f;
        pieceC_[i] = vec3(std::max(0.f, v.x), std::max(0.f, v.y), std::max(0.f, v.z));
    }
    for (int i = 0; i < 4; i++) worldC_[i] = hexLin(pal().world[i]);
}

// ---- Setup

bool VectorWorld::init(int width, int height) {
    pLine_ = program(vector_shaders::LINE_VS, vector_shaders::LINE_FS, "tube-beams");
    pCell_ = program(vector_shaders::CELL_VS, vector_shaders::CELL_FS, "tube-pieces");
    pPanel_ = program(vector_shaders::PANEL_VS, vector_shaders::PANEL_FS, "tube-panels");
    pDecay_ = program(FULLSCREEN_VS, vector_shaders::DECAY_FS, "tube-persistence");
    pDown_ = program(FULLSCREEN_VS, vector_shaders::DOWN_FS, "tube-bloom-down");
    pUp_ = program(FULLSCREEN_VS, vector_shaders::UP_FS, "tube-bloom-up");
    pComp_ = program(FULLSCREEN_VS, vector_shaders::COMPOSITE_FS, "tube-glass");
    const float corners[8] = {0, -1, 1, -1, 0, 1, 1, 1};
    glGenBuffers(1, &corner_);
    glBindBuffer(GL_ARRAY_BUFFER, corner_);
    glBufferData(GL_ARRAY_BUFFER, sizeof(corners), corners, GL_STATIC_DRAW);
    auto instanced = [&](GLuint& vao, GLuint& vbo, int n) {
        glGenBuffers(1, &vbo);
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glBindBuffer(GL_ARRAY_BUFFER, corner_);
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
        for (int i = 0; i < n; i++) {
            glEnableVertexAttribArray(1 + i);
            glVertexAttribDivisor(1 + i, 1);
        }
    };
    instanced(vao_, vbo_, 4);
    instanced(cellVao_, cellVbo_, 3);
    glGenBuffers(1, &panelVbo_);
    glGenVertexArrays(1, &panelVao_);
    glBindVertexArray(panelVao_);
    glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    glBindVertexArray(0);
    resize(width, height);
    return glGetError() == GL_NO_ERROR;
}

void VectorWorld::resize(int width, int height) {
    width_ = std::max(1, width);
    height_ = std::max(1, height);
    px_ = height_ / 1080.f;
    vp_ = layout::camera(width_, height_).vp;
    targets();
}

VectorWorld::~VectorWorld() {
    freeTargets();
    for (GLuint p : {pLine_, pCell_, pPanel_, pDecay_, pDown_, pUp_, pComp_})
        if (p) glDeleteProgram(p);
    GLuint b[4] = {corner_, vbo_, cellVbo_, panelVbo_}, v[3] = {vao_, cellVao_, panelVao_};
    glDeleteBuffers(4, b);
    glDeleteVertexArrays(3, v);
}

void VectorWorld::freeTargets() {
    if (!fbo_[0]) return;
    glDeleteFramebuffers(4, fbo_);
    glDeleteTextures(4, tex_);
    glDeleteFramebuffers(MIPS, bFbo_);
    glDeleteTextures(MIPS, bTex_);
    fbo_[0] = 0;
}

void VectorWorld::targets() {
    freeTargets();
    auto make = [](GLuint& tex, int w, int h) {
        glGenTextures(1, &tex);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, w, h, 0, GL_RGBA, GL_HALF_FLOAT, nullptr);
        for (GLenum p : {GL_TEXTURE_MIN_FILTER, GL_TEXTURE_MAG_FILTER}) glTexParameteri(GL_TEXTURE_2D, p, GL_LINEAR);
        for (GLenum p : {GL_TEXTURE_WRAP_S, GL_TEXTURE_WRAP_T}) glTexParameteri(GL_TEXTURE_2D, p, GL_CLAMP_TO_EDGE);
    };
    glGenFramebuffers(4, fbo_);
    for (int i = 0; i < 4; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, fbo_[i]);
        make(tex_[i], width_, height_);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex_[i], 0);
        glClearColor(0, 0, 0, 0);
        glClear(GL_COLOR_BUFFER_BIT);
    }
    int w = width_, h = height_;
    glGenFramebuffers(MIPS, bFbo_);
    for (int i = 0; i < MIPS; i++) {
        w = std::max(1, w / 2);
        h = std::max(1, h / 2);
        bw_[i] = w;
        bh_[i] = h;
        glBindFramebuffer(GL_FRAMEBUFFER, bFbo_[i]);
        make(bTex_[i], w, h);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, bTex_[i], 0);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ---- The song

void VectorWorld::setSong(const SongLook& l, float) {
    if (l.variant >= 0) var_ = l.variant % 4;
    else {
        const int idx = ((int)std::lround(l.hue / TAU * 24.f) % 24 + 24) % 24;
        var_ = ((idx + 3) / 6) % 4;
        if (var_ == l.avoidVariant) var_ = (var_ + 1 + (int)(l.seed % 3)) % 4;
    }
    colors();
    if (hasSong_) degauss_ = 0.6f;
    hasSong_ = true;
    butterfly_.song(l.duration, worldC_[2], worldC_[3], worldC_[0], worldC_[1]);
}

void VectorWorld::setLevel(int level, float, float seconds, float) {
    lvTo_ = (float)level;
    if (level < 2) inDrop_ = false;
    if (seconds < 0.1f) lv_ = lvTo_;
}

void VectorWorld::drop(float) {
    inDrop_ = true;
    dropT_ = 0.f;
    barT_ = 0.f;
    butterfly_.hit();
}

TransitionHints VectorWorld::hints() const {
    TransitionHints h;
    h.background = pal().ink * 0.004f;
    h.ink = pal().ink * 0.6f;
    h.accent = pal().ink;
    h.styles = TS_REBUILD | TS_RIPPLE | TS_TILES;
    return h;
}

vec2 VectorWorld::project(const vec3& p) const {
    const vec4 c = vp_ * vec4(p, 1.f);
    if (c.w <= 1e-4f) return {-1000, -1000};
    return {(c.x / c.w * 0.5f + 0.5f) * width_, (0.5f - c.y / c.w * 0.5f) * height_};
}

// ---- Beams and cells

void VectorWorld::beam(const vec3& a, const vec3& b, const vec3& ca, const vec3& cb, float width, float hotA, float hotB, int layer) {
    const float m = std::max(std::max(ca.x + cb.x, ca.y + cb.y), std::max(ca.z + cb.z, hotA + hotB));
    if (m <= 0.008f) return;
    float w = std::fabs(width) * 1.15f * px_;
    if (layer) w = std::max(w, 0.6f);
    beams_.push_back({vec4(a, width < 0 ? -w : w), vec4(b, (float)layer), vec4(ca, hotA), vec4(cb, hotB)});
}

void VectorWorld::cell(const vec3& c, float size, int mask, int type, float drop, float in, float hot, float sx, float sy) {
    cells_.push_back({vec4(c, size), vec4((float)mask, (float)type + 0.9f * drop, in, hot), {sx, sy}});
}

void VectorWorld::shape(const int q[4][2], const vec3& org, float size, int type, float in, float hot) {
    for (int i = 0; i < 4; i++) {
        if (org.y - q[i][1] * size > 12.f && size >= 1.f) continue; // still above the picture
        int m = 0;
        for (int j = 0; j < 4; j++)
            for (int d = 0; d < 8; d++)
                if (q[j][0] == q[i][0] + NX[d] && q[j][1] == q[i][1] + NY[d]) m |= 1 << d;
        cell(org + vec3((float)q[i][0], (float)-q[i][1], 0) * size, size, m, type, dropLoose(), in, hot);
    }
}

// ---- The board

void VectorWorld::board(const Game& g) {
    const float gain = 1.f - 0.6f * dim_;
    const vec3 ink = pal().ink * gain;
    {
        const vec3 c = ink * 0.72f, bk = ink * 0.2f;
        const vec3 bl(-WELL_X, WELL_BOT, 0), br(WELL_X, WELL_BOT, 0), tl(-WELL_X, WELL_TOP, 0), tr(WELL_X, WELL_TOP, 0), z(0, 0, -WELL_DEPTH);
        const float hot = 0.05f + 0.6f * flashWell_ * gain;
        beam(tl, bl, c, c, -1.4f, hot, hot, 1);
        beam(bl, br, c, c, -1.4f, hot, hot, 1);
        beam(br, tr, c, c, -1.4f, hot, hot, 1);
        beam(tl, tl + vec3(-0.45f, 0, 0), c, c, -1.4f, hot, hot, 1);
        beam(tr, tr + vec3(0.45f, 0, 0), c, c, -1.4f, hot, hot, 1);
        beam(tl + z, bl + z, bk, bk, 1.f, 0, 0, 1);
        beam(bl + z, br + z, bk, bk, 1.f, 0, 0, 1);
        beam(br + z, tr + z, bk, bk, 1.f, 0, 0, 1);
        for (const vec3& p : {bl, br, tl, tr}) beam(p, p + z, bk * 1.3f, bk, 1.f, 0, 0, 1);
        for (int r = 1; r < 20; r++) {
            const float y = WELL_BOT + 0.12f + r, len = r % 5 == 0 ? 0.42f : 0.18f;
            for (float s : {-1.f, 1.f}) beam(vec3(s * WELL_X, y, -WELL_DEPTH), vec3(s * (WELL_X - len), y, -WELL_DEPTH), bk, bk, 1.f, 0, 0, 1);
        }
        for (int x = 1; x < 10; x++)
            beam(vec3(-5.f + x, WELL_BOT, -WELL_DEPTH), vec3(-5.f + x, WELL_BOT + 0.18f, -WELL_DEPTH), bk * 0.8f, bk * 0.8f, 1.f, 0, 0, 1);
    }
    for (int y = 0; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++) {
            const Cell& c = g.cell(x, y);
            if (c.type < 0) continue;
            int m = 0;
            for (int d = 0; d < 8; d++) {
                const int nx = x + NX[d], ny = y + NY[d];
                if (nx < 0 || nx >= Game::W || ny < 0 || ny >= Game::H) continue;
                if (std::fabs(g.rowOffset(ny) - g.rowOffset(y)) > 0.01f) continue; // rows still coming down
                if (g.cell(nx, ny).type >= 0 && g.samePiece(x, y, nx, ny)) m |= 1 << d;
            }
            const float age = (1.f - c.flash) * Game::LOCK_FX_SECONDS;
            const float hot = std::exp(-age / 0.13f) * (c.dropped ? 0.5f : 0.3f) * (1.f - 0.8f * dropAt(x, y)); // (in the drop its color holds as it lands)
            const vec3 at = layout::cellPos((float)x, y - g.rowOffset(y));
            cell(at, 1.f, m, c.type, dropAt(x, y), 0.92f * gain * layout::shownLit(at.y), hot * gain);
        }
    if (g.hasPiece() && !g.over()) {
        const Piece& p = g.piece();
        int q[4][2];
        g.pieceCells(p, q);
        const int gy = g.ghostY();
        if (gy > p.y) shape(q, layout::cellPos(0, (float)(gy - p.y)), 1.f, p.type, 0.62f * gain, -1.f);
        shape(q, layout::cellPos(0, g.pieceVisualY() - p.y), 1.f, p.type, lerpf(1.08f, 0.92f, dropLoose()) * gain, (0.05f + 0.25f * g.lockProgress() * g.lockProgress()) * (1.f - dropLoose()) * gain);
    }
    auto preview = [&](int type, const vec3& at, float s, float in) {
        int q[4][2];
        g.pieceCells(Piece{type, 0, 0, 0}, q);
        float x0 = 9, x1 = -9, y0 = 9, y1 = -9;
        for (auto& c : q) {
            x0 = std::min(x0, (float)c[0]); x1 = std::max(x1, (float)c[0]);
            y0 = std::min(y0, (float)c[1]); y1 = std::max(y1, (float)c[1]);
        }
        shape(q, at + vec3(-(x0 + x1) * 0.5f, (y0 + y1) * 0.5f, 0) * s, s, type, in * gain, 0.f);
    };
    if (g.holdType() >= 0) preview(g.holdType(), layout::HOLD_CENTER, layout::previewScale(0), g.holdUsed() ? 0.35f : 0.95f);
    for (int i = 0; i < 3; i++)
        if (g.next(i) >= 0) preview(g.next(i), layout::nextCenter(i), layout::previewScale(i), i == 0 ? 1.f : lerpf(0.8f, 1.f, dropLoose()));
    for (float s : {-1.f, 1.f}) {
        const vec3 c = ink * 0.32f, a(s * (layout::COL_X - 2.f), 8.85f, 0), b(s * (layout::COL_X + 2.f), 8.85f, 0), d(0, -0.2f, 0);
        beam(a, b, c, c, 1.f, 0, 0, 1);
        beam(a, a + d, c, c, 1.f, 0, 0, 1);
        beam(b, b + d, c, c, 1.f, 0, 0, 1);
    }
}

// ---- Clears: each cell folds into a line, then a point, where it is: nothing leaves the well.

void VectorWorld::onEvent(const GameEvent& ev, const Game&) {
    if (ev.type == GameEvent::Clear) {
        for (auto& c : ev.cells) {
            int m = 0;
            for (auto& o : ev.cells)
                if (o.y == c.y && o.type == c.type && std::abs(o.x - c.x) == 1) m |= o.x > c.x ? 1 : 2;
            folds_.push_back({layout::cellPos((float)c.x, (float)c.y), c.type, m, 0.f, std::fabs(c.x - 4.5f) * 0.012f, dropAt(c.x, c.y)}); // from the middle out
        }
        if (ev.count >= 4) flashWell_ = 0.5f;
    } else if (ev.type == GameEvent::TopOut) {
        for (auto& c : ev.cells) folds_.push_back({layout::cellPos((float)c.x, (float)c.y), c.type, 0, 0.f, (c.y - 2) * 0.035f, dropAt(c.x, c.y)});
        overT_ = 0.f;
    }
}

void VectorWorld::folds(float dt, bool draw) {
    for (auto& f : folds_) {
        f.t += dt * clearPace_;
        f.drop = thrownAt(f.drop);
        const float u = saturate((f.t - f.delay) / 0.2f);
        if (u >= 1.f || !draw) continue;
        const float sy = std::max(0.07f, 1.f - 1.6f * u), sx = 1.f - smoothstepf(0.45f, 1.f, u);
        cell(f.p, 1.f, f.mask, f.type, f.drop, 1.f + 0.5f * u, 0.12f, std::max(0.05f, sx), sy);
    }
    folds_.erase(std::remove_if(folds_.begin(), folds_.end(), [](const Fold& f) { return f.t > f.delay + 0.2f; }), folds_.end());
}

// ---- The HUD: the stroke font, in the tube's light

void VectorWorld::hudLine(const HudText& h, text::Line& out) {
    const float a = std::min(1.f, h.alpha), b = saturate(bridge_.amount);
    vec3 c = pal().ink * ((h.accent ? 1.25f : 1.05f) * a * hudGain_) + vec3((h.accent ? 0.2f : 0.06f) * a);
    const float mx = std::max(c.x, std::max(c.y, c.z));
    c = c * (mx / (mx + 0.03f));
    auto ex = [&](const vec3& v) { return toSrgb(vec3(1.f - std::exp(-v.x), 1.f - std::exp(-v.y), 1.f - std::exp(-v.z))); };
    const vec3 ink = ex(c * 1.2f);
    out.add(h.text, vectorFont(), 6.f * h.scale * 1.2f, b > 0.001f ? lerp(ink, toSrgb(bridge_.ink), b) : ink, 2.f / 6.f, hudOn_);
    out.look.glow = ex(c * 0.35f);
    out.look.glowA = 0.6f * (1.f - b);
    out.look.glowW = 0.18f;
    // (a thin dark halo: the letters stay readable over a line of the world)
    out.look.halo = vec3(0, 0, 0);
    out.look.haloA = 0.75f * (1.f - b);
    out.look.haloW = 0.35f;
}

// ---- The frame

void VectorWorld::render(const Frame& f, GLuint fbo) {
    const MusicState& mu = f.music;
    const float dt = f.dt, wdt = f.paused ? 0.f : dt;
    slow_ = approach(slow_, bonus_ ? 1.f : 0.f, 3.f, dt);
    const float w = wdt * lerpf(1.f, 0.35f, slow_);
    time_ += w;
    lv_ = approach(lv_, lvTo_, lvTo_ > lv_ ? 3.2f : 1.8f, wdt);
    if (std::fabs(lv_ - lvTo_) < 0.002f) lv_ = lvTo_;
    wMid_ = smoothstepf(0.f, 1.f, lv_);
    wPeak_ = smoothstepf(1.f, 2.f, lv_);
    dropT_ += wdt;
    const bool on = inDrop_ && (mu.inDrop || dropT_ < 1.f || !mu.hasSong);
    barT_ += wdt;
    const long long bi = (long long)std::floor(mu.beat);
    if (mu.hasSong && !f.paused && bi != lastBeat_) {
        if (lastBeat_ >= 0 && bi == lastBeat_ + 1 && ((bi % 4) + 4) % 4 == 0 && dropT_ > 0.3f) barT_ = 0.f;
        lastBeat_ = bi;
    }
    if (!mu.hasSong) lastBeat_ = -1;
    swell_ = approach(swell_, 0.f, 2.f, dt);
    degauss_ = std::max(0.f, degauss_ - dt * 1.4f);
    flashWell_ = approach(flashWell_, 0.f, 4.f, dt);
    dim_ = approach(dim_, f.dim || f.paused ? 1.f : 0.f, 3.f, dt);
    if (overT_ >= 0.f && !f.bare) {
        if (!f.game.over()) overT_ = -1.f;
        else overT_ += dt;
    }

    const float still = 1.f - bridge_.amount;
    const float yaw = (0.008f + 0.014f * wPeak_) * std::sin(time_ * 0.17f) * still;
    const layout::Camera cam = layout::camera(width_, height_, 1.f, yaw);
    vp_ = cam.vp;

    beams_.clear();
    cells_.clear();
    {
        Butterfly::Music m;
        m.dt = w;
        m.slow = slow_;
        m.time = time_;
        m.beat = mu.beat;
        m.bpm = mu.bpm;
        m.song = mu.hasSong;
        m.mid = wMid_;
        m.peak = wPeak_;
        m.barT = barT_;
        m.drop = on;
        const float light = (1.f - 0.6f * dim_) * still, halfH = std::tan(cam.fovDeg * 0.5f * PI / 180.f);
        butterfly_.draw(m, cam.dist, halfH * width_ / height_, halfH, [&](const vec3& a, const vec3& b, const vec3& ca, const vec3& cb, float width, float ha, float hb) {
            beam(a, b, ca * light, cb * light, width, ha * light, hb * light, 0);
        });
    }
    const float drop = saturate(butterfly_.spread());
    const size_t worldEnd = beams_.size();
    folds(wdt, !f.bare);
    if (!f.bare) board(f.game);

    // the phosphor keeps the last frame a little
    const int pair = f.bare ? 2 : 0, prev = pair + cur_[pair / 2];
    cur_[pair / 2] ^= 1;
    const int acc = pair + cur_[pair / 2];
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_[acc]);
    glViewport(0, 0, width_, height_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glUseProgram(pDecay_);
    set1i(pDecay_, "uPrev", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_[prev]);
    double& last = accTime_[pair / 2];
    const float ddt = last < 0.0 ? dt : (float)std::clamp(f.time - last, 0.0, 0.1);
    last = f.time;
    set1f(pDecay_, "uDecay", std::exp(-ddt / lerpf(lerpf(0.022f, 0.012f, drop), 0.05f, std::max(slow_, overT_ >= 0.f ? 0.7f : 0.f))));
    drawFullscreen();

    glUseProgram(pLine_);
    setMat(pLine_, "uVP", vp_);
    set2f(pLine_, "uRes", (float)width_, (float)height_);
    set1f(pLine_, "uDist", cam.dist);
    {
        const vec3 q[4] = {{-WELL_X - 0.05f, WELL_BOT - 0.05f, 0}, {WELL_X + 0.05f, WELL_BOT - 0.05f, 0}, {WELL_X + 0.05f, WELL_TOP + 1.6f, 0}, {-WELL_X - 0.05f, WELL_TOP + 1.6f, 0}};
        float qv[8], rv[8];
        for (int i = 0; i < 4; i++) {
            const vec2 p = project(q[i]);
            qv[i * 2] = p.x;
            qv[i * 2 + 1] = height_ - p.y;
        }
        glUniform2fv(U(pLine_, "uQuad"), 4, qv);
        const float* col[2] = {layout::LEFT_COLUMN, layout::RIGHT_COLUMN};
        for (int i = 0; i < 2; i++) {
            const vec2 a = project(vec3(col[i][0], col[i][1], 0)), b = project(vec3(col[i][2], col[i][3], 0));
            rv[i * 4] = std::min(a.x, b.x);
            rv[i * 4 + 2] = std::max(a.x, b.x);
            rv[i * 4 + 1] = height_ - std::max(a.y, b.y);
            rv[i * 4 + 3] = height_ - std::min(a.y, b.y);
        }
        glUniform4fv(U(pLine_, "uRects"), 2, rv);
        set1f(pLine_, "uQuadDim", f.bare ? 1.f : 0.f);
        set1f(pLine_, "uQuadPad", std::fabs(project(vec3(1, 0, 0)).x - project(vec3(0, 0, 0)).x) * 0.9f);
        set1f(pLine_, "uRectDim", f.bare ? 1.f : lerpf(0.13f, 0.07f, drop));
    }
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, beams_.size() * sizeof(Beam), beams_.data(), GL_STREAM_DRAW);
    auto draw = [&](size_t first, size_t n) {
        if (!n) return;
        for (int i = 0; i < 4; i++) glVertexAttribPointer(1 + i, 4, GL_FLOAT, GL_FALSE, sizeof(Beam), (void*)(first * sizeof(Beam) + i * sizeof(vec4)));
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)n);
    };
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE); // (of no account to a maximum, but a driver may build the program again for another)
    glBlendEquation(GL_MAX);
    draw(0, worldEnd);
    draw(worldEnd, beams_.size() - worldEnd);
    if (!cells_.empty()) {
        glUseProgram(pCell_);
        setMat(pCell_, "uVP", vp_);
        set2f(pCell_, "uRes", (float)width_, (float)height_);
        set1f(pCell_, "uLine", 0.85f);
        float c[21];
        for (int i = 0; i < 7; i++) {
            const vec3& v = pieceC_[i];
            c[i * 3] = v.x; c[i * 3 + 1] = v.y; c[i * 3 + 2] = v.z;
        }
        glUniform3fv(U(pCell_, "uCol"), 7, c);
        for (int i = 0; i < 7; i++) {
            const vec3 v = blockColor(pieceC_[i], i, 1.f); // (what the glass turns into this color)
            const float at = std::min(0.88f, 0.68f / std::max(std::max(v.x, v.y), std::max(v.z, 0.1f))), l[3] = {v.x * at, v.y * at, v.z * at};
            for (int k = 0; k < 3; k++) c[i * 3 + k] = -std::log(1.f - std::min(l[k], 0.7f));
        }
        glUniform3fv(U(pCell_, "uDrop"), 7, c);
        glBindVertexArray(cellVao_);
        glBindBuffer(GL_ARRAY_BUFFER, cellVbo_);
        glBufferData(GL_ARRAY_BUFFER, cells_.size() * sizeof(CellI), cells_.data(), GL_STREAM_DRAW);
        for (int i = 0; i < 3; i++) glVertexAttribPointer(1 + i, i == 2 ? 2 : 4, GL_FLOAT, GL_FALSE, sizeof(CellI), (void*)(i * sizeof(vec4)));
        glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)cells_.size());
    }
    if (!f.panels.empty()) { // refall-scene's menu
        glUseProgram(pPanel_);
        set2f(pPanel_, "uRes", (float)width_, (float)height_);
        glBindVertexArray(panelVao_);
        glBindBuffer(GL_ARRAY_BUFFER, panelVbo_);
        for (const HudRect& r : f.panels) {
            const float q[12] = {r.x, r.y, r.x + r.w, r.y, r.x + r.w, r.y + r.h, r.x, r.y, r.x + r.w, r.y + r.h, r.x, r.y + r.h};
            glBufferData(GL_ARRAY_BUFFER, sizeof(q), q, GL_STREAM_DRAW);
            if (r.accent || r.custom) {
                const vec3 c = (r.custom ? r.color : pal().ink * 0.35f) * r.alpha;
                glBlendEquation(GL_MAX);
                set4f(pPanel_, "uColor", c.x, c.y, c.z, 1.f);
            } else {
                glBlendEquation(GL_FUNC_ADD);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                set4f(pPanel_, "uColor", 0.f, 0.f, 0.f, std::min(1.f, r.alpha * 1.2f));
            }
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }
    glBlendEquation(GL_FUNC_ADD);
    glDisable(GL_BLEND);

    // the glow
    glUseProgram(pDown_);
    set1i(pDown_, "uTex", 0);
    GLuint src = tex_[acc];
    int sw = width_, sh = height_;
    for (int i = 0; i < MIPS; i++) {
        glBindFramebuffer(GL_FRAMEBUFFER, bFbo_[i]);
        glViewport(0, 0, bw_[i], bh_[i]);
        glBindTexture(GL_TEXTURE_2D, src);
        set2f(pDown_, "uTexel", 0.5f / sw, 0.5f / sh);
        set1f(pDown_, "uPieces", i ? 1.f : 0.12f); // (the pieces hardly glow: read by their own edges, dark gaps between them)
        drawFullscreen();
        src = bTex_[i];
        sw = bw_[i];
        sh = bh_[i];
    }
    glUseProgram(pUp_);
    set1i(pUp_, "uTex", 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE);
    for (int i = MIPS - 1; i > 0; i--) {
        glBindFramebuffer(GL_FRAMEBUFFER, bFbo_[i - 1]);
        glViewport(0, 0, bw_[i - 1], bh_[i - 1]);
        glBindTexture(GL_TEXTURE_2D, bTex_[i]);
        set2f(pUp_, "uTexel", 1.f / bw_[i], 1.f / bh_[i]);
        drawFullscreen();
    }
    glDisable(GL_BLEND);

    // the glass
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, width_, height_);
    glUseProgram(pComp_);
    set1i(pComp_, "uAccum", 0);
    set1i(pComp_, "uBloom", 1);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_[acc]);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bTex_[0]);
    glActiveTexture(GL_TEXTURE0);
    set2f(pComp_, "uRes", (float)width_, (float)height_);
    hudGain_ = 1.f + 0.06f * swell_;
    set1f(pComp_, "uGain", 1.12f * hudGain_);
    set1f(pComp_, "uBloomAmt", 0.26f + 0.08f * swell_);
    set1f(pComp_, "uCurv", 0.07f * still);
    set1f(pComp_, "uScan", 0.12f);
    set1f(pComp_, "uTime", (float)f.time);
    set1f(pComp_, "uDegauss", degauss_ * degauss_);
    set1f(pComp_, "uFade", f.fade);
    set3f(pComp_, "uInk", pal().ink);
    set1f(pComp_, "uBridge", bridge_.amount);
    set3f(pComp_, "uBridgeColor", bridge_.color);
    set3f(pComp_, "uBridgeInk", bridge_.ink);
    // the tube switching off and on: a game over, the setup, the teardown
    float sx = 1.f, sy = 1.f, dot = 0.f;
    const float LINE = 0.004f;
    if (overT_ >= 0.f) {
        const float t = overT_;
        if (t >= 0.9f && t < 1.15f) {
            const float k = smoothstepf(0.9f, 1.15f, t);
            sy = lerpf(1.f, LINE, k * k);
            dot = 0.7f * k;
        } else if (t >= 1.15f && t < 1.4f) {
            const float k = smoothstepf(1.15f, 1.4f, t);
            sy = LINE;
            sx = lerpf(1.f, LINE, k * k);
            dot = 0.8f;
        } else if (t >= 1.4f && t < 2.2f) {
            sx = sy = LINE;
            dot = 0.9f * (1.f - smoothstepf(1.4f, 2.2f, t));
        } else if (t >= 2.2f && t < 2.5f) {
            const float k = smoothstepf(2.2f, 2.5f, t);
            sy = lerpf(LINE, 1.f, k);
            dot = 0.4f * (1.f - k);
        }
    }
    const float k = std::max(1.f - smoothstepf(0.04f, 0.6f, f.setup), smoothstepf(0.42f, 0.97f, f.teardown));
    if (k > 0.f) {
        const float ky = smoothstepf(0.f, 0.4f, k), kx = smoothstepf(0.38f, 0.7f, k);
        sy = std::min(sy, lerpf(1.f, LINE, ky * ky));
        sx = std::min(sx, lerpf(1.f, LINE, kx * kx));
        dot = std::max(dot, 0.8f * smoothstepf(0.38f, 0.46f, k) * (1.f - smoothstepf(0.75f, 1.f, k)));
    }
    set2f(pComp_, "uCollapse", sx, sy);
    hudOn_ = saturate(f.fade) * sx * sy;
    set1f(pComp_, "uDot", dot);
    drawFullscreen();
}

// ---- Registry

const WorldEntry& world_vector() {
    static const WorldEntry e{
        "VECTOR", "a butterfly of light drawn by the beams of a strange attractor on a dark tube, following the song",
        [] { return std::unique_ptr<World>(new VectorWorld()); },
        // Driving, electronic songs suit the tube best; anything can play on it.
        [](const SongLook& l) { return 0.7f + 0.6f * smoothstepf(95.f, 135.f, l.bpm) + 0.3f * l.density; },
        {VARIANTS[0].name, VARIANTS[1].name, VARIANTS[2].name, VARIANTS[3].name},
        false,
        // former names (one phosphor each), to the butterfly of the nearest color; and the part of them the docs gave
        {{"P1 GREEN", 2}, {"P3 AMBER", 1}, {"P4 WHITE", 0}, {"P22 ROSE", 3}, {"GREEN", 2}, {"AMBER", 1}, {"WHITE", 0}, {"ROSE", 3}}};
    return e;
}
