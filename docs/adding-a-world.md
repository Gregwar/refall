# Adding a world

A world is one complete art direction: a scene, a palette, materials, a HUD typography and its own way of
staging the music. This guide covers how to design one, how to plug it in, and how to test it.

## Design

**One place, not a set of options.** Everything on screen belongs to the same place, lit by the same light and
made of the same materials: the background, the well, the pieces, the particles and the HUD text. The song changes
the intensity inside it (calm, mid, peak), never the place itself. Avoid random combinations of effects.

**Restraint.** Fewer elements, done well. A busy, over-textured background competes with the stack: the player must
read the pieces at a glance at any level. Keep the scene quiet behind the well and let the music bring it to life.
Aim for a look that could be a screenshot from an indie game, not a demo of shader effects.

**The pieces.** They are the main material of the world (brushed ink, phosphor lines, clay, frosted glass,
jelly...). The seven piece types must stay easy to tell apart, by color, value or pattern, in every variant.

**Variants.** Ship about 6 to 8 curated variants: hand-designed sets of background, light, accent **and their own
7 piece colors** (two variants with the same pieces look like the same world). Pick one per song from the
`SongLook` (key, mode, brightness, dynamics...), never with random hue math.

**Staging the music.** Plan each moment, quietly at first:

| Moment | What to plan |
|---|---|
| Calm | A still, sparse version of the world: little motion, slow envelopes |
| Mid | The world starts moving with the tempo, events on beats and bars |
| Peak | The big picture of the world; beat pulses and kick hits only here |
| Lock, hard drop | A small, local reaction |
| Line clear | How the row leaves, in the world's own material |
| Quad | One memorable celebration |
| Slow motion (bonus) | A clearly different mood of the same world (night, negative, time stretch...) |
| Game over | How the stack ends, in the world's terms |
| Exit and entrance | How the world fades to the neutral bridge state (fog, water, clouds closing in...) |

Calm and mid parts follow slow (~1 s) envelopes of the music. **Peaks must be alive and punchy**: `drop()` is the
signature hit on the drop's first downbeat, and for the whole peak the world hits with the kicks, moves with the beats
and changes with the bars, so that even with the sound off it is obvious the song is in a drop. No camera shake and no
strobing (one soft flash on the drop is fine).

**Preparing the drop.** `MusicState::toDrop` counts the seconds of the song to the next `drop()`, -1 when none is
known (a song not analysed, no DROP section left). Use it to have the scene in place on the first beat instead of starting
to change there: a move eased over `toDrop` lands on the beat whatever the clock does, since it is song time (slow motion
stretches it, a pause holds it). Keep the case where nothing was announced (react from `drop()`), and expect it to jump when
the player seeks or the song changes: take the move back from where it is. `src/dropmove.hpp` (`DropMove`) does all of this,
and `nextDrop` there draws one drop among several, never the same twice running: see ORBITAL STATION's and ABYSS's.

**Priorities.** Living, clearly different looks for the song's sections (a DROP, a CHORUS and a BREAK must each be
noticeable at a glance) matter far more than the slow motion bonus or the game over: spend the effort there first.

**Effects that look good** (rules from play testing):
- A line clear makes the blocks themselves disappear (fade, melt, break, fall, pop), quickly (under ~0.5 s). Never
  draw something over the row (a brush stroke, a white dash, a blade of light), and leave nothing behind (no tide
  mark, no lingering trail).
  It runs at the real speed even in slow motion (the slowed world clock would leave the row hiding the stack). Whatever of it stands
  over the well runs by `dt * clearPace_` (1, up to 3.3 with a short LCD in OPTIONS > HANDLING: the next piece is then in play at once).
- No scan or swipe crossing the whole screen (for phase changes or anything else): changes come from the world
  itself, dynamically (things rising, bursting, moving with the music).
- Locks and hard drops stay small and come from where the impact is (smoke or dust pushed out from under the
  piece, at the contact), as one cohesive effect for the piece, never a scatter of small puffs per cell.
- Nothing frequent may be big: an effect on every lock (a glow wave around the piece, a ring) quickly feels like
  too much.
- No preview of the falling piece's path beyond the ghost.
- Changes of world stay easy on the eyes and keep the stack readable from start to end: smooth fades, no
  dither checkerboards, pixelation or scattered flickering cells over the screen.
- The stack must contrast clearly with what is behind it, in every variant (pale pieces on a pale sky do not
  read).
