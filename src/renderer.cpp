#include "renderer.hpp"
#include "scenesplit.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include "hud.hpp"
#include "stb_image_write.h"

Renderer::~Renderer() {
    fxaaT_.destroy();
    if (fxaaProg_) glDeleteProgram(fxaaProg_);
    cur_.u.reset();
    next_.u.reset();
    texA_.destroy();
    texB_.destroy();
    if (cellsTex_) glDeleteTextures(1, &cellsTex_);
    if (mixProg_) glDeleteProgram(mixProg_);
    if (cardProg_) glDeleteProgram(cardProg_);
    if (smp_.tex) {
        glDeleteTextures(1, &smp_.tex);
        glDeleteFramebuffers(1, &smp_.fbo);
        glDeleteBuffers(3, smp_.pbo);
        for (GLsync& f : smp_.fence)
            if (f) glDeleteSync(f);
    }
    for (CardLine& l : cardLines_)
        if (l.tex) glDeleteTextures(1, &l.tex);
}

namespace {
// A break's frame: the world alone (B) and the whole frame (A) mixed by how much of the game shows, then toward black.
// The slow-motion bonus's common look (uK eases it in and out): outside the well the world goes a cold desaturated
// silver, darker, with a vignette; a pale halo hugs the well's edge. The well (uv, x0 y0 x1 y1) and the bonus gauge
// (uv center, radius in screen heights) keep their colors, and a bright ring round the gauge empties clockwise with
// the time left (uLeft), so the bonus is seen running out whatever the world's own gauge looks like.
const char* BONUS_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uT;
uniform float uK, uTime;
uniform vec2 uAspect;
uniform vec4 uWell;
uniform vec3 uGauge;
uniform float uLeft;
float boxOut(vec4 b) { vec2 q = max(max(b.xy - vUv, vUv - b.zw), 0.0) * uAspect; return length(q); }
void main() {
    vec3 c = texture(uT, vUv).rgb;
    float dw = boxOut(uWell);
    vec2 pg = (vUv - uGauge.xy) * uAspect;
    float dg = length(pg), rg = uGauge.z;
    float keep = max((1.0 - smoothstep(0.0, 0.012, dw)) * 0.9, 1.0 - smoothstep(rg * 1.1, rg * 1.6, dg));
    float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
    vec3 g = mix(c, vec3(l) * vec3(0.8, 0.92, 1.22), 0.82) * 0.8;
    float vig = smoothstep(0.3, 0.95, length((vUv - 0.5) * uAspect));
    g *= 1.0 - 0.6 * vig;
    g = mix(g, c, keep);
    float halo = exp(-dw * 18.0) * step(0.0005, dw) * (0.85 + 0.15 * sin(uTime * 1.6));
    g += vec3(0.6, 0.75, 1.0) * halo * 0.3;
    // the time left: a ring round the gauge, lit over the part left (from 12 o'clock, clockwise), a faint track
    float fr = fract(atan(pg.x, pg.y) / 6.2831853 + 1.0);
    float ring = 1.0 - smoothstep(rg * 0.05, rg * 0.05 + 1.5 / 1080.0, abs(dg - rg * 1.32));
    float glow = exp(-abs(dg - rg * 1.32) / (rg * 0.12));
    float lit = step(fr, uLeft);
    g = mix(g, vec3(0.92, 0.97, 1.0), ring * mix(0.18, 1.0, lit));
    g += vec3(0.5, 0.7, 1.0) * glow * lit * 0.35;
    frag = vec4(mix(c, g, uK), 1.0);
}
)";

// The bonus gauge: a ring of radius uRing.z round uRing.xy (window pixels, bottom-left origin), uRing.w thick: a faint
// track and the charge (uFill, clockwise from 12 o'clock) in the ink, the accent and a soft glow while hot. uAuto:
// the world letters its own HUD, the ink is pale or dark on what is behind (uBg).
const char* RING_FS = R"(#version 330 core
out vec4 frag;
uniform sampler2D uBg;
uniform vec2 uRes;
uniform vec4 uRing;
uniform float uFill, uHot, uAlpha, uAuto;
uniform vec3 uInk, uAcc;
void main() {
    vec2 p = gl_FragCoord.xy;
    vec3 ink = uInk, acc = uAcc;
    if (uAuto > 0.5) {
        bool pale = dot(texture(uBg, p / uRes).rgb, vec3(0.2126, 0.7152, 0.0722)) > 0.55;
        ink = pale ? vec3(0.13, 0.12, 0.11) : vec3(0.94, 0.93, 0.9);
        acc = pale ? vec3(0.72, 0.36, 0.1) : vec3(0.98, 0.7, 0.42);
    }
    vec2 q = p - uRing.xy;
    float dr = abs(length(q) - uRing.z), th = uRing.w;
    float track = 1.0 - smoothstep(th * 0.5 - 0.5, th * 0.5 + 0.5, dr);
    float band = 1.0 - smoothstep(th * 0.8 - 0.5, th * 0.8 + 0.5, dr);
    // along the ring, antialiased over a pixel of its length
    float u = fract(atan(q.x, q.y) / 6.2831853 + 1.0);
    float px = 1.0 / (6.2831853 * uRing.z);
    float on = uFill <= 0.0 ? 0.0 : uFill >= 1.0 ? 1.0 : (1.0 - smoothstep(uFill - px, uFill + px, u)) * smoothstep(0.0, px, u);
    vec3 c = ink;
    float a = track * 0.2;
    float af = band * on * mix(0.8, 1.0, uHot);
    c = mix(c, mix(ink, acc, uHot), af);
    a = max(a, af);
    float g = uHot * 0.4 * exp(-max(dr - th * 0.8, 0.0) / (2.0 * th)) * on * (1.0 - af);
    c = mix(c, acc, g / max(a + g, 1e-4));
    a = min(1.0, a + g) * uAlpha;
    frag = vec4(c * a, a);
}
)";

const char* BREAK_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uA, uB;
uniform float uPlay, uLight;
void main() {
    vec3 c = mix(texture(uB, vUv).rgb, texture(uA, vUv).rgb, uPlay);
    frag = vec4(c * uLight, 1.0);
}
)";
// A captured line of the title card: its letters (their colors, their coverage) over the box uRect (x0, y0, x1, y1
// in uv, bottom-left origin), dark ink turned white by uNight (on the black), premultiplied.
const char* CARD_FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uTex;
uniform vec4 uRect;
uniform vec3 uWhite;
uniform float uAlpha, uNight;
void main() {
    vec2 q = (vUv - uRect.xy) / (uRect.zw - uRect.xy);
    if (q.x < 0.0 || q.y < 0.0 || q.x > 1.0 || q.y > 1.0) discard;
    vec4 t = texture(uTex, vec2(q.x, 1.0 - q.y));
    float a = t.a * uAlpha;
    // dark ink turns white on the black (light ink keeps its color)
    float l = dot(t.rgb, vec3(0.3, 0.55, 0.15));
    frag = vec4(mix(t.rgb, uWhite, uNight * (1.0 - smoothstep(0.35, 0.65, l))) * a, a);
}
)";
} // namespace

