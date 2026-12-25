# Refall on Xbox: a test

Can Refall's OpenGL 3.3 run natively on an Xbox Series console? This folder is a small program, not the game: one of
its scenes (ABYSS's water), the gamepad and the GPU's time on screen. OpenGL goes through
[Mesa over Direct3D 12](https://docs.mesa3d.org/drivers/d3d12.html), with the UWP builds of Mesa and GLFW gathered in
[worleydl/uwp-dep](https://github.com/worleydl/uwp-dep), downloaded at build time.

- **Build:** each push to the `xbox` branch makes the package on GitHub Actions (the run's `refall-xbox` artifact).
- **Install:** on a console in [developer mode](https://learn.microsoft.com/windows/uwp/xbox-apps/devkit-activation),
  with remote access on in Dev Home: `portal.py install refall-xbox.* Microsoft.VCLibs*`, or the console's own page.
  Then, in Dev Home, set the app's type to **Game** (as an App it only gets a share of the GPU and of the memory).
- **Controls:** A changes the resolution, X the multisampling, the left stick moves the fish.
- **Log:** `portal.py log`.
