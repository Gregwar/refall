#!/usr/bin/env python3
"""Two corrections to Mesa's Direct3D 12 driver, in the DLL this project downloads (Mesa is under the MIT license). To be
dropped for a Mesa built with them.

1. It asks every texture for a 64 KB alignment (init_texture, d3d12_resource.cpp). Direct3D only allows that to
   multisampled ones up to 4 MB: a PC's drivers let it pass, the Xbox's refuses every larger buffer. The constant becomes
   0, "the alignment this texture needs".
2. A shader's sample mask is dropped where the target isn't multisampled, as OpenGL asks (_mesa_is_multisample_enabled,
   framebuffer.c). The game needs it there: on this console a shader with a `discard` in it gets its derivatives wrong
   along its triangles' edges, so ugl.cpp writes an empty mask instead. "At least 1 sample" becomes "at least 0".

    fix_mesa.py <libgallium_wgl.dll> <fixed.dll>
"""
import hashlib, sys

SHA = "bfb5bb37dc3d56c1c63922a8d314f4214358967edfad827901ff827d561dd679"  # worleydl/uwp-dep at 1dae2bb, Mesa 25.1.1
FIXES = [("66ffc0 48c745a800000100 668945be", "66ffc0 48c745a800000000 668945be"),
         ("0f44c2 833c0801 7203 b001 c3 32c0 c3", "0f44c2 833c0800 7203 b001 c3 32c0 c3")]

dll = open(sys.argv[1], "rb").read()
if hashlib.sha256(dll).hexdigest() != SHA:
    sys.exit("fix_mesa.py: not the Mesa these fixes were made for")
for old, new in FIXES:
    old, new = (bytes.fromhex(h.replace(" ", "")) for h in (old, new))
    if dll.count(old) != 1:
        sys.exit("fix_mesa.py: a place to fix was not found")
    dll = dll.replace(old, new)
open(sys.argv[2], "wb").write(dll)