bool Renderer::init(int width, int height) {
    w_ = std::max(1, width);
    h_ = std::max(1, height);
    layout::setScreen(w_, h_); // the wide or the compact layout, before any world is made
    unified_ = hud::unifiedFromEnv();
    comp_.init();
    card_.init();
    if (!text_.init()) std::fprintf(stderr, "[text] the text engine could not start\n");
    mixProg_ = ugl::program(ugl::FULLSCREEN_VS, BREAK_FS, "break");
    cardProg_ = ugl::program(ugl::FULLSCREEN_VS, CARD_FS, "card");
    bonusProg_ = ugl::program(ugl::FULLSCREEN_VS, BONUS_FS, "bonus look");
    veilProg_ = ugl::program(ugl::FULLSCREEN_VS, "#version 330 core\nout vec4 frag;\nuniform float uK;\nvoid main() { frag = vec4(0.0, 0.0, 0.0, uK); }\n", "pause veil");
    glow_.init();
    waves_.init();
    rings_.init();
    tint_.init();
    shake_.init();
    shake_.room(w_, h_);
    if (!pictureAtHand()) {
        waves_.room(w_, h_);
        tint_.room(w_, h_);
    }
    ringProg_ = ugl::program(ugl::FULLSCREEN_VS, RING_FS, "bonus ring");
    glGenTextures(1, &cellsTex_);
    glBindTexture(GL_TEXTURE_2D, cellsTex_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, Game::W, Game::H - Game::HIDDEN, 0, GL_RED, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    const bool ok = glGetError() == GL_NO_ERROR;
    // the programs used only later (a change of world, a scene drawn smaller or spread over frames) built and drawn
    // once now: at their first use in play they stalled a frame, and on the web the sound looped while it lasted
    comp_.warm(cellsTex_);
    ugl::prebuild();
    scenesplit::prebuild();
    ugl::settlePrograms();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    while (glGetError() != GL_NO_ERROR) {}
    return ok;
}

void Renderer::resize(int width, int height) {
    w_ = std::max(1, width);
    h_ = std::max(1, height);
    if (layout::setScreen(w_, h_)) std::printf("[layout] %s\n", layout::compact ? "compact (upright screen)" : "wide");
    each([&](World& u) { u.resize(uw(), uh()); });
    if (!pictureAtHand()) {
        waves_.room(w_, h_);
        tint_.room(w_, h_);
    }
    shake_.room(w_, h_);
    if (texA_.fbo) {
        texA_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
        texB_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    }
}

// =====================================================================================================
// Worlds
// =====================================================================================================

Renderer::Slot Renderer::make(int index, const SongLook& look, int level, float energy, int share) {
    Slot s;
    s.index = std::clamp(index, 0, worlds::count() - 1);
    s.u = worlds::entry(s.index).make();
    s.u->setSceneScale(sceneScale_); // (its buffers made at that share at once)
    if (!s.u->init(uw() / share, uh() / share)) std::fprintf(stderr, "[gl] warning: world %s init reported a GL error\n", worlds::entry(s.index).name);
    s.u->setSceneLines(sceneLinesFor(look));
    s.u->setSong(look, 0.f);
    s.u->setLevel(level, energy, 0.f, 0.f);
    if (inDrop_) s.u->drop(0.6f); // (it comes in during a DROP section: in its look)
    if (bonus_) s.u->setBonus(true);
    return s;
}

void Renderer::setWorld(int index, const SongLook& look, int level, float energy) {
    level_ = level;
    energy_ = energy;
    next_ = Slot{};
    state_ = IDLE;
    cur_ = Slot{}; // the old one's GL resources go first
    cur_ = make(index, look, level, energy);
    sung_ = false;
    std::printf("[world] %s\n", label().c_str());
}

void Renderer::finishChange() {
    if (state_ == IDLE || !next_.u) return;
    next_.u->setBridge(Bridge{});
    cur_ = std::move(next_);
    sung_ = true;
    next_ = Slot{};
    state_ = IDLE;
}

void Renderer::changeWorld(int index, const SongLook& look, int level, float energy, const Change& c) {
    if (!cur_.u) {
        setWorld(index, look, level, energy);
        return;
    }
    if (state_ == RUNNING) finishChange(); // a change asked during another: that one ends at once
    level_ = level;
    energy_ = energy;
    next_ = Slot{};
    SongLook l = look;
    if (index == cur_.index && l.variant < 0) l.avoidVariant = cur_.u->variant(); // a world following itself: another variant
    next_ = make(index, l, level, energy);
    want_ = c;
    changes_++;
    const TransitionHints a = cur_.u->hints(), b = next_.u->hints();
    kind_ = c.transition >= 0 ? std::min(c.transition, transitions::count() - 1)
                              : transitions::pick(a, b, c.why, look.seed ^ splitmix64(changes_), lastKind_);
    lastKind_ = kind_;
    state_ = PENDING;
    pendingInit_ = true;
    pendingT_ = 0;
    p_ = 0;
    if (!texA_.fbo) {
        texA_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
        texB_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    }
    std::printf("[world] %s -> %s (%s)\n", worlds::label(cur_.index, cur_.u->variant()).c_str(), label().c_str(),
                transitions::name(kind_));
}

void Renderer::setSong(const SongLook& look, float seconds) {
    finishChange();
    if (!cur_.u) return;
    sung_ = true;
    cur_.u->setSceneLines(sceneLinesFor(look)); // the same world into the next song: on at its pace
    cur_.u->setSong(look, seconds);
}

int Renderer::world() const { return next_.u ? next_.index : cur_.index; }
bool Renderer::scalable(int index) {
    static std::map<int, bool> known;
    const auto it = known.find(index);
    if (it != known.end()) return it->second;
    return known[index] = worlds::entry(index).make()->scalableScene();
}
bool Renderer::scalableScene() const {
    const Slot& s = next_.u ? next_ : cur_;
    return s.u && s.u->scalableScene();
}
bool Renderer::splittableScene() const {
    const Slot& s = next_.u ? next_ : cur_;
    return s.u && s.u->splittableScene();
}
int Renderer::variant() const {
    const Slot& s = next_.u ? next_ : cur_;
    return s.u ? s.u->variant() : 0;
}
std::string Renderer::label() const { return world() < 0 ? std::string() : worlds::label(world(), variant()); }

// =====================================================================================================
// Forwarding: both worlds hear everything during a change (locks and clears look right in both halves)
// =====================================================================================================

void Renderer::setLevel(int level, float energy, float seconds, float impact) {
    level_ = level;
    energy_ = energy;
    each([&](World& u) { u.setLevel(level, energy, seconds, impact); });
}
void Renderer::refresh(float strength) { each([&](World& u) { u.refresh(strength); }); }
void Renderer::drop(float strength) {
    inDrop_ = true;
    each([&](World& u) { u.drop(strength); });
}
void Renderer::dropEnd() {
    inDrop_ = false;
    each([&](World& u) { u.dropEnd(); });
}
void Renderer::onEvent(const GameEvent& ev, const Game& game) {
    tint_.onEvent(ev);
    shake_.onEvent(ev);
    each([&](World& u) { u.onEvent(ev, game); });
}
void Renderer::kick(float amount) { each([&](World& u) { u.kick(amount); }); }
void Renderer::levelUp() { each([&](World& u) { u.levelUp(); }); }
void Renderer::setBonus(bool on) {
    bonus_ = on;
    each([&](World& u) { u.setBonus(on); });
}
void Renderer::forceFx(int slow, int quadClear) { each([&](World& u) { u.forceFx(slow, quadClear); }); }

void Renderer::setShare(float s, bool now) {
    s = std::clamp(s, 0.25f, 1.f);
    if (s == share_) return;
    share_ = s;
    if (!now) return;
    each([&](World& u) { u.resize(uw(), uh()); });
}

void Renderer::draw(World& u, const Frame& f, GLuint fbo) {
    u.setClearPace(f.game.over() ? 1.f : f.game.clearPace());
    World::DropTones tones;
    if (tint_.shows() && !f.game.over()) tones.amount = tint_.tones(tones.color);
    u.setDropTones(tones);
    const int slot = &u == next_.u.get() ? 1 : 0;
    const bool own = ringsLook(slot ? next_ : cur_, slot).own;
    if (own) colors_.give(blocks_[slot]);
    u.setDropBlocks(own ? &blocks_[slot] : nullptr);
    if (share_ >= 1.f) { u.render(f, fbo); return; }
    if (small_.w != uw() || small_.h != uh()) small_.create(uw(), uh(), GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    Frame g = f;
    std::vector<vec4> boxes;
    if (f.hudBoxes) {
        boxes = *f.hudBoxes;
        for (vec4& b : boxes) b = vec4(b.x * share_, b.y * share_, b.z * share_, b.w * share_);
        g.hudBoxes = &boxes;
    }
    small_.bind();
    u.render(g, small_.fbo);
    const GLuint whole = ugl::fsrScene(small_.tex, small_.w, small_.h, w_, h_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    glViewport(0, 0, w_, h_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    ugl::drawTexture(whole);
}

vec2 Renderer::project(const vec3& p) const {
    if (!cur_.u) return layout::project(p, w_, h_);
    const float k = 1.f / share_;
    const vec2 a0 = cur_.u->project(p), a{a0.x * k, a0.y * k};
    if (state_ != RUNNING || !next_.u) return a;
    const vec2 b0 = next_.u->project(p), b{b0.x * k, b0.y * k};
    const float m = smoothstepf(0.f, 1.f, p_);
    return {lerpf(a.x, b.x, m), lerpf(a.y, b.y, m)};
}

// =====================================================================================================
// Frame
// =====================================================================================================

// The host's targets off the texture units (0 .. n - 1) once composited: a world is drawn into them again at the next
// frame, and WebGL drops every draw of a program with a sampler, even one it doesn't read, on the texture drawn into.
static void unbindInputs(int n) {
    for (int i = n - 1; i >= 0; i--) {
        glActiveTexture(GL_TEXTURE0 + i);
        glBindTexture(GL_TEXTURE_2D, 0);
    }
}

void Renderer::warm(const Game& game, const MusicState& music, double time, const Game* blank) {
    if (!texA_.fbo) {
        texA_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
        texB_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    }
    std::vector<HudText> none;
    Frame f{game, music, time, 0.f, false, dim_, 1.f, none, panels_};
    for (World* u : {cur_.u.get(), next_.u.get()}) {
        if (!u) continue;
        texA_.bind();
        draw(*u, f, texA_.fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, w_, h_);
        draw(*u, f, 0);
        if (blank) { // (then as it comes out of the black before a song: what it builds for that, now)
            Frame b{*blank, music, time, 0.f, false, dim_, 1.f, none, panels_, true};
            b.setup = 0.f;
            b.live = &game;
            texB_.bind();
            draw(*u, b, texB_.fbo);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
}

void Renderer::render(const Game& game, const MusicState& music, double time, float dt, bool paused,
                      const std::vector<HudText>& hud, float fade) {
    if (!cur_.u) return;
    Frame f{game, music, time, dt, paused, dim_, fade, hud, panels_};
    // the scene's setup / teardown, on the break's clock (the app's: they keep moving through its holds)
    {
        f.setup = saturate(brk_.setup);
        f.teardown = saturate(brk_.teardown);
        static const char* ts = std::getenv("REFALL_TEST_SETUP");
        static const char* tt = std::getenv("REFALL_TEST_TEARDOWN");
        if (ts) f.setup = saturate((float)std::atof(ts));
        if (tt) f.teardown = saturate((float)std::atof(tt));
    }
    bonusK_ = std::clamp(bonusK_ + (game.bonusActive() && !game.over() && brk_.hud >= 1.f ? dt / 0.5f : -dt / 0.9f), 0.f, 1.f);
    ringShown_ = approach(ringShown_, game.bonusActive() ? saturate(game.bonusLeft() / game.bonusSeconds()) : game.bonusGauge(), game.bonusActive() ? 12.f : 3.f, dt);
    ringHot_ = approach(ringHot_, game.bonusReady() || game.bonusActive() ? 1.f : 0.f, 4.f, dt);
    const float bpm = music.hasSong ? std::clamp(music.bpm, 40.f, 220.f) : 120.f;
    hudDt_ = dt;
    const bool asks = std::any_of(hud.begin(), hud.end(), [](const HudText& h) { return h.role == HUD_DIALOG && h.alpha > 0.f; });
    veilK_ = std::clamp(veilK_ + (asks ? dt : -dt) / 0.12f, 0.f, 1.f);
    rings_.step(dt, !game.over());
    tint_.step(dt, !paused && !game.over(), game);
    if (!paused && !game.over()) colors_.step(dt, game);
    { // (their colors found as a world comes, not at its first drop)
        ringsLook(cur_, 0);
        if (next_.u) ringsLook(next_, 1);
    }
    waves_.step(dt, !paused && !game.over()); // (every frame, drawn or not: none left over for the next song)
    shake_.step(dt, game, !paused && !game.over());
#ifdef REFALL_WEB
    if (unified_) takeSample();
#endif

    // ---- A change waits for the next downbeat (or the next beat if the bar is far), then runs for a few bars.
    if (state_ == PENDING) {
        if (pendingInit_) {
            pendingInit_ = false;
            const float barSec = 240.f / bpm;
            const float bars = want_.bars > 0 ? want_.bars : std::clamp(std::round(4.f / barSec), 1.f, 4.f);
            beats_ = bars * 4.f;
            seconds_ = beats_ * 60.f / bpm;
            startBeat_ = music.beat;
            if (music.hasSong && want_.onBeat) {
                const double nextBar = (std::floor(music.beat / 4.0 + 1e-3) + 1.0) * 4.0;
                startBeat_ = (nextBar - music.beat) * 60.0 / bpm <= 1.6 ? nextBar : std::floor(music.beat) + 1.0;
            }
        }
        if (!paused) pendingT_ += dt;
        const bool reached = !music.hasSong || !want_.onBeat || music.beat >= startBeat_ - 1e-3 ||
                             music.beat < startBeat_ - 12.0 || pendingT_ > 3.f;
        if (reached) {
            state_ = RUNNING;
            p_ = 0;
        }
    }
    if (state_ == RUNNING && !paused) p_ += dt / std::max(0.2f, seconds_);

    if (state_ != RUNNING) {
        if (brk_.play < 1.f || brk_.black > 0.f || brk_.card[0].alpha > 0.f || brk_.card[1].alpha > 0.f || brk_.cardAlpha > 0.f) {
            renderBreak(f);
            return;
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, w_, h_);
        if (hosted(*cur_.u)) {
            std::vector<text::Line> lines;
            std::vector<vec4> boxes;
            hudLines(*cur_.u, hud, lines, boxes);
            std::vector<HudText> mute;
            Frame fl = withHud(f, quiet(*cur_.u, hud, mute));
            fl.hudBoxes = &boxes;
            draw(*cur_.u, fl, 0);
            fxaa();
            if (unified_) sampleFrame();
            dropGlowUnder(game, paused, 1.f);
            shakeWell();
            pauseVeil();
            letter(*cur_.u, hud, brk_.hud, time, veilK_);
            bonusRing(*cur_.u, game, time, brk_.hud);
            bonusLook(game, time);
            dropGlowOver(game, paused, 1.f);
            return;
        }
        draw(*cur_.u, f, 0);
        fxaa();
        dropGlowUnder(game, paused, 1.f);
        shakeWell();
        bonusRing(*cur_.u, game, time);
        bonusLook(game, time);
        dropGlowOver(game, paused, 1.f);
        return;
    }

    // ---- Both worlds, each in its own texture, meeting at the bridge in the middle of the change.
    const float p = saturate(p_);
    const TransitionHints ha = cur_.u->hints(), hb = next_.u->hints();
    const float depth = transitions::bridgeDepth(kind_);
    Bridge ba = transitions::bridgeFor(ha, hb, false), bb = transitions::bridgeFor(hb, ha, true);
    ba.amount = depth * smoothstepf(0.f, 0.5f, p);
    bb.amount = depth * (1.f - smoothstepf(0.5f, 1.f, p));
    cur_.u->setBridge(ba);
    next_.u->setBridge(bb);

    std::vector<text::Line> lines;
    std::vector<vec4> boxA, boxB;
    std::vector<HudText> muteA, muteB;
    Frame fa = withHud(f, quiet(*cur_.u, hud, muteA)), fb = withHud(f, quiet(*next_.u, hud, muteB));
    if (hosted(*cur_.u)) { hudLines(*cur_.u, hud, lines, boxA); fa.hudBoxes = &boxA; }
    if (hosted(*next_.u)) { hudLines(*next_.u, hud, lines, boxB); fb.hudBoxes = &boxB; }
    texA_.bind();
    draw(*cur_.u, fa, texA_.fbo);
    texB_.bind();
    draw(*next_.u, fb, texB_.fbo);

    // The stack, for the bridge the host draws (rows from the bottom).
    unsigned char cells[(Game::H - Game::HIDDEN) * Game::W];
    for (int y = Game::HIDDEN; y < Game::H; y++)
        for (int x = 0; x < Game::W; x++)
            cells[(Game::H - 1 - y) * Game::W + x] = game.cell(x, y).type >= 0 ? 255 : 0;
    if (game.hasPiece() && !game.over()) {
        int pc[4][2];
        game.pieceCells(game.piece(), pc);
        for (auto& c : pc)
            if (c[1] >= Game::HIDDEN && c[1] < Game::H) cells[(Game::H - 1 - c[1]) * Game::W + c[0]] = 180;
    }
    glBindTexture(GL_TEXTURE_2D, cellsTex_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    ugl::texSub(Game::W, Game::H - Game::HIDDEN, GL_RED, GL_UNSIGNED_BYTE, cells);

    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    transitions::Inputs in;
    in.texA = texA_.tex;
    in.texB = texB_.tex;
    in.cells = cellsTex_;
    in.width = w_;
    in.height = h_;
    in.progress = p;
    in.beats = beats_;
    in.a = ha;
    in.b = hb;
    in.bridgeA = ba;
    in.bridgeB = bb;
    in.hostBridgeA = cur_.u->bridgeable() ? 0.f : ba.amount;
    in.hostBridgeB = next_.u->bridgeable() ? 0.f : bb.amount;
    in.kick = music.kick;
    in.beatPhase = music.beatPhase;
    in.time = time;
    in.seed = changes_ * 7919u;
    comp_.draw(kind_, in);
    unbindInputs(3);
    fxaa();
    if (unified_) sampleFrame();
    dropGlowUnder(game, paused, 1.f);
    shakeWell();
    // the lettering changes hands at the bridge
    const float handover = smoothstepf(0.35f, 0.65f, p);
    if (unified_) { // one lettering all along, its colors crossing over
        mixWith_ = next_.u.get();
        mixT_ = handover;
        pauseVeil();
        letter(*cur_.u, hud, 1.f, time, veilK_);
        mixWith_ = nullptr;
    } else {
        if (cur_.u->hostText()) letter(*cur_.u, hud, 1.f - handover, time);
        if (next_.u->hostText()) letter(*next_.u, hud, handover, time);
    }
    bonusRing(handover < 0.5f ? *cur_.u : *next_.u, game, time);
    bonusLook(game, time);
    dropGlowOver(game, paused, 1.f);

    if (p_ >= 1.f) finishChange();
}

bool Renderer::labelInks(World& u, float x, float y, vec3& ink, vec3& acc) {
    ink = vec3(0.94f, 0.93f, 0.9f);
    acc = vec3(0.95f, 0.8f, 0.55f);
    if (!hosted(u)) return false;
    HudText h{"BONUS", x, y, 1.4f * layout::hudScale(w_, h_), 1.f, false, true, HUD_LABEL};
    text::Line l;
    style(u, h, l);
    if (!l.spans.empty()) ink = l.spans[0].ink;
    h.accent = true;
    text::Line la;
    style(u, h, la);
    if (!la.spans.empty()) acc = la.spans[0].ink;
    return true;
}

void Renderer::bonusRing(World& u, const Game& game, double time, float alpha) {
    alpha *= underVeil();
    if (!ringProg_ || alpha <= 0.f || game.over() || !game.bonusAllowed()) return;
    const vec2 c = project(layout::GAUGE_CENTER), e = project(layout::GAUGE_CENTER + vec3(0.f, layout::GAUGE_R, 0.f));
    const float r = std::fabs(e.y - c.y);
    if (r < 2.f) return;
    const float th = std::round(std::max(1.f, h_ / 540.f));
    const float yg = h_ - c.y;
    const int pad = (int)std::ceil(th * 10.f + 6.f);
    const int x0 = std::max(0, (int)(c.x - r) - pad), x1 = std::min(w_, (int)(c.x + r) + pad);
    const int y0 = std::max(0, (int)(yg - r) - pad), y1 = std::min(h_, (int)(yg + r) + pad);
    if (x1 <= x0 || y1 <= y0) return;
    vec3 ink, acc;
    const bool host = labelInks(u, c.x, c.y, ink, acc);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    if (!host) {
        if (post_.w != w_ || post_.h != h_) post_.create(w_, h_);
        glBindTexture(GL_TEXTURE_2D, post_.tex);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, x0, y0, x0, y0, x1 - x0, y1 - y0);
    }
    glEnable(GL_SCISSOR_TEST);
    glScissor(x0, y0, x1 - x0, y1 - y0);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(ringProg_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, post_.tex);
    ugl::set1i(ringProg_, "uBg", 0);
    ugl::set2f(ringProg_, "uRes", (float)w_, (float)h_);
    ugl::set4f(ringProg_, "uRing", c.x, yg, r, th);
    ugl::set1f(ringProg_, "uFill", ringShown_ > 0.995f ? 1.f : saturate(ringShown_));
    // full and waiting: the glow breathes a little
    const float breathe = game.bonusReady() ? 0.85f + 0.15f * std::sin((float)time * TAU * 0.4f) : 1.f;
    ugl::set1f(ringProg_, "uHot", saturate(ringHot_) * breathe);
    ugl::set1f(ringProg_, "uAlpha", alpha);
    ugl::set1f(ringProg_, "uAuto", host ? 0.f : 1.f);
    ugl::set3f(ringProg_, "uInk", ink);
    ugl::set3f(ringProg_, "uAcc", acc);
    ugl::drawFullscreen();
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_BLEND);
}

void Renderer::dropWaves(const Game& game, float alpha) {
    if (!cur_.u || !waves_.shows()) return;
    const auto seen = [&](const vec2& p, vec3& c) {
        const int x = (int)std::lround(p.x / w_ * smp_.pw), y = (int)std::lround((1.f - p.y / h_) * smp_.ph);
        if (smp_.px.empty() || x < 1 || y < 1 || x >= smp_.pw || y >= smp_.ph) return false;
        int s[3] = {};
        for (int i = 0; i < 4; i++)
            for (int k = 0; k < 3; k++) s[k] += smp_.px[((size_t)(y - (i >> 1)) * smp_.pw + x - (i & 1)) * 4 + k];
        c = vec3((float)s[0], (float)s[1], (float)s[2]) * (1.f / 1020.f);
        return true;
    };
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const DropWaves::Fit fit = DropWaves::fit(worlds::entry(state_ == RUNNING && next_.u && p_ > 0.5f ? next_.index : cur_.index).name);
    waves_.draw(w_, h_, game, [this](const vec3& p) { return project(p); }, pictureAtHand() ? smp_.tex : 0, seen, fit, alpha, hudDt_);
}

const Renderer::RingsLook& Renderer::ringsLook(const Slot& s, int slot) {
    RingsLook& l = ringsLook_[slot];
    const int v = s.u->variant();
    if (l.of != s.u.get() || l.index != s.index || l.variant != v) {
        const auto& e = worlds::entry(s.index);
        const HudInk k = s.u->hudInk({"NEXT", 0.f, 0.f, 1.f, 1.f, false, true, HUD_LABEL});
        const char* variant = v >= 0 && v < (int)e.variants.size() ? e.variants[v].c_str() : "";
        const bool light = s.u->hints().light;
        const DropRings::Look rings = DropRings::look(e.name, variant, light ? k.deep : k.pale, k.accent);
        l = {s.u.get(), s.index, v, rings, DropTint::look(e.name, variant, rings.ring, light)};
        l.own = s.u->dropColors() && DropColors::look(e.name, variant, colors_.pick(), blocks_[slot].color);
        l.pick = colors_.pick();
        if (l.own) l.tint.on = false;
    } else if (l.own && l.pick != colors_.pick()) { // (another drop: another of its lines, if it has several)
        const auto& e = worlds::entry(s.index);
        l.pick = colors_.pick();
        DropColors::look(e.name, v >= 0 && v < (int)e.variants.size() ? e.variants[v].c_str() : "", l.pick, blocks_[slot].color);
    }
    return l;
}

// The blocks in the drop. In a change of world they go back to the one's own, then take the other's tint.
void Renderer::dropTint(const Game& game, float alpha) {
    if (!cur_.u) return;
    const bool change = state_ == RUNNING && next_.u;
    const Slot& s = change && p_ > 0.5f ? next_ : cur_;
    tint_.setLook(ringsLook(s, change && p_ > 0.5f ? 1 : 0).tint); // (made ready before it shows)
    if (!tint_.shows()) return;
    if (change) alpha *= smoothstepf(0.f, 0.3f, std::fabs(2.f * p_ - 1.f) - 0.5f);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    tint_.draw(w_, h_, game, [this](const vec3& p) { return project(p); }, pictureAtHand() ? smp_.tex : 0, DropWaves::fit(worlds::entry(s.index).name), alpha);
}

void Renderer::dropRings(const Game& game, float alpha) {
    if (alpha <= 0.f || !cur_.u || !rings_.on()) return;
    DropRings::Look look = ringsLook(cur_, 0).look;
    const bool change = state_ == RUNNING && next_.u;
    if (change) {
        const DropRings::Look& b = ringsLook(next_, 1).look;
        const float t = smoothstepf(0.35f, 0.65f, p_);
        look = DropRings::mix(look, b, t);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    rings_.draw(w_, h_, game, [this](const vec3& p) { return project(p); }, dropEdge(), DropWaves::fit(worlds::entry(change && p_ > 0.5f ? next_.index : cur_.index).name), look, alpha);
}

void Renderer::dropGlowUnder(const Game& game, bool paused, float alpha) {
    dropTint(game, alpha);
    dropRings(game, alpha * (paused ? 0.5f : 1.f) * (1.f - smoothstepf(0.f, 1.f, bonusK_)));
    dropWaves(game, alpha);
    glowShows_ = glow_.step(paused ? 0.f : hudDt_, !game.over());
    if (!glowShows_) return;
    const auto spot = [&](float x0, float y0, float x1, float y1) {
        const vec2 a = project({x0, y1, 0.f}), b = project({x1, y0, 0.f});
        hud::Backdrop back;
        backdrop({"", a.x, a.y, 1.f, 1.f, false, false, HUD_PLAIN}, a.x, a.y, b.x, b.y, false, back);
        return dropglow::Ground::spot(back.color);
    };
    for (int i = 0; i < 4; i++) {
        const float y = -7.5f + 5.f * i; // (short boxes: the margin round one is half its height, clear of the well)
        glowGround_.left[i] = spot(-6.4f, y - 0.4f, -5.6f, y + 0.4f);
        glowGround_.right[i] = spot(5.6f, y - 0.4f, 6.4f, y + 0.4f);
    }
    glowGround_.top = spot(-5.f, 10.6f, 5.f, 11.f);
    glowGround_.pane = 0.5f * (spot(-4.6f, 6.9f, -3.6f, 7.3f).luma + spot(3.6f, 6.9f, 4.6f, 7.3f).luma);
    glowPiece_ = game.hasPiece();
    if (glowPiece_) {
        int pc[4][2];
        game.pieceCells(game.piece(), pc);
        for (int i = 0; i < 4; i++) {
            const vec3 p = layout::cellPos((float)pc[i][0], pc[i][1] + game.pieceVisualY() - game.piece().y);
            glowCells_[i] = vec2{p.x, p.y};
        }
    }
    dropGlow(alpha * (paused ? 0.5f : 1.f) * (1.f - smoothstepf(0.f, 1.f, bonusK_)), 0.f); // (dimmed with the world by a pause)
}

// The pause menu's ground: the picture gone dark, under every letter.
void Renderer::pauseVeil() {
    if (veilK_ <= 0.f) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(veilProg_);
    ugl::set1f(veilProg_, "uK", 0.74f * smoothstepf(0.f, 1.f, veilK_));
    ugl::drawFullscreen();
    glDisable(GL_BLEND);
}

void Renderer::shakeWell() {
    if (!cur_.u) return;
    const dropglow::WellEdge e = dropglow::wellEdge(worlds::entry(state_ == RUNNING && next_.u && p_ > 0.5f ? next_.index : cur_.index).name);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    shake_.draw(w_, h_, [this](const vec3& p) { return project(p); }, e.side + rings_.width(), e.top + rings_.width());
}

void Renderer::dropGlowOver(const Game& game, bool paused, float alpha) {
    dropRings(game, alpha * (paused ? 0.5f : 1.f) * smoothstepf(0.f, 1.f, bonusK_));
    if (glowShows_) dropGlow(alpha * (paused ? 0.5f : 1.f) * smoothstepf(0.f, 1.f, bonusK_), 1.f);
}

dropglow::WellEdge Renderer::dropEdge() const {
    dropglow::WellEdge e = dropglow::wellEdge(worlds::entry(cur_.index).name);
    if (state_ == RUNNING && next_.u) {
        const dropglow::WellEdge b = dropglow::wellEdge(worlds::entry(next_.index).name);
        const float t = smoothstepf(0.35f, 0.65f, p_);
        const dropglow::WellEdge& nearer = t < 0.5f ? e : b;
        e = {lerpf(e.side, b.side, t), lerpf(e.top, b.top, t), lerpf(e.round, b.round, t), nearer.shaft, nearer.steps, nearer.one};
    }
    return e;
}

void Renderer::dropGlow(float alpha, float apart) {
    if (alpha <= 0.f || !cur_.u) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glow_.draw(w_, h_, [this](const vec3& p) { return project(p); }, dropEdge(), glowGround_, glowPiece_ ? glowCells_ : nullptr, alpha, apart);
}

void Renderer::bonusLook(const Game& game, double time) {
    if (bonusK_ <= 0.002f || !bonusProg_) return;
    if (post_.w != w_ || post_.h != h_) post_.create(w_, h_);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, post_.tex);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w_, h_);
    // the well, from board units to the screen's uv (through the world's own projection)
    auto box = [&](float x0, float y0, float x1, float y1) {
        const vec2 a = project({x0, y0, 0.f}), b = project({x1, y1, 0.f});
        return std::array<float, 4>{std::min(a.x, b.x) / w_, 1.f - std::max(a.y, b.y) / h_, std::max(a.x, b.x) / w_, 1.f - std::min(a.y, b.y) / h_};
    };
    const vec3 lo = layout::cellPos(-0.5f, Game::H - 0.5f), hi = layout::cellPos(Game::W - 0.5f, Game::HIDDEN - 0.5f);
    const auto well = box(lo.x, lo.y, hi.x, hi.y);
    glViewport(0, 0, w_, h_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(bonusProg_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, post_.tex);
    ugl::set1i(bonusProg_, "uT", 0);
    ugl::set1f(bonusProg_, "uK", smoothstepf(0.f, 1.f, bonusK_));
    ugl::set1f(bonusProg_, "uTime", (float)time);
    ugl::set2f(bonusProg_, "uAspect", (float)w_ / h_, 1.f);
    ugl::set4f(bonusProg_, "uWell", well[0], well[1], well[2], well[3]);
    const vec2 gc = project(layout::GAUGE_CENTER), ge = project(layout::GAUGE_CENTER + vec3(0.f, layout::GAUGE_R, 0.f));
    ugl::set3f(bonusProg_, "uGauge", vec3(gc.x / w_, 1.f - gc.y / h_, std::fabs(ge.y - gc.y) / h_));
    ugl::set1f(bonusProg_, "uLeft", game.bonusActive() ? saturate(game.bonusLeft() / game.bonusSeconds()) : 0.f);
    ugl::drawFullscreen();
}

// A break: the world alone (a blank board, the bare HUD) and the whole frame, each in its own texture while both
// show (the world alone renders without time passing, the whole frame moves it on), mixed, darkened,
// then the title card on top.
void Renderer::renderBreak(const Frame& f) {
    if (!texA_.fbo) {
        texA_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
        texB_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    }
    const bool host = hosted(*cur_.u);
    if (!host && !brk_.cardHud.empty() && brk_.cardId != cardId_ && brk_.blank) {
        cardId_ = brk_.cardId;
        captureCard(f);
    }
    const float play = saturate(brk_.play);
    const bool bare = play < 1.f && brk_.blank, whole = play > 0.f || !brk_.blank;
    // (both at once cost twice a frame: on a light machine the one fading away, a second at most, stays as it was)
    const bool both = bare && whole && gfx::light(), hold = both && faded_;
    faded_ = both;
    // (in the black before a song nothing of the world is drawn, and after a second of it its first frame took the Xbox 80 to
    // 130 ms, as it came up; why is not known. Drawn now and then, unseen, it does not. On a light machine; not before its
    // song's look is known: a world keeps what its first frame finds)
    if (sung_ && brk_.black >= 0.999f && !brk_.leaving && brk_.blank && gfx::light() && ++dark_ % 10 == 0) {
        std::vector<HudText> none;
        Frame fb{*brk_.blank, f.music, f.time, 0.f, false, false, f.fade, none, panels_, true};
        fb.setup = f.setup;
        fb.live = &f.game;
        texB_.bind();
        draw(*cur_.u, fb, texB_.fbo);
    }
    if (brk_.black < 0.999f) {
        std::vector<text::Line> lines;
        std::vector<vec4> boxBare, boxWhole;
        if (bare && !(hold && !brk_.leaving)) {
            std::vector<HudText> mute;
            Frame fb{*brk_.blank, f.music, f.time, whole && !(hold && brk_.leaving) ? 0.f : f.dt, false, false, f.fade, quiet(*cur_.u, brk_.bareHud, mute), panels_, true};
            fb.setup = f.setup;
            fb.teardown = f.teardown;
            fb.live = &f.game;
            if (host) { hudLines(*cur_.u, brk_.bareHud, lines, boxBare); fb.hudBoxes = &boxBare; }
            texB_.bind();
            draw(*cur_.u, fb, texB_.fbo);
        }
        if (whole && !(hold && brk_.leaving)) {
            std::vector<HudText> mute;
            Frame fw = withHud(f, quiet(*cur_.u, f.hud, mute));
            if (host) { hudLines(*cur_.u, f.hud, lines, boxWhole); fw.hudBoxes = &boxWhole; }
            texA_.bind();
            draw(*cur_.u, fw, texA_.fbo);
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(mixProg_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, whole ? texA_.tex : texB_.tex);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, bare ? texB_.tex : texA_.tex);
    glActiveTexture(GL_TEXTURE0);
    ugl::set1i(mixProg_, "uA", 0);
    ugl::set1i(mixProg_, "uB", 1);
    ugl::set1f(mixProg_, "uPlay", bare ? play : 1.f);
    ugl::set1f(mixProg_, "uLight", 1.f - saturate(brk_.black));
    ugl::drawFullscreen();
    unbindInputs(2);
    if (unified_) sampleFrame();
    // White on the black; on a light world it turns to the world's ink as it comes up.
    const TransitionHints hi = cur_.u->hints();
    const float day = hi.light ? 1.f - saturate(brk_.black) : 0.f;
    const vec3 white(0.96f, 0.95f, 0.92f), dark = ugl::toSrgb(hi.ink) * 0.8f;
    const vec3 cardInk = white + (dark - white) * day, cardHalo = white * day;
    cardPlace_ = CardPlace{};
    cardPlace_.ink = cardInk;
    cardPlace_.day = day;
    if (brk_.cardAlpha > 0.f && !brk_.card[1].text.empty()) { // (the host's own card: see the app; the others say theirs)
        cardPlace_.ok = true;
        cardPlace_.cap = layout::areaH((float)h_) * 0.022f;
    }
    if (whole) {
        const float shown = (bare ? play : 1.f) * (1.f - saturate(brk_.black));
        dropGlowUnder(f.game, f.paused, shown);
        dropGlowOver(f.game, f.paused, shown);
    }
    if (host) {
        // the HUD over the mixed frame: the world alone's lines and the whole frame's, each line once; the card's
        // lines gliding home instead of the corner's own
        const bool card = !brk_.cardHud.empty() && brk_.cardIn > 0.f;
        std::vector<HudText> lines;
        // (the tempo and key under the title wait for it to land)
        const float landed = card ? smoothstepf(0.85f, 1.f, brk_.cardShrink) : 1.f;
        for (const HudText& h : f.hud) {
            if (card && (h.role == HUD_TITLE || h.role == HUD_WORLD)) continue;
            lines.push_back(h);
            lines.back().alpha *= (whole ? (bare ? play : 1.f) : 0.f) * (h.role == HUD_INFO ? landed : 1.f);
        }
        for (const HudText& h : brk_.bareHud) {
            if (!bare || (card && (h.role == HUD_TITLE || h.role == HUD_WORLD))) continue;
            const float a = h.alpha * (1.f - play) * (h.role == HUD_INFO ? landed : 1.f);
            auto same = std::find_if(lines.begin(), lines.end(), [&](const HudText& o) { return o.role == h.role && o.text == h.text; });
            if (same != lines.end()) same->alpha += a;
            else {
                lines.push_back(h);
                lines.back().alpha = a;
            }
        }
        // the lines go dark with the frame they letter (as they did inside it), a dialog (the pause menu) aside
        const float lit = 1.f - saturate(brk_.black);
        for (HudText& h : lines)
            if (h.role != HUD_DIALOG) h.alpha *= lit;
        pauseVeil();
        letter(*cur_.u, lines, 1.f, f.time, std::max(saturate(brk_.black), veilK_));
        if (card) letterCard(*cur_.u, f.time);
        if (brk_.card[0].alpha > 0.f || brk_.card[1].alpha > 0.f)
            if (!card) card_.draw(brk_.card, 2, w_, h_, cardInk, cardHalo);
        return;
    }
    if (!brk_.cardHud.empty() && cardLines_[0].ok && cardId_ == brk_.cardId) drawCard();
    else card_.draw(brk_.card, 2, w_, h_, cardInk, cardHalo);
}

// ---- The HUD lettered by the host.

namespace {
// The default style: the title card's fonts (Cormorant Garamond Italic, Tenor Sans), pale ink on a soft dark halo.
const unsigned char HOST_SERIF[] = {
#include "worlds/host/CormorantGaramond-Italic.ttf.inc"
};
const unsigned char HOST_SANS[] = {
#include "worlds/host/TenorSans-Regular.ttf.inc"
};
} // namespace

void World::hudLine(const HudText& h, text::Line& out) {
    text::Font* serif = text::font(HOST_SERIF);
    text::Font* sans = text::font(HOST_SANS);
    const float b = h.scale * 12.f;
    const vec3 ink(0.94f, 0.93f, 0.9f), accent(0.95f, 0.8f, 0.55f);
    const bool italic = h.role == HUD_TITLE || h.role == HUD_SECTION || h.role == HUD_NOTICE || h.role == HUD_TOAST;
    const bool caps = h.role == HUD_WORLD || h.role == HUD_LABEL || h.role == HUD_INFO;
    out.add(caps ? text::upper(h.text) : h.text, italic ? serif : sans, italic ? b * 1.25f : b, h.accent ? accent : ink,
            caps ? 0.25f : 0.02f, std::min(1.f, h.alpha));
    out.look.halo = vec3(0.f);
    out.look.haloA = 0.45f;
    out.look.haloW = 0.12f;
}

HudInk World::hudInk(const HudText& h) {
    HudInk k;
    const TransitionHints hi = hints();
    if (hostText()) {
        // the world's own lettering of this line: its ink (the pale or the deep one, by its lightness), its accent
        HudText q = h;
        q.alpha = 1.f;
        q.accent = false;
        text::Line l;
        hudLine(q, l);
        if (!l.spans.empty()) (ugl::luma(l.spans[0].ink) >= 0.45f ? k.pale : k.deep) = l.spans[0].ink;
        q.accent = true;
        text::Line la;
        hudLine(q, la);
        // (a lettering whose accent doesn't show on this kind of line: the world's accent)
        const bool same = la.spans.empty() || l.spans.empty() || length(la.spans[0].ink - l.spans[0].ink) < 0.02f;
        k.accent = same ? ugl::toSrgb(hi.accent) : la.spans[0].ink;
    } else {
        // a world lettering its own HUD: the board's ink as the deep one on a light world, its accent
        if (hi.light) k.deep = ugl::toSrgb(hi.ink);
        k.accent = ugl::toSrgb(hi.accent);
    }
    return k;
}

HudInk Renderer::inkOf(World& u, const HudText& h) {
    HudInk k = u.hudInk(h);
    if (mixWith_) k = hud::mix(k, mixWith_->hudInk(h), mixT_);
    return k;
}

float Renderer::hudWidth(const HudText& h) {
    if (!cur_.u) return 0.f;
    text::Line l;
    style(*cur_.u, h, l);
    return text_.measure(l).width();
}

void Renderer::style(World& u, const HudText& h, text::Line& out) {
    if (!unified_) {
        u.hudLine(h, out);
        return;
    }
    const HudInk k = inkOf(u, h);
    // the line laid out once to find its box, then lettered for what is behind it
    hud::Backdrop back;
    text::Line probe;
    hud::line(h, k, back, probe);
    const text::Box b = text_.measure(probe);
    const float x = ugl::hudLeft(h, b.width(), w_);
    backdrop(h, x + b.x0, h.y + b.y0, x + b.x1, h.y + b.y1, k.quick, back);
    hud::line(h, k, back, out);
}

// ---- FXAA (OPTIONS > GRAPHICS > ANTI-ALIASING): the frame copied, then drawn back smoothed where its luma has an
// edge (a blend along the edge's direction, kept only if it stays within its neighbours' range).
void Renderer::fxaa() {
    if (!gfx::fxaa()) return;
    static const char* FS = R"(#version 330 core
in vec2 vUv;
out vec4 frag;
uniform sampler2D uSrc;
uniform vec2 uTexel;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
    vec3 nw = texture(uSrc, vUv + vec2(-1.0, -1.0) * uTexel).rgb, ne = texture(uSrc, vUv + vec2(1.0, -1.0) * uTexel).rgb;
    vec3 sw = texture(uSrc, vUv + vec2(-1.0, 1.0) * uTexel).rgb, se = texture(uSrc, vUv + vec2(1.0, 1.0) * uTexel).rgb;
    vec3 m = texture(uSrc, vUv).rgb;
    float lNW = luma(nw), lNE = luma(ne), lSW = luma(sw), lSE = luma(se), lM = luma(m);
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE))), lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    if (lMax - lMin < max(0.0312, lMax * 0.125)) { frag = vec4(m, 1.0); return; } // (no edge: as it was)
    vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), (lNW + lSW) - (lNE + lSE));
    float reduce = max((lNW + lNE + lSW + lSE) * 0.25 * 0.125, 1.0 / 128.0);
    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + reduce), vec2(-8.0), vec2(8.0)) * uTexel;
    vec3 a = 0.5 * (texture(uSrc, vUv + dir * (1.0 / 3.0 - 0.5)).rgb + texture(uSrc, vUv + dir * (2.0 / 3.0 - 0.5)).rgb);
    vec3 b = a * 0.5 + 0.25 * (texture(uSrc, vUv - dir * 0.5).rgb + texture(uSrc, vUv + dir * 0.5).rgb);
    float lB = luma(b);
    frag = vec4(lB < lMin || lB > lMax ? a : b, 1.0);
}
)";
    if (!fxaaProg_) fxaaProg_ = ugl::program(ugl::FULLSCREEN_VS, FS, "fxaa");
    if (fxaaT_.w != w_ || fxaaT_.h != h_) fxaaT_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, false, GL_LINEAR);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, fxaaT_.tex);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w_, h_);
    glViewport(0, 0, w_, h_);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glUseProgram(fxaaProg_);
    glActiveTexture(GL_TEXTURE0);
    ugl::set1i(fxaaProg_, "uSrc", 0);
    ugl::set2f(fxaaProg_, "uTexel", 1.f / w_, 1.f / h_);
    ugl::drawFullscreen();
}

