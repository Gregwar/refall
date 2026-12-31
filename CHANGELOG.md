# Changelog

Each release's section is its GitHub release message (the release workflow takes the section of its tag): the
changes to the whole game, then those of single universes, each list with the most important changes first.

## 1.2.0

### Game

- **The blocks change in the drop**: in nearly every world they take other colours for as long as it lasts, each in its own matter: ice grows, ink floods in, windows light up again (OPTIONS > EXPERIENCE > DROP BLOCKS).
- **Every press counts**: controllers are read 500 times a second and the keyboard press by press, each one played at its own time.
- **DROP INDICATOR**, off at first: a frame closes in on the well, and the drop starts when it gets there. It takes the place of 1.1.0's glow and light through the blocks.
- OPTIONS > EXPERIENCE: a page for what the well and the blocks do with the music.
- Menus easier to read: FREE PLAY, SAVE SLOTS, HANDLING.
- Fixes: the variants you choose are kept from the first song on; a new piece is seen whole in HANDLING's TRY IT; free play on Xbox no longer offers playlists it can't download.

### Worlds

- **PIXEL**: the wells' inside much lighter, in its eight places.
- **GIANT TREE**: its panels more opaque, without their thin line.
- **VECTOR**: the ghost drawn in one clean line.

## 1.1.0

### Game

- **In time with the music**: the game now follows the kick drum. In over half of the songs it was half a beat late.
- **Every drop is an event**: a glow round the well announces it, light runs through the blocks, and almost every world has a new one.
- **New modes** in FREE PLAY: NONSTOP, one world and no break between two songs, 40 LINES against the clock and GARBAGE, the well to clean (`--nonstop`, `--40-lines`, `--garbage`); choose the worlds you play in, down to their variants.
- **Voyage**: every level open from the start, planets that light up as you clear them, your streak on the title card.
- **60 fps** on modest PCs and on Xbox, the resolution adapting ahead of the heavy moments.
- **Options**: HANDLING (ARR, DAS, SDF, DCD, LCD; a FAST setting in one press), WELL SHAKE, dark or light menus.
- **Quick presses kept**: a turn or a hold pressed just before a piece appears is played on it.
- RETRY in the pause menu, now readable over anything.
- Blocks that stand over the well's top are drawn, fainter, no longer cut.
- In the browser: free play, and the whole screen on phones, upright or flat, with better touch controls.
- A new logo.

### Worlds

- **VANILLA**, a new one: the game at its plainest, in fourteen colours, its drop drawn among seven.
- **Remade**: ISLANDS (dive under the sea on the drop), SWISS POSTER (each row a coach of the train), MANGA (monsters sliced by your rows), ARCHITECT (cranes build with your blocks), CITY, ABYSS, CELESTIAL OCEAN, BLUEPRINT, NOTEPAD, ORIGAMI, VECTOR.
- **Better drawn**: SHADOW, GLACIER, CORAL REEF, BAUHAUS, RECYCLE, FLUO, LIMBO, FRACTAL, BIOME, RAIN, RISOGRAPH, LOST PANDA, SKY WHALE, LIGHTSOURCE, PRISM.
- **Blocks easier to read** in PIXEL, SMOKE, WATERCOLOR, GARDEN, LANTERNS and RAINY WINDOW.

The worlds were called universes in the options too: `--world` and `--worlds` now, the old names still work.

## 1.0.26

### Game

- Xbox Series X|S: a first native version, experimental, for a console in developer mode (`Refall-xbox-series.zip`: the package, how to install it, and the script that sends it your songs from a computer; no song is included)
- YouTube: the game keeps its own yt-dlp up to date: when the system's one can no longer read a video, the latest is fetched into the game's cache and used instead
- Fixes: on a 5.1 output, the music plays on the front speakers only (it came out of all six, too loud and distorted)

### Universes

- FRACTAL: the drop turns to neon (dark bands, the lines between them lit, each in its own color) over a fast continuous zoom, and is gone within a second after it
- LIGHTSOURCE: the drop turns each side to a hue near its own, through vivid colors, never grey; the lamp's shadows are half as hard
- RAINY WINDOW: the city's other colors come with the drops only, no longer with a chorus, and leave as the drop ends
- NOTEPAD: the falling piece slides smoothly instead of jumping from drawing to drawing
- NEON: the deep blue and violet pieces brighter
- SKY WHALE: the planet's continent has a winding shore, with gulfs and capes, no longer a coast cut straight
- Fixes: LIGHTSOURCE keeps the pieces of a stack come from another universe joined; PINK VIBE's white lines at the edges of the background's cells on some GPUs

