#include "renderer.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "worlds/registry.hpp"

// See Renderer::rehearse.
namespace {

struct Rehearsal {
    World& u;
    int w, h;
    double time;
    std::vector<HudText> hud;
    std::vector<HudRect> panels;
    Game game, blank;
    MusicState music;
    int frames = 0;
    bool bonus = false;
    float setup = 1.f, teardown = 0.f;

    Rehearsal(World& u_, int w_, int h_, double t, uint64_t seed, const SongLook& look) : u(u_), w(w_), h(h_), time(t) {
        game.reset(seed);
        game.setRunDifficulty(look.difficulty);
        blank.makeBlank();
        music.hasSong = true;
        music.bpm = look.bpm > 0.f ? look.bpm : 120.f;
        music.audio.loud = 0.7f;
        music.audio.bass = 0.7f;
        music.audio.mid = music.audio.high = 0.5f;
        for (int b = 0; b < NUM_BANDS; b++) music.audio.bands[b] = music.bandsFast[b] = 0.5f;
        music.intensity = music.energy = 0.7f;
    }
    void events() {
        for (const GameEvent& ev : game.events()) u.onEvent(ev, game);
        game.events().clear();
    }
    void draw(bool bare) {
        Frame f{bare ? blank : game, music, time, 0.f, false, false, 1.f, hud, panels};
        f.dt = dt;
        f.bare = bare;
        f.setup = setup;
        f.teardown = teardown;
        if (bare) f.live = &game;
        // (into a texture of the host's as in a break and a change of world, else into the window)
        glBindFramebuffer(GL_FRAMEBUFFER, into);
        glViewport(0, 0, w, h);
        u.render(f, into);
        frames++;
    }
    float dt = 0.05f;
    GLuint into = 0;
    void play(int n, float step, bool bare = false) {
        dt = step;
        for (int i = 0; i < n; i++) {
            time += dt;
            music.beat += dt * music.bpm / 60.0;
            music.beatPhase = (float)(music.beat - std::floor(music.beat));
            music.beatPulse = 1.f - music.beatPhase;
            music.kick = music.beatPhase < 0.3f ? 0.9f : 0.1f;
            if (music.toDrop > 0.f) music.toDrop = std::max(0.f, music.toDrop - dt);
            if (music.kick > 0.5f) u.kick(music.kick);
            // (a piece laid every few frames)
            if (!game.over()) {
                if (game.hasPiece() && frames % 5 == 4) {
                    int rot = 0, x = 0;
                    if (game.planMove(rot, x)) {
                        for (int k = 0; k < 4 && game.piece().rot != rot; k++) game.rotate(1);
                        for (int k = 0; k < 12 && game.piece().x != x; k++) game.move(game.piece().x < x ? 1 : -1);
                    }
                    if (frames % 25 == 24) game.hold();
                    else game.hardDrop();
                }
                game.update(std::min(dt, 0.1f));
            }
            events();
            draw(bare);
        }
    }
    void clear(int count) {
        GameEvent ev{GameEvent::Clear};
        ev.count = count;
        ev.points = 100 * count;
        for (int y = Game::H - count; y < Game::H; y++)
            for (int x = 0; x < Game::W; x++) ev.cells.push_back({x, y, (x + y) % 7});
        game.debugAddLines(count);
        u.onEvent(ev, game);
    }
};

} // namespace