#ifdef REFALL_WEB
constexpr float SAMPLE_EVERY = 0.045f;

// WebGL maps no buffers: reading one back makes the page wait for the browser's GPU process to be through with all it was
// sent (2 to 6 ms a frame, asked after the world's drawing). So: three buffers in turn, each read once its fence has
// passed (asked, never waited for), at the frame's very start, before anything is sent; and what the letters see goes
// from one read to the next (mix), not in steps.
void Renderer::takeSample() {
    smp_.mix = std::min(1.f, smp_.mix + std::max(0.f, hudDt_) / SAMPLE_EVERY);
    const int sw = std::max(1, w_ >> 3), sh = std::max(1, h_ >> 3);
    if (smp_.w != w_ || smp_.h != h_) return;
    for (int k = 0; k < 3; k++) {
        const int b = (smp_.cur + k) % 3; // (cur: the next to fill, the oldest still out)
        if (!smp_.fence[b]) continue;
        GLint st = 0;
        glGetSynciv(smp_.fence[b], GL_SYNC_STATUS, 1, nullptr, &st);
        if (st != GL_SIGNALED) break;
        glDeleteSync(smp_.fence[b]);
        smp_.fence[b] = nullptr;
        const size_t n = (size_t)sw * sh * 4;
        if (smp_.px.size() == n && smp_.next.size() == n) // (from what is seen now)
            for (size_t i = 0; i < n; i++) smp_.px[i] = (unsigned char)(smp_.px[i] + (smp_.next[i] - smp_.px[i]) * smp_.mix + 0.5f);
        smp_.next.resize(n);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, smp_.pbo[b]);
        glGetBufferSubData(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)n, smp_.next.data());
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        if (smp_.px.size() != n) smp_.px = smp_.next;
        smp_.mix = 0.f;
        smp_.pw = sw;
        smp_.ph = sh;
        break; // (one a frame)
    }
}
#endif

