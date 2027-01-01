# Refall on Xbox

The game runs natively on an Xbox Series console in
[developer mode](https://learn.microsoft.com/windows/uwp/xbox-apps/devkit-activation), as a UWP package. It is the same
code as everywhere else (`-DREFALL_XBOX=ON` in the main `CMakeLists.txt`): OpenGL goes through
[Mesa over Direct3D 12](https://docs.mesa3d.org/drivers/d3d12.html), with the UWP builds of Mesa and GLFW gathered in
[worleydl/uwp-dep](https://github.com/worleydl/uwp-dep), downloaded at build time (`fix_mesa.py` corrects one value in
that Mesa).

- **Get it:** `Refall-xbox-series.zip` in each [release](https://github.com/Gregwar/refall/releases) (or build it: a
  push to the `xbox` branch makes the package on GitHub Actions). It holds no songs.
- **Install:** with remote access on in the console's Dev Home, its address in `~/.config/refall/xbox.json` (see
  `portal.py`, which needs only Python): `python3 portal.py install refall-xbox.msix Microsoft.VCLibs.x64.14.00.appx`, or the console's own page. Then, once, in Dev
  Home, set the app's type to **Game** (as an App it only gets a share of the GPU and of the memory).
- **Songs:** the console downloads nothing itself. `portal.py songs campaign` (or `all`) copies the songs this computer
  has already downloaded into the game's own folder there; they stay from one version to the next.
- **Tests:** `portal.py start -- --world ABYSS --autoplay ytdl:<id>` starts it with arguments, `portal.py log` reads
  its log, `portal.py shot out.png` takes a picture of the screen.

## 120 Hz, on trial

OPTIONS > GRAPHICS > FRAME RATE, on the Xbox alone: 60 as usual, 120 or UNLOCKED. The last two ask the console for its screen
at 120 Hz (`HdmiDisplayInformation`, `start.cpp`; put back when the game leaves). The console still tells an app of 60 blanks a second, so past that
the game presents without waiting for one. At 120 it reckons the blanks in between itself and gives each frame whole, in one, in the
worlds that take less than 8 ms a frame; the others stay at a regular 60. UNLOCKED gives each frame as it is drawn, and may tear. OPTIONS >
GRAPHICS > STATS shows the frames a second and whether the world is at 120, and the log tells them every 5 s (`[rate]`). The choice is not kept: each start is at 60 again.
`portal.py start -- REFALL_TEST_RATE=1` starts at 120, `=2` unlocked.
