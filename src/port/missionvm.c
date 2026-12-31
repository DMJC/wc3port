/* The mission script machine and the mission's simple lists (messages,
   flags, programs, casts) and the nav map layout loader. Ported from the
   assembly.

   VM: +0 pc (in dwords), +4 code, +8 op, +0xc arg, +0x10 / +0x14 the
   modifier words (feed0009 pairs, else -1), +0x18 accumulator, +0x1c the
   order / timer result, +0x20 stop, +0x24 the part it runs for, +0x28
   compare flags (4 greater, 2 equal, 1 less), +0x2c call depth, +0x30
   saved code, +0x70 saved pc (16 deep).
   Mission: +0x1b areas, +0x23 spots, +0x2b messages, +0x3b parts, +0x43
   scenes, +0x4f programs, +0x5c / +0x60 variables, +0x64 the next movie
   name (8). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_Read ORIG(0x00483c50, void(__thiscall *)(u8 *, void *, u32))
#define Error ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define Random_Int ORIG(0x0046fc30, s32(__cdecl *)(s32))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define FixedMul ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define PartList_FindById ORIG(0x0044f120, u8 *(__thiscall *)(u8 *, s32))
#define Part_GetCastName ORIG(0x0044ea60, const char *(__thiscall *)(u8 *))
#define Part_GetPosition ORIG(0x0044ea80, s32 *(__thiscall *)(u8 *, s32 *))
#define Part_Remove ORIG(0x0044e2e0, void(__thiscall *)(u8 *))
#define Part_Cmd44e3e0 ORIG(0x0044e3e0, void(__thiscall *)(u8 *))
#define Part_ReviveSpawn ORIG(0x0044e360, void(__thiscall *)(u8 *))
#define Part_RevivePlace ORIG(0x0044e370, void(__thiscall *)(u8 *))
#define Part_Cmd44e150 ORIG(0x0044e150, void(__thiscall *)(u8 *, u8 *, s32 *))
#define Part_Spawn ORIG(0x0044de40, void(__thiscall *)(u8 *))
#define Part_GiveOrder ORIG(0x0044e4d0, s32(__thiscall *)(u8 *, s32, s32, s32))
#define Part_JumpOut ORIG(0x0044ee40, void(__thiscall *)(u8 *))
#define Part_Place ORIG(0x0044eb20, void(__thiscall *)(u8 *))
#define AreaList_Get ORIG(0x0044f750, u8 *(__thiscall *)(u8 *, s32))
#define SceneList_FindAt ORIG(0x0044fd50, u8 *(__thiscall *)(u8 *, u8 *))
#define SpotList_GetPosition ORIG(0x0044f8a0, s32 *(__thiscall *)(u8 *, s32 *, s32))
#define Mission_GetCurrentNavPart ORIG(0x00452c20, u8 *(__thiscall *)(u8 *))
#define Mission_SetChainMovie ORIG(0x00451360, void(__thiscall *)(u8 *, const char *))
#define Mission_SwitchCamera ORIG(0x0044fee0, void(__thiscall *)(u8 *, s32))
#define Cam48cb40 ORIG(0x0048cb40, void(__thiscall *)(u8 *, s32))
#define Ship439830 ORIG(0x00439830, void(__thiscall *)(u8 *))
#define Ship4399e0 ORIG(0x004399e0, void(__thiscall *)(u8 *))

#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_Language GLOBAL(0x004a9720, s32)
#define g_FrameTicks GLOBAL(0x004ab280, s32)
#define g_DistScale GLOBAL(0x004ab124, s32)
#define g_Player GLOBAL(0x004ab3c0, s32)
#define g_ErrBuf ((char *)0x004aa2a8)
#define g_ObjectList ((u8 *)0x004b2540)
#define g_MissionTimerA GLOBAL(0x004b17c8, s32)
#define g_MissionTimerB GLOBAL(0x004b17c4, s32)
#define g_MissionExit GLOBAL(0x004a41c8, s32)
#define g_NoMovies GLOBAL(0x004a2d90, u8)
#define g_GlobalVars ((s32 *)0x004ab840)
#define TAG(a, b, c, d) ((u32)(a) | (u32)(b) << 8 | (u32)(c) << 16 | (u32)(d) << 24)
#define SKIP(f) (I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8)
#define REWIND(f) (I32(f, 0x60) = I32(f, 0x94) + 8)

/* 0044c120 / 0044c140 */
void __cdecl MissionTimerA_Clear(void) { g_MissionTimerA = 0; }
void __cdecl MissionTimerB_Clear(void) { g_MissionTimerB = 0; }

/* 0044c150: DATA (0x21), TEXT (0xf0, or the language's TEXF / TEXG),
   OBJT (OBJF / OBJG), the cockpit chunk named at +0x1c, an optional VDU */
void __thiscall NavMap_Load(u8 *ly, u8 *f) {
  if (!Iff_FindChunk(f, TAG('D', 'A', 'T', 'A'), 0)) Error((const char *)0x004a4268);
  Iff_Read(f, ly, 0x21);
  SKIP(f);
  if (!Iff_FindChunk(f, TAG('T', 'E', 'X', 'T'), 0)) Error((const char *)0x004a4238);
  if (g_Language == 2) { if (!Iff_FindChunk(f, TAG('T', 'E', 'X', 'F'), 0)) Iff_FindChunk(f, TAG('T', 'E', 'X', 'T'), 0); }
  else if (g_Language == 1) { if (!Iff_FindChunk(f, TAG('T', 'E', 'X', 'G'), 0)) Iff_FindChunk(f, TAG('T', 'E', 'X', 'T'), 0); }
  Iff_Read(f, ly + 0x21, 0xf0);
  SKIP(f);
  if (!Iff_FindChunk(f, TAG('O', 'B', 'J', 'T'), 0)) Error((const char *)0x004a4208);
  if (g_Language == 2) { if (!Iff_FindChunk(f, TAG('O', 'B', 'J', 'F'), 0)) Iff_FindChunk(f, TAG('O', 'B', 'J', 'T'), 0); }
  else if (g_Language == 1) { if (!Iff_FindChunk(f, TAG('O', 'B', 'J', 'G'), 0)) Iff_FindChunk(f, TAG('O', 'B', 'J', 'T'), 0); }
  u8 *p = Mem_Alloc(U32(f, 0x90));
  PTR(ly, 0x111) = p;
  REWIND(f);
  Iff_Read(f, p, U32(f, 0x90));
  SKIP(f);
  s32 t = (s8)ly[0x1f];
  t = (t << 8) + (s8)ly[0x1e];
  t = (t << 8) + (s8)ly[0x1d];
  t = (t << 8) + (s8)ly[0x1c];
  if (!Iff_FindChunk(f, (u32)t, 0)) Error((const char *)0x004a41dc, ly + 0x1c);
  p = Mem_Alloc(U32(f, 0x90));
  PTR(ly, 0x115) = p;
  REWIND(f);
  Iff_Read(f, p, U32(f, 0x90));
  SKIP(f);
  PTR(ly, 0x119) = 0;
  if (Iff_FindChunk(f, TAG('V', 'D', 'U', 0), 0)) {
    p = Mem_Alloc(U32(f, 0x90));
    PTR(ly, 0x119) = p;
    REWIND(f);
    Iff_Read(f, p, U32(f, 0x90));
    SKIP(f);
  }
}

/* 0044c3c0 .. 0044c480: +0 count, +4 the NUL-separated strings */
void __fastcall MessageList_Init(u8 *l) { I32(l, 4) = 0; I32(l, 0) = 0; }