// Whether sampleFrame() copies the whole frame at every one (the web 20 times a second, the Xbox every other frame).
bool Renderer::pictureAtHand() const {
#if defined(REFALL_WEB) || defined(REFALL_XBOX)
    return false;
#else
    return unified_;
#endif
}

// ---- The unified HUD's eyes: the frame (before the HUD is lettered) copied, mipmapped, and its 1/8 scale read back
// a frame later (no stall); each line reads its box there.
void Renderer::sampleFrame() {
    const int L = 3;
    const int sw = std::max(1, w_ >> L), sh = std::max(1, h_ >> L);
    if (smp_.w != w_ || smp_.h != h_) {
        if (!smp_.tex) {
            glGenTextures(1, &smp_.tex);
            glGenFramebuffers(1, &smp_.fbo);
            glGenBuffers(3, smp_.pbo);
        }
        glBindTexture(GL_TEXTURE_2D, smp_.tex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w_, h_, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, L); // (no smaller ones made at each frame)
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindFramebuffer(GL_FRAMEBUFFER, smp_.fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, smp_.tex, L);
        for (GLuint pb : smp_.pbo) {
            glBindBuffer(GL_PIXEL_PACK_BUFFER, pb);
#ifdef REFALL_WEB
            constexpr GLenum USAGE = GL_STREAM_COPY; // (READ: Chrome copies each for nothing, and warns at each)
#else
            constexpr GLenum USAGE = GL_STREAM_READ;
#endif
            glBufferData(GL_PIXEL_PACK_BUFFER, (GLsizeiptr)sw * sh * 4, nullptr, USAGE);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        smp_.w = w_;
        smp_.h = h_;
        smp_.filled[0] = smp_.filled[1] = false;
        for (GLsync& f : smp_.fence)
            if (f) { glDeleteSync(f); f = nullptr; }
        smp_.cur = 0;
    }
#ifdef REFALL_XBOX
    // (every other frame, and each read taken once the GPU is done with it, never waited for: that wait held the next
    // frame back, one in two then missed where the GPU takes most of the time)
    for (int k = 0; k < 3; k++) {
        const int i = (smp_.cur + k) % 3; // (the oldest first)
        if (!smp_.fence[i]) continue;
        const GLenum done = glClientWaitSync(smp_.fence[i], 0, 0);
        if (done != GL_ALREADY_SIGNALED && done != GL_CONDITION_SATISFIED) break;
        glDeleteSync(smp_.fence[i]);
        smp_.fence[i] = nullptr;
        glBindBuffer(GL_PIXEL_PACK_BUFFER, smp_.pbo[i]);
        if (const void* m = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)sw * sh * 4, GL_MAP_READ_BIT)) {
            smp_.px.assign((const unsigned char*)m, (const unsigned char*)m + (size_t)sw * sh * 4);
            smp_.pw = sw;
            smp_.ph = sh;
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        }
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    }
    if (smp_.frame % 2 == 0 && !smp_.fence[smp_.cur]) {
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, smp_.tex);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w_, h_);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, smp_.fbo);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, smp_.pbo[smp_.cur]);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        smp_.fence[smp_.cur] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        smp_.cur = (smp_.cur + 1) % 3;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
#elif defined(REFALL_WEB)
    // (20 times a second: the copy, its mipmaps and the read are not free on a small GPU; see takeSample)
    if ((smp_.wait -= hudDt_) <= 0.f && !smp_.fence[smp_.cur]) {
        smp_.wait = SAMPLE_EVERY;
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, smp_.tex);
        glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w_, h_);
        glGenerateMipmap(GL_TEXTURE_2D);
        glBindFramebuffer(GL_READ_FRAMEBUFFER, smp_.fbo);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, smp_.pbo[smp_.cur]);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        glReadPixels(0, 0, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
        smp_.fence[smp_.cur] = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0);
        smp_.cur = (smp_.cur + 1) % 3;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0); // (always: the world may have left its own bound for reading)
