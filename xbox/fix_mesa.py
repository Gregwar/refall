#!/usr/bin/env python3
"""Mesa's Direct3D 12 driver asks every texture for a 64 KB alignment (init_texture, d3d12_resource.cpp). Direct3D only
allows that to multisampled ones up to 4 MB: a PC's drivers let it pass, the Xbox's refuses every larger buffer. Its
constant becomes 0, "the alignment this texture needs", in the DLL this project downloads (Mesa is under the MIT
license). To be dropped for a Mesa built with the fix.

    fix_mesa.py <libgallium_wgl.dll> <fixed.dll>
"""
import hashlib, sys

SHA = "bfb5bb37dc3d56c1c63922a8d314f4214358967edfad827901ff827d561dd679"  # worleydl/uwp-dep at 1dae2bb, Mesa 25.1.1
OLD = bytes.fromhex("66ffc0 48c745a800000100 668945be".replace(" ", ""))  # desc.Alignment = 0x10000
NEW = bytes.fromhex("66ffc0 48c745a800000000 668945be".replace(" ", ""))

dll = open(sys.argv[1], "rb").read()
if hashlib.sha256(dll).hexdigest() != SHA or dll.count(OLD) != 1:
    sys.exit("fix_mesa.py: not the Mesa this fix was made for")
open(sys.argv[2], "wb").write(dll.replace(OLD, NEW))