## 1.0.25

### Game

- No changes to the whole game in this release: the changes are in single universes

### Universes

- BAUHAUS: the drop turns the whole picture into its negative at once (the paper black, the ink white, the forms, the pieces and the HUD in their complementary colors), back over half a second after it

## 1.0.24

### Game

- Campaign: CORAL REEF (stage 13, song 1) plays Crunkz - Hurt You (was The Bausa - Magnetic); ARCHITECT (stage 13, song 2) plays oskar med k, Haley Joelle - i think i'm addicted (was CloZee - Koto)

### Universes

- CORAL REEF: the drop makes night fall on the reef at once (the water near black, a faint moonlight from the surface) and the reef lights up in the dark: fluorescent corals, glowing polyps and blocks; the day comes back over a few seconds after it
- LANTERNS: a dark haze on the well's glass (about 20% darker behind the well): the lanterns stand out from the water and the far lights
- SMOKE: the smoke no longer pixelated on a big screen (drawn at up to 540 lines, softer when upscaled)
- Fixes: CORAL REEF's light follows the music's swell slowly, no more sudden brightening as a chorus comes in

## 1.0.23

### Game

- No changes to the whole game in this release: the changes are in single universes

### Universes

- LIBRARY: the blocks are tin boxes painted in pastels of their pieces' colors (an embossed rim, a groove, a rivet at each corner, a little sheen) instead of books; the ghost is the landing piece's box in 3D wire; the room's books keep their own colors in the drop; lighter on the GPU (about 30% less a frame, in the browser too)
- RECYCLE: bigger cubes with a hairline gap; the next piece's cubes leave the heaps as a piece locks and come together at the top, timed to its coming whatever the fall's speed (a clear leaves them the time: the piece appears whole); a piece whose cubes are still coming (a fast fall, a hyperdrop) is drawn as a dotted outline in its color
- BAUHAUS: the grey pieces green (a Bauhaus green, an olive in ALBERS)
- ORBITAL: the rings' land one pattern round each whole ring, no longer broken at every arc
- SMOKE: the smoke no longer grainy and pixelated in the drop
- Fixes: BLUEPRINT's print comes back at once as a drop ends (half way through its fade the game was all but gone for a moment); RECYCLE's cube sent elsewhere mid-flight no longer hangs in the air

## 1.0.22

### Game

- Free play: the Chillout 2026 playlist is the default (the menu's first card, and `--free`'s when no songs are given); Electro House 2026 is the next card, then the game's own, all three featured
- Web version: no more note under the loading screen; the game can be framed by another isolated page, and `tools/itch.sh` makes an itch.io zip whose page frames the self-hosted site

### Universes

- MARBLES: blocks of colored glass, each holding a marble still uncut inside; a cleared block's shell cracks along random cracks of its own and its slabs tumble away in 3D, freeing the marble; the cubes more transparent, the marbles flatter out of the drop and glossy in it, jolting in their tiles only on a hard drop
- GLACIER: the pieces in frosted stained glass (one block of deep-coloured ice per piece, a dark lead line around it); a cleared row sublimates into frost powder and mist instead of melting, and faster; no more snowy mound under the well
- BIOME: in the sea each piece is one block of glass holding one water, clearer toward the top; the submarine, the fish, the anglerfish and the jellyfish soft and wavering in the water
- WHITE ROOM: the well's pane translucent frosted glass, the room and the shadow play showing through it
- Fixes: GLACIER's top of a tall screen (a phone held upright) no longer black; BIOME's hold and next panes follow the HUD on a narrow screen; WHITE ROOM's light rim along the blocks' tops behind the pane gone; MARBLES's blocks no longer lay their sides over a neighbour's face

## 1.0.21

### Game

- No changes to the whole game in this release: the changes are in single universes

### Universes

