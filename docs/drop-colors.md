# The drop's colors in a world

In a drop the blocks take other colors (OPTIONS > GRAPHICS > DROP BLOCKS). A world draws them itself: its seven piece colors are
replaced, from the hit to the drop's end, by seven others chosen by hand for each of its variants, and all it makes of a piece's
color (matter, cracks, light, glow, reflections, ghost, HOLD, NEXT, what a cleared row throws) follows. Nothing is laid over the
picture, so it costs nothing. A world that does not do it yet has the host's filter instead (`src/droptint.cpp`); the filter goes
once all of them do. POLAR NIGHT is the example (`src/worlds/polar/`).

## What the host gives

`World::DropBlocks` (`src/world.hpp`), at each frame before `render()`; the course is `src/dropcolors.cpp`, the same for all:

| In a world | What it is |
| --- | --- |
| `bool dropColors() const override { return true; }` | this world does it; the filter is off for each variant that has a line in the table |
| `dropAt(x, y)` | how far the stack's block at column x, row y has changed: 0 its own color, 1 the drop's. One number for a whole piece |
| `dropLoose()` | the same for the falling piece, its ghost, HOLD and NEXT |
| `blockColor(own, type, k)` | the color then (linear in, linear out) |
| `thrownAt(k)` | what a flying debris' share becomes this frame |
| `dropBlocks_->back` | the change goes the other way (the drop's end) |

The colors: one line a variant in `src/dropcolors.inc`, `{"WORLD:VARIANT", {I, O, T, S, Z, J, L}}`, sRGB. A variant without a line
keeps the filter.

## The steps

1. **Find where the world turns a type into a color**: nearly always one function or one palette entry (`pieceColor(type)`,
   `pal_.piece[type]`). Everything drawn from a block goes through it. Give it the share: `ice(type, k)` in POLAR NIGHT.
2. **Pass the right share at each use**: `dropAt(x, y)` for the stack (and its icicles, its reflections, the light it gives),
   `dropLoose()` for the falling piece, its ghost, HOLD and NEXT.
3. **Debris**: whatever a block throws keeps `float drop`, taken with `dropAt(c.x, c.y)` in `onEvent` (the row as it was before the
   clear), then `d.drop = thrownAt(d.drop)` at each frame for as long as it **moves**, and is drawn with `blockColor(own, type, d.drop)`.
   So it is in the drop's color wherever it flies, in front of the scenery and where it lies, after the drop too; what already lay
   there keeps its own. A debris that stores a color and no type must store the type too.
4. **The change** (a quarter of a second a piece, the ones against the frame first): a change in the matter, not a fade. In POLAR
   NIGHT the new ice grows in from each piece's faces behind a front of frost: the tile gets the color it goes to and, in a slot
   it did not use, its type and how far it is; the shader has the seven colors it leaves in a uniform. `src/dropturn.hpp` has the same for any world's block
   shader (`turned()`: a front through the matter, the world says which way it goes; BRUTALIST, BRICKS, TILES...). A plain `blockColor` blend
   is right for a start, and enough where the matter has no better way (a lamp, a screen).
5. **Constants in shaders, textures, baked meshes** that hold a piece's color: turn them into the palette's uniform. A texture
   painted by type is painted a second time, at loading, for the drop. Nothing is made at the hit.
6. **The seven colors**. The two hues (or the one) the owner has validated for the variant are the reference: `src/droptint.inc`.
   A gradient becomes flat colors: some types in one hue, the others in the other, never a gradient through a piece. Choose them in
   the world, by eye: the matter darkens and greys them (thick ice: the violets had to be much lighter than those wanted). Seven
   that are told apart, none dark, none grey, T S Z L J spread over both hues, for any two to meet in the stack.

## What to check

- A picture in the middle of a 30 s drop, at full size, for each variant, beside the same moment before it: it must look as if the
  world had been designed in these colors. No old color left: glows, reflections, the light on the floor, the gap beside the stack.
- The change frame by frame at the hit, and the way back at the end.
- A cleared row in the drop, one just before the hit and one just before the end, frame by frame until nothing moves.
- DROP BLOCKS off: the picture identical to the one without all this, to the bit (`REFALL_WELL_SHAKE=0` to compare).
- The option switched in the middle of a drop, slow motion, a pause, a game over, a change of world in the drop.
- `REFALL_DRAW_KEYS=1`: no new state after the first second. `REFALL_GPU_PROFILE=60`: the world's programs cost what they did.
- `python3 tools/msvc_strings.py --check`, `REFALL_MASK_DISCARD=1`, the web build.

## The worlds

How each has its pieces' colors today, and what its debris carry. **A**: one function or palette entry read on the CPU at each
draw (as POLAR NIGHT): an hour or less. **B**: the palette goes to a shader as an array and is read there by type: the share has to
reach the shader with the block. **C**: more to do.

| World | Way | Colors | Debris |
| --- | --- | --- | --- |
| ABYSS, SMOKE, KINTSUGI, WHITE ROOM, LASER SHOW | A | palette entry by type | type |
| DIORAMA, NOTEPAD, PINK VIBE, FRACTAL, GLACIER, BLUEPRINT | A | palette entry by type | type (PINK VIBE's bubbles, NOTEPAD's stars: a color) |
| GIANT TREE, MEGACITY, MYCELIUM, ORBITAL STATION, SKY WHALE, TIDE POOL, TERRARIUM, LOST PANDA | A | palette entry by type, one family of code | type, their motes a color |
| CORAL REEF, TOPOGRAPHY, WATERCOLOR, RUINS | A | palette entry by type | type; RUINS' rubble a color |
| BRUTALIST, DOCKS, ARCHITECT, RAIN, ELECTRON, FLUO, TILES, BRICKS, PLANKS, ISLANDS, RECYCLE, LIBRARY | A | one function by type | type; DOCKS, FLUO a color. BRUTALIST, DOCKS, ARCHITECT, RAIN have already taken the filter's: to replace |
| LANTERNS, RAINY WINDOW, MIRROR | A | one function by type (`tint`, `tintOf`) | type; MIRROR's shards a color |
| BAUHAUS, SWISS POSTER, GLOWING FOREST | A | one function by type | the row's types |
| LIGHTSOURCE | A | one function, and the light each block gives | type |
| BIOME | A | palette (`pal.cell`) | type (`Ctx::loose`, done for the filter) |
| VANILLA | A | palette by type | no debris of its own |
| GARDEN | A | palette, earth over it | type; earth keeps its own |
| VECTOR, SUMI, MARBLES, SHADOW, PRISM | B | `uniform vec3 [7]` read by type in the shader (SHADOW: light, glass and model; PRISM: two arrays more for its light) | type; SUMI's drops a color |
| SONAR | B | an array of seven kept on the CPU, points given their color | a color |
| ORIGAMI, MANGA | B | paper or ink by type, drawn with patterns | type |
| CITY | C | windows lit by type, their light on the street and in the reflection | type |
| CRYSTAL CAVE | C | one mineral color, each block a shade of it, kept in the crystal as it grows | type and color |
| PIXEL | C | an indexed palette of pixels: a second set of indices | type |
| RISOGRAPH | C | three inks, each piece a mix of drums: seven mixes of the drop's inks | type |
| NEON | C | a color drawn at each drop: several lines a variant, one taken at the hit | type |
| LIMBO, HEAT, LASER SHOW, MIRROR, MARBLES, GARDEN, DIORAMA, RECYCLE, SMOKE, LIBRARY, WHITE ROOM | none | validated with their own colors through the drop: nothing to do (they are in the rows above for what they are) | |

Shared by many: the palette entry (`pal_.piece[clamp(type)]`) in the worlds marked A: the same four edits. The palette may be eased from
one variant to the next, or changed in slow motion: the drop's color is blended after that, on the color just read.
