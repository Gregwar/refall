# Reference

Everything beyond the [README](../README.md): command-line options, tools, how the game reads the music.

## Menu and modes

Started with no songs, the game opens on its menu: a flat galaxy under a soft light on a very dark ground, the game's planet with four pieces circling it, plain words
(the game is called **Refall** for now: `GAME_TITLE` in `src/menu.hpp`, shown on the title screen and as the window title):
**VOYAGE**, **FREE PLAY**, **SAVE SLOTS**, OPTIONS or QUIT (arrows or D-pad, Enter / A to choose, Esc / B to go back). On the
first launch the title opens with a short, sober animation. The camera leaves the planet for each screen, and the planets move a
little with the menu's music. Behind the logo, one wide flat nebula falls from the top left to the bottom right: four tones close
to the ground's, blue violet to plum, whose long contours hardly move (`src/menunebula.cpp`; none behind the Voyage's galaxy). The code: `src/menu.cpp` (the state, the keys), `src/menulook.cpp` (the words, the screens),
`src/menuspace.cpp` (the planets, the stars, the galaxy), `src/menulogo.cpp` (the logo), `src/menuvoyage.cpp` (the Voyage's screen), `src/menufree.cpp` (free play's: its rows, its worlds). The menu remembers
where it was (`menu-state.tsv` next to the progress: the title entry, the voyage open and its difficulty, free play's
mode, difficulty, starting level, playlist and worlds) and opens there on the next launch (per save slot; ERASE forgets it). The menu has
its own music, [`data/menu_music.mp3`](data/menu_music.mp3), looping seamlessly (a 1 s crossfade at its loop point) at about 70% of a
game song's level: it fades in when the menu appears, fades out (0.8 s) when a game starts and starts over from the top
back on the menu (`--no-menu-music` keeps the menu silent; `--mute` silences everything; offline renders never play it).
The file is found in the sources' `data/`, else next to the executable (installed builds ship it there). The menu plays
no song previews.