- SWISS POSTER: a prettier setup and teardown: the far mountains always cover the poster's foot (no more empty sky as the depths slide in or out), and the evening falls through a warm sunset into the night's blue instead of a muddy grey
- CITY: the city behind the tower a little dimmer than the facade the game is played on; a new section relights its windows one by one over a few seconds instead of all at once
- LIMBO: no more far train crossing the plain in the drop
- Fixes: LIMBO's end of a drop no longer leaves the whole scene grey and the stack unreadable for a moment; SWISS POSTER's lake shore a crisp line instead of a blurred gradient into the fields

## 1.0.20

### Game

- Web version at 60 fps on integrated GPUs (thanks to cgaspard3333): the 3D worlds upscaled with AMD FSR 1 (sharp edges instead of a blur), the heaviest universes lighter for the same picture (TIDE POOL, ORBITAL STATION, TERRARIUM, ARCHITECT, MEGACITY, ISLANDS, SKY WHALE, GLOWING FOREST...), and no more freezes in play
- Web version: the music no longer stutters or repeats a bit of the song as a universe starts (every shader is built under LOADING, the song held, the run's first universe included)
- The pieces are kept across a change of universe: a stack built in one universe comes into the next as the pieces it was, no longer as single cells
- Drops placed better on the music: a false drop becomes a chorus, a drop starts where its drums and loudness land and ends where they thin out
- Web version: `?diag` shows on a panel what the browser offers and what goes wrong, for devices without developer tools
- Fixes: no more dark line down the pieces on some phones (odd-width screens); DOCKS and LOST PANDA draw again on Mesa (Intel, Linux); SKY WHALE's Moon works again on the web

### Universes

- Stronger drops in many universes, right on the drop's first beat: MIRROR (a warm and a cool color swapping on every bar), NEON (the colors changing in a pattern on every bar), FRACTAL (shoves of zoom and color steps on the bars), TIDE POOL (a jump into hyperspace), PLANKS (the village bursts, whirls, rings and fireworks into the sky and builds itself again, the colors mixed), ABYSS (irregular waves of bubbles crossing the sea), LIBRARY (the room in two inks, a new pair on every bar), SONAR, GIANT TREE (3D leaves and comets), MARBLES, CELESTIAL OCEAN (an aurora and a creature on every bar), LASER SHOW, RISOGRAPH
- LIBRARY: a bigger library: once the room is full it rises two storeys and widens, galleries of bookcases along its walls and a tall bookcase across the back wall; the well's ground frosted glass, the cleared books seen leaving
- TIDE POOL: the pieces are wet pebbles; the well's backing more opaque, the world behind it lightly frosted
- MIRROR and ABYSS: no more jumps of light (pieces settling, phase changes, the drop: all eased)
- RECYCLE: the light tables' wells a bright white tray, deep saturated pieces on them
- RAIN: the heaps pile up into mounds, the tiles free to slide down the slopes
- HEAT: the blocks' glow a little softer; TERRARIUM: the ghost no longer flickers on hard drops, the city's windows steadier as the camera pulls back; ABYSS: the motes under a piece on hard drops only
- Fixes: RUINS's and GIANT TREE's left pane around HOLD alone again (the score's column on the world); LASER SHOW's well black again (gray in AMBER); PLANKS's ghost outline closed at every corner; FRACTAL's end of song no longer glitches when it ends in a drop; ABYSS's bubbles no longer hidden by an empty rectangle as a song ends; LIBRARY's black blocks beside the well gone; NEON's line across a rejoined piece gone; KINTSUGI's inner corners clean; LOST PANDA's ears no longer glitch as the head turns; SWISS POSTER's houses no longer over the lake; TIDE POOL's ghost without seams; CORAL REEF's caustics no longer streak down the tower; CELESTIAL OCEAN's sea of clouds without seams; ORBITAL STATION's spokes and cables no longer broken into dots

## 1.0.19

### Game

- EASY and NORMAL clearly easier, HARD a little: slower falls through the Voyage, a longer lock delay on EASY and NORMAL, their bonus charged in 8 lines, a gentler free play (now on NORMAL by default); EXPERT and MASTER unchanged
- Smoother on integrated GPUs, up to 60 fps (thanks to cgaspard3333): a new OPTIONS > GRAPHICS menu (anti-aliasing, shadows, effects, resolution, GPU) set automatically from the graphics card, and the heaviest universes lighter for the same picture
- Web version: the heavy 3D universes drawn over two or three frames while the pieces and the HUD stay at full speed, much smoother on integrated GPUs (ORBITAL STATION, TERRARIUM, ISLANDS, CORAL REEF, GLOWING FOREST...)
- Web version: a steadier adaptive resolution, lowered only for lasting slowdowns and tried again after a calm
- Web version: full screen no longer forces landscape (the touch pad's button and the installed app): upright or lying, as the device is held
- Web version: the browser is asked for the fast GPU where there are several
- Fixes: on the web, TIDE POOL starts on Intel GPUs and SKY WHALE works again on Mesa drivers

### Universes

- ARCHITECT: the well and the HUD on panes of dark smoked glass, the well's with a faint drawing grid; the drop turns the day's light to another hue (a violet sky, then jade, rose, cobalt) with sunbeams crawling over the site; a slight depth of field on the trees and the cranes
- CORAL REEF: the blocks no longer change as they settle (they keep their corals through the clears and their place among their neighbours)
- Fixes: ARCHITECT's first concrete slabs no longer flicker; the stars of ORBITAL STATION and GIANT TREE no longer in a grid on Intel GPUs; in CORAL REEF, a piece locked while rows close up is no longer drawn cut

## 1.0.18

### Game

- Phones held upright: a compact layout, the well bigger and the HUD smaller, its lettering scaled to the screen's width
- The song's title fits narrow screens, in the corner and on the title card
- Controllers become active only once one of their buttons is pressed: a laptop's accelerometer seen as a joystick no longer takes over from the keyboard nor moves the pieces
- Web version: changing universe no longer makes the music stutter: it pauses briefly with a LOADING hint, then picks up where it was
- Web version: each song starts at the best resolution and adapts again
- Web version: the touch pad's PAUSE button moved up on the right, above HOLD, out of the way of a thumb reaching for it
- Fixes: on the web, a universe after a 3D one no longer inherits its lowered resolution (very blurry)

### Universes

- RUINS: the whole universe drawn and inked like a comic: flat colours, hard shadows, bold ink outlines, flat clouds; the pieces flat stone blocks with an inked glyph; the well and HUD panes frosted glass; lighter on the GPU
- TERRARIUM: the made world in shades of grey, only what lives keeping its colours; the jar's flanks clear curved glass; the camera no longer flies through big leaves; calm, steady neon out in the street
- RAINY WINDOW: the drop changes only the colours, right on its downbeat (the pieces' pastel glass turning to other pastels with the city's lights); more rain in the drop
- MEGACITY: on a real drop the sky turns to another hue right on the downbeat, and back slowly after; the hut's door a real plank door with the fire's light leaking through
- PIXEL: the blocks as plain tiles
- ISLANDS: only HOLD and NEXT keep their navy pane, the score standing on the sea
- Fixes: RAINY WINDOW's mist no longer changes in visible steps and no spot jumps on a piece when it locks; RUINS works again on the web (it was all black), its ink lines no longer thick when drawn at lower resolution, and it no longer starts and ends through a white haze; TERRARIUM no longer jumps while pulling back from the bench; PIXEL's side cards centred under their labels

## 1.0.17

### Game

- Web version: when frames run late in a 3D universe, only the background's resolution drops (in steps down to 35%), the pieces, the well and the HUD staying sharp; the whole page's resolution drops only as a last resort
- Web version: antialiasing at x2, lighter on modest GPUs
- Web version: faster on the CPU (WebAssembly SIMD and link-time optimization); it now needs Safari 16.4, Chrome 91, Firefox 89 or newer
- Web version: ?stats in the address shows the frame rate, the CPU and GPU times and the resolution in a corner of the page
- Campaign: FLUO and DOCKS swap places (FLUO in stage 6, DOCKS in stage 9), so DOCKS no longer comes right before BRUTALIST
- Fixes: on the web, no more back and forth between resolution steps

### Universes

- MEGACITY: the first houses detailed: their roofs overhang the walls and the gables, windows fitted to each wall with a margin under the eaves, framed with sills and shutters, corner stones or timber posts, a framed door with a lit fanlight, plastered gables with a round attic window
- RUINS: a lighter version on the web for modest GPUs, chosen automatically (?lite=0 or ?lite=1 in the address forces it)
- DOCKS: the port's containers (on the quay, the ships and in the yard) in the same ribbed, lamp-lit look as the game's
- DOCKS: game over lifts the stack away row by row from the top, each container staying in the well until its row is taken
- FLUO: game over bursts the stack cell by cell from the top instead of vanishing first
- FLUO: the specks of paint under a landing piece only on a hard drop
- ISLANDS: the sea flows about a third slower
- Fixes: MEGACITY's trees around the hut no longer drawn in the wrong order (far ones over near ones); RUINS no longer flickers in its light version on the web

## 1.0.16

### Game

- macOS: controllers macOS drives itself (such as the Switch Pro Controller) now work, read through Apple's GameController too; every connected controller is read, each can be remapped, and their Home button no longer opens the Games app while playing
- Fixes: on macOS, memory piling up at every frame while reading controllers, and the game switching to the keyboard when a controller was still connected

### Universes

- No universe changes in this release

## 1.0.15

### Game

- No changes to the whole game in this release

### Universes

- GIANT TREE: the HUD's columns (HOLD and the score, NEXT and the bonus gauge) in the same material as the well, set apart from it; the well and the columns cut clean with a fine rail of light along their edges, no longer soft gradients
- CORAL REEF: the line clears' coral chunks sink fast out of the way (a small sideways kick, no longer flung up over the board)

## 1.0.14

### Game

- PERFECT CLEAR: survive every song of a stage in one run from its first (no game over; RETRY SONG starts a new run) and its petal becomes a plate of polished gold, its number on a gold coin, with its own celebration on the Voyage's wheel (golden waves, a burst of sparkles); the end-of-run screen and the stage's panel say PERFECT CLEAR

### Universes

- LIBRARY: a gentler perspective on the board (the top rows seen from the front, the lower books only a little from above)
- TERRARIUM: realistic stars in the night sky at the end (fine points, a few brighter, most faint), no longer big round dots

## 1.0.13

### Game

- No changes to the whole game in this release

### Universes

- MARBLES: each cell a marble wrapped in a clear glass cube seen in real perspective (as LIBRARY's books), its edges fine lines of light in a pale tint of the marble's color; the ghost the cube's edges alone
- MARBLES: no frame around the play area, HOLD or NEXT; the well's grid a faint dot where four cells meet; no glow under the falling piece

## 1.0.12

### Game

- No changes to the whole game in this release

### Universes

- ISLANDS in a new flat illustrated style whose drops turn psychedelic: neon paint washes in from the horizon over the same islands and flowing sea, then recedes; four palettes, LAGOON, CORAL, GOLDEN and ULTRAVIOLET (the old variants load as the nearest one); a lighter HUD, NEXT and the bonus gauge in one pane
- TERRARIUM becomes BREAKOUT: a sealed specimen jar on a lab bench cracks, its roots, vines and beetle escape, overgrow the lab and take over the city at night; the drop bursts the glass; the pieces are shards of fogged glass with moss in their cracks
- Joined pieces: each piece one shape, with no gaps between its own cells, in FRACTAL, DIORAMA (one clay shape, tumbling as one body when cleared) and TERRARIUM
- DIORAMA: the ghost as a 3D preview of the piece in translucent clay glass; the drop's light a true dusk (was a bright pink evening); cleared blocks ejected harder, toward the viewer and to a side
- MARBLES: no trail of light above the falling piece, only its soft glow
- Fixes: DIORAMA's cleared blocks staying stuck against the tower

## 1.0.11

### Game

- Fixes: HYPERDROP stayed on during the bonus (each piece fell straight onto the stack and couldn't be moved where wanted); it now pauses for the bonus, and a piece already dropped goes back up when the bonus starts

### Universes

- ISLANDS: the camera flies higher and looks down on the sea and the islands
- Fixes: ISLANDS's boats sailing into the islands and drifting sideways (they now sail bow first and steer around the land), ISLANDS's camera going inside the mountains, LIGHTSOURCE's pieces lit as separate cubes (a bar in several shades, a T half in shadow)

## 1.0.10

### Game

- MASTER, a fifth difficulty after EXPERT: every song at the top velocity (40), a 0.3 s lock delay, 5 move resets, EXPERT's other rules; free play starts at level 40; a stage opens on MASTER once done on EXPERT
- NORMAL slightly easier: the Voyage's velocities 10% lower (stage 1 from 4.5, the finale at 20.2), free play's gravity x0.75 (was x0.8)
- Release messages now list the changes as bullet lists

### Universes

- No universe changes in this release

## 1.0.9

### Game

- SAVE SLOTS on the title screen: 3 slots, each with UNLOCK ALL STAGES and ERASE
- Smoother song clock: the fall stays steady at high velocities (no more wobble at velocity 40)
- Web version: installable as an app and playable offline (songs kept once played); runs a frame at a time in the browser; touch pad X button
- A portrait layout for every menu (windows and screens taller than wide)
- Custom voyages: a SHUFFLE SONGS checkbox when naming one; songs over 10 minutes are left out
- Free play: Electro House 2026 first and featured, selected by default
- Voyage: a stage's word follows the wheel's animation (CLEARED when its petal turns, LOCKED until the lock breaks)
- UNLOCK ALL STAGES also opens custom voyages made since
- Campaign: stage 2's FRACTAL song (Elderbrook - Shallow Water) on OBSIDIAN
- Fixes: the game over logo freezing mid-orbit, the space nebula on phones and WebGL

### Universes

- GLACIER reworked: a sculpted blue ice cave, a frosted ice well, pyramid-topped ice cubes, a golden sunburst drop
- FRACTAL: two near-black palettes, OBSIDIAN and EMBERS; smooth petals without stippled rings
- BIOME sea: fish, jellyfish, anglerfish and the submarine as 3D meshes (were flat sprites)
- RUINS: lush 3D bushes and a 3D leaf canopy (were flat cards)
- SHADOW: the projector setup builds the scene up before the light comes on
- NOTEPAD · CHALK: a darker blackboard
- Fixes: ABYSS's falling piece cut at the top when it appears, SMOKE's cleared rows cut flat

## 1.0.8

### Game

- Voyage game over: RETRY SONG, RETRY STAGE or MENU
- Voyage wheel reworked: the focused petal grows, songs coloured only once solved, an unlock animation on a newly opened stage
- A stage done over several runs counts as cleared
- Free play: Electro House 2026 as a built-in playlist
- Slow-motion bonus: pressing down again sets a resting piece down
- Fullscreen fills the monitor the window is on
- Campaign: new songs and universes for stages 2, 6 and 8 (Nu Aspect - Sweet Release in GLACIER, Ordley - imissthetimes in DOCKS)
- Fixes: gamepad remapping screen and pad keys, the web touch pad hiding when a real gamepad is used, Windows (MSVC) build of the longest shaders

### Universes

- New block looks: LIBRARY's 3D books, CORAL REEF's living coral, LOST PANDA's 3D bamboo cubes, ORBITAL STATION's solar arrays, SMOKE's acrylic slabs, DOCKS's night-sheen containers
- Line clears that burst and tumble: CORAL REEF's blocks fly apart in coral chunks, DIORAMA's tumble down and splash into the sea
- ISLANDS in flattened low poly, with pastel low-poly cubes and cleaner water
- GLACIER: cleared ice cubes melt into puddles; the drop's warm sun rays sweep across the cave
- ORBITAL STATION: a cinematic sky (the sun low in the frame, a lens flare, a layered planet limb)
- LOST PANDA: the world muted while the cub is lost, its colours coming back in the drops
- Fixes: SUMI's outlines at inner corners

## 1.0.7

### Game

- A new menu theme, SPACE (the default): a nebula that follows the stages, stars, asteroids, and a camera gliding between screens; the crystal KALEIDOSCOPE stays available in OPTIONS > MENU THEME
- The logo's orbiting pieces as lit, tumbling 3D cubes, anti-aliased; new icons to match
- OPTIONS > MENU MUSIC: ON / OFF
- Shorter options with their answers told in the panel; frosted glass voyage cards
- Fixes: free play without the menu looping on game over, the options panel overlapping its title

### Universes

- LOST PANDA: chamfered bamboo cubes, a stronger drop that turns the scene's hues, red sparkles flying to the cub, no more silhouettes in the subway
- MANGA: a slight paper texture
- Fixes: ISLANDS blocks losing their glass when they land