void __thiscall MessageList_Load(u8 *l, u8 *f) {
  MessageList_Init(l);
  if (!I32(f, 0x90)) return;
  u8 *p = op_new(U32(f, 0x90));
  PTR(l, 4) = p;
  REWIND(f);
  Iff_Read(f, p, U32(f, 0x90));
  s32 i = 0;
  while (I32(f, 0x90) > i) {
    s32 n = I32(f, 0x90);
    while (n > i) {
      u8 c = PTR(l, 4)[i++];
      if (!c) { I32(l, 0)++; break; }
    }
  }
}

void __fastcall MessageList_Free(u8 *l) {
  if (!I32(l, 0)) return;
  op_delete(PTR(l, 4));
  I32(l, 0) = 0; I32(l, 4) = 0;
}

const char *__thiscall MessageList_Get(u8 *l, u32 k) {
  if (U32(l, 0) <= k) {
    crt_sprintf(g_ErrBuf, (const char *)0x004a4298);
    Error(g_ErrBuf);
    return 0;
  }
  const char *p = (const char *)PTR(l, 4);
  if (!k) return p;
  u32 n = 0;
  do { if (!*p) n++; p++; } while (k != n);
  return p;
}

/* 0044c4d0: an offset, from the object's position when there is one */
s32 *__thiscall PosRef_Resolve(u8 *r, s32 *out) {
  s32 t[3] = {I32(r, 4), I32(r, 8), I32(r, 0xc)};
  u8 *o = PTR(r, 0);
  if (o) { t[0] += I32(o, 0x24); t[1] += I32(o, 0x28); t[2] += I32(o, 0x2c); }
  out[0] = t[0]; out[1] = t[1]; out[2] = t[2];
  return out;
}

/* 0044c530 .. 0044c5d0: +0 count, +4 the dwords */
void __fastcall FlagList_Init(u8 *l) { I32(l, 0) = 0; }

void __thiscall FlagList_Load(u8 *l, u8 *f) {
  FlagList_Init(l);
  u32 n = U32(f, 0x90) >> 2;
  U32(l, 0) = n;
  PTR(l, 4) = n ? op_new(n << 2) : 0;
  if (!PTR(l, 4) && I32(l, 0)) { crt_sprintf(g_ErrBuf, (const char *)0x004a42bc); Error(g_ErrBuf); }
  REWIND(f);
  Iff_Read(f, PTR(l, 4), U32(f, 0x90));
}

void __fastcall FlagList_Free(u8 *l) {
  if (!I32(l, 0)) return;
  op_delete(PTR(l, 4));
  I32(l, 0) = 0;
}

/* 0044c5f0: the next op, its argument and up to two modifiers */
void __fastcall MissionVM_Fetch(u8 *vm) {
  s32 *code = (s32 *)PTR(vm, 4);
  s32 pc = I32(vm, 0);
  I32(vm, 8) = code[pc++]; I32(vm, 0) = pc;
  I32(vm, 0xc) = code[pc++]; I32(vm, 0) = pc;
  I32(vm, 0x10) = -1; I32(vm, 0x14) = -1;
  if (code[pc] == (s32)0xfeed0009) { pc++; I32(vm, 0) = pc; I32(vm, 0x10) = code[pc++]; I32(vm, 0) = pc; }
  pc = I32(vm, 0);
  if (code[pc] == (s32)0xfeed0009) { pc++; I32(vm, 0) = pc; I32(vm, 0x14) = code[pc++]; I32(vm, 0) = pc; }
}

/* 0044c650: on to just past label (feed0008) n */
s32 __thiscall MissionVM_Jump(u8 *vm, s32 n) {
  s32 *code = (s32 *)PTR(vm, 4);
  s32 pc = I32(vm, 0), found = 0;
  for (;;) {
    s32 op = code[pc];
    if (!op) break;
    s32 a = code[pc + 1];
    pc += 2;
    if (op == (s32)0xfeed0008 && a == n) found = 1;
    if (found) break;
  }
  if (found) { I32(vm, 0) = pc; return found; }
  crt_sprintf(g_ErrBuf, (const char *)0x004a42e4);
  Error(g_ErrBuf);
  return found;
}

s32 __thiscall ProgList_Get(u8 *l, s32 n);

/* 0044c6c0 */
void __thiscall MissionVM_Call(u8 *vm, s32 n) {
  if (I32(vm, 0x2c) >= 0x10) { crt_sprintf(g_ErrBuf, (const char *)0x004a430c); Error(g_ErrBuf); return; }
  s32 p = ProgList_Get(g_Mission + 0x4f, n);
  if (!p) return;
  I32(vm, 0x30 + I32(vm, 0x2c) * 4) = I32(vm, 4);
  I32(vm, 0x70 + I32(vm, 0x2c) * 4) = I32(vm, 0);
  I32(vm, 0x2c)++;
  I32(vm, 4) = p;
  I32(vm, 0) = 0;
}

/* 0044c730 */
void __fastcall MissionVM_Return(u8 *vm) {
  s32 d = I32(vm, 0x2c);
  if (!d) { I32(vm, 0x20) = 1; return; }
  I32(vm, 0x2c) = --d;
  I32(vm, 0) = I32(vm, 0x70 + d * 4);
  I32(vm, 4) = I32(vm, 0x30 + d * 4);
}

/* 0044c760: the part named by the argument, or the VM's own */
u8 *__thiscall MissionVM_GetPart(u8 *vm, s32 id) {
  if (I32(vm, 0xc) == -1) return PTR(vm, 0x24);
  return PartList_FindById(g_Mission + 0x3b, id);
}

#define VARS(m) ((s32 *)PTR(m, 0x60))
#define NV(m) I32(m, 0x5c)
#define FLAGS I32(vm, 0x28)
#define ACC I32(vm, 0x18)
#define RES I32(vm, 0x1c)
#define ARG I32(vm, 0xc)
#define PART PTR(vm, 0x24)
static void vm_cmp(u8 *vm, s32 a, s32 b) {
  FLAGS = 0;
  if (a > b) FLAGS = 4;
  if (a == b) FLAGS |= 2;
  if (a < b) FLAGS |= 1;
}
static s32 vm_order(u8 *vm, u8 *p) { return p ? Part_GiveOrder(p, I32(vm, 8), ARG, I32(vm, 0x10)) : 0; }
static void vm_flag(u8 *vm, s32 on) { if (on) FLAGS |= 2; else FLAGS &= ~2; }
/* a countdown in 24.8 ticks: RES stays 1 until it runs out */
static void vm_timer(u8 *vm, s32 *t, s32 start) {
  RES = 1;
  if (PART) t = (s32 *)(PART + 0x54);
  if (!*t) { *t = start; return; }
  *t -= g_FrameTicks;
  if (*t <= 0) { *t = 0; RES = 0; }
}

