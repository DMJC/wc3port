#!/usr/bin/env python3
"""For every hooked port function declared void, scan the original exe's
direct call sites for EAX being read after the call before it is written:
such callers use a return value the original leaves in EAX (Ghidra's
"void" is not proof). Needs a disassembly from objdump -d -M intel with
addresses stripped to "addr insn" lines (see README)."""
import re, sys, glob, os
dis = sys.argv[1]
here = os.path.dirname(os.path.abspath(__file__))
src = "".join(open(f).read() for f in glob.glob(os.path.join(here, "..", "src", "port", "*.c")))
voids = {}
for m in re.finditer(r"\{0x([0-9a-fA-F]{8}), \(void \*\)(\w+), \"\w+\"\}", src):
    addr, fn = m.group(1).lower().lstrip("0"), m.group(2)
    if re.search(r"\bvoid\s+__\w+\s+" + fn + r"\s*\(", src):
        voids[addr] = fn
lines = [l.rstrip("\n") for l in open(dis)]
eax = re.compile(r"\b(eax|ax|al|ah)\b")
writes_dst = ("mov", "lea", "movzx", "movsx", "pop", "setg", "sete", "setne", "setl", "setge", "setle", "seta", "setb")
found = 0
for i, l in enumerate(lines):
    m = re.match(r"([0-9a-f]+) (?:call|jmp) +0x([0-9a-f]+)$", l)
    if not m or m.group(2) not in voids: continue
    if " jmp " in l:
        print("TAILJMP %s -> %s (%s): caller's caller may use EAX" % (m.group(1), m.group(2), voids[m.group(2)])); continue
    for j in range(i + 1, min(i + 30, len(lines))):
        parts = lines[j].split(" ", 1)
        if len(parts) < 2 or not parts[1].strip(): continue
        ins = parts[1].strip(); op = ins.split()[0]
        if op in ("ret", "jmp", "call") or op.startswith("j"): 
            if op == "ret": print("RET  %s -> %s (%s): returns straight after (tail use)" % (m.group(1), m.group(2), voids[m.group(2)])); found += 1
            break
        if not eax.search(ins): continue
        args = ins[len(op):].strip()
        dst, _, rest = args.partition(",")
        if op in ("xor", "sub") and dst.strip() == rest.strip(): break
        if op in writes_dst and eax.search(dst) and "[" not in dst and not eax.search(rest): break
        print("READ %s -> %s (%s): %s" % (m.group(1), m.group(2), voids[m.group(2)], lines[j])); found += 1
        break
print("%d void ports checked, %d suspicious call sites" % (len(voids), found))
print("void ports:", " ".join(sorted(voids.values())))
