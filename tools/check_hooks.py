#!/usr/bin/env python3
"""Check every hook address in src/port/*.c: it must start a function in the
Ghidra export and the function must be at least 5 bytes long (the JMP
written over it), so a hook never overwrites the next function. Also flags
an address hooked twice."""
import os, re, sys, glob
RAW = os.path.expanduser("~/refined_c_v2/raw_ghidra")
starts = sorted(int(f[:8], 16) for f in os.listdir(RAW) if re.match(r"[0-9a-f]{8}_", f))
# Code reached only through a pointer (no Ghidra function there), with the
# size of its body read from the disassembly.
LABELS = {0x403cd0: 0x4e, 0x422b90: 0x3f, 0x405780: 0x22, 0x4057b0: 0x15, 0x405dc0: 0x1d, 0x40f6b0: 0x6e, 0x40f730: 0xa, 0x424550: 0x28, 0x424590: 0x1d, 0x425240: 0x17, 0x449660: 0xf, 0x470450: 0x1f, 0x483580: 0x2d, 0x40f790: 0x4c, 0x4849f0: 0x5b, 0x484a50: 0x24, 0x480df5: 0xf, 0x405090: 0x415, 0x4049b0: 0x5f, 0x4382f0: 0x91, 0x438900: 0x0b, 0x438910: 0x0e, 0x438920: 0x11, 0x438940: 0x38, 0x41c1c0: 0x14, 0x41c1e0: 0x0c, 0x41c700: 0x18a, 0x41cd70: 0x4b,
          0x453920: 0x43, 0x470190: 0x2a, 0x48f140: 0x10, 0x487c10: 0x35,
          0x48f8c0: 0x0a, 0x48f980: 0x05, 0x48fd40: 0xe7, 0x48fe30: 0x05, 0x490300: 0x0a, 0x490310: 0x05,
          0x48f0f0: 0x43, 0x48f8d0: 0xa7, 0x48fe40: 0x43, 0x490330: 0x43,
          0x455480: 0x58, 0x4561f0: 0x2e, 0x424aa0: 0x2f, 0x424ae0: 0x48,
          0x44bf40: 0x1cb,
          0x439100: 0x20, 0x439160: 0x26, 0x4391f0: 0x19, 0x4392a0: 0x2f, 0x439340: 0x26,
          0x444d20: 0x34, 0x444d60: 0x0c, 0x444d70: 0x16,
          0x482980: 0xc8, 0x483410: 0xb2, 0x470660: 0x14, 0x470680: 0x18,
          0x458b00: 0x06, 0x458dc0: 0x34, 0x458e00: 0x27, 0x458e30: 0x84, 0x458ec0: 0x29, 0x458ef0: 0x35}   # Pointer vtable 49d140   # key / mouse message handlers, pointer present   # music stream callbacks, thread entry   # sound ForEach callbacks (inside the callers in Ghidra)   # AnimScreen vt 0 (inside FUN_0044bef0 in Ghidra)   # TypeRegistry vt 4 / 3, PreloadCache / TypeRegistry deleting dtors   # TriTex*V_Create (vtables)   # TerrainTri_Create, LineSprite_Draw (vtables)
names = {int(f[:8], 16): f[9:-2] for f in os.listdir(RAW) if re.match(r"[0-9a-f]{8}_", f)}
here = os.path.dirname(os.path.abspath(__file__))
bad = 0; seen = {}
for src in sorted(glob.glob(os.path.join(here, "..", "src", "port", "*.c")) + glob.glob(os.path.join(here, "..", "src", "port", "*_gen.h"))):
    for m in re.finditer(r"\{0x([0-9a-fA-F]{8}), \(void \*\)(\w+), \"(\w+)\"\}", open(src).read()):
        a = int(m.group(1), 16)
        if a in seen and os.path.basename(src) != "debug.c":   # (debug.c: WC3PORT_TRACE's stand-ins, installed over the ports)
            print("DUP  %08x %s (%s and %s)" % (a, m.group(3), seen[a], os.path.basename(src))); bad += 1
        seen[a] = os.path.basename(src)
        if a not in names:
            if a in LABELS and LABELS[a] >= 5: continue
            print("NOFN %08x %s: not a function start" % (a, m.group(3))); bad += 1; continue
        i = starts.index(a)
        size = starts[i + 1] - a if i + 1 < len(starts) else 99
        if size < 5:
            print("SMALL %08x %s: %d bytes before %s" % (a, m.group(3), size, names[starts[i + 1]])); bad += 1
print("%d hooks checked, %d problems" % (len(seen), bad))
sys.exit(1 if bad else 0)