The menu's small sounds, wood and felt, a soft muted marimba (`src/menusfx.cpp`; OPTIONS > MENU SOUNDS, kept like MENU MUSIC, the same on every save slot) are made
by the game, no file: a move, a value changed, OK, back, on and off, refused (nothing to erase, a playlist that can't be read), the whole voyage opening, the
camera going down to a level, a run starting, and the debrief's moments (a level beaten for the first time, a new
best). They are in the scale of the menu's song (G minor pentatonic; the song is in
G minor, 72.5 / 145 BPM): along the planets the notes climb four by four, each four starting one note higher, and down
the other way. Held keys are softer, one sound makes way for the next, and all are a few dB softer while the song is quiet. None
plays in a game nor in its pause menu (`--mute`: none at all). `REFALL_MENU_SOUNDS_LOG=1` prints each one with its time (and keeps a clip's mix, `OUT.mp4.f32`).

- **Voyage** first shows the voyages (on a new save with none of the player's own, it goes straight to level 1): the game's own first (**Refall**), then the ones made from the
  player's playlists (the last played first), each with its levels and how far it went (its songs beaten on any difficulty, in
  %), then **ADD A PLAYLIST**: paste a YouTube playlist link or a bare playlist ID (`PL...`), Enter reads it, then its name
  (the playlist's title to start with, editable) and whether its songs are shuffled, Enter registers the voyage and opens it.
  Delete twice deletes a player's voyage with its progress. A voyage
  made from a playlist takes up to 60 of its songs (60 drawn at random, in the playlist's order, from a longer one) in
  zones of 4, each in a world of the main campaign dealt at random (each once before any comes back, never twice in
  a zone) with a random variant, at the velocity the main campaign has at the same point of its journey: the same curve
  for 60 songs, the same climb in fewer steps for a shorter playlist. It plays like the main one (the runs,
  scores, the debriefs) with its own progress, in `voyages/` next to the campaign progress:
  `voyages.tsv` (the index), and per voyage `<id>.tsv` (`data/campaign.tsv`'s format, editable) and
  `<id>-progress.tsv` (the code: `src/voyages.cpp`).
- **Free play** has four **modes** (the MODE row, the first; `src/freemodes.hpp`), the rows one has no use for gone:
  - **JOURNEY**, the game as it always was (below): a new world for each song.
  - **NONSTOP**, the same in one world, the songs following each other without a break. Its row is WORLD: the one it plays in
    (VANILLA at first; the same screen of planets, one to choose), kept apart from the other modes' WORLDS.
  - **40 LINES**: forty lines against the clock. The fall is the slowest there is (EASY's level 1) and constant: it follows
    neither the song's sections nor its drops nor the lines (no glow announces them); no level, no difficulty, no slow-motion bonus (its ring hidden). The
    HUD has the time (hundredths), the lines of 40 and the record. The line that makes forty (or more) ends the run at once.
  - **GARBAGE**: the well starts with 10 rows of garbage, a hole or two in each, never one under another, another garbage each
    time; the run is won as soon as a piece placed leaves nothing above the dotted line, three rows from the bottom, which lights
    up. No other garbage comes. Difficulty, starting level, levels and bonus as in JOURNEY. The garbage is laid as welded
    pieces, two of a kind never side by side, told to the worlds as a filled board is (`GameEvent::Fill`); the line is the
    host's (`src/goalline.cpp`).
  - These two are timed: the clock runs from the first piece's appearance, in play only (not in a pause), in real time, and on
    from a song to the next, which comes as in NONSTOP. The end screen says the time, the record (NEW RECORD), the pieces; AGAIN or MENU. A game over sets no
    record. The title card before a song names the mode: GARBAGE before the difficulty, 40 LINES alone with its record, no scale.
    The records, one for 40 LINES and one per difficulty for GARBAGE, are each save slot's (`free-records.tsv` next to its
    progress, erased with it; older versions of the game leave it alone) and stand under the modes' names. `--autoplay` sets none.
  - **WORLDS**, in the other modes, opens a screen of them all, the planets they are in the Voyage, in colour when they are on, in
    grey when they are off: the arrows go over them, Enter (gamepad A) switches one on or off, Space (X) leaves it **alone**, A
    (Y) switches **all** on again; one at least stays on. Free play only plays in those that are on: at each song, with NEW SCENE
    (T), at a peak (`--world-on-peak`); one alone comes back for every song in another of its variants.
    **VARIANTS** (V, gamepad RB) opens those of the world chosen, to switch them one by one (one at least stays on); switching **all** the
    worlds on brings them all back. NONSTOP's WORLD has it too, to choose one, or ANY. Where some are off, one of the others is drawn. Kept with
    the menu's place, per save slot, as the ids of those that are off (a world a later version brings is on). `--world` wins over it.
- **JOURNEY**: the playlist in a random order, a world picked for each song, levels
  rising with the lines (one per 20 lines, up to level 40: the Voyage's velocities, on the same scale). Each song
  starts with a warm-up: half the level's velocity, back to all of it over its first 20 seconds (EXPERT: from 80%, over 8 s). Choose a difficulty:
  EASY, NORMAL, HARD or EXPERT, a multiplier on the gravity of every level (x0.45, x0.6, x1, x1.4: HARD is the full
  speed, and goes 20G as the Voyage does: the drops from level 30 on, the choruses too at level 40; EXPERT falls 1.4
  times as fast, goes 20G from level 24 on and has a shorter lock delay, see below), a **starting level** (the
  line under the difficulty, in the same frame: Enter or gamepad A to go into it, Esc or B out: 1, then every 5 up to 40; `--level N` on the command line, any level from 1 to 40), and a **playlist**: down to the PLAYLIST row, the built-in
  ones first (they can't be removed): **Chillout 2026**, the default (also `--free`'s
  when no songs are given), **Electro House 2026**, then the game's own; then the ones used before (most recent first); **ADD ONE** opens a field where a YouTube playlist link, a bare
  playlist ID (`PL...`) or a single video link is typed or pasted (Ctrl+V); Enter reads it (its song count, and its
  title through yt-dlp) and keeps it. Delete forgets the selected one (not a built-in one). They are remembered in `playlists.tsv` in the
  user data folder (url, title, songs, last use; `--playlists FILE` for another file). A game over has the
  Voyage's debrief: PLAY AGAIN or MENU.
- **On the web** (`tools/web.sh`), Voyage is the game's own campaign alone, and free play has all of the above but the choice of
  a playlist: its PLAYLIST row is locked on the campaign's songs, those the site serves (`songs/<id>.mp3`), and the cursor passes over
  it. Only the song playing and the next one are fetched.
- **Voyage** (the campaign) is 60 **levels**, each a song in its world (`src/campaign.hpp`). Each
  level has its velocity (on the scale of free play's own levels, its speed; fixed for the whole song) and its world
  set by the voyage, higher with each level, and with the difficulty (EASY, NORMAL, HARD, EXPERT, MASTER, chosen
  on the Voyage's screen).
  - Every level is open from the first launch, on every difficulty: a run starts from any of them. Surviving a level to its
    end **beats** it, on that difficulty; the first one not beaten is the **NEXT** one, where the Voyage's screen opens.
  - **A run** goes straight on, level after level, up to the voyage's last level, a game over or the
    player leaving. The stack, the score, the lines and the bonus carry on from song to song (`REFALL_ZONE_STACK=empty`:
    every four levels start on an empty board; `ZONE_EMPTIES_STACK` in `src/main.cpp`). The pause menu leaves it, or starts it
    again from the level being played (**RETRY**, as the debrief's RETRY LEVEL: the score starts from zero; in free play,
    the same game from its start, on the same song).
  - **A level cleared** (`src/clearedword.cpp`), as a song of free play survived to its end: the game stops and the word CLEARED
    comes over the whole screen, a letter after the other on the beat; all goes dark but the letters, through which the game
    is still seen, lifted where the picture is dark so that they always read. They leave one after another, on the black of the
    next song's title card. It takes the song's last seconds (3 to 4, from the moment the game stops) and holds the next
    song only when the last lock comes very late, by 0.6 s at most; Enter (A on a gamepad) ends it once it is there. Not on a
    game over, nor as the player asks for the next song.
  - **The streak** (`src/streak.cpp`): at the top of each song's title card, the planets of the levels survived one after
    another in this run, small, in their colours, linked by a thin line, then the one of the level about to be played, larger,
    in grey, ringed; under them how many (`STREAK 12`). As the card comes the level just survived takes its colours and the
    line goes on to the next. All of the run is there, up to the 60 levels: in a long one the last few
    keep their size and the older ones draw closer, smaller and dimmer, like beads going away. On a run's
    first level (a retry's too) its planet stands there alone. All of it is made as the run starts, nothing in a
    break. `REFALL_TEST_STREAK=N` (testing): as if the N levels before the run's first had been survived.
  - **Scores**: per level (the points made during it) and the **best run**, the best score of a
    whole run on each difficulty however it ended: in the game's BEST, on the Voyage screen, and on the debrief (NEW BEST).
  - **The end of a run** has its debrief (`src/debrief.cpp`), on black: the score, large (gold and counting up for a NEW
    BEST), the run's path across the screen, a planet to a level in its world's colour (the level lost in grey,
    ringed; the voyage's levels before and after it on either side; a long run in up to three lines,
    seven in portrait), and one line under it (the lines, the difficulty, the best). What is new on the path is told once,
    in under two seconds: its line goes along, the levels beaten for the first time rise a little as they take their
    colours; any key ends the telling, Enter or Esc acts at once. A game over offers RETRY LEVEL (a new run from the level
    lost) and MENU. A run left before its first level is survived goes back to the menu at once. A song that can't be
    loaded ends the run after the level being played.
  - **The screen**: the levels are little planets along a galaxy's arm, each with its own face (gas giants and their storms,
    seas and lands, craters, deserts, ice, fire under a crust; some ringed, some with a moon) in a colour of its world's.
    The levels beaten are in their colours; the others are in grey, like moons, a
    gold edge and a slow light round the one to beat; the way is bright between two levels beaten. It
    opens on the whole voyage for a moment (when something changed since it was last seen; any key cuts it short), then goes
    down to the level to beat. Left / right goes from level to level, up or down
    (or Page Up / Down, gamepad LB / RB) shows the whole voyage again, where up / down go 10 levels on or back and Enter or Esc
    comes close. **Enter starts a run from the level chosen**, Space (or Tab, gamepad X) takes the next difficulty, B (gamepad
    Y) goes to the level to beat. A line of marks along the foot of the screen says how far the voyage has come; the speed
    of the one chosen on the difficulty chosen (`x2.4`, the title card's own figure and colours, from orange where a difficulty begins to red where it ends,
    `src/carddiff.cpp`) stands under its mark, beside its number in the whole view; the best run
    is at the top, with how many levels are beaten. Back from a
    run, the planets of the levels beaten take their colours one after the other, then the light comes round the next one.
  - **The file**: `campaign-progress.tsv` in the user data folder (`~/.local/share/refall/` on Linux). It keys levels by video
    id. It also has a line for each group of four (a *zone*, or *stage*, in the data and the code) whose levels are all beaten,
    with its best points, by its songs: the versions of the game that had zones read it, and the best run starts as the best of
    them in a file from before the runs went on through the zones. The `perfect` at such a line's end, from when the game told
    perfect clears, is kept where it is, nothing said of it and none added. A group that no longer exists is dropped. A
    file written while levels were locked keeps its records, its `reach`, `levels` and `@open:` lines passed over; every
    file is written with `unlock all`, so that such a version of the game, which still reads it whole, has all its levels
    open too. A file from the
    first Voyage (12 stages of 5, keyed by index) is migrated on load, the old file kept as `campaign-progress.tsv.bak`.
    Records name their difficulty `EASY`, `NORMAL`, `HARD`, `EXPERT2` or `MASTER`: EXPERT is written `EXPERT2` because a
    bare `EXPERT` is HARD's former name, which files written before it still use and which is read as HARD.
    `cmake --build build --target campaigncheck` then `./build/campaigncheck FOLDER` (an empty one) checks the rules and
    the files, free play's modes, garbage, records and choice of worlds too.
- **SAVE SLOTS** (`src/saveslots.cpp`): three slots, one in use. Each shows its main voyage's progress (the songs
  beaten in %, the best scores summed, when it was last played). Left / right chooses a slot; Enter puts it in use (the main voyage opens
  with its progress, the menu where it was on that slot); on the one in use, ERASE forgets it, once confirmed. A slot
  holds the campaign progress, free play's records, the menu's place and the custom voyages' progress; the menu's music, the graphics, the
  gamepad mapping, the playlists and the custom voyages themselves are shared. Slot 1 is the files where they always
  were (`campaign-progress.tsv`, `menu-state.tsv`, `voyages/<id>-progress.tsv`), so a save from before the slots is
  slot 1 as it is; slots 2 and 3 are the same files in `slot2/` and `slot3/`, and `save-slot.tsv` says which one is in
  use.

A game over muffles the song like the slow-motion bonus does (a low-pass filter) and lowers its volume, then fades it out
to silence, as the game fades away and leaves the world alone, darkening, behind the debrief; with songs given on the
command line it is told over the world, and a key plays again.

| Option | |
|---|---|
| `--free` | free play straight away, without the menu |
| `--difficulty easy\|normal\|hard\|expert` | free play's difficulty (default: hard, the menu's normal; or `e`, `n`, `h`, `x`), or a gravity multiplier such as `0.7`; also Voyage's |
| `--40-lines` (or `--40l`), `--garbage`, `--nonstop` | a run of 40 LINES, of GARBAGE or of NONSTOP straight away, without the menu (`--free --mode 40`, `--free --mode garbage`) |
| `--mode journey\|nonstop\|40\|garbage` | free play's mode; with `--free`, or with songs, such a run straight away (its end screen, then the menu) |
| `--worlds A,B,...` | free play in these worlds alone |
| `--voyage-level N` | a Voyage run straight away, from its level N (1 to 60) |
| `--zone Z[:K]` | the same from the Z-th group of four, its level K (1 by default); `--stage`, its former name, works too |

Songs or playlists given on the command line play free play straight away, as before; so do the offline renders
(`--review-shot`, `--clip`, `--analysis`, ...).

Without a display, `--menu-shot OUT.png [--menu-screen title|voyages|campaign|free|options|handling|graphics|experience|slots] [--menu-level N]`
saves a menu screen (`--menu-level`: the Voyage on that level; `REFALL_TEST_KEYS` presses keys before it) and
`--menu-clip OUT.mp4` records a 34 s walk through the menu with its sound, the music and the small sounds as the game mixes them (`--mute`: none; needs ffmpeg; `REFALL_MENU_CLIP_SECONDS` changes its
length), printing the menu's average CPU and GPU time per frame; both can show made-up progress and playlists
(`--menu-demo`, always on in clips, never saved; `--menu-demo normal-done`: every level beaten on NORMAL, the first
twenty on EASY, none on HARD; `start`, `middle` or `late`: how far the voyage went). `--menu-screen debrief-over`, `debrief-first`, `debrief-new`, `debrief-clear`, `debrief-long`, `debrief-all`,
`debrief-complete` or `debrief-free` shows the debrief that ends a run (nothing new; levels beaten for the first time;
a new best; left after 4 levels survived; 30 levels; all 60; the voyage's end; free play's), for a made-up run, `--menu-time S` taking the shot S seconds into it (with `--menu-clip`, the clip is
its animation, no key pressed). The menu's font, Josefin Sans, is OFL, in `src/embed/`
with its licence.

### The Voyage file

The campaign is [`data/campaign.tsv`](data/campaign.tsv), one song per line, tab-separated (`#` starts a comment):

```
# stage  song  id           world             easy  normal  hard  expert  title
1        1     1QmPstAR070  PRISM:AURORA         1.60  2.20    7.00  16.00   nimino - Beside Of Me (feat. Maverick Sabre)
15       4     9Sh9ZSecyFU  SKY WHALE:MOONLIGHT  7.20  14.40   32.80 40.00   callah x Laura Brehm - skyline
```

- `stage`, `song`: the group the level is in (1..; the shipped Voyage's are of 4) and its place in it (1..); any number of either works.
- `id`: the YouTube video id (songs are downloaded and cached like the playlist's).
- `world`: `NAME` or `NAME:VARIANT` as `--world` takes it (empty: picked for the song as in free play).
- `easy`, `normal`, `hard`, `expert`: the song's velocity on each difficulty, as a game level from 1 (the first level)
  to 40 (20 is ten times velocity 1's gravity, 40 about twenty times); decimals are fine. `expert` may be left out
  (a line of seven columns and the title, as files written before EXPERT): it is then HARD's + 7, at most 40
  (the shipped Voyage has its own).
- `title`: shown in the menu and the title card.

The game reads the file from the sources when it starts (or `--campaign FILE`), else from next to the executable,
else the copy built into it. The shipped Voyage tours 60 worlds once each (SKY WHALE in its MOONLIGHT variant
ends it) on songs of the default playlist. Its velocities only climb, a little more at each level than at the
one before: EASY goes from 1.6 to 7.2, NORMAL from 2.2 to 14.4, HARD from 7 to 32.8,
EXPERT from 16 to 40 (reached three levels before the end), each on one curve (its formula is in the file).
On HARD, from velocity 30 on (the last five levels), the drops go into hyperdrop (20G: a piece falls to the stack the
moment it appears, with a longer lock delay to slide and turn it along the stack; at velocity 40, free play's top, the
choruses too), the rest of the song keeping a visible fall.
On EXPERT hyperdrop comes from velocity 24 on (level 27), under the same rules (drops, and choruses too at 40); its fall is also 1.15 times as fast as its
velocity says (beyond 40 at the end, under the 60 rows/s cap). The lock delay is 0.55 s down to 0.5 s, and 0.5 s in
hyperdrop (a fast fall never leaves less time to slide a piece than hyperdrop); it is 0.8 s on EASY, 0.7 s on NORMAL and 0.4 s on EXPERT, throughout. Up to
15 slides or turns of a resting piece restart it (10 on EXPERT). The
lock delay's clock starts once the piece is seen to rest (the drawn piece trails the real one a little in a fast fall).
A song's velocity is not a constant: the run's first song starts as a chill warm-up (a third of its velocity) and
climbs to it over its first 30 seconds, each next song climbs from the previous one's over its first 20. EXPERT's
warm-ups are short: the first song from 70% over 10 s, the next ones over 8 s. Over a song's first 20 s (EXPERT: 8)
the fall's pace stays at most that of a build, even if the song opens on a chorus or a drop.


## Controls in detail

Keyboard and gamepad both work at the same time. A gamepad is detected at startup and on hot-plug,
and the controls page in the pause menu follows whichever device you used last.
Controllers are recognised through the bundled [SDL_GameControllerDB](https://github.com/mdqinc/SDL_GameControllerDB)
(`third_party/gamecontrollerdb.txt`; extra mappings can be given in `SDL_GAMECONTROLLERCONFIG`). A controller
missing from it still works with a generic layout.

**OPTIONS > HANDLING** (`src/handling.hpp`, `src/menuhandling.cpp`; the main menu only, not the pause menu) says how held keys
repeat, for the keyboard, the gamepad (D-pad and stick) and the web's touch pad, in every mode, at once. **RESET TO** has two
buttons that set them all: DEFAULT, the game's own, to the frame what it always did, and FAST (ARR 0, SDF INSTANT, DAS 100 ms, DCD 0, LCD 0). Left / right changes a value, faster as it is held:

| | | Default | Range |
|---|---|---|---|
| **ARR** | from a repeated move to the next; 0: straight to the wall | 33 ms | 0 to 100, by 1 |
| **SDF** | the soft drop: 30 rows a second whatever the fall, on top of it, or so many times the fall's speed, or INSTANT: to the floor at once, not locked | 30 rows/s | x5 to x40, INSTANT |
| **DAS** | how long left or right is held before it repeats | 150 ms | 30 to 400, by 5 |
| **DCD** | how long a direction already repeating waits when a piece appears (after a drop or a hold) or is turned; one just pressed never waits | 0 ms | 0 to 200, by 5 |
| **LCD** | the pause after a line: from a clear to the next piece; 0: at once | 500 ms | 0 to 500, by 20 |

LCD only moves the next piece's time (`Game::setClearDelay`): the board is compacted at once whatever it is, the same moves give the
same board. The stack is seen coming down in the same way, faster with a shorter pause (a tenth of a second at the least), and is
pushed down by a piece that gets there first; the cleared blocks leave faster too (`World::clearPace_`, up to 3.3 times).
`REFALL_TEST_LCD=N` sets it in clips and shots, that don't read the kept options.

**TRY IT** plays in the small well beside them with the values as they stand (Esc or B leaves it); on a phone it has the
screen to itself (the corner's button or the arrow leaves it). A step is due at a time of its own, not at a count of frames, and taken by the first frame past it.
Kept with the menu's other options, the same on every save slot (`handling-*` in slot 1's `menu-state.tsv`; out of range: the nearest).

**The web's touch pad** (`web/index.php`, `placePad`): a cross at the left (left, right, faster down, the hard drop above), A and B at the right (both turns),
SLOW (the bonus) and HOLD over them. The pause is at the top right, free play's next song beside it. It is there in the menus too: the cross moves, A chooses, B goes back, X is a gamepad's X; the menus can be touched directly as
well. On an upright phone it has the foot of the screen to itself, the picture stopping above it; held flat, it stands on both sides of the well, and the menus right
of its cross. A finger may slide between left, right and down; the hard drop only goes with a finger put down on it.

**OPTIONS > EXPERIENCE > WELL SHAKE** (OFF, LOW, MEDIUM, HIGH; MEDIUM at first; `src/wellshake.hpp`): the well knocked a little by its pieces, in every
world: down by a hard drop, the further it fell the harder, and barely by a piece landing on its own; sideways by a piece brought
against the left or right wall, harder when it slid there, or pushed into it again. A move that stays clear of the walls does nothing.
**SHAKE ON BEAT** (OFF, EVERY BEAT, EVERY 2 BEATS; EVERY BEAT at first; nothing with WELL SHAKE off): in a drop, lightly, on its beats too, from its hit on.
The host does it over the finished picture; HOLD, NEXT and the HUD stay where they are. Kept as the others (`well-shake`, `shake-beats`).

**OPTIONS > EXPERIENCE > DROP INDICATOR** (ON, OFF; OFF at first; `--drop-indicator` puts it on): a drop told by one ring that closes in on the well, there on the hit, its
thick frame through it (`src/droprings.cpp`). **DROP BLOCKS** (ON, OFF; ON at first; `--no-drop-blocks` goes without): the blocks tell it too, all in one vivid tint of the world's
or two (`src/droptint.cpp`); off, they keep their own colors through the drop. Each by itself, taken up at once, even in the middle of a drop, and kept (`drop-frame`,
`drop-blocks`) for every slot.

**OPTIONS > MENU COLORS** (DARK, LIGHT; DARK at first): the menu's ground very dark under white words, or nearly white under dark ones, its waves lavender and
pink, the Voyage's galaxy too (`tone()` in `src/menupaint.hpp`: each colour of the dark one has its own on the light one). The game itself, its pause and its debriefs do not
change. Kept as the others (`menu-light`).

The OPTIONS hold for songs given on the command line too (`refall song.mp3`), and with `--free`; clips, shots and analyses keep the defaults.

Testing and debugging keys:

| Action | Keyboard | Gamepad |
|---|---|---|
| Seek ±10 s in the song (testing; in the Voyage only with `--cheat-skip`) | Ctrl+Shift+Left/Right | |
| Next level (debugging) | L | |
| Fill the bonus gauge (testing) | B | |
| Complete the song; on the Voyage's screen, clear the chosen level and the others of its four (testing, with `--cheat-skip`; S is then no soft drop) | S | |

### Playing from a phone

`python3 tools/stream.py` (from the sources, after a build; needs `aiohttp` and `Pillow`) runs the game here, without a
window, and streams it to a phone's browser on the same Wi-Fi: open the address it prints and accept its self-signed
certificate (the browser's Gamepad API needs HTTPS). A controller paired with the phone plays as a gamepad; without
one, the page shows touch buttons (the gamepad's D-pad, A, B, LB, Back and Start). The frames go as JPEG at 60 fps
(about 3 MB/s) at the phone's aspect ratio, the sound with them. Arguments after `--` go to the game.


The window carries the REFALL logo ([`data/icon.png`](data/icon.png); `tools/logo.py --icon` draws it and every other picture of the logo in the repository). On Linux desktops that take icons from desktop
entries (Wayland, the app grid), `tools/install-desktop.sh [path/to/refall]` installs a `refall.desktop` entry and the
icon for the current user, so the taskbar and Alt+Tab show it.

## Command-line options

YouTube playlists (or single videos) work too, through [yt-dlp](https://github.com/yt-dlp/yt-dlp)
(install it with `pipx install "yt-dlp[default]"`; YouTube also needs a JavaScript runtime such as Deno or
Node.js, and Node.js is picked up automatically). YouTube changes often and an old yt-dlp stops working: when it
fails, the game downloads the latest one for itself into `~/.cache/refall/tools/` (yours is left as it is), tries
again, and from then on uses that one, updated once a week. Songs are downloaded when queued and cached as MP3 in
`~/.cache/refall/youtube/`. Downloading from YouTube is against its terms of service: personal use only.

```sh
./build/refall "https://www.youtube.com/playlist?list=PLWHPu2N_Gb2lbZ8-7sYKSEbDlb3UiAVye"   # quote it: & is special in the shell
./build/refall-scope "https://www.youtube.com/watch?v=..."
```

Options: `--in-order` (play songs in order: folders alphabetically, playlists in their order; the default is a random order), `--seed N` (repeat a run), `--world NAME[:VARIANT]` (play every song in that world, e.g. `--world vector`
or `--world "vector:monarch"`, as the bottom-left corner names it; the terminal prints the command that shows
the same world again), `--world-on-peak` (a long song may also change world when it rises into a peak),
`--autoplay`, `--mute`, `--drop-indicator` and `--no-drop-blocks` (a drop with its rings and thick frame, without its colors in the blocks), `--size WxH`,
`--shots PREFIX N` (renders N screenshots of different worlds and exits), `--phase-shots PREFIX` (one screenshot per scene level of a song),
`--transition-shots PREFIX N` (at `--shot-time` in the song, with a filled board, changes from `--world` to `--to NAME`
with `--transition NAME`, saves N frames across the change and exits),
`--free`, `--difficulty`, `--voyage-level`, `--zone`, `--campaign FILE`, `--progress FILE`, `--playlists FILE`,
`--no-menu-music`, `--menu-shot`, `--menu-screen`, `--menu-level`, `--menu-time`, `--menu-demo` and `--menu-clip` (the menu, Voyage and
modes: see [the README](../README.md#modes)),
`--clip OUT.mp4` (records a video with sound, via ffmpeg, from 4 s before the first drop of the song to 6 s after it,
with the game played at a calm pace; `--clip-before` / `--clip-after SEC` change the span; with `--mode 40` or `garbage`,
and no `--clip-at`, the whole run from its first title card to its end screen, `REFALL_TEST_BONUS=0` for no slow motion: `src/runclip.cpp`).

`tools/scenereview.py` reviews worlds: `generate` renders 100 random snapshots (each for a downloaded song, at a
calm, mid or peak part of it, with a filled board; `refall --review-shot OUT.png` makes one), and `serve [--lan]`
opens a dashboard, on a computer or a phone, to skip scenes or comment on them. Comments become threads that
`pending` / `watch` hand to whoever processes them, and `reply` answers one with before/after snapshots to accept
or discuss further.

`tools/promo.py [OUT.mp4]` makes a promo video: 5 random songs of the default playlist, each recorded around its
first drop in its world, stitched with crossfades (`--songs N`, `--before`, `--after`, `--fade`, `--size`).

`tools/demo.py [tools/demo.json] -o demo.mp4` makes the demo video: the whole song of `tools/demo.json`, in chapters
(shots of the game in many worlds, cut on the song's bars, none shorter than `min_shot`; optional title cards on
black, crossfades on the cuts), each showing a line clear (`--plan-only` prints the timeline, `-j N` records shots in
parallel, cached between runs). It uses `refall --analysis OUT.json` (the song's beats, structure and scene
levels as JSON), the test hook `REFALL_CLIP_FILL=1` (a clip's warm-up starts on a filled board; `REFALL_TEST_BOT=expert`: played as an expert does, moving while the pieces fall; `REFALL_TEST_FALL_LOG=FILE`: the fall, in rows a second) and the
`[clip] clear N at T` lines a clip prints.

Test hook for the menus and Voyage: `REFALL_TEST_PLAY=1` runs the game as when played (title screen, breaks, game
overs) without a window, the songs on a simulated clock, with `REFALL_TEST_KEYS="T:KEY,..."` (up, down, left, right, ok,
back, alt (Space), pause, quit, prev, next (Page Up / Down), last (End), all (A), beat (B), del, skip (S with `--cheat-skip`), cw, hard, hold pressed at T seconds; `hold-left-0.6`, `hold-right-...`, `hold-down-...` held as long), `REFALL_TEST_SHOTS="T:FILE.png,..."`, `REFALL_TEST_QUIT=T` and `REFALL_TEST_TAIL=S`
(each song starts S seconds before its end), e.g. a few levels run through with `--autoplay`, lost on level N with
`REFALL_TEST_OVER_LEVEL=N`. In real play (`--stream` too) `REFALL_TEST_SONG_FROM=S` jumps each song to S seconds, or, negative, to
that long before its end. Measuring the menu:
`--menu-clip` prints its CPU and GPU time per frame; `REFALL_MENU_FINISH=1` adds the wall time with `glFinish` (software
renderers, whose timer queries mean nothing), `REFALL_MENU_SLOW=1` lists the frames over 30 ms; the clip also prints the worst frame within 0.6 s of a key.

## refall-scope: see what the game hears

`./build/refall-scope [songs or folders...]` (the default playlist when no song is given) plays a song and shows the analysis that drives the game:
- a phase timebar with the scene levels (calm / mid / peak) and where the scene changes happen
- the detected structure: intro, verse, build, chorus, drop, break, outro, with similar parts grouped
- pulse zones, a 16-band spectrum, loudness, intensity and onsets, and bar lines
- a live readout of the current section and the game's density/speed/glow profile, with the beat in the bar
- a zoomed detail view with the beat grid
- four beat-aligned samples cut from the song (an experiment for line clears, not used by the game yet):
  HIT (one clean transient, 1 beat), LOW (a bass-led half bar), TONE (a sustained, steady half bar) and
  HOOK (the first bar of the most repeated chorus/drop)

Space plays/pauses, Left/Right seek 5 s, Up/Down zoom the detail view, N/P change song, click to seek,
1–4 or a click on a sample button plays that sample (over the song, or alone when paused).
The SPEED buttons (top right) slow the song down to ×0.9 or ×0.5, tape-style (the pitch drops too);
click the active one again to go back to normal speed.

**Notes:** press A to write a note at the playhead (e.g. "the drop should start earlier here"); Enter saves it,
Esc cancels (the song pauses while you type). Notes go to `annotations.jsonl` in the user data folder
(`~/.local/share/refall/` on Linux; `--notes FILE` to change it), one JSON object per line with the song, the time,
the text and what the analysis said there (the phase and section, and the whole scene plan and structure).
They show as cyan flags on the timeline, with their text in the detail view.
`--song ID|TITLE` starts at a song of the playlist (a YouTube id or part of its title), `--at SEC` at a time, and
`ytdl:<video id>` plays a single YouTube song, and `--shuffle` plays the songs in a random order. Playlist listings are cached (and refreshed in the background for the
next run) and songs stay downloaded in the cache, so reopening an annotated song is instant and works offline.

The game and refall-scope share the same analysis and song plan code (`src/songplan.*`), so what you see is what the game uses.

## refall-voyage-viewer: review a campaign

`./build/refall-voyage-viewer [campaign]` plays a campaign's songs in a row, each in its world and variant at its
velocity, the computer playing (a game over starts a new board at once, the song plays on). The campaign is the
main one by default (`data/campaign.tsv`, as the game reads it), or a campaign file, or a custom voyage (its id or
its title). An overlay (Tab or H hides it) shows:
- the campaign's songs by zone, each card the world in miniature (the menu's snapshots), the video's thumbnail
  (downloaded once into `~/.cache/refall/thumbs/`), its title, world and velocity; the song playing is lit, and
  a song being downloaded or prepared says so
- the song's timeline: its sections (intro, verse, build, chorus, drop, break, outro), the scene levels over them
  (calm, mid, peak) and the playhead

The tour (on at the start; Space) plays each section about 6 s, from 1.5 s into it, then goes on to the next song.
Taking over pauses it: Left/Right seek 10 s, `[` / `]` go to the previous / next section, Up/Down to the previous /
next song, Page Up/Down to the previous / next zone; a click on a card plays its song, a click (or a drag) on the
timeline seeks. Songs not downloaded yet are fetched when played, and the next one is prepared in the background.

Options: `--difficulty easy|normal|hard|expert` (the velocities played, NORMAL by default), `--voyage-level N` or `--zone Z --song K` (start
there), `--size WxH`, `--fullscreen`, `--mute`, and `--shot OUT.png` (saves the viewer `--shot-after SEC`, 8 by
default, into the first song, offscreen, then exits; `REFALL_VIEWER_KEYS="T:COMMAND,..."` gives it commands on the way:
next, prev, stage+, stage-, fwd, back, sec+, sec-, tour, hide).

## Slow motion and quad rewards

Each cleared line charges one step of the bonus gauge, a ring below the next pieces (12 steps to fill it, 8 on
EASY and NORMAL, 20 on EXPERT; a quad charges 5). Once it's full, the slow-motion button starts the bonus: for 10 s (5 s on EXPERT) the gauge drains, the
pieces don't fall at all (whatever the velocity, 20G included), and a piece resting on the stack doesn't lock by itself: only a
hard drop sets it down, so starting the bonus as a piece is about to lock gives all of it to think, or to hold; when it ends, a
resting piece gets a fresh lock delay. The song keeps playing normally: only a very
slight tape-like slow-down (and back) marks the start and the end. Use it to clean up the stack in a part that's too fast. Gravity gets
back on the beat when the bonus ends. Meanwhile the world shows the slow motion its own way (VECTOR's
butterfly slows to half its beats), under a look common to every world: outside the well the scene
drains to a cold silver, darker, with a vignette and a pale halo round the well; the well and the gauge keep their
colors, and a bright ring round the gauge empties with the time left.

A quad scores a 400-point bonus (800 back-to-back) and the world celebrates it its own way.

## How the music shapes the game

Each song is decoded and analyzed in the background (under 1 s):

- **Song sections**: gravity counts beats of a fixed 130 BPM (not the song's tempo: the same velocity falls as fast in every song), at a pace set by the current section, in rows per beat: break ×0.4, intro ×0.5, outro ×0.5, verse ×0.8, build ×1, chorus ×1.2, drop ×1.3 (at most ×1 in a song's first 20 s). During a change of world gravity eases down to ×0.25 (the stack can be hard to read while two worlds blend) and back up over about a second once the new one is in.
- **Levels**: one level per 20 lines, up to level 50 (980 lines). Each level speeds up the beat-locked gravity (the levels spread over the velocity 1 .. 40: ×10 at velocity 20, ×19.5 at 40, capped at 60 rows/s) and, up to level 20, shortens the lock delay (0.55 s → 0.5 s; EASY 0.8 s, NORMAL 0.7 s and EXPERT 0.4 s throughout). Every song starts with a warm-up (half the level's velocity, all of it after 20 s; EXPERT: 80%, after 8 s). On HARD, from level 38 on (velocity 30), the drops go 20G (at level 50 the choruses too), as in the Voyage; on EXPERT from velocity 24 on. Game over resets the level.
- **The speed on the title card** (`src/carddiff.cpp`): before each song, a line at the bottom of the card is lit up to the speed of the level about to start, on a log scale, with the difficulty and that speed at its end (`EXPERT x13`) and a mark at each difficulty's speed at the same level. It is the fall's once the song has warmed up, in a section at ×1: (1 + 9 (velocity - 1) / 19) × the multiplier (free play's difficulty, ×1.15 for the Voyage's EXPERT and MASTER), so ×1 is level 1 on HARD and free play at level 1 shows the menu's figures.
- **Key**: the song's hue follows the circle of fifths; worlds may pick their variant from it (VECTOR's butterfly).
- **Tempo, brightness, bass/air balance, dynamics, density**: weigh which world suits the song.
- **Song structure**: the song is split at bar lines into labelled segments (intro, verse, build, chorus, drop, break, outro), and segments that sound alike are grouped. A section that gets louder starts where it lands, on the first beat where its bass and loudness are back (after the gap, bass cut or riser before a drop), and a drop is the song's most intense material entered by a rise. That rise is measured against the section before it, or, when the section starts on a bass return, against how the one before it ended (a loud section that thins out into a breakdown keeps a high mean: the drop after it is no louder than it on average, only than its end). A drop is heard where the full bass comes back after a cut, so a bass return (a beat whose bass reaches the next two bars' level after a bar or more of clearly lower bass, into loud material) places a section boundary on that beat; a cut of a bar or so inside a section that already had the full bass is a fill and is ignored. A drop can also come out of a loud chorus without getting louder on average: after a gap of a beat or two, its hits land clearly harder (bass and loudness peaks above those of the steady full-bass bars before it, as in a pumping, sidechained drop); that landing starts a drop too. The gap may be shallower (a beat or two at 60% rather than cut) between two stretches of steady full bass: a pre-drop that already has the bass, then the drop itself. When two loud sections follow each other and the second is clearly fuller, the first is its build and the second the drop; a section's energy leaves out the fade at its tail (the song ending), so a final drop still counts. Then the drops are placed on their beat, the bass, the loudness and the drums (the transients) at the drop's own level: a drop whose drums are much thinner (under 65%) than a later drop's, counting the loud sections that carry it on, is a false drop (a vocal chorus over the full bass) and becomes a chorus; a drop whose boundary is not a full landing (no jump from the bars before it, or still clearly quieter than its body) starts where its drums and loudness reach its level for two bars, up to eight bars later, as after a pre-drop riding on the bass; a drop already full a bar or so before its boundary starts there, and one that landed out of a breakdown before a fill of a bar or two (the drums going on, the highs still filtered) starts on that landing, up to ten bars earlier; a drop ends where its drums thin out for four bars, even if the bass goes on; and the song's drop texture landing out of a breakdown inside a long section, for eight bars or more and not right before a drop, is a drop too. Each segment eases the scene's density, speed, glow and saturation (builds ramp up, breaks thin out).
- **One world per song**: at most three intensity levels (calm, mid, peak) are staged by the world itself (VECTOR: a dim, slow butterfly, then more beams, then wider wings beating faster). Rising changes are quick and anticipated so they land on the boundary, falling ones slow and soft; a new section inside the same level gets a light refresh.
- **The drop's waves** (`src/dropwaves.cpp`), no longer drawn (the drop's rings and blocks came in its place; its code is still there), the same over every world: from a drop's hit on, waves run down the well through the falling piece, the stack, HOLD and NEXT, each block lighter in its own color as one passes, never darker nor near white. The first is on the floor a beat after the hit, then one lands on every second beat (every one under 80 BPM), slower and fainter over the drop's last bars. The host lays them over the finished picture: a new world has nothing to do, unless its blocks are not just their cells (tops seen from above, previews of another size, a stack falling row by row: `KNOWN` there, beside how strong a wave is).
- **The drop's glow** (`src/dropglow.cpp`), no longer drawn (the drop's rings and blocks came in its place; its code is still there), the same over every world: about 4.5 s before a drop a light climbs behind the well's sides, which turns what is there into its negative (so it shows on any world), and closes over its top on the hit, then leaves in the second after it: it announces, the waves in the blocks tell the rest.
- **The drop's rings** (`src/droprings.cpp`, OPTIONS > EXPERIENCE > DROP INDICATOR): before a drop, one ring closes in on the well at a steady pace, from as far out as the HUD leaves room, growing thicker, there on the hit; it is the well's thick frame through the drop, swells a little on each beat (every second one from 174 BPM on) and gives off a ring that fades before the HUD, then thins back over the drop's last four beats. One pass over the finished picture, no copy of it, nothing drawn outside a drop and its approach. Their colors follow the world's HUD accent, each variant's own; where that is too close to the scenery, or a red (it would read as danger), a line in `src/droprings.inc` gives others, for a world or for one variant. The well's outer edge is the glow's (`KNOWN` in `src/dropglow.cpp`).
- **The drop's blocks** (`src/droptint.cpp`, OPTIONS > EXPERIENCE > DROP BLOCKS): from the hit to the end of a drop, the stack, the falling piece, its ghost, HOLD and NEXT take one vivid tint of the world's, or one gradient of two colors running through all of them. The host lays it over the finished picture, each pixel as much lighter or darker than its piece as it was: the blocks keep their matter and their bevels, and a new world has nothing to do. Pieces are told apart by steps of lightness (chosen as each is laid, away from those it touches) and a dark line at their limits. It comes from the frame inwards in a third of a second and goes back all at once. That is the filter; a world that has its drop's seven colors itself (`src/dropcolors.cpp`, [drop-colors.md](drop-colors.md); POLAR NIGHT) draws its blocks in them and has none. A line in `src/droptint.inc` gives a world's or a variant's colors, how two of them run (a gradient, or each piece one or the other), its own colors only lit (ORBITAL STATION), or its blocks left alone (`{false}`); without one, the hue of its rings. What is left of a cleared row in the well follows; a block that a world throws out of it takes the color by `setDropTones` (`src/world.hpp`).
- **Calm by design**: visuals follow slow (~1 s) envelopes of the music and there is no camera shake or flashing. Beat pulses appear only during peak sections (choruses, drops), stronger for faster songs; songs above ~110 BPM also get soft hits on strong transients there.
- **Live bands and loudness**, heavily smoothed, drive particle motion and glow.

## Releasing

`.github/workflows/wheels.yml` builds wheels for Linux (x86_64, aarch64), macOS (x86_64, arm64) and
Windows (x86_64) plus a source distribution on every push, and publishes them to PyPI when a `v*` tag is
pushed (`git tag v0.1.0 && git push --tags`). Publishing uses PyPI trusted publishing: on pypi.org, add a
publisher for project `refall`, repository `Gregwar/refall`, workflow `wheels.yml`, environment `pypi`.