#else
    // last frame's read
    const int prev = smp_.cur ^ 1;
    if (smp_.filled[prev]) {
        glBindBuffer(GL_PIXEL_PACK_BUFFER, smp_.pbo[prev]);
        if (const void* m = glMapBufferRange(GL_PIXEL_PACK_BUFFER, 0, (GLsizeiptr)sw * sh * 4, GL_MAP_READ_BIT)) {
            smp_.px.assign((const unsigned char*)m, (const unsigned char*)m + (size_t)sw * sh * 4);
            smp_.pw = sw;
            smp_.ph = sh;
            glUnmapBuffer(GL_PIXEL_PACK_BUFFER);
        }
        smp_.filled[prev] = false;
    }
    // this frame's
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, smp_.tex);
    glCopyTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 0, 0, w_, h_);
    glGenerateMipmap(GL_TEXTURE_2D);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, smp_.fbo);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, smp_.pbo[smp_.cur]);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, sw, sh, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    smp_.filled[smp_.cur] = true;
    smp_.cur ^= 1;
#endif
    smp_.frame++;
    // forget the lines not seen for a while
    if (smp_.lines.size() > 192)
        for (auto it = smp_.lines.begin(); it != smp_.lines.end();)
            it = smp_.frame - it->second.seen > 60 ? smp_.lines.erase(it) : std::next(it);
}