/* 0044c780: run until the program stops or yields */
void __fastcall MissionVM_Run(u8 *vm) {
  u8 *m = g_Mission;
  s32 v, i, n;
  char buf[0x40], msg[0x40];
  if (!PTR(vm, 4)) return;
  do {
    if (I32(vm, 0x20)) return;
    MissionVM_Fetch(vm);
    u32 op = (u32)I32(vm, 8) - 0xfeed0000u;
    i = ARG;
    switch (op <= 0xe4 ? op : 0xffff) {
      case 0x00: case 0x01: MissionVM_Return(vm); break;
      case 0x02: MissionVM_Call(vm, ARG); break;
      case 0x03: MissionVM_Call(vm, ACC); break;
      case 0x04: I32(vm, 0x20) = 1; I32(vm, 0x2c) = 0; break;
      case 0x05: case 0x08: case 0x14: break;
      case 0x0f: g_MissionExit = ARG; break;
      case 0x10: ACC = ARG; break;
      case 0x11: ACC = NV(m) > i ? VARS(m)[i] : 0; break;
      case 0x12: v = i < NV(m) ? VARS(m)[i] : 0; if (NV(m) > i) VARS(m)[i] = ACC; ACC = v; break;
      case 0x13: ACC = RES; break;
      case 0x15: ACC = Random_Int(ARG + 1); break;
      case 0x20: ACC += ARG; break;
      case 0x21: if (NV(m) > i) ACC += VARS(m)[i]; break;
      case 0x22: if (i < NV(m)) VARS(m)[i] = VARS(m)[i] + i; break;
      case 0x23: if (i < NV(m)) VARS(m)[i] = VARS(m)[i] + ACC; break;
      case 0x24: ACC -= ARG; break;
      case 0x25: if (NV(m) > i) ACC -= VARS(m)[i]; break;
      case 0x26: if (i < NV(m)) VARS(m)[i] = VARS(m)[i] - i; break;
      case 0x27: if (NV(m) > i) VARS(m)[i] = VARS(m)[i] - ACC; break;
      case 0x28: ACC |= ARG; break;
      case 0x29: if (NV(m) > i) ACC |= VARS(m)[i]; break;
      case 0x2a: ACC &= ARG; break;
      case 0x2b: if (NV(m) > i) ACC &= VARS(m)[i]; else ACC = 0; break;
      case 0x2c: ACC ^= ARG; break;
      case 0x2d: if (NV(m) > i) ACC ^= VARS(m)[i]; break;
      case 0x2e: ACC = ACC * ARG; break;
      case 0x2f: ACC = NV(m) > i ? VARS(m)[i] * ACC : 0; break;
      case 0x30: ACC = ARG ? ACC / ARG : 0; break;
      case 0x31: ACC = i < NV(m) && VARS(m)[i] ? ACC / VARS(m)[i] : 0; break;
      case 0x40: vm_cmp(vm, ACC, ARG); break;
      case 0x41: vm_cmp(vm, ARG, ACC); break;
      case 0x42: vm_cmp(vm, ACC, NV(m) > i ? VARS(m)[i] : 0); break;
      case 0x43: vm_cmp(vm, NV(m) > i ? VARS(m)[i] : 0, ACC); break;
      case 0x44: vm_cmp(vm, RES, ARG); break;
      case 0x45: vm_cmp(vm, NV(m) > i ? VARS(m)[i] : 0, 1); break;
      case 0x46: if (RES) MissionVM_Jump(vm, ARG); break;
      case 0x47: if (!RES) MissionVM_Jump(vm, ARG); break;
      case 0x48: if (FLAGS & 2) MissionVM_Jump(vm, ARG); break;
      case 0x49: if (!(FLAGS & 2)) MissionVM_Jump(vm, ARG); break;
      case 0x4a: if (FLAGS & 1) MissionVM_Jump(vm, ARG); break;
      case 0x4b: if (FLAGS & 4) MissionVM_Jump(vm, ARG); break;
      case 0x4c: if (FLAGS & 3) MissionVM_Jump(vm, ARG); break;
      case 0x4d: if (FLAGS & 6) MissionVM_Jump(vm, ARG); break;
      case 0x4e: MissionVM_Jump(vm, ARG); break;
      case 0x4f: MissionVM_Jump(vm, ACC); break;
      case 0x50: if (NV(m) > i) VARS(m)[i] = ACC; break;
      case 0x51: if (NV(m) > i) VARS(m)[i] = RES; break;
      case 0x52: if (NV(m) > i) VARS(m)[i] = 1; break;
      case 0x53: if (NV(m) > i) VARS(m)[i] = 0; break;
      case 0x54: if (NV(m) > i) VARS(m)[i] ^= 1; break;
      case 0x55: v = i < NV(m) ? VARS(m)[i] : 0; if (NV(m) > i) VARS(m)[i] = v + 1; break;
      case 0x56: v = i < NV(m) ? VARS(m)[i] : 0; if (i < NV(m)) VARS(m)[i] = v - 1; break;
      case 0x57: GLOBAL(0x004a41a0, u8) = 1; break;
      case 0x80: case 0x81: {
        u8 *s = SceneList_FindAt(m + 0x43, AreaList_Get(m + 0x1b, ARG));
        if (s) *s = op == 0x80;
        break;
      }
      case 0x82: FLAGS -= FLAGS & 2; if (*SceneList_FindAt(m + 0x43, AreaList_Get(m + 0x1b, ARG))) FLAGS |= 2; break;
      case 0x90: { u8 *p = MissionVM_GetPart(vm, ARG); if (p) Part_Spawn(p); break; }
      case 0x91: { u8 *p = MissionVM_GetPart(vm, ARG); if (p) Part_Remove(p); break; }
      case 0x92: vm_flag(vm, U8(MissionVM_GetPart(vm, ARG), 0x50) & 1); break;
      case 0x93: vm_flag(vm, U8(MissionVM_GetPart(vm, ARG), 0x50) & 2); break;
      case 0x94: { u8 *p = MissionVM_GetPart(vm, ARG); if (p) Part_Cmd44e3e0(p); break; }
      case 0x96: vm_flag(vm, I32(MissionVM_GetPart(vm, ARG), 0x76) != 0); break;
      case 0x97: { u8 *p = MissionVM_GetPart(vm, ARG); if (p) Part_ReviveSpawn(p); break; }
      case 0x98: {
        s32 o1[3], o2[3], a[3], b[3], *s;
        ACC = 0;
        if (!PART) break;
        s = SpotList_GetPosition(m + 0x23, o1, ARG);
        a[0] = s[0]; a[1] = s[1]; a[2] = s[2];
        s = Part_GetPosition(PART, o2);
        b[0] = s[0] - a[0]; b[1] = s[1] - a[1]; b[2] = s[2] - a[2];
        ACC = FixedMul(Vec3_ApproxLength(b[0], b[1], b[2]), g_DistScale) >> 8;
        break;
      }
      case 0x99: {
        u8 *p = MissionVM_GetPart(vm, ARG);
        if (p) {
          u8 *q = MissionVM_GetPart(vm, I32(vm, 0x10));
          if (I32(q, 0x76)) {
            s32 o[3], l[3], *s = SpotList_GetPosition(m + 0x23, o, I32(vm, 0x14));
            l[0] = s[0]; l[1] = s[1]; l[2] = s[2];
            Part_Cmd44e150(p, q, l);
          }
        }
        p = MissionVM_GetPart(vm, ARG);
        if (p) Part_Spawn(p);
        break;
      }
      case 0x9a: { u8 *p = MissionVM_GetPart(vm, ARG); if (p) Part_RevivePlace(p); break; }
      case 0x9b: case 0x95: {
        if (op == 0x9b) {
          u8 *o = PTR(MissionVM_GetPart(vm, ARG), 0x76);
          if (o && (U8(o, 0x1c) & 0x7f) == 0x5e) vm_flag(vm, U8(o, 0xc5));
        }
        ACC = 0;
        u8 *p = MissionVM_GetPart(vm, ARG);
        if (!p || !PART) break;
        s32 o1[3], o2[3], a[3], *s = Part_GetPosition(p, o1);
        a[0] = s[0]; a[1] = s[1]; a[2] = s[2];
        s = Part_GetPosition(PART, o2);
        a[0] -= s[0]; a[1] -= s[1]; a[2] -= s[2];
        ACC = FixedMul(Vec3_ApproxLength(a[0], a[1], a[2]), g_DistScale) >> 8;
        break;
      }
      case 0x9c: case 0x9e: {
        u8 *p = MissionVM_GetPart(vm, ARG), *o = PTR(p, 0x76);
        if (o) { v = op == 0x9c ? -1 : 1; I32(o, 0x70) = v; I32(p, 0x3c) = v; }
        break;
      }
      case 0x9d: {
        u8 *p = MissionVM_GetPart(vm, ARG), *o = PTR(p, 0x76);
        if (o) { I32(o, 0x70) = 0; I32(p, 0x3c) = 0; }
        u8 *c = Mission_GetCurrentNavPart(g_Mission);
        if (!c || !(o = PTR(c, 0x76))) break;
        u8 *sh = PTR(o, 0x94);
        if (I32(PTR(sh, 0x7ac), 0x70)) break;
        Cam48cb40(sh + 0x7ac, 0);
        U8(sh, 0x7c0) = 0;
        Ship439830(sh);
        Ship4399e0(sh);
        break;
      }
      case 0xa0: vm_timer(vm, &g_MissionTimerA, ARG << 8); break;
      case 0xa1: case 0xa2: case 0xa4: case 0xa5: case 0xa6: case 0xa7: case 0xa8: case 0xa9: case 0xaa: case 0xab:
      case 0xac: case 0xad: case 0xb4: case 0xb5: case 0xbf:
        RES = vm_order(vm, PART);
        break;
      case 0xa3: Part_JumpOut(MissionVM_GetPart(vm, ARG)); break;
      case 0xae: Part_Place(MissionVM_GetPart(vm, ARG)); break;
      case 0xaf: RES = GLOBAL(0x004a419c, u8); break;
      case 0xb0: RES = GLOBAL(0x004a4198, u8); break;
      case 0xb3:
        if (!PART) { RES = 0; break; }
        I32(PART, 0x40) = ARG;
        RES = vm_order(vm, PART);
        break;
      case 0xb6: case 0xb7: case 0xb8: case 0xb9: {
        u8 *p = MissionVM_GetPart(vm, ARG);
        if (!p) break;
        if (op == 0xb6) U32(p, 0x50) |= 0x10;
        else if (op == 0xb7) U32(p, 0x50) &= ~0x10u;
        else if (op == 0xb8) U32(p, 0x50) |= 0x20;
        else U32(p, 0x50) &= ~0x20u;
        break;
      }
      case 0xbe: {
        u8 *p = MissionVM_GetPart(vm, ARG);
        RES = p && !(U32(p, 0x50) & 2) ? vm_order(vm, p) : 0;
        break;
      }
      case 0xc0: GLOBAL(0x004a3580, s32) = ARG; break;
      case 0xc1: GLOBAL(0x004a3584, s32) = ARG; break;
      case 0xc2: GLOBAL(0x004a3588, s32) = ARG; break;
      case 0xc3: ACC = g_GlobalVars[ARG]; break;
      case 0xc4: g_GlobalVars[ARG] = ACC; break;
      case 0xc5: if (!g_NoMovies) Mission_SetChainMovie(g_Mission, MessageList_Get(g_Mission + 0x2b, (u32)ARG)); break;
      case 0xc6: case 0xc8: {
        const char *s = MessageList_Get(g_Mission + 0x2b, (u32)ARG);
        u8 *d = g_Mission + 0x64;
        crt_strncpy((char *)d, s, 8);
        d[8] = 0;
        if (op == 0xc8) GLOBAL(0x004a41d0, u8) = 1;
        break;
      }
      case 0xc7: if (!g_NoMovies) g_MissionExit = 9; break;
      case 0xd0: Mission_SwitchCamera(m, ARG); break;
      case 0xd1: {
        s32 *t = &g_MissionTimerB;
        RES = 1;
        if (PART) t = (s32 *)(PART + 0x54);
        if (!*t) { u8 *mm = g_Mission; *t = NV(mm) > i ? VARS(mm)[i] << 8 : 0; break; }
        *t -= g_FrameTicks;
        if (*t <= 0) { *t = 0; RES = 0; }
        break;
      }
      case 0xe0: U8(g_Mission, 0x1a) = (u8)ARG; break;
      case 0xe1: { u8 *p = MissionVM_GetPart(vm, ARG); if (p) U32(p, 0x50) |= 0x40; break; }
      case 0xe2: {
        u8 *p = MissionVM_GetPart(vm, ARG);
        if (!p) break;
        u8 *o = PTR(p, 0x76), *d = PTR(o, 0xa4);
        v = I32(o, 0xd0) != (s32)0xbeef0003 ? (I32(d, 0x40) << 8) / I32(d, 0x3c) : (I32(d, 0x24) << 8) / I32(d, 0x20);
        ACC = (v * 100) >> 8;
        break;
      }
      case 0xe3: {
        u8 *p = MissionVM_GetPart(vm, ARG);
        if (!p) break;
        s32 s = (I32(vm, 0x10) << 8) / 100;
        u8 *o = PTR(p, 0x76), *d = PTR(o, 0xa4);
        if (I32(o, 0xd0) != (s32)0xbeef0003) I32(d, 0x40) = (I32(d, 0x3c) * s) >> 8;
        else I32(d, 0x24) = (I32(d, 0x20) * s) >> 8;
        break;
      }
      case 0xe4: {
        s32 o1[3], a[3], *s = SpotList_GetPosition(m + 0x23, o1, ARG);
        a[0] = s[0]; a[1] = s[1]; a[2] = s[2];
        n = 0;
        u8 *it = 0, *P32 cur;
        for (;;) {
          cur = it;
          if (it && PTR(it, 0x10)) it = PTR(it, 0x10);
          else it = ObjectList_Next(g_ObjectList, &cur);
          if (!it) break;
          if (!VT(it, 0xc, s32(__fastcall *)(u8 *))(it)) continue;
          if (VT(it, 0x1c, s32(__fastcall *)(u8 *))(it) != 0x32) continue;
          if (I32(it, 0xa4) != 0x12 || I32(it, 0x74) != g_Player) continue;
          if ((Vec3_ApproxLength(I32(it, 0x28) - a[0], I32(it, 0x2c) - a[1], I32(it, 0x30) - a[2]) & ~0xff) > 0x4e2000) continue;
          n++;
        }
        ACC = n;
        break;
      }
      default: {
        if (PART) crt_sprintf(buf, (const char *)0x004a4334, Part_GetCastName(PART));
        else buf[0] = 0;   /* (the original appends to whatever the buffer held) */
        crt_sprintf(msg, (const char *)0x004a4320, I32(vm, 8), ARG);
        char *e = buf;
        while (*e) e++;
        for (const char *s = msg; (*e++ = *s++) != 0;) {}
        Error(buf);
        break;
      }
    }
  } while (PTR(vm, 4));
}

