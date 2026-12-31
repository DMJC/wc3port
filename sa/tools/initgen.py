# initgen.py <disassembly> <inits.h> <hooked.txt> <stubs.h> <functions.txt>
# C for the static initialisers (the functions the C++ initialiser thunks
# reach), translated from their assembly. Only the forms these functions
# use are accepted (constant and register stores, byte masks, stack-slot
# constants, calls with their arguments and cleanup, tail jumps, the
# counted constructor loop over an array); anything else stops the script,
# so a new form is ported by hand. Output on stdout (src/port/statinit.c's
# generated part).
import re, sys
dis, initsf, hookedf, stubsf, funcsf = sys.argv[1:6]
lines = {}; order = []
for l in open(dis):
    p = l.split(None, 1)
    if len(p) == 2: lines[int(p[0], 16)] = p[1].strip(); order.append(int(p[0], 16))
idx = {a: i for i, a in enumerate(order)}
hooked = set(int(x, 16) for x in open(hookedf).read().split())
stubs = set(int(l.split(',')[0].strip('{ '), 16) for l in open(stubsf) if l.startswith('{'))
names = {}
for l in open(funcsf):
    if l[0] == '#': continue
    a, s, n = l.split(None, 2); names[int(a, 16)] = n.strip()
targets = []
for l in open(initsf):
    for a in re.findall(r'0x([0-9a-f]{8})', l):
        a = int(a, 16)
        if a and a not in targets: targets.append(a)
todo = [a for a in targets if a not in hooked and a not in stubs]

IMM = r'(-?0x[0-9a-f]+|\d+)'
def imm(s): return int(s, 16) & 0xffffffff if 'x' in s else int(s) & 0xffffffff
def body(a):
    i = idx[a]; out = []
    while True:
        ins = re.sub(r' <[^>]*>', '', lines[order[i]])
        out.append((order[i], ins)); i += 1
        if ins.startswith('ret') or (ins.startswith('jmp') and not loop_jump(ins, out)): return out
def loop_jump(ins, out): return False