void Renderer::backdrop(const HudText& h, float x0, float y0, float x1, float y1, bool quick, hud::Backdrop& out) {
    float lum = 0.f, lum2 = 0.f, n = 0.f;
    vec3 col(0.f);
    if (!smp_.px.empty()) {
        // the box and a margin round it (the veil's reach)
        const float m = (y1 - y0) * 0.5f;
        const int tx0 = std::clamp((int)std::floor((x0 - m) / w_ * smp_.pw), 0, smp_.pw - 1);
        const int tx1 = std::clamp((int)std::ceil((x1 + m) / w_ * smp_.pw), tx0 + 1, smp_.pw);
        const int ty0 = std::clamp((int)std::floor((h_ - (y1 + m)) / h_ * smp_.ph), 0, smp_.ph - 1);
        const int ty1 = std::clamp((int)std::ceil((h_ - (y0 - m)) / h_ * smp_.ph), ty0 + 1, smp_.ph);
        for (int y = ty0; y < ty1; y++)
            for (int x = tx0; x < tx1; x++) {
                const unsigned char* p = &smp_.px[((size_t)y * smp_.pw + x) * 4];
#ifdef REFALL_WEB
                const unsigned char* q = &smp_.next[((size_t)y * smp_.pw + x) * 4];
                const float k = smp_.mix;
                const vec3 c((p[0] + (q[0] - p[0]) * k) / 255.f, (p[1] + (q[1] - p[1]) * k) / 255.f, (p[2] + (q[2] - p[2]) * k) / 255.f);
#else
                const vec3 c(p[0] / 255.f, p[1] / 255.f, p[2] / 255.f);
#endif
                const float l = ugl::luma(c);
                col = col + c;
                lum += l;
                lum2 += l * l;
                n += 1.f;
            }
    }
    if (n <= 0.f) { // nothing read yet: the world's own idea of its ground
        const TransitionHints hi = cur_.u->hints();
        out.color = ugl::toSrgb(hi.background);
        out.luma = hi.light ? 0.8f : 0.12f;
        out.busy = 0.4f;
    } else {
        out.color = col * (1.f / n);
        out.luma = lum / n;
        out.busy = saturate(std::sqrt(std::max(0.f, lum2 / n - out.luma * out.luma)) * 5.f);
    }
    // deep ink over a light world; between the thresholds a line keeps its side, and it turns over gently
    // (a line shown once at a time, which may glide or grow, is known by its role, a toast by its text too; the
    // others, many of a role, by their place)
    const bool single = h.role == HUD_TITLE || h.role == HUD_INFO || h.role == HUD_SECTION || h.role == HUD_WORLD;
    const bool toast = h.role == HUD_TOAST || h.role == HUD_TOAST_SUB || h.role == HUD_NOTICE;
    const uint64_t key = single ? (uint64_t)h.role << 48
                         : toast ? ((uint64_t)h.role << 48) ^ (std::hash<std::string>{}(h.text) & 0xFFFFFFFFFFFull)
                                 : ((uint64_t)h.role << 48) ^ ((uint64_t)(uint32_t)std::lround(h.x / 24.f) << 24) ^
                                       (uint64_t)(uint32_t)std::lround(h.y / 24.f) ^ (h.center ? 1ull << 60 : 0ull);
    const bool fresh = smp_.lines.find(key) == smp_.lines.end();
    Sampler::Side& sd = smp_.lines[key];
    if (fresh) {
        sd.target = out.luma > 0.5f ? 1.f : 0.f;
        sd.deep = sd.target;
        sd.seen = smp_.frame;
    } else if (sd.seen != smp_.frame) {
        if (out.luma > 0.56f) sd.target = 1.f;
        if (out.luma < 0.44f) sd.target = 0.f;
        // (at once when the world has gone clearly to the other side, a drop's night: the letters would be lost on it)
        const float far = saturate((std::fabs(out.luma - 0.5f) - 0.12f) / 0.18f);
        const float k = 1.f - std::exp(-std::max(0.f, hudDt_) * (quick ? 80.f : 5.f + 20.f * far));
        sd.deep += (sd.target - sd.deep) * k;
        sd.seen = smp_.frame;
    }
    out.deep = sd.deep;
}

float Renderer::lightAt(const vec4& b) {
    hud::Backdrop back;
    if (cur_.u) backdrop({"", b.x, b.y, 1.f, 1.f, false, false, HUD_PLAIN}, b.x, b.y, b.z, b.w, false, back);
    return back.luma;
}