/* 0044da90 .. 0044db50: +0 count, +4 code, +8 owner */
void __fastcall ProgList_Clear(u8 *l) { I32(l, 8) = 0; I32(l, 0) = 0; }
void __thiscall ProgList_Init(u8 *l, s32 owner) { ProgList_Clear(l); I32(l, 8) = owner; }

void __thiscall ProgList_Load(u8 *l, s32 owner, u8 *f) {
  ProgList_Init(l, owner);
  u8 *p = Mem_Alloc(U32(f, 0x90));
  PTR(l, 4) = p;
  REWIND(f);
  Iff_Read(f, p, U32(f, 0x90));
  s32 *c = (s32 *)PTR(l, 4);
  for (u32 n = U32(f, 0x90) >> 3; n; n--, c += 2)
    if (*c == (s32)0xfeed0000) I32(l, 0)++;
}

void __fastcall ProgList_Free(u8 *l) {
  if (!I32(l, 0)) return;
  Mem_Free(PTR(l, 4));
  I32(l, 0) = 0;
}

/* program n: just past the n-th end marker */
s32 __thiscall ProgList_Get(u8 *l, s32 n) {
  if (n == -1) return 0;
  if (I32(l, 0) <= n) { crt_sprintf(g_ErrBuf, (const char *)0x004a4340); Error(g_ErrBuf); return 0; }
  s32 *c = (s32 *)PTR(l, 4);
  if (!n) return (s32)c;
  s32 k = 0;
  do { if (*c == (s32)0xfeed0000) k++; c += 2; } while (k != n);
  return (s32)c;
}