void Renderer::rehearse(int index, const SongLook& look, double time, float sceneScale) {
    const auto t0 = std::chrono::steady_clock::now();
    auto since = [&] { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count(); };
    const bool drop0 = inDrop_, bonus0 = bonus_;
    inDrop_ = bonus_ = false;
    // (a quarter of the size: the same programs, little for the GPU to draw)
    const int SHARE = 4;
    Slot s = make(index, look, 0, 0.3f, SHARE);
    inDrop_ = drop0;
    bonus_ = bonus0;
    if (!s.u) return;
    s.u->setSceneScale(sceneScale);
    const double made = since();
    Rehearsal r(*s.u, uw() / SHARE, uh() / SHARE, time, look.seed ^ 0x5EEDull, look);
    World& u = *s.u;
    const int scene = (int)std::ceil(sceneLinesFor(look));
    // the world alone, the setup, then the game
    if (!texA_.fbo) {
        texA_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
        texB_.create(w_, h_, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, true);
    }
    r.into = texA_.fbo;
    r.setup = 0.2f;
    r.play(1, 0.05f, true);
    r.setup = 0.8f;
    r.play(1, 0.05f, true);
    r.setup = 1.f;
    r.play(1, 0.05f);
    r.game.debugFillBoard(look.seed);
    r.clear(1);
    r.play(3, 0.05f);
    r.into = 0;
    r.play(2, 0.05f);
    // the scene, stage by stage; a clear of each size
    const int STAGES = 5;
    for (int k = 0; k < STAGES; k++) {
        const int want = scene * (k + 1) / STAGES, more = want - r.game.lines();
        const int n = std::clamp(k % 4 + 1, 1, 4);
        r.game.debugAddLines(std::max(0, more - n));
        u.forceFx(-1, k);
        r.clear(n);
        if (k == 1) u.setLevel(1, 0.6f, 1.8f, 0.5f);
        if (k == 3) u.refresh(0.5f);
        if (k == 4) u.levelUp();
        r.play(2, 0.05f);
        r.play(2, 0.1f);
        r.play(2, 0.5f);
        if (k == 0 && u.scalableScene()) { // (its scene at another share of the resolution, as it may be brought to in play)
            u.setSceneScale(sceneScale < 1.f ? 1.f : 0.72f);
            r.play(2, 0.05f);
            u.setSceneScale(sceneScale);
            r.play(1, 0.05f);
        }
        if (!k) continue;
        // a drop, coming then there, then gone (at each stage: many worlds have several, one after the other)
        u.rehearseDrop(k - 1);
        r.music.toDrop = 1.2f;
        r.play(2, 0.2f);
        u.setLevel(2, 0.95f, 1.8f, 1.f);
        r.play(3, 0.2f);
        r.music.inDrop = true;
        r.music.dropFor = 4.f;
        r.music.toDrop = -1.f;
        u.drop(1.f);
        r.play(2, 0.03f);
        r.play(5, 0.1f);
        r.play(2, 0.4f);
        r.clear(4);
        r.play(2, 0.1f);
        r.play(4, 0.5f);
        r.music.inDrop = false;
        r.music.dropFor = -1.f;
        u.dropEnd();
        r.play(2, 0.1f);
        r.play(2, 0.5f);
        u.setLevel(k == 2 ? 0 : 1, 0.4f, 1.f, 0.f);
    }
    // what comes rarely
    for (int k = 0; k < 8 && u.rehearseRare(k); k++) {
        r.play(2, 0.05f);
        r.play(4, 0.6f);
    }
    // the bonus, the game over, the teardown
    r.game.debugChargeBonus();
    r.play(1, 0.05f);
    r.game.activateBonus();
    u.setBonus(true);
    r.play(3, 0.1f);
    u.setBonus(false);
    r.play(2, 0.1f);
    r.into = texA_.fbo;
    r.play(1, 0.1f);
    r.teardown = 0.5f;
    r.play(2, 0.1f, true);
    r.teardown = 0.f;
    r.into = 0;
    for (int i = 0; i < 60 && !r.game.over(); i++) {
        if (r.game.hasPiece()) r.game.hardDrop();
        r.game.update(0.1f);
        r.events();
    }
    r.play(6, 0.1f);
    // the host's own passes over it: the bonus's look, its ring, the drop's cue
    {
        std::swap(cur_, s);
        const float bonusK = bonusK_;
        bonusK_ = 1.f;
        r.game.restart();
        const auto lines = smp_.lines; // (which ink each line of the HUD has over what is behind it: kept as it was)
        const float x = 0.3f * w_, y = 0.5f * h_, size = 1.4f * layout::hudScale(w_, h_);
        // (every letter the game may write in play: a new one is drawn into the letters' texture, which waits for the GPU)
        std::vector<HudText> all;
        for (const HudRole role : {HUD_PLAIN, HUD_TITLE, HUD_INFO, HUD_SECTION, HUD_WORLD, HUD_LABEL, HUD_VALUE, HUD_NOTICE, HUD_KEY, HUD_TOAST, HUD_TOAST_SUB, HUD_HINT})
            for (const char* t : {"ABCDEFGHIJKLMNOPQRSTUVWXYZ", "0123456789 +-x:.,/&'()!%#", "abcdefghijklmnopqrstuvwxyz"})
                all.push_back({t, x, y, size, 0.01f, role == HUD_TOAST, true, role});
        letter(u, all, 1.f, time);
        bonusRing(u, r.game, time);
        bonusLook(r.game, time);
        // (and the drop's cue: under the bonus's look, over it)
        r.game.debugFillBoard(look.seed);
        const dropglow::Glow glow = glow_;
        dropglow::State hit;
        hit.on = true;
        hit.left = 64.f;
        for (const float tau : {-1.f, 0.5f}) {
            hit.tau = tau;
            hit.beat = tau / hit.beatSec;
            glow_.set(hit);
            glow_.step(10.f, true);
            waves_.set(hit); // (its waves through the blocks with it)
            waves_.step(1.f, true);
            rings_.set(hit);
            for (int i = 0; i < 3; i++) rings_.step(0.3f, true);
            for (const float k : {0.f, 1.f}) {
                bonusK_ = k;
                dropGlowUnder(r.game, false, 1.f);
                dropGlowOver(r.game, false, 1.f);
            }
        }
        glow_ = glow;
        waves_.set({});
        rings_.set({});
        for (int i = 0; i < 2; i++) { waves_.step(1.f, true); rings_.step(1.f, true); }
        ringsLook_[0] = {};
        smp_.lines = lines;
        bonusK_ = bonusK;
        std::swap(cur_, s);
    }
    const double drawn = since();
    s = Slot{};
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, w_, h_);
    while (glGetError() != GL_NO_ERROR) {}
    glFinish();
    std::printf("[app] rehearsed: made in %.0f ms, %d frames in %.0f ms, the GPU %.0f ms more\n", made, r.frames, drawn - made, since() - drawn);
}