const std::vector<HudText>& Renderer::quiet(const World& u, const std::vector<HudText>& hud, std::vector<HudText>& store) const {
    if (!unified_ || u.hostText()) return hud;
    store = hud;
    for (HudText& h : store) h.alpha = 0.f;
    return store;
}

Frame Renderer::withHud(const Frame& f, const std::vector<HudText>& hud) {
    Frame g{f.game, f.music, f.time, f.dt, f.paused, f.dim, f.fade, hud, f.panels, f.bare, f.card, f.hudBoxes};
    g.setup = f.setup;
    g.teardown = f.teardown;
    g.live = f.live;
    return g;
}

void Renderer::hudLines(World& u, const std::vector<HudText>& hud, std::vector<text::Line>& lines, std::vector<vec4>& boxes) {
    lines.clear();
    boxes.clear();
    for (const HudText& h : hud) {
        lines.emplace_back();
        if (h.alpha > 0.002f && !h.text.empty()) style(u, h, lines.back());
        const text::Box b = text_.measure(lines.back());
        const float x = ugl::hudLeft(h, b.width(), w_); // (the box's x0 is the line's own dx)
        boxes.push_back(vec4{x + b.x0, h.y + b.y0, x + b.x1, h.y + b.y1});
    }
}

void Renderer::letter(World& u, const std::vector<HudText>& hud, float weight, double time, float night) {
    if (weight <= 0.002f) return;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    const vec3 white(0.96f, 0.95f, 0.92f);
    for (const HudText& h : hud) {
        if (h.alpha * weight <= 0.002f || h.text.empty()) continue;
        text::Line l;
        style(u, h, l);
        l.alpha *= weight;
        if (h.role != HUD_DIALOG) l.alpha *= underVeil(); // (the game's own lines: under the pause's veil, as the rest)
        if (night > 0.f) {
            // (the line chosen in the pause menu, in the accent, made light)
            vec3 to = white;
            if (h.role == HUD_DIALOG && h.accent) {
                to = inkOf(u, h).accent;
                const float l = ugl::luma(to);
                if (l < 0.7f) to = lerp(to, vec3(1.f), (0.7f - l) / (1.f - l));
            }
            for (text::Span& s : l.spans) s.ink = s.ink + (to - s.ink) * night;
            l.look.haloA *= 1.f - night;
            l.look.shadowA *= 1.f - night;
            l.look.outlineA *= 1.f - night;
            l.plate.alpha *= 1.f - night;
            l.plate.borderA *= 1.f - night;
            if (l.blend == text::BLEND_MULTIPLY) l.blend = text::BLEND_OVER;
        }
        const text::Box b = text_.measure(l);
        text_.draw(l, ugl::hudLeft(h, b.width(), w_), h.y, w_, h_, (float)time);
    }
}

// The title card of a world the host letters: its corner lines (the song, the world) big in the middle, then
// gliding and shrinking onto the corner, where they are the HUD's own lines: the same line all along.
void Renderer::letterCard(World& u, double time) {
    const HudText* t = nullptr;
    const HudText* un = nullptr;
    for (const HudText& h : brk_.cardHud) {
        if (h.role == HUD_TITLE) t = &h;
        if (h.role == HUD_WORLD) un = &h;
    }
    const float e = saturate(brk_.cardShrink), night = saturate(brk_.black), in = saturate(brk_.cardIn);
    // each line's size in the middle: its capitals as tall as asked, never wider than most of the screen
    struct Big { const HudText* h; float k, top; text::Box box; };
    auto bigOf = [&](const HudText* h, float cap) {
        Big g{h, 1.f, 0.f, {}};
        if (!h) return g;
        text::Line l;
        style(u, *h, l);
        const text::Box b = text_.measure(l);
        // (smaller than the corner line itself when even that is wider than a narrow screen)
        g.k = std::clamp(std::min(std::max(1.f, cap / std::max(1.f, b.cap)), w_ * layout::cardW() / std::max(1.f, b.width())), 0.2f, 8.f);
        HudText big = *h;
        big.scale *= g.k;
        text::Line lb;
        style(u, big, lb);
        g.box = text_.measure(lb);
        return g;
    };
    Big bt = bigOf(t, layout::areaH((float)h_) * 0.075f);
    float under = layout::areaH((float)h_) * 0.022f;
    if (t && layout::compact) { // (upright, a title made smaller to fit: the world under it smaller still)
        text::Line lt;
        style(u, *t, lt);
        under = std::min(under, 0.62f * bt.k * text_.measure(lt).cap);
    }
    Big bu = bigOf(un, under);
    const float gap = layout::areaH((float)h_) * 0.035f;
    const float tH = t ? bt.box.y1 - bt.box.y0 : 0.f, uH = un ? bu.box.y1 - bu.box.y0 : 0.f;
    const float top = layout::areaH((float)h_) * 0.45f - (tH + gap + uH) * 0.5f;
    bt.top = top;
    bu.top = top + tH + gap;
    cardPlace_.cap = un ? bu.box.cap : under;
    std::vector<HudText> lines;
    for (const Big* g : {&bt, &bu}) {
        if (!g->h) continue;
        // big: centered; small: the corner line itself (its anchor, its size)
        const float k = std::exp(std::log(g->k) * (1.f - e));
        const float bigX = w_ * 0.5f - (g->box.x0 + g->box.x1) * 0.5f, bigY = g->top - g->box.y0;
        HudText h = *g->h;
        text::Line l0;
        style(u, h, l0);
        const text::Box small = text_.measure(l0);
        const float smallX = ugl::hudLeft(h, small.width(), w_);
        // the anchor moves as the box does: the box's left edge and cap line go straight from the middle to the corner
        h.scale *= k;
        h.center = false;
        const float w0 = g->box.x0 * (k / g->k) , y0 = g->box.y0 * (k / g->k);
        h.x = lerpf(bigX + g->box.x0, smallX + small.x0, e) - w0;
        h.y = lerpf(bigY + g->box.y0, h.y + small.y0, e) - y0;
        h.alpha *= in;
        lines.push_back(h);
    }
    letter(u, lines, 1.f, time, night);
}

// ---- The title card in the world's lettering. Each corner line is rendered by the world on its bare scene
// at k times its size (about the screen's corner it hangs from: offsets proportional to the text size scale with
// it), and once without: the difference is the lettering. Its coverage is kept with one ink; shrunk back by k about
// the same corner, it lands exactly on the world's own corner lettering, which takes over at the end.
void Renderer::captureCard(const Frame& f) {
    for (CardLine& l : cardLines_) l.ok = false;
    const HudText* title = nullptr;
    const HudText* uni = nullptr;
    for (const HudText& h : brk_.cardHud) {
        if (h.role == HUD_TITLE) title = &h;
        if (h.role == HUD_WORLD) uni = &h;
    }
    if (!title || !uni) return;
    if (!captureLine(f, *title, false, layout::areaH((float)h_) * 0.075f, cardLines_[0])) return;
    if (!captureLine(f, *uni, true, layout::areaH((float)h_) * 0.024f, cardLines_[1])) cardLines_[0].ok = false;
}