- The stack's cells over the well's top (the board's first `Game::HIDDEN` rows: a piece may lock partly there) are drawn
  too, in the world's own material but fainter: `layout::shown(y)` is how much of a cell is there at a height
  (`shownLit` where the world blends in light), `layout::over(color, y)` the paler color of a solid one. A piece stays
  whole across the line, the falling one in full. `REFALL_FILL_OVER=1` fills a review shot's board over the top.
- Background textures stay soft (smooth gradients, a fine grain, a paper tone), never a pattern of visible dots,
  hatches or marks behind the UI: RISOGRAPH's halftone washes across the sheet were "totally ruining the UI".
- Drops never move the stack, the pieces, the previews or the HUD (no registration offset, shake or jolt on them),
  and large background motion stays slow (no big shapes jumping, sliding or re-composing on beats): fast moving
  shapes on a drop cause nausea. Show the drop with color, density and slow envelopes instead.
- Never pulse the light of the whole scene (its brightness, exposure, sky or water glow, ink density) with the beat or
  the kicks: it is uncomfortable to watch. The scene glows instead: a steady level per section (brighter at a peak),
  a single swell on the drop that settles over seconds. Beats and kicks may only move or light small, local things
  (a creature blinking, a spark, a drop of ink), and the stack never moves with them.
- Rhythmic motion of the scene (the world surging) stays regular and slow: on the beat grid, never
  on detected onsets (they fire on syncopations and miss beats: irregular pulses are dizzying), and every two beats
  or slower, never on every beat. The host's `kick` and `beatPulse` already follow this (every two beats, their
  strength from the music); a world keeping its own beat clock pulses at half time (`music.beat / 2`).
- Merging cells into one shape is fine when it is the world's design (one brush stroke per piece in SUMI),
  never by accident (different pieces of the same color fusing).

**Taste, from play testing the first ten worlds.** In one line: minimalist, no bloat, and original, never a
classic falling-block look. What worked and what did not:

| Liked | Disliked |
|---|---|
| WATERCOLOR, SUMI, VECTOR, SMOKE: one strong idea, minimalist, lots of empty space | Bloated screens full of graphics: the first SYNTHWAVE (sun, road, lamps, palms, grain) looked "like an old game of 2010" |
| Pieces made of the world's own material (ink, phosphor, wash, lit smoke) | Generic, "standard" falling-block looks (PIXEL is fine but not original) |
| Limited, deliberate palettes: neutral white or black paper, dark nights with pastel pieces (CLOUDSCAPE's POLAR NIGHT, its blue-hour slow motion) | Tinted "vintage" grounds (SUMI's yellowish paper), pale pieces on pale skies |
| Pieces with depth and life that read at a glance | Flat, bright, dull blocks (POLAR NIGHT), bevels and relief (old CLOUDSCAPE tiles), visible tile junctions inside a shape |
| Text set in the world, restrained HUD | Opaque white cards or framed panels around the HUD (DIORAMA's cards, CLOUDSCAPE's pane borders) |
| Drops that clearly change the energy, with elegance | Too much animation on drops (VECTOR's first punchy peak), shockwaves and glow rings |
| Night moods (players asked for DIORAMA's bonus night as a normal look) | Odd scenery: towering clouds above the horizon, a skyline added for its own sake |

When a world starts to feel busy, remove elements instead of tuning them. When the right direction is unclear,
render two or three alternatives side by side and let the player pick.

**Progression worlds.** A world that grows or travels with the lines cleared in the game (`linesHere(g)`:
GIANT TREE, MYCELIUM, MEGACITY, ORBITAL STATION, LIBRARY, SKY WHALE, TIDE POOL, LOST PANDA...) completes its scene,
its most advanced stage, in one song of normal play, whatever the song's length: at `linesPerMinute()` lines a minute of
song (`src/world.hpp`: 17 on EXPERT, 15 on HARD, 12 on NORMAL, 10 on EASY, the run's difficulty in `SongLook::difficulty`), clamped
to 20..100 lines (50 for a 3:20 song on HARD, the default playlist's average; 50 too when the length is unknown: no
song, the viewer). A world coming in mid-song paces on the time
left; one following itself into the next song keeps its progress and goes on at the new song's pace. Write the tables
for **50 lines** (`SCENE_REF_LINES`) and read the lines through `paceLines(g)`: linesHere() rescaled so that scene
completion is always 50 (a float; `sceneLines()` is the real target, `paceScale()` the factor). Spread the stages
over 0 to 50 so the early and middle ones are enjoyed too, with something visibly new every 5 to 10 lines; do not
just squeeze the end. After 50 slow growth or variation is fine, but no new major stage should need more. Where it
fills a space (shelves, a village), size the space or the share of each line so it is full around 50 without looking
sparse early or crammed late; if what fills it comes from the lines themselves (LIBRARY's books), scale each line's
share by `paceScale()` rather than inventing things. Each line carries a big step (up to 2.5 times bigger in a short
song), so ease it: the growth springs smoothly to its target, and a cap on its speed keeps a quad calm (a breath
longer, never a jolt); if a cap would stop a short song from reaching the end in time, let it rise with
`paceScale()`, a little. Extra growth from other sources (a drop's bonus, a quad) stays proportionate: it never
skips a stage. A `REFALL_<ID>_LINES=N` test hook (real lines; and `REFALL_GROW_RATE=R`) lets you check the stills;
`REFALL_SCENE_LINES=N` forces the target (check 20, 50 and 100: the final stage at the target, half of it looking like
half), `REFALL_LINES_PER_MINUTE=R` changes the pace, and `REFALL_LINES_HERE=N` holds linesHere() at N whatever the review
shot's bot clears (exact stills).

**Typography.** One or two fonts that fit the world, under the SIL Open Font License, placed in
`src/worlds/<id>/embed/` with their license text next to the world (`src/worlds/<id>/OFL-*.txt`).

## Implementation

1. Make a folder `src/worlds/<id>/` (CMake picks up every `.cpp` in it) with a class deriving from `World`
   (`src/world.hpp`), and a function `const WorldEntry& world_<id>()` returning its registry entry:
   its name (upper case), a one-line blurb, a factory, an affinity function (how well it suits a song, from the
   `SongLook`: tempo, brightness, bass/air, dynamics, density; ~1 neutral, 0 never) and its variants.
2. Add one line to `src/worlds/registry.def`: `WORLD(<id>, weight)`. Nothing else in the host changes. The weight
   is how often it is picked: 1 for an atmosphere that fits almost any song and stays fresh when it comes back,
   lower for a world with a strong identity that would feel repetitive if it came back often (DIORAMA is 0.3).
3. Implement the interface. The world owns all its GL resources (created in `init`, freed in its destructor)
   and draws the whole frame into the framebuffer `render` is given (not necessarily the window: during a
   transition it is a texture): scene, well, stack, piece, ghost, previews, bonus gauge and effects. The HUD text
   is lettered by the host on top of that frame (`src/text.hpp`): return true from `hostText()` and style each line
   in `hudLine(h, out)` (its spans from `h.text` at the size `h.scale` gives: fonts, case, tracking, inks; its
   `text::Look`: halo, glow, outline, shadow, weight, slant; a plate; for a lettering of the medium, a
   `text::Lettering` GLSL function and a blend). Each line's `HudRole` says what it is, so a world can space,
   weigh or extend each kind its own way (SUMI adds the level's name after its own, DIORAMA sets them on a
   feathered shadow). Sizes and offsets derive from `h` only: the title card letters the same lines big in the
   middle and glides them into their corners. A world that makes room for the text reads `Frame::hudBoxes`.
   - Assets: every file in `src/worlds/<id>/embed/` is compiled in as a byte array, to include as
     `"worlds/<id>/<file>.inc"`.
   - `setSong` picks the variant (`look.variant >= 0` forces it; avoid `look.avoidVariant`, the one on screen
     when the world follows itself); `setLevel` stages calm / mid / peak with its own change inside the world.
   - `refresh`, `onEvent` (locks, hard drops, clears, quads, top out), `setBonus` (slow motion), `levelUp` and
     `Frame::music` (beat phase, beat grid, kick, bands) make it react. `Frame::dim` / `paused` / `fade` dim it.
4. **Layout contract** (`src/layout.hpp`): the well's cells lie on the plane z = 0 of board space (one unit per
   cell, x in [-5, 5], y in [-10, 10]); draw them through `layout::camera()` (or a camera mapping that plane to the
   same pixels; a slight breathing is fine, report it through `project()`), with the previews, the gauge and the
   HUD columns at the `layout::` anchors. This is what lets transitions keep the stack in place. A world with a
   camera of its own (DIORAMA's elevated long lens) glides to the layout's front view while a change runs (from
   `setBridge`) and reports its camera through `project()`, so the HUD follows it.
5. **Transition contract**: there is no code per pair of worlds, so any world pairs with any other.
   - `hints()`: the active variant's background, ink and accent colors, light or dark, and the transition styles
     it likes (`TS_*`). The host's transitions only use this.
   - Optionally, a native exit and entrance: return true from `bridgeable()` and honor `setBridge(Bridge)`, called
     every frame of a change before `render` (amount 0 = itself .. 1 = the bridge): fade the scene out toward
     `bridge.color`, keep the camera on the layout, draw the stack plainly in `bridge.ink`. Worlds that don't do
     it get it from the host (the stack drawn plainly from the game's cells over their own frame).
6. **Portability**: the Windows build uses MSVC, which rejects `[]` lambdas that use local constants: capture
   explicitly (`[&]`). No VLAs or GCC extensions. Keep expensive passes (ray marching, simulations) at a reduced
   resolution.
7. **60 frames a second everywhere**: the game holds that pace first, on an Xbox Series S and on a laptop's integrated GPU
   too (`src/pace.hpp`). For a world that means:
   - an opaque shader must hold no `discard` if it can: the GPU then runs it on every pixel hidden behind others too. Keep
     what has holes (lattices, leaves, a cut) in a program of its own, or clear a rectangle's depth to keep it empty;
   - where many surfaces hide each other, lay their depth first on a light machine (`gfx::light()`, asked once in `init`),
     with `invariant gl_Position` in both programs and `#define EARLY_DEPTH` in the shading one, drawn with `GL_LEQUAL` and
     no depth written. The picture must stay the same;
   - a heavy 3D scene is drawn at `sceneScale()` of the resolution (`scalableScene`), the well and the pieces whole;
   - nothing may be made, compiled or drawn in a new state for the first time in the middle of a drop. The first time a
     machine meets a world, a copy of it is played through unseen while it loads (`Renderer::rehearse`): check that it covers everything
     with `REFALL_REHEARSE=1 REFALL_DRAW_KEYS=1` (each `[keys] ... new` line past the first second is a possible stall),
     over a whole song. What comes only minutes in (an animal passing by) is shown there by `rehearseRare`; a blending by
     maximum still states its factors, or the state depends on what was drawn before;
   - what is out of the view, or small on the screen, is where triangles are wasted: ORBITAL STATION drew 6 million a frame
     for the 1 million it needed;
   - a texture written each frame goes by `ugl::texSub`: straight, a driver may wait there for the last frame to be drawn;
   - a long shader takes some drivers seconds to compile, at every launch on the Xbox. A big function is copied at each
     place that calls it: call it in one, in a loop if need be (MEGACITY's planet: 11 s, then 3). A noise's hashes read
     from a small texture (`ugl::Lattice`) are shorter and faster than worked out;
   - `REFALL_LIGHT=1` shows it as a light machine draws it; `REFALL_PACE_LOG=1 REFALL_HITCH=20` tells the late frames and what they
     had to do, `REFALL_GPU_PROFILE=300` what each program costs (a `*`: it may drop pixels). `REFALL_GPU_SLOW=5` takes
     this GPU for one five times slower, `REFALL_TEST_VSYNC=60 REFALL_DEBUG_FALL=/dev/null --hidden` plays in real time
     with no window.
8. Give it the seven colors its blocks take in a drop: [drop-colors.md](drop-colors.md).
9. Document it: a section in [worlds.md](worlds.md) with a screenshot in `docs/worlds/<id>.jpg`, a short
   line in the README gallery.

## Testing

Always test **off screen** (never on your display) and at a low resolution unless the look's details are being
judged (full 1920x1080 only for final checks):

```sh
xvfb-run -a -s "-screen 0 1280x720x24" ./build/refall --size 960x540 --world <id> --review-level 2 --review-shot out.png song.mp3
xvfb-run -a -s "-screen 0 1280x720x24" ./build/refall --size 640x360 --world <id> --phase-shots out_ song.mp3
xvfb-run -a -s "-screen 0 1280x720x24" ./build/refall --size 640x360 --world vector --to <id> --transition ink --transition-shots tr_ 6 song.mp3
tools/worldsheet.sh <id> sheet.png 2      # every variant in one contact sheet (level 0, 1 or 2)
```

- Review every variant side by side (`tools/worldsheet.sh`) at calm, mid and peak.
- Check a few transitions with a dark and a light world, both ways (`--world A --to B` and back).
- A world is often entered with a stack on the board it never saw built (no Lock event for it). A world that
  joins the cells of a piece must take those in by the piece that laid them (`Cell::piece`, `Game::samePiece()`), never
  by their color nor as loose cells. `tools/entrycheck.py SONGS_DIR OUT_DIR --only "my world" --seed 2 --skip-at 45`
  plays the same game twice, built there and met there, and puts the two wells side by side (no `--only`: every
  world); run it for every new world.
- `REFALL_TEST_OVER=9` before a shot command hard-drops every piece from 9 s into the shot's settle (the shot then
  shows the game over).
- `REFALL_WARMUP=60` before a shot or `--clip` command plays 60 s (default 12) before the picture is taken or the
  recording starts, so that a world that accumulates (FLUO's paint) has time to build up.