/* 0044dbb0 */
void __stdcall MissionVM_RunProgram(s32 prog, u8 *part) {
  if (!prog) return;
  u32 vm[0x2c];
  for (int k = 0; k < 0x2c; k++) vm[k] = 0;
  vm[0] = 0; vm[1] = (u32)prog; vm[9] = (u32)part;
  MissionVM_Run((u8 *)vm);
}

/* 0044dc00 / 0044dc80: +0 count, +4 the 13-byte cast names */
void __thiscall CastList_Load(u8 *l, u8 *f) {
  I32(l, 0) = 0; I32(l, 4) = 0;
  u32 n = U32(f, 0x90) / 13;
  U32(l, 0) = n;
  PTR(l, 4) = op_new(n * 13);
  if (!PTR(l, 4)) { crt_sprintf(g_ErrBuf, (const char *)0x004a4364); Error(g_ErrBuf); }
  REWIND(f);
  Iff_Read(f, PTR(l, 4), U32(f, 0x90));
}

void __fastcall CastList_Clear(u8 *l) {
  if (!PTR(l, 4) || !I32(l, 0)) return;
  op_delete(PTR(l, 4));
  I32(l, 0) = 0; I32(l, 4) = 0;
}

const Hook missionvm_hooks[] = {
  {0x0044c120, (void *)MissionTimerA_Clear, "MissionTimerA_Clear"}, {0x0044c140, (void *)MissionTimerB_Clear, "MissionTimerB_Clear"},
  {0x0044c150, (void *)NavMap_Load, "NavMap_Load"}, {0x0044c3c0, (void *)MessageList_Init, "MessageList_Init"},
  {0x0044c3d0, (void *)MessageList_Load, "MessageList_Load"}, {0x0044c450, (void *)MessageList_Free, "MessageList_Free"},
  {0x0044c480, (void *)MessageList_Get, "MessageList_Get"}, {0x0044c4d0, (void *)PosRef_Resolve, "PosRef_Resolve"},
  {0x0044c530, (void *)FlagList_Init, "FlagList_Init"}, {0x0044c540, (void *)FlagList_Load, "FlagList_Load"},
  {0x0044c5d0, (void *)FlagList_Free, "FlagList_Free"}, {0x0044c5f0, (void *)MissionVM_Fetch, "MissionVM_Fetch"},
  {0x0044c650, (void *)MissionVM_Jump, "MissionVM_Jump"}, {0x0044c6c0, (void *)MissionVM_Call, "MissionVM_Call"},
  {0x0044c730, (void *)MissionVM_Return, "MissionVM_Return"}, {0x0044c760, (void *)MissionVM_GetPart, "MissionVM_GetPart"},
  {0x0044c780, (void *)MissionVM_Run, "MissionVM_Run"}, {0x0044da90, (void *)ProgList_Clear, "ProgList_Clear"},
  {0x0044daa0, (void *)ProgList_Init, "ProgList_Init"}, {0x0044dac0, (void *)ProgList_Load, "ProgList_Load"},
  {0x0044db30, (void *)ProgList_Free, "ProgList_Free"}, {0x0044db50, (void *)ProgList_Get, "ProgList_Get"},
  {0x0044dbb0, (void *)MissionVM_RunProgram, "MissionVM_RunProgram"}, {0x0044dc00, (void *)CastList_Load, "CastList_Load"},
  {0x0044dc80, (void *)CastList_Clear, "CastList_Clear"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: random forward-only programs (labels, calls into call-free
   sub-programs, a zero terminator) over a random mission, and the list
   loaders over a stub IFF; callees are stubs that fold their arguments */
static u8 g_mv_ar[0x1a00];
enum { MV_VM = 0, MV_MIS = 0x100, MV_VARS = 0x180, MV_SCENE = 0x1c0, MV_CODE = 0x200 /* 0x300 */, MV_PROG = 0x500 /* 0x300 */,
  MV_PART = 0x800 /* 4 x 0x80 */, MV_OBJ = 0xa00 /* 4 x 0xe0 */, MV_DMG = 0xd80 /* 4 x 0x48 */, MV_SHIPX = 0xea0, MV_CAM = 0xec0,
  MV_STR = 0xf40 /* 0x100 */, MV_LOBJ = 0x1040 /* 4 x 0xe0 */, MV_IFF = 0x13c0, MV_LY = 0x1460 /* 0x120 */, MV_LIST = 0x1580,
  MV_HEAP = 0x15a0 /* 0x400 */, MV_REF = 0x19a0 };
static void *g_mv_ovt[8];
static u32 g_mv_k, g_mv_n, g_mv_seen, g_mv_heap, g_mv_nx, g_mv_sp, g_mv_scene0;
#define MB(o) (g_mv_ar + (o))
static u32 mvh(u32 k) { u32 x = g_mv_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 mvs(s32 lo, s32 hi) { return lo + (s32)(mvh(g_mv_n++) % (u32)(hi - lo + 1)); }
static s32 mvr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void mv_fold(u32 v) { if (v - (g_mv_sp - 0x10000) < 0x20000) v = 0x57ac0000; g_mv_seen = g_mv_seen * 31 + v; }
static void mv_folds(const char *s) { if (!s) { mv_fold(0); return; } for (int i = 0; i < 40 && s[i]; i++) mv_fold((u8)s[i]); }
static s32 mv_ret(void) { return (s32)mvh(0x1000 + g_mv_n++); }
static s32 mv_t0(u32 ecx, const u32 *a) { mv_fold(ecx); return mv_ret(); }
static s32 mv_t1(u32 ecx, const u32 *a) { mv_fold(ecx); mv_fold(a[0]); return mv_ret(); }
static s32 mv_t3(u32 ecx, const u32 *a) { mv_fold(ecx); mv_fold(a[0]); mv_fold(a[1]); mv_fold(a[2]); return mvs(0, 1); }
static s32 mv_c1(u32 ecx, const u32 *a) { mv_fold(a[0]); return mv_ret(); }
static s32 mv_alloc(u32 ecx, const u32 *a) {
  mv_fold(a[0]);
  u32 n = (a[0] + 15) & ~15u;
  if (n > 0x100 || g_mv_heap + n > 0x400) return 0;
  u8 *p = MB(MV_HEAP) + g_mv_heap;
  g_mv_heap += n;
  return (s32)p;
}
static s32 mv_find(u32 ecx, const u32 *a) {
  mv_fold(ecx); mv_fold(a[0]); mv_fold(a[1]);
  I32(ecx, 0x90) = mvs(0, 0x40); I32(ecx, 0x94) = mvs(0, 0x1000);
  return mvs(0, 5) != 0;
}
static s32 mv_read(u32 ecx, const u32 *a) {
  mv_fold(ecx); mv_fold(a[0]); mv_fold(a[1]);
  u8 *b = (u8 *)a[0];
  for (u32 i = 0; i < a[1]; i += 4) {
    s32 k = mvs(0, 5);
    u32 w = k == 0 ? 0xfeed0000u : k == 1 ? 0 : k == 2 ? (u32)mvs(0x41, 0x5a) : mvh(0x3000 + i);
    for (u32 j = 0; j < 4 && i + j < a[1]; j++) b[i + j] = (u8)(w >> (8 * j));
  }
  return 0;
}
/* the arguments the callers pass (the game's own calls give "%d" none) */
static int mv_fmt_args(const char *f) { return f == (const char *)0x004a4320 ? 2 : f == (const char *)0x004a4334 || f == (const char *)0x004a41dc ? 1 : 0; }
static s32 mv_error(u32 ecx, const u32 *a) { mv_folds((const char *)a[0]); for (int i = 1; i <= mv_fmt_args((const char *)a[0]); i++) mv_fold(a[i]); return 0; }
static s32 mv_sprintf(u32 ecx, const u32 *a) {
  u32 x = 0x2545;
  mv_folds((const char *)a[1]);
  for (int i = 2; i < 2 + mv_fmt_args((const char *)a[1]); i++) { mv_fold(a[i]); x = x * 33 + a[i]; }
  char *b = (char *)a[0];
  for (int i = 0; i < 8; i++) b[i] = (char)('a' + ((x >> (i * 4)) & 15));
  b[8] = 0;
  return 8;
}
static s32 mv_strncpy(u32 ecx, const u32 *a) {
  char *d = (char *)a[0]; const char *s = (const char *)a[1];
  mv_fold(a[2]); mv_folds(s);
  u32 i = 0;
  for (; i < a[2] && s[i]; i++) d[i] = s[i];
  for (; i < a[2]; i++) d[i] = 0;
  return (s32)a[0];
}
static s32 mv_rand(u32 ecx, const u32 *a) { mv_fold(a[0]); return mvs(0, 1000); }
static s32 mv_len(u32 ecx, const u32 *a) { mv_fold(a[0]); mv_fold(a[1]); mv_fold(a[2]); return (s32)((a[0] ^ a[1] * 3 ^ a[2] * 5) & 0x7ffffff); }
static s32 mv_fm(u32 ecx, const u32 *a) { mv_fold(a[0]); mv_fold(a[1]); return (s32)(((long long)(s32)a[0] * (s32)a[1]) >> 16); }
static s32 mv_next(u32 ecx, const u32 *a) {
  if (g_mv_nx++ >= 5 || !mvs(0, 5)) return 0;
  u8 *o = MB(MV_LOBJ) + 0xe0 * mvs(0, 3);
  *(u8 *P32 *)a[0] = o;
  return (s32)o;
}
static s32 mv_byid(u32 ecx, const u32 *a) { mv_fold(ecx); mv_fold(a[0]); return (s32)a[0] >= 100 ? 0 : (s32)(MB(MV_PART) + 0x80 * (a[0] & 3)); }
static s32 mv_cast(u32 ecx, const u32 *a) { mv_fold(ecx); return (s32)(MB(MV_STR) + (ecx & 0x1f)); }
static s32 mv_pos(u32 ecx, const u32 *a) { s32 *o = (s32 *)a[0]; mv_fold(ecx); mv_fold(a[0]); mv_fold(a[1]); for (int k = 0; k < 3; k++) o[k] = mvs(-0x100000, 0x100000); return (s32)a[0]; }
static s32 mv_pos2(u32 ecx, const u32 *a) { s32 *o = (s32 *)a[0]; mv_fold(ecx); mv_fold(a[0]); for (int k = 0; k < 3; k++) o[k] = mvs(-0x100000, 0x100000); return (s32)a[0]; }
static s32 mv_cmd2(u32 ecx, const u32 *a) { s32 *v = (s32 *)a[1]; mv_fold(ecx); mv_fold(a[0]); mv_fold(a[1]); for (int k = 0; k < 3; k++) mv_fold((u32)v[k]); return 0; }
static s32 mv_area(u32 ecx, const u32 *a) { mv_fold(ecx); mv_fold(a[0]); return (s32)(0x00ad0000 + (a[0] & 0xff) * 0x10); }
static s32 mv_scene(u32 ecx, const u32 *a) { mv_fold(ecx); mv_fold(a[0]); return g_mv_scene0 && !mvs(0, 3) ? 0 : (s32)(MB(MV_SCENE) + mvs(0, 7)); }
static s32 mv_navpart(u32 ecx, const u32 *a) { mv_fold(ecx); return mvs(0, 3) ? (s32)(MB(MV_PART) + 0x80 * mvs(0, 3)) : 0; }
static s32 mv_movie(u32 ecx, const u32 *a) { mv_fold(ecx); mv_folds((const char *)a[0]); return 0; }
static s32 mv_valid(u32 ecx, const u32 *a) { return I32(ecx, 0xd8); }
static s32 mv_class(u32 ecx, const u32 *a) { return I32(ecx, 0xdc); }
/* a program of n ops; calls only when sub is 0 */
static s32 *mv_gen(s32 *p, int n, int sub, int haspart, int nprog, int nmsg, int nv) {
  static const u8 ops[] = {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x0f, 0x10, 0x11, 0x12, 0x13, 0x15, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25, 0x26,
    0x27, 0x28, 0x29, 0x2a, 0x2b, 0x2c, 0x2d, 0x2e, 0x2f, 0x30, 0x31, 0x40, 0x41, 0x42, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4a,
    0x4b, 0x4c, 0x4d, 0x4e, 0x4f, 0x50, 0x51, 0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x80, 0x81, 0x82, 0x90, 0x91, 0x92, 0x93, 0x94, 0x95,
    0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b, 0x9c, 0x9d, 0x9e, 0xa0, 0xa1, 0xa3, 0xa5, 0xa9, 0xab, 0xae, 0xaf, 0xb0, 0xb3, 0xb5, 0xb6, 0xb7,
    0xb8, 0xb9, 0xbe, 0xbf, 0xc0, 0xc1, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xd0, 0xd1, 0xe0, 0xe1, 0xe2, 0xe3, 0xe4, 0x06, 0x60};
  for (int k = 0; k < n; k++) {
    if (!mvr(0, 5)) { *p++ = (s32)0xfeed0008; *p++ = mvr(0, 3); }   /* a label */
    u32 op;
    for (;;) {
      op = ops[mvr(0, sizeof ops - 1)];
      if (sub && (op == 2 || op == 3)) continue;
      if (!haspart && (op == 0x06 || op == 0x60)) continue;
      if (op <= 1 && mvr(0, 3)) continue;   /* (mostly run on) */
      break;
    }
    s32 a;
    if (op >= 0x46 && op <= 0x4f) a = mvr(0, 3);
    else if (op == 2 || op == 3) a = mvr(-1, nprog + 1);
    else if (op == 0xc3 || op == 0xc4) a = mvr(0, 15);
    else if (op == 0xc5 || op == 0xc6 || op == 0xc8) a = mvr(0, nmsg - 1);
    else if (op == 0x92 || op == 0x93 || op == 0x96 || op == 0x9b || op == 0x9c || op == 0x9d || op == 0x9e || op == 0xa3 || op == 0xae)
      a = haspart && !mvr(0, 3) ? -1 : mvr(0, 3);
    else if (op == 0xe2 || op == 0xe3) a = haspart && !mvr(0, 3) ? -1 : mvr(0, 3) ? mvr(0, 2) : 100;
    else if (op >= 0x90 && op <= 0xe4) a = !mvr(0, 3) ? -1 : mvr(0, 4) ? mvr(0, 3) : 100;
    else if (op == 0x0f || op == 0x10 || op == 0x15 || op == 0x20 || op == 0x24 || op == 0x28 || op == 0x2a || op == 0x2c || op == 0x2e || op == 0x30)
      a = mvr(0, 2) ? mvr(-1, nv + 1) : mvr(-0x10000, 0x10000);
    else a = mvr(0, 2) ? mvr(-1, nv + 1) : mvr(-7, 0x1f);   /* (unchecked below 0: stay clear of the mission at 0x100..0x164) */
    if (op == 0xe2 || op == 0xe3 || op == 0x92 || op == 0x93 || op == 0x96 || op == 0x9b || op == 0x9c || op == 0x9d || op == 0x9e || op == 0xa3 || op == 0xae)
      if (a == -1 && !haspart) a = 0;
    if (op == 3) { *p++ = (s32)0xfeed0010; *p++ = mvr(-1, nprog + 1); }   /* (a negative index other than -1 makes the original scan forever) */
    *p++ = (s32)(0xfeed0000u + op); *p++ = a;
    for (int j = !mvr(0, 2) ? mvr(1, 2) : 0; j > 0; j--) { *p++ = (s32)0xfeed0009; *p++ = op == 0x99 ? mvr(0, 3) : mvr(-1, 200); }
  }
  *p++ = (s32)0xfeed0000; *p++ = 0;
  return p;
}
static int t_missionvm(void) {
  static TraceDef defs[] = {
    {0x491080, 1, 0, 1, 0, 0, mv_alloc}, {0x490810, 1, 0, 1, 0, 0, mv_c1}, {0x480b0b, 1, 0, 1, 0, 0, mv_alloc}, {0x480c92, 1, 0, 1, 0, 0, mv_c1},
    {0x483830, 2, 1, 0, 0, 0, mv_find}, {0x483c50, 2, 1, 0, 0, 0, mv_read}, {0x4702b0, 1, 0, 1, 0, 0, mv_error}, {0x490820, 2, 0, 1, 0, 0, mv_sprintf},
    {0x490b20, 3, 0, 1, 0, 0, mv_strncpy}, {0x46fc30, 1, 0, 1, 0, 0, mv_rand}, {0x46f320, 3, 0, 1, 0, 0, mv_len}, {0x46eacf, 2, 0, 1, 0, 0, mv_fm},
    {0x486a40, 1, 1, 0, 0, 0, mv_next}, {0x44f120, 1, 1, 0, 0, 0, mv_byid}, {0x44ea60, 0, 1, 0, 0, 0, mv_cast}, {0x44ea80, 1, 1, 0, 0, 0, mv_pos2},
    {0x44e2e0, 0, 1, 0, 0, 0, mv_t0}, {0x44e3e0, 0, 1, 0, 0, 0, mv_t0}, {0x44e360, 0, 1, 0, 0, 0, mv_t0}, {0x44e370, 0, 1, 0, 0, 0, mv_t0},
    {0x44e150, 2, 1, 0, 0, 0, mv_cmd2}, {0x44de40, 0, 1, 0, 0, 0, mv_t0}, {0x44e4d0, 3, 1, 0, 0, 0, mv_t3}, {0x44ee40, 0, 1, 0, 0, 0, mv_t0},
    {0x44eb20, 0, 1, 0, 0, 0, mv_t0}, {0x44f750, 1, 1, 0, 0, 0, mv_area}, {0x44fd50, 1, 1, 0, 0, 0, mv_scene}, {0x44f8a0, 2, 1, 0, 0, 0, mv_pos},
    {0x452c20, 0, 1, 0, 0, 0, mv_navpart}, {0x451360, 1, 1, 0, 0, 0, mv_movie}, {0x44fee0, 1, 1, 0, 0, 0, mv_t1}, {0x48cb40, 1, 1, 0, 0, 0, mv_t1},
    {0x439830, 0, 1, 0, 0, 0, mv_t0}, {0x4399e0, 0, 1, 0, 0, 0, mv_t0},
    {0, 0, 1, 0, 0, 0, mv_valid}, {0, 0, 1, 0, 0, 0, mv_class},   /* 34 / 35: object vt +0xc / +0x1c */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x4a2d90, 4}, {0x4a3580, 0xc}, {0x4a4198, 4}, {0x4a419c, 4}, {0x4a41a0, 4}, {0x4a41ac, 4}, {0x4a41c8, 4},
    {0x4a41d0, 4}, {0x4a9720, 4}, {0x4aa2a8, 0x40}, {0x4ab124, 4}, {0x4ab280, 4}, {0x4ab3c0, 4}, {0x4ab840, 0x40}, {0x4b17c4, 8}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0xf8 };
  static u8 save[sizeof g_mv_ar], mout[2][sizeof g_mv_ar], gsave[NG], gin[NG], gout[2][NG];
  #define MVG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *g = (u8 *)rg[r][0] + i; body; } }
  MVG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof missionvm_hooks / sizeof missionvm_hooks[0] - 1 };
  for (int it = 0; it < 20000; it++) {
    const Hook *hk = &missionvm_hooks[it % NH];
    u32 x = hk->addr, h[2];
    int run = x == 0x0044c780 || x == 0x0044dbb0 || (it / NH) % 4 == 0;   /* (runs get extra steps below) */
    if (it % NH == 0 && (it / NH) % 2) { hk = &missionvm_hooks[16]; x = hk->addr; }   /* MissionVM_Run twice as often */
    (void)run;
    rng_fill(g_mv_ar, sizeof g_mv_ar);
    for (int i = 0; i < 8; i++) g_mv_ovt[i] = 0;
    g_mv_ovt[3] = g_trace_thunks[34]; g_mv_ovt[7] = g_trace_thunks[35];
    u8 *vm = MB(MV_VM), *m = MB(MV_MIS);
    /* the mission */
    s32 nv = mvr(0, 14), nprog = mvr(0, 3), nmsg = mvr(1, 8), haspart = mvr(0, 3) != 0;
    I32(m, 0x5c) = nv; PTR(m, 0x60) = MB(MV_VARS);
    for (int k = 0; k < 16; k++) I32(MB(MV_VARS), 4 * k) = mvr(0, 3) ? mvr(-5, 20) : mvr(-0x10000, 0x10000);
    /* messages: nmsg strings */
    { u8 *s = MB(MV_STR); for (int k = 0; k < nmsg; k++) { int l = mvr(0, 12); for (int j = 0; j < l; j++) *s++ = (u8)mvr(0x41, 0x5a); *s++ = 0; } }
    I32(m, 0x2b) = nmsg; PTR(m, 0x2f) = MB(MV_STR);
    /* the sub-programs and the program list */
    { s32 *p = (s32 *)MB(MV_PROG); for (int k = 0; k < nprog; k++) p = mv_gen(p, mvr(0, 6), 1, haspart, nprog, nmsg, nv); *p++ = 0; *p++ = 0; }
    I32(m, 0x4f) = nprog; PTR(m, 0x53) = MB(MV_PROG);
    /* the main program */
    { s32 *p = mv_gen((s32 *)MB(MV_CODE), mvr(0, 20), 0, haspart, nprog, nmsg, nv); *p++ = 0; *p++ = 0; }
    g_mv_scene0 = 1;
    for (s32 *p = (s32 *)MB(MV_CODE); *p; p += 2) if (*p == (s32)0xfeed0082) g_mv_scene0 = 0;
    for (s32 *p = (s32 *)MB(MV_PROG); *p; p += 2) if (*p == (s32)0xfeed0082) g_mv_scene0 = 0;
    /* parts, their objects and damage */
    for (int k = 0; k < 4; k++) {
      u8 *pt = MB(MV_PART) + 0x80 * k, *o = MB(MV_OBJ) + 0xe0 * k, *d = MB(MV_DMG) + 0x48 * k;
      PTR(pt, 0x76) = k < 3 || mvr(0, 1) ? o : 0; I32(pt, 0x54) = mvr(0, 1) ? 0 : mvr(-0x100, 0x800); U32(pt, 0x50) = (u32)mvr(0, 0x7f);
      U8(o, 0x1c) = (u8)(mvr(0, 1) ? 0x5e : mvr(0, 1) ? 0xde : 0x13); U8(o, 0xc5) = (u8)mvr(0, 1);
      I32(o, 0xd0) = mvr(0, 1) ? (s32)0xbeef0003 : 2; PTR(o, 0xa4) = d; PTR(o, 0x94) = MB(MV_SHIPX) - 0x7ac;
      I32(d, 0x20) = mvr(1, 0x4000); I32(d, 0x3c) = mvr(1, 0x4000); I32(d, 0x24) = mvr(0, 0x4000); I32(d, 0x40) = mvr(0, 0x4000);
    }
    if (!haspart) PTR(MB(MV_PART) + 0x180, 0x76) = MB(MV_OBJ) + 0x2a0;
    PTR(MB(MV_SHIPX), 0) = MB(MV_CAM); I32(MB(MV_CAM), 0x70) = mvr(0, 1);
    for (int k = 0; k < 4; k++) {
      u8 *o = MB(MV_LOBJ) + 0xe0 * k;
      PTR(o, 0) = (u8 *)g_mv_ovt; PTR(o, 0x10) = k < 3 && !mvr(0, 2) ? o + 0xe0 : 0;
      I32(o, 0xd8) = mvr(0, 3) != 0; I32(o, 0xdc) = mvr(0, 2) ? 0x32 : 0x28; I32(o, 0xa4) = mvr(0, 2) ? 0x12 : 3;
      I32(o, 0x74) = mvr(0, 2) ? 0x1234 : 0;
    }
    /* the VM */
    I32(vm, 0) = 0; PTR(vm, 4) = mvr(0, 15) || x != 0x0044c780 ? MB(MV_CODE) : 0; I32(vm, 0x20) = !mvr(0, 15); I32(vm, 0x2c) = mvr(0, 3) ? 0 : mvr(1, 16);
    for (int k = 0; k < 16; k++) { PTR(vm, 0x30 + 4 * k) = mvr(0, 1) || !nprog ? MB(MV_CODE) : MB(MV_PROG); I32(vm, 0x70 + 4 * k) = 0; }   /* (returns land on a program start) */
    PTR(vm, 0x24) = haspart ? MB(MV_PART) + 0x80 * mvr(0, 2) : 0;
    I32(vm, 0x18) = mvr(-100, 100); I32(vm, 0x1c) = mvr(0, 1); I32(vm, 0x28) = mvr(0, 7); I32(vm, 0xc) = mvr(0, 3) ? mvr(-1, 4) : mvr(0, 1) ? 100 : mvr(-3, -2);
    /* the list, the IFF and the position ref */
    u8 *l = MB(MV_LIST), *f = MB(MV_IFF);
    I32(f, 0x90) = x == 0x0044c540 ? 4 * mvr(0, 16) : mvr(0, 0x40); I32(f, 0x94) = mvr(0, 0x1000);
    if (x == 0x0044db50) { I32(l, 0) = nprog + mvr(-1, 1); PTR(l, 4) = MB(MV_PROG); }
    else if (x == 0x0044c480) { I32(l, 0) = nmsg - mvr(0, 1); PTR(l, 4) = MB(MV_STR); }
    else { I32(l, 0) = mvr(0, 3) ? mvr(1, 4) : 0; PTR(l, 4) = MB(MV_HEAP) + 0x300; }
    PTR(MB(MV_REF), 0) = mvr(0, 1) ? MB(MV_OBJ) : 0;
    /* globals */
    MVG(*g = (u8)rng_next());
    GLOBAL(0x4a2d90, u8) = (u8)mvr(0, 1); GLOBAL(0x4a41ac, u8 *P32) = m; GLOBAL(0x4a9720, s32) = mvr(0, 2); GLOBAL(0x4ab3c0, s32) = 0x1234;
    GLOBAL(0x4ab124, s32) = mvr(0x100, 0x20000); GLOBAL(0x4ab280, s32) = mvr(0, 0x200);
    GLOBAL(0x4b17c4, s32) = mvr(0, 1) ? 0 : mvr(-0x100, 0x800); GLOBAL(0x4b17c8, s32) = mvr(0, 1) ? 0 : mvr(-0x100, 0x800);
    if (!mvr(0, 3)) {   /* a countdown that runs out exactly this frame */
      s32 tk = GLOBAL(0x4ab280, s32);
      if (mvr(0, 1)) GLOBAL(0x4b17c4, s32) = tk; else GLOBAL(0x4b17c8, s32) = tk;
      for (int k = 0; k < 4; k++) if (!mvr(0, 2)) I32(MB(MV_PART) + 0x80 * k, 0x54) = tk;
    }
    MVG(gin[o] = *g);
    u32 seed = rng_next();
    s32 a1 = mvr(0, 3) ? mvr(-1, 9) : (s32)(rng_next() >> 1), a2 = mvr(-1, 4), rp = mvr(0, 7) ? (s32)MB(MV_CODE) : 0;
    for (u32 i = 0; i < sizeof g_mv_ar; i++) save[i] = g_mv_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_mv_ar; i++) g_mv_ar[i] = save[i];
      MVG(*g = gin[o]);
      u32 here; g_mv_sp = (u32)&here;
      g_mv_seen = 0; g_mv_k = seed; g_mv_n = 0; g_mv_heap = 0; g_mv_nx = 0;
      void *fn = s ? hk->fn : (void *)x;
      s32 out[3] = {0, 0, 0};
      trace_begin(defs, ND);
      switch (x) {
        case 0x0044c120: case 0x0044c140: ((void(__cdecl *)(void))fn)(); break;
        case 0x0044c150: ((void(__thiscall *)(u8 *, u8 *))fn)(MB(MV_LY), f); break;
        case 0x0044c3d0: case 0x0044c540: case 0x0044dc00: ((void(__thiscall *)(u8 *, u8 *))fn)(l, f); break;
        case 0x0044c480: ret[s] = (u32)((const char *(__thiscall *)(u8 *, u32))fn)(l, (u32)a1); break;
        case 0x0044c4d0: ret[s] = (u32)((s32 *(__thiscall *)(u8 *, s32 *))fn)(MB(MV_REF), out) - (u32)out; ret[s] ^= (u32)(out[0] ^ out[1] * 3 ^ out[2] * 5); break;
        case 0x0044c650: ret[s] = (u32)((s32(__thiscall *)(u8 *, s32))fn)(vm, a2); break;
        case 0x0044c6c0: ((void(__thiscall *)(u8 *, s32))fn)(vm, a1); break;
        case 0x0044c760: ret[s] = (u32)((u8 *(__thiscall *)(u8 *, s32))fn)(vm, a1); break;
        case 0x0044daa0: ((void(__thiscall *)(u8 *, s32))fn)(l, a1); break;
        case 0x0044dac0: ((void(__thiscall *)(u8 *, s32, u8 *))fn)(l, a1, f); break;
        case 0x0044db50: ret[s] = (u32)((s32(__thiscall *)(u8 *, s32))fn)(l, a1); break;
        case 0x0044dbb0: ((void(__stdcall *)(s32, u8 *))fn)(rp, PTR(vm, 0x24)); break;
        case 0x0044c5f0: case 0x0044c730: case 0x0044c780: ((void(__fastcall *)(u8 *))fn)(vm); break;
        default: ((void(__fastcall *)(u8 *))fn)(l); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_mv_seen;
      MVG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_mv_ar; i++) mout[s][i] = g_mv_ar[i];
    }
    int d = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    MVG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_mv_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    if (d && bad < 4 && md && (x == 0x0044c780 || x == 0x0044dbb0)) {
      log_fmt("    mem %x: %x / %x  nv %d nprog %d part %d\n", md - 1, *(u32 *)(mout[0] + ((md - 1) & ~3)), *(u32 *)(mout[1] + ((md - 1) & ~3)), nv, nprog, haspart);
      for (s32 *p = (s32 *)(save + MV_CODE); *p && p < (s32 *)(save + MV_CODE + 0x300); p += 2) log_fmt("     %x %x\n", (u32)p[0], (u32)p[1]);
      log_fmt("    progs\n");
      for (s32 *p = (s32 *)(save + MV_PROG); *p && p < (s32 *)(save + MV_PROG + 0x300); p += 2) log_fmt("     %x %x\n", (u32)p[0], (u32)p[1]);
    }
    bad += d;
  }
  MVG(*g = gsave[o]);
  return bad;
}
const Test missionvm_tests[] = {{"mission vm", t_missionvm}, {0}};
#else
const Test missionvm_tests[] = {{0}};
#endif