bool Renderer::captureLine(const Frame& f, const HudText& line, bool fromBottom, float bigCap, CardLine& out) {
    const std::vector<HudText> none;
    auto grab = [&](const std::vector<HudText>& hud, std::vector<unsigned char>& px) {
        Frame fb{*brk_.blank, f.music, f.time, 0.f, false, false, f.fade, hud, panels_, true};
        fb.card = true;
        fb.setup = f.setup;
        fb.teardown = f.teardown;
        texB_.bind();
        draw(*cur_.u, fb, texB_.fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, texB_.fbo);
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        px.resize((size_t)w_ * h_ * 4);
        glReadPixels(0, 0, w_, h_, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    };
    std::vector<unsigned char> bare, base, with;
    grab(none, bare);
    // the lettering at scale 1 first: its height gives the scale that makes it as big as the card asks
    float k = 1.f;
    for (int pass = 0; pass < 6; pass++) {
        HudText big = line;
        big.alpha = line.alpha;
        const float ay = fromBottom ? (float)h_ : 0.f;
        big.scale = line.scale * k;
        big.x = line.x * k;
        big.y = ay + (line.y - ay) * k;
        grab({big}, with);
        base = bare;
        // the difference, and the lettering's ink (the color where it differs most)
        std::vector<float> d((size_t)w_ * h_);
        float dMax = 0;
        for (size_t i = 0; i < d.size(); i++) {
            float m = 0;
            for (int c = 0; c < 3; c++) m = std::max(m, std::fabs((float)with[i * 4 + c] - (float)base[i * 4 + c]) / 255.f);
            d[i] = m;
            dMax = std::max(dMax, m);
        }
        if (dMax < 0.12f) return false;
        double ink[3] = {0, 0, 0}, wsum = 0;
        for (size_t i = 0; i < d.size(); i++)
            if (d[i] >= 0.7f * dMax) {
                for (int c = 0; c < 3; c++) ink[c] += with[i * 4 + c] / 255.0;
                wsum += 1;
            }
        const vec3 I((float)(ink[0] / wsum), (float)(ink[1] / wsum), (float)(ink[2] / wsum));
        // a pixel's difference when it is a move toward the ink, else none (see the coverage below)
        auto toward = [&](const unsigned char* W8, const unsigned char* P8) {
            const vec3 W(W8[0] / 255.f, W8[1] / 255.f, W8[2] / 255.f), P(P8[0] / 255.f, P8[1] / 255.f, P8[2] / 255.f);
            const vec3 dv = P - W, iv = I - W;
            const float li = length(iv), ld = length(dv);
            if (li < 0.14f || dot(dv, iv) < 0.5f * li * ld) return 0.f;
            return std::max({std::fabs(dv.x), std::fabs(dv.y), std::fabs(dv.z)});
        };
        if (pass > 0) {
            // The lettering again lower (or higher) on the scene, each of its pixels kept from where it stands out
            // most: where the scene behind it is as light as its ink (a beam of light, a bright sky) another place
            // shows it.
            std::vector<float> best(d.size());
            for (size_t i = 0; i < d.size(); i++) best[i] = toward(&base[i * 4], &with[i * 4]);
            std::vector<unsigned char> shot;
            const int dir = fromBottom ? -1 : 1;
            for (int j = 1; j < 3; j++) {
                const int sh = dir * (int)std::lround(h_ * 0.27f * j);
                HudText moved = big;
                moved.y += (float)sh;
                grab({moved}, shot);
                for (int y = 0; y < h_; y++) {
                    const int ys = y + sh; // top-left rows: the moved lettering's row
                    if (ys < 0 || ys >= h_) continue;
                    const size_t r0 = (size_t)(h_ - 1 - y) * w_, rs = (size_t)(h_ - 1 - ys) * w_;
                    for (int x = 0; x < w_; x++) {
                        const size_t i = r0 + x, is = rs + x;
                        const float v = toward(&bare[is * 4], &shot[is * 4]);
                        if (v > best[i] + 0.02f) {
                            best[i] = v;
                            for (int c = 0; c < 4; c++) { base[i * 4 + c] = bare[is * 4 + c]; with[i * 4 + c] = shot[is * 4 + c]; }
                            d[i] = v;
                        }
                    }
                }
            }
        }
        // coverage: how much each pixel differs, against the lettering's core (its strongest differences), with a
        // firm threshold: a soft glow or halo around the letters (the world's style over its scene, a blob on
        // black) is left out, the letters' own edges kept. Only a move toward the ink counts: a halo or a plate
        // lifting a line of the scene into the paper's color (MANGA's panel borders) is not the lettering.
        std::vector<float> strong;
        for (float v : d)
            if (v > 0.15f * dMax) strong.push_back(v);
        std::nth_element(strong.begin(), strong.begin() + strong.size() * 4 / 5, strong.end());
        const float dCore = std::max(0.05f, strong[strong.size() * 4 / 5]);
        std::vector<float> a(d.size(), 0.f), opac;
        std::vector<vec3> col(d.size(), vec3(0.f));
        int bx0 = w_, by0 = h_, bx1 = -1, by1 = -1;
        for (int y = 0; y < h_; y++)
            for (int x = 0; x < w_; x++) {
                const size_t i = (size_t)y * w_ + x;
                if (d[i] < 0.03f) continue;
                const vec3 W(base[i * 4] / 255.f, base[i * 4 + 1] / 255.f, base[i * 4 + 2] / 255.f);
                const vec3 P(with[i * 4] / 255.f, with[i * 4 + 1] / 255.f, with[i * 4 + 2] / 255.f);
                const vec3 dv = P - W, iv = I - W;
                const float li = length(iv), ld = length(dv);
                if (li < 0.14f || dot(dv, iv) < 0.5f * li * ld) continue;
                const float r = std::min(1.f, d[i] / dCore);
                const float v = smoothstepf(0.45f, 0.9f, r);
                if (v <= 0.f) continue;
                a[i] = v;
                // the ink's own color here (several inks: SKY WHALE's name and its variant in the accent)
                const float f = std::max(0.25f, r);
                col[i] = vec3(std::clamp(W.x + dv.x / f, 0.f, 1.f), std::clamp(W.y + dv.y / f, 0.f, 1.f), std::clamp(W.z + dv.z / f, 0.f, 1.f));
                if (r > 0.95f) opac.push_back(std::clamp(dot(dv, iv) / (li * li), 0.f, 1.f));
                if (v > 0.06f) {
                    const int yt = h_ - 1 - y; // top-left origin
                    bx0 = std::min(bx0, x); bx1 = std::max(bx1, x);
                    by0 = std::min(by0, yt); by1 = std::max(by1, yt);
                }
            }
        float aMax = 1.f; // the lettering's own opacity (its core's move toward the ink)
        if (!opac.empty()) {
            std::nth_element(opac.begin(), opac.begin() + opac.size() / 2, opac.end());
            aMax = std::max(0.2f, opac[opac.size() / 2]);
        }
        if (bx1 < 0) return false;
        const float bw = (float)(bx1 - bx0 + 1), bh = (float)(by1 - by0 + 1);
        if (pass == 0) {
            // the scale for the card, from the lettering at its own size (bigger, a world may leave out what runs
            // off the screen, and the box would shrink): the capital height asked (the box is a little taller than
            // the capitals), never wider than most of the screen
            k = std::min({bigCap * 1.25f / bh, w_ * layout::cardW() / bw, 6.f});
            continue;
        }
        // still too wide (a long title on a narrow screen: in portrait even the corner line, at its own size, ran
        // off the screen and measured short): smaller again, until it fits with a margin
        const bool clipped = bx0 <= 1 || bx1 >= w_ - 2;
        if ((clipped || bw > w_ * 0.9f) && pass < 5) {
            k *= std::min(0.9f, w_ * layout::cardW() / bw * (clipped ? 0.8f : 1.f));
            continue;
        }
        // keep it: the coverage cropped to its box (a margin for the glow), normalized
        const int m = 4;
        const int x0 = std::max(0, bx0 - m), x1 = std::min(w_ - 1, bx1 + m);
        const int y0 = std::max(0, by0 - m), y1 = std::min(h_ - 1, by1 + m);
        const int cw = x1 - x0 + 1, ch = y1 - y0 + 1;
        std::vector<unsigned char> cov((size_t)cw * ch * 4);
        for (int y = 0; y < ch; y++)
            for (int x = 0; x < cw; x++) {
                const size_t i = (size_t)(h_ - 1 - (y0 + y)) * w_ + (x0 + x);
                unsigned char* o = &cov[((size_t)y * cw + x) * 4];
                o[0] = (unsigned char)std::lround(255.f * col[i].x);
                o[1] = (unsigned char)std::lround(255.f * col[i].y);
                o[2] = (unsigned char)std::lround(255.f * col[i].z);
                o[3] = (unsigned char)std::lround(255.f * a[i]);
            }
        // the edges' color bled into the transparent texels around, so the mipmaps don't darken them
        for (int pass2 = 0; pass2 < 3; pass2++)
            for (int y = 0; y < ch; y++)
                for (int x = 0; x < cw; x++) {
                    unsigned char* o = &cov[((size_t)y * cw + x) * 4];
                    if (o[3] > 8) continue;
                    for (int dy = -1; dy <= 1; dy++)
                        for (int dx = -1; dx <= 1; dx++) {
                            const int xx = x + dx, yy = y + dy;
                            if (xx < 0 || yy < 0 || xx >= cw || yy >= ch) continue;
                            const unsigned char* n = &cov[((size_t)yy * cw + xx) * 4];
                            if (n[3] > 8) { o[0] = n[0]; o[1] = n[1]; o[2] = n[2]; }
                        }
                }
        if (!out.tex) glGenTextures(1, &out.tex);
        glBindTexture(GL_TEXTURE_2D, out.tex);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, cw, ch, 0, GL_RGBA, GL_UNSIGNED_BYTE, cov.data());
        glGenerateMipmap(GL_TEXTURE_2D);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        out.x0 = (float)x0; out.y0 = (float)y0; out.x1 = (float)x1 + 1; out.y1 = (float)y1 + 1;
        out.k = k;
        out.ax = 0.f;
        out.ay = fromBottom ? (float)h_ : 0.f;
        out.aMax = aMax;
        out.ok = true;
        // Test hook: REFALL_CARD_DEBUG=DIR writes each capture (the scene, the scene with the lettering, the coverage).
        if (const char* dbg = std::getenv("REFALL_CARD_DEBUG")) {
            const std::string pre = std::string(dbg) + "/card-" + std::to_string(fromBottom ? 1 : 0);
            stbi_flip_vertically_on_write(1);
            stbi_write_png((pre + "-scene.png").c_str(), w_, h_, 4, bare.data(), w_ * 4);
            stbi_write_png((pre + "-with.png").c_str(), w_, h_, 4, with.data(), w_ * 4);
            stbi_flip_vertically_on_write(0);
            stbi_write_png((pre + "-cov.png").c_str(), cw, ch, 4, cov.data(), cw * 4);
        }
        std::printf("[card] %s captured at x%.2f (%.0f x %.0f px)\n", line.text.c_str(), k, bw, bh);
        return true;
    }
    return false;
}

// The captured lines: big in the middle (the title above the world), shrinking onto their corners, in their
// own colors (dark ink white on the black, taking its color as its scene comes up).
void Renderer::drawCard() {
    const float e = saturate(brk_.cardShrink), day = 1.f - saturate(brk_.black);
    const vec3 white(0.96f, 0.95f, 0.92f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(cardProg_);
    ugl::set1i(cardProg_, "uTex", 0);
    glActiveTexture(GL_TEXTURE0);
    const CardLine& t = cardLines_[0];
    const CardLine& u = cardLines_[1];
    const float gap = layout::areaH((float)h_) * 0.035f;
    const float tH = t.y1 - t.y0, uH = u.y1 - u.y0;
    const float top = layout::areaH((float)h_) * 0.45f - (tH + gap + uH) * 0.5f;
    cardPlace_.cap = std::min(layout::areaH((float)h_) * 0.022f, uH * 0.8f);
    for (int i = 0; i < 2; i++) {
        const CardLine& l = cardLines_[i];
        // big: centered; small: the capture shrunk by k about its corner
        const float bw = l.x1 - l.x0, bh = l.y1 - l.y0;
        const float bx0 = w_ * 0.5f - bw * 0.5f, by0 = i == 0 ? top : top + tH + gap;
        const float sx0 = l.ax + (l.x0 - l.ax) / l.k, sy0 = l.ay + (l.y0 - l.ay) / l.k;
        const float sx1 = l.ax + (l.x1 - l.ax) / l.k, sy1 = l.ay + (l.y1 - l.ay) / l.k;
        const float x0 = lerpf(bx0, sx0, e), y0 = lerpf(by0, sy0, e), x1 = lerpf(bx0 + bw, sx1, e), y1 = lerpf(by0 + bh, sy1, e);
        ugl::set4f(cardProg_, "uRect", x0 / w_, 1.f - y1 / h_, x1 / w_, 1.f - y0 / h_);
        ugl::set3f(cardProg_, "uWhite", white);
        ugl::set1f(cardProg_, "uNight", 1.f - day);
        ugl::set1f(cardProg_, "uAlpha", saturate(brk_.cardAlpha) * lerpf(i == 0 ? 1.f : 0.85f, l.aMax, e));
        glBindTexture(GL_TEXTURE_2D, l.tex);
        ugl::drawFullscreen();
    }
    glDisable(GL_BLEND);
}

void Renderer::readFrame(std::vector<unsigned char>& px, int& w, int& h) {
    w = w_;
    h = h_;
    px.resize((size_t)w_ * h_ * 3);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadBuffer(GL_BACK);
    glReadPixels(0, 0, w_, h_, GL_RGB, GL_UNSIGNED_BYTE, px.data());
}

bool Renderer::screenshot(const std::string& path) {
    std::vector<unsigned char> px, flipped;
    int w, h;
    readFrame(px, w, h);
    flipped.resize(px.size());
    for (int y = 0; y < h; y++) std::memcpy(&flipped[(size_t)y * w * 3], &px[(size_t)(h - 1 - y) * w * 3], w * 3);
    return stbi_write_png(path.c_str(), w, h, 3, flipped.data(), w * 3) != 0;
}