class Fail(Exception): pass
def translate(a):
    ins = body(a)
    text = [x[1] for x in ins]
    # the counted constructor loop
    m = None
    if len(text) >= 12 and text[0] == 'push esi' and text[1] == 'push edi':
        j = ' | '.join(text)
        m = re.match(r'push esi \| push edi \| mov edi, (0x[0-9a-f]+) \| mov esi, (0x[0-9a-f]+) \| mov ecx, edi \| add edi, (0x[0-9a-f]+) \| call (0x[0-9a-f]+) \| dec esi \| jns 0x[0-9a-f]+ \| pop edi \| pop esi \| ret$', j)
        if not m: raise Fail('loop form')
        base, n, stride, fn = (int(x, 16) for x in m.groups())
        return ['  for (u32 i = 0; i <= 0x%x; i++) ((void(__fastcall *)(u32))0x%08x)(0x%08x + i * 0x%x);' % (n, fn, base, stride)]
    c = []; pushes = []; ecx_set = False; regs = {}
    def val(r):
        if r in ('eax', 'ecx', 'edx'): return r
        if r == 'ax': return '(u16)eax'
        if r == 'al': return '(u8)eax'
        if r == 'cl': return '(u8)ecx'
        raise Fail('register ' + r)
    def call(target, cleanup, tail):
        nonlocal pushes, ecx_set
        args = list(reversed(pushes)); pushes = []
        if cleanup is not None:
            if cleanup != 4 * len(args): raise Fail('cleanup')
            conv = '__cdecl'; types = ['u32'] * len(args); vals = args
        elif ecx_set:
            conv = '__thiscall'; types = ['u32'] * (len(args) + 1); vals = ['ecx'] + args
        else:
            conv = '__stdcall'; types = ['u32'] * len(args); vals = args
        if target == 0x490a00: c.append('  atexit_((void *)%s);' % vals[0]); return
        if target == 0x490b20: c.append('  strncpy_((char *)%s, (const char *)%s, %s);' % tuple(vals)); return
        c.append('  eax = ((u32(%s *)(%s))0x%08x)(%s);' % (conv, ', '.join(types) or 'void', target, ', '.join(vals)))
    k = 0
    while k < len(text):
        t = text[k]; k += 1
        if t == 'ret': break
        mm = re.match(r'mov (e[acd]x), ' + IMM + '$', t)
        if mm: c.append('  %s = 0x%x;' % (mm.group(1), imm(mm.group(2)))); ecx_set |= mm.group(1) == 'ecx'; continue
        mm = re.match(r'xor (e[acd]x), \1$', t)
        if mm: c.append('  %s = 0;' % mm.group(1)); continue
        mm = re.match(r'mov (e[acd]x), dword ptr \[(0x[0-9a-f]+)\]$', t)
        if mm: c.append('  %s = G32(%s);' % (mm.group(1), mm.group(2))); continue
        mm = re.match(r'mov (e[acd]x), dword ptr \[esp\]$', t)
        if mm: c.append('  %s = slot;' % mm.group(1)); continue
        mm = re.match(r'mov dword ptr \[esp\], ' + IMM + '$', t)
        if mm: c.append('  slot = 0x%x;' % imm(mm.group(1))); continue
        mm = re.match(r'mov (dword|word|byte) ptr \[(0x[0-9a-f]+)\], ' + IMM + '$', t)
        if mm:
            w = {'dword': 'G32', 'word': 'G16', 'byte': 'G8'}[mm.group(1)]
            c.append('  %s(%s) = 0x%x;' % (w, mm.group(2), imm(mm.group(3)) & {'G32': 0xffffffff, 'G16': 0xffff, 'G8': 0xff}[w])); continue
        mm = re.match(r'mov (dword|word|byte) ptr \[(0x[0-9a-f]+)\], ([a-z]+)$', t)
        if mm:
            w = {'dword': 'G32', 'word': 'G16', 'byte': 'G8'}[mm.group(1)]
            c.append('  %s(%s) = %s;' % (w, mm.group(2), val(mm.group(3)))); continue
        mm = re.match(r'and byte ptr \[(0x[0-9a-f]+)\], ' + IMM + '$', t)
        if mm: c.append('  G8(%s) &= 0x%x;' % (mm.group(1), imm(mm.group(2)) & 0xff)); continue
        mm = re.match(r'or byte ptr \[(0x[0-9a-f]+)\], ' + IMM + '$', t)
        if mm: c.append('  G8(%s) |= 0x%x;' % (mm.group(1), imm(mm.group(2)) & 0xff)); continue
        mm = re.match(r'mov ([ac])l, byte ptr \[(0x[0-9a-f]+)\]$', t)
        if mm: r = 'e%sx' % mm.group(1); c.append('  %s = (%s & ~0xffu) | G8(%s);' % (r, r, mm.group(2))); continue
        mm = re.match(r'and ([ac])l, ' + IMM + '$', t)
        if mm: r = 'e%sx' % mm.group(1); c.append('  %s &= 0x%x;' % (r, 0xffffff00 | (imm(mm.group(2)) & 0xff))); continue
        mm = re.match(r'push ' + IMM + '$', t)
        if mm: pushes.append('0x%x' % imm(mm.group(1))); continue
        mm = re.match(r'push (e[acd]x)$', t)
        if mm: pushes.append(mm.group(1)); continue
        if t == 'sub esp, 0x4' or t == 'add esp, 0x4' and not pushes: continue
        mm = re.match(r'call (0x[0-9a-f]+)$', t)
        if mm:
            cl = None
            if k < len(text):
                m2 = re.match(r'add esp, (0x[0-9a-f]+)$', text[k])
                if m2 and pushes: cl = int(m2.group(1), 16); k += 1
                elif re.match(r'mov byte ptr .*$', text[k]) and k + 1 < len(text) and re.match(r'add esp, (0x[0-9a-f]+)$', text[k + 1]) and pushes:   # (a store between the call and its cleanup)
                    cl = int(re.match(r'add esp, (0x[0-9a-f]+)$', text[k + 1]).group(1), 16)
                    text = text[:k + 1] + text[k + 2:]
            call(int(mm.group(1), 16), cl, False); continue
        mm = re.match(r'jmp (0x[0-9a-f]+)$', t)
        if mm: call(int(mm.group(1), 16), None, True); break
        raise Fail('form: ' + t)
    if pushes: raise Fail('pushes left')
    return c

out = []; bad = []
for a in todo:
    try:
        c = translate(a)
        uses = ' '.join(c)
        decl = []
        for r in ('eax', 'ecx', 'edx'):
            if re.search(r'\b%s\b' % r, uses): decl.append(r)
        if 'slot' in uses: decl.append('slot')
        if 'eax' in decl: c.append('  (void)eax;')
        out.append('/* %06x %s */\nvoid __cdecl StaticInit_%06x(void) {\n%s%s\n}' % (a, names.get(a, ''), a, ('  u32 %s;\n' % ', '.join(decl)) if decl else '', '\n'.join(c)))
    except Fail as e:
        bad.append((a, names.get(a, ''), str(e)))
print('/* generated by sa/tools/initgen.py from the static initialisers\' assembly */')
print('\n'.join(out))
print('const Hook statinit_gen_hooks[] = {')
for a in todo:
    if a not in [b[0] for b in bad]: print('  {0x%08x, (void *)StaticInit_%06x, "StaticInit_%06x"},' % (a, a, a))
print('  {0, 0, 0}};')
for a, n, e in bad: print('by hand: %06x %s (%s)' % (a, n, e), file=sys.stderr)
