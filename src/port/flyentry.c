/* Into and out of a space flight: the audio set up for flight or for the
   gameflow, the mission flags cleared, and Mission_Fly (the mission
   built on the stack, loaded, flown and destroyed, memory and caches
   trimmed around it). Also the ship-control factory. Ported from the
   assembly. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define DSound_SetPrimaryFormat ORIG(0x0041e2a0, void(__cdecl *)(void *))
#define Audio_LoadBank ORIG(0x0040f4a0, void(__thiscall *)(u8 *, s32))
#define Sound_Noop ORIG(0x004393e0, void(__fastcall *)(u8 *))
#define MemBlock_FreeAll ORIG(0x00485e90, void(__cdecl *)(void))
#define FileCache_Trim ORIG(0x00485610, void(__cdecl *)(void))
#define Video_ClearScreen ORIG(0x004057e0, void(__cdecl *)(void))
#define AreaList_Init ORIG(0x0044f520, void(__fastcall *)(u8 *))
#define SpotList_Init ORIG(0x0044f770, void(__fastcall *)(u8 *))
#define MessageList_Init ORIG(0x0044c3c0, void(__fastcall *)(u8 *))
#define PartList_Init ORIG(0x0044ef40, void(__fastcall *)(u8 *))
#define SceneList_Init ORIG(0x0044fbb0, void(__fastcall *)(u8 *))
#define ProgList_Clear ORIG(0x0044da90, void(__fastcall *)(u8 *))
#define FlagList_Init ORIG(0x0044c530, void(__fastcall *)(u8 *))
#define Noop_ctor ORIG(0x00406030, u8 *(__fastcall *)(u8 *))
#define Triple_ctor ORIG(0x00424e50, u8 *(__fastcall *)(u8 *))
#define Mission_Load ORIG(0x00451de0, void(__thiscall *)(u8 *, const char *, s32))
#define Mission_FlightLoop ORIG(0x00450690, s32(__fastcall *)(u8 *))
#define Mission_Destroy ORIG(0x00451140, void(__fastcall *)(u8 *))
#define Music_StopAndWait ORIG(0x004397a0, void(__cdecl *)(void))
#define Sound_StopAll ORIG(0x00439140, void(__stdcall *)(THIS_(void *) s32))
#define Pilot_ctor ORIG(0x00432ba0, u8 *(__fastcall *)(u8 *))
#define ShipControl_Init ORIG(0x004608a0, void(__thiscall *)(u8 *, u8 *))
#define Factory_Register ORIG(0x00460800, void(__thiscall *)(u8 *, u8 *))
#define Flags_Hook426a20 ORIG(0x00426a20, void(__cdecl *)(void))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define k_Sleep NAT(*(void(__stdcall *P32 *)(u32))0x004b5310)
#define X_OpenFlightBank ORIG(0x00424bf0, void(__cdecl *)(void))
#define X_OpenGameflowBank ORIG(0x00424b90, void(__cdecl *)(void))
#define X_ControlFactory_dtor ORIG(0x004607d0, void(__fastcall *)(u8 *))
#define SOUND ((u8 *)0x004a9578)
#define MUSIC ((u8 *)0x004a9580)

/* the primary buffer at 22050 Hz, 16-bit stereo, and a bank loaded */
static void open_bank(s32 which) {
  u16 wf[9];   /* WAVEFORMATEX, its padding left as the original's */
  wf[0] = 1; wf[1] = 2;
  *(u32 *)&wf[2] = 0x5622; *(u32 *)&wf[4] = 0x15888;
  wf[6] = 4; wf[7] = 0x10; wf[8] = 0;
  DSound_SetPrimaryFormat(wf);
  GLOBAL(0x004b0968, u8) = 1;
  Audio_LoadBank(SOUND, which);
}
/* 00424b90 */
void __cdecl Audio_OpenGameflowBank(void) { open_bank(1); }
/* 00424bf0 */
void __cdecl Audio_OpenFlightBank(void) { open_bank(0); }

static void clear_screen(void) {
  u32 *d = *GLOBAL(0x0049f980, u32 *P32 *P32);
  for (u32 i = 0; i < 0x12c00; i++) d[i] = 0;
  Video_ClearScreen();
}

/* 00424c50: the mission's result, -1 when it was not flown */
s32 __cdecl Mission_Fly(const char *name) {
  u8 m[0x614];   /* (the original frame: the last Triple ends at 0x613) */
  u8 saved = GLOBAL(0x0049f6f8, u8);
  Sound_Noop(MUSIC);
  MemBlock_FreeAll();
  GLOBAL(0x004a7e8c, u8) = 1; GLOBAL(0x004a7e84, s32) = 0;
  FileCache_Trim();
  GLOBAL(0x004a7e8c, u8) = 1; GLOBAL(0x004a7e84, s32) = 0x20000;
  FileCache_Trim();
  clear_screen();
  X_OpenFlightBank();
  I32(m, 0) = 0; I32(m, 4) = 0; U8(m, 8) = 0;
  AreaList_Init(m + 0x1b);
  SpotList_Init(m + 0x23);
  MessageList_Init(m + 0x2b);
  I32(m, 0x33) = 0; I32(m, 0x37) = 0;
  PartList_Init(m + 0x3b);
  SceneList_Init(m + 0x43);
  ProgList_Clear(m + 0x4f);
  FlagList_Init(m + 0x5c);
  I32(m, 0x64) = 0; I32(m, 0x68) = 0; U8(m, 0x6c) = 0;
  Noop_ctor(m + 0x89);
  I32(m, 0x95) = 0;
  I32(m, 0xa1) = (s32)0xfeed0000;
  for (int k = 0; k < 7; k++) Triple_ctor(m + 0x2f4 + 9 * k);
  for (int k = 0; k < 7; k++) Triple_ctor(m + 0x333 + 9 * k);
  for (int k = 0; k < 30; k++) Triple_ctor(m + 0x3b2 + 9 * k);
  for (int k = 0; k < 3; k++) Triple_ctor(m + 0x5f8 + 9 * k);
  Mission_Load(m, name, 0);
  s32 r = Mission_FlightLoop(m);
  if (r == -1) {   /* (the flag at 0x49f6f8 left as it is) */
    Music_StopAndWait();
    Mission_Destroy(m);
    return -1;
  }
  Music_StopAndWait();
  Sound_StopAll(THISARG_(0) 0);
  Mission_Destroy(m);
  k_Sleep(500);
  X_OpenGameflowBank();
  clear_screen();
  GLOBAL(0x0049f6f8, u8) = saved;
  return r;
}

/* 004269b0: the mission's event flags cleared, the time limit reset */
void __cdecl Flight_ResetMissionFlags(void) {
  static const u32 f[] = {0x4a2d78, 0x4a2d74, 0x4a2d7c, 0x4a2d80, 0x4a2d84, 0x4a2d88, 0x4a2d8c, 0x4a2d90,
                          0x4a2d98, 0x4a2d94, 0x4a2d9c, 0x4a2da0, 0x4a2da4, 0x4a2da8, 0x4a2dac};
  for (int k = 0; k < 15; k++) *(u8 *)f[k] = 0;
  GLOBAL(0x004ab3b4, s32) = 0x500;
  Flags_Hook426a20();
}

/* 004607d0 */
void __fastcall ControlFactory_dtor(u8 *f) { *(u32 *)f = 0x0049d2b0; }
/* 004607e0 */
u8 *__thiscall ControlFactory_DeletingDtor(u8 *f, u32 flags) {
  X_ControlFactory_dtor(f);
  if (flags & 1) op_delete(f);
  return f;
}
/* 00460830: a ship's control (0x650: a pilot at +0xc) */
u8 *__thiscall ControlFactory_Create(u8 *f, s32 ship) {
  u8 *c = op_new(0x650);
  if (c) {
    Pilot_ctor(c + 0xc);
    *(u32 *)(c + 0xc) = 0x0049c180;
    *(u32 *)c = 0x0049c170;
    ShipControl_Init(c, f);
  } else c = 0;
  Factory_Register(f, c);
  *(volatile s32 *)(c + 4) = ship;   /* (as the original, also when the allocation failed) */
  return c;
}

const Hook flyentry_hooks[] = {
  {0x00424b90, (void *)Audio_OpenGameflowBank, "Audio_OpenGameflowBank"},
  {0x00424bf0, (void *)Audio_OpenFlightBank, "Audio_OpenFlightBank"},
  {0x00424c50, (void *)Mission_Fly, "Mission_Fly"},
  {0x004269b0, (void *)Flight_ResetMissionFlags, "Flight_ResetMissionFlags"},
  {0x004607d0, (void *)ControlFactory_dtor, "ControlFactory_dtor"},
  {0x004607e0, (void *)ControlFactory_DeletingDtor, "ControlFactory_DeletingDtor"},
  {0x00460830, (void *)ControlFactory_Create, "ControlFactory_Create"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: the callees stubbed; the stack mission's pieces checked by
   their offsets from its base (taken at the first list init) */
static u32 g_fe_m, g_fe_fold, g_fe_r;
static u8 g_fe_scr[0x4b000], g_fe_surf[8], g_fe_heap[0x700];
static s32 fe_base(u32 ecx, const u32 *a) { g_fe_m = ecx - 0x1b; g_fe_fold = g_fe_fold * 31 + 1; return 0; }
static s32 fe_off(u32 ecx, const u32 *a) { g_fe_fold = g_fe_fold * 31 + (ecx - g_fe_m); return (s32)ecx; }
static s32 fe_load(u32 ecx, const u32 *a) {
  const u8 *m = (const u8 *)g_fe_m;
  static const u8 o[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 0x33, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x6b, 0x6c,
                         0x95, 0x96, 0x97, 0x98, 0xa1, 0xa2, 0xa3, 0xa4};
  g_fe_fold = g_fe_fold * 31 + (ecx - g_fe_m);
  for (u32 k = 0; k < sizeof o; k++) g_fe_fold = g_fe_fold * 31 + m[o[k]];
  return 0;
}
static s32 fe_loop(u32 ecx, const u32 *a) { g_fe_fold = g_fe_fold * 31 + (ecx - g_fe_m); return (s32)g_fe_r; }
static s32 fe_wf(u32 ecx, const u32 *a) { const u8 *w = (const u8 *)a[0]; for (int k = 0; k < 18; k++) g_fe_fold = g_fe_fold * 31 + w[k]; return 0; }
static s32 fe_triple(u32 ecx, const u32 *a) {   /* a Triple's 9 bytes written, as the constructor does */
  g_fe_fold = g_fe_fold * 31 + (ecx - g_fe_m);
  for (int k = 0; k < 9; k++) ((u8 *)ecx)[k] = (u8)(0x40 + k);
  return (s32)ecx;
}
/* Mission_Fly called with known values in the registers a caller keeps
   (ebx, esi, edi, ebp); g_fe_regs gets which of them came back changed
   (the mission on the stack must not reach the saved ones) */
u32 g_fe_regs, g_fe_ret;   /* (not static: the asm names them) */
__attribute__((naked)) static void fe_call_fly(void *fn, const char *name) {
  __asm__ volatile(
    "pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tpushl %ebp\n\t"
    "movl 20(%esp), %eax\n\tpushl 24(%esp)\n\t"
    "movl $0x11111111, %ebx\n\tmovl $0x22222222, %esi\n\tmovl $0x33333333, %edi\n\tmovl $0x44444444, %ebp\n\t"
    "call *%eax\n\taddl $4, %esp\n\t"
    "movl %eax, " SYM(g_fe_ret) "\n\txorl %ecx, %ecx\n\t"
    "cmpl $0x11111111, %ebx\n\tje 1f\n\torl $1, %ecx\n1:\n\t"
    "cmpl $0x22222222, %esi\n\tje 2f\n\torl $2, %ecx\n2:\n\t"
    "cmpl $0x33333333, %edi\n\tje 3f\n\torl $4, %ecx\n3:\n\t"
    "cmpl $0x44444444, %ebp\n\tje 4f\n\torl $8, %ecx\n4:\n\t"
    "movl %ecx, " SYM(g_fe_regs) "\n\t"
    "popl %ebp\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\tret");
}
static s32 fe_new(u32 ecx, const u32 *a) { return (g_fe_r & 3) ? (s32)g_fe_heap : 0; }
static int t_flyentry(void) {
  static const TraceDef defs[] = {
    {0x0041e2a0, 1, 0, 1, 0, 0, fe_wf}, {0x0040f4a0, 1, 1, 0}, {0x004393e0, 0, 1, 0}, {0x00485e90, 0, 0, 1}, {0x00485610, 0, 0, 1},
    {0x004057e0, 0, 0, 1}, {0x0044f520, 0, 1, 0, 0, 0, fe_base}, {0x0044f770, 0, 1, 0, 0, 0, fe_off}, {0x0044c3c0, 0, 1, 0, 0, 0, fe_off},
    {0x0044ef40, 0, 1, 0, 0, 0, fe_off}, {0x0044fbb0, 0, 1, 0, 0, 0, fe_off}, {0x0044da90, 0, 1, 0, 0, 0, fe_off}, {0x0044c530, 0, 1, 0, 0, 0, fe_off},
    {0x00406030, 0, 1, 0, 0, 0, fe_off}, {0x00424e50, 0, 1, 0, 0, 0, fe_triple}, {0x00451de0, 2, 1, 0, 0, 0, fe_load},
    {0x00450690, 0, 1, 0, 0, 0, fe_loop}, {0x00451140, 0, 1, 0, 0, 0, fe_off}, {0x004397a0, 0, 0, 1}, {0x00439140, 1, 0, 0},
    {0x00432ba0, 0, 1, 0}, {0x004608a0, 1, 1, 0}, {0x00460800, 1, 1, 0}, {0x00426a20, 0, 0, 1}, {0x00491080, 1, 0, 1, 0, 0, fe_new},
    {0x00490810, 1, 0, 1}, {0x004607d0, 0, 1, 0}, {0x00424bf0, 0, 0, 1}, {0x00424b90, 0, 0, 1}, {0, 1, 0, 0},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  static const u32 fl[] = {0x4a2d78, 0x4a2d74, 0x4a2d7c, 0x4a2d80, 0x4a2d84, 0x4a2d88, 0x4a2d8c, 0x4a2d90, 0x4a2d98, 0x4a2d94, 0x4a2d9c, 0x4a2da0, 0x4a2da4,
                           0x4a2da8, 0x4a2dac, 0x4ab3b4, 0x4b0968, 0x4a7e8c, 0x4a7e84, 0x49f6f8, 0x49f980};
  enum { NF = sizeof fl / sizeof fl[0] };
  u32 fsave[NF]; for (int k = 0; k < NF; k++) fsave[k] = *(u32 *)fl[k];
  u32 isleep = *(u32 *)0x004b5310;
  enum { NH = sizeof flyentry_hooks / sizeof flyentry_hooks[0] - 1 };
  int bad = 0;
  for (int it = 0; it < 3000; it++) {
    const Hook *hk = &flyentry_hooks[it % NH];
    u32 x = hk->addr, fv[NF], r = rng_next(), arg = rng_next(), fac[4] = {rng_next(), rng_next(), rng_next(), rng_next()};
    for (int k = 0; k < NF; k++) fv[k] = rng_next();
    if (r & 4) r = (u32)-1;
    u32 h[2], o[2][NF + 6];
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < NF; k++) *(u32 *)fl[k] = fv[k];
      *(u8 *P32 *)0x0049f980 = g_fe_surf; *(u8 *P32 *)g_fe_surf = g_fe_scr;
      for (int k = 0; k < 64; k++) g_fe_scr[k * 0x12c0] = (u8)(k + 1);
      g_fe_scr[0x4b000 - 1] = 9;
      for (int k = 0; k < 4; k++) ((u32 *)g_fe_heap)[k] = 0; for (int k = 0; k < 4; k++) ((u32 *)g_fe_heap)[0x40 + k] = fac[k];
      g_fe_m = 0; g_fe_fold = 0; g_fe_r = r;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(wd, ND);
      *(void *P32 *)0x004b5310 = g_trace_thunks[ND - 1];
      u32 ret = 0;
      switch (x) {
        case 0x00424c50: fe_call_fly(fn, (const char *)0x004a4190); ret = g_fe_ret + g_fe_regs * 0x10000000u; break;
        case 0x004607d0: ((void(__fastcall *)(u8 *))fn)(g_fe_heap + 0x100); break;
        case 0x004607e0: ret = (u32)((u8 *(__thiscall *)(u8 *, u32))fn)(g_fe_heap + 0x100, arg) - (u32)g_fe_heap; break;
        case 0x00460830: if (!(r & 3)) { ret = 0; break; } ret = (u32)((u8 *(__thiscall *)(u8 *, s32))fn)(g_fe_heap + 0x100, (s32)arg) - (u32)g_fe_heap; break;
        default: ((void(__cdecl *)(void))fn)(); break;
      }
      *(u32 *)0x004b5310 = isleep;
      trace_end();
      h[s] = trace_hash();
      for (int k = 0; k < NF; k++) o[s][k] = *(u32 *)fl[k];
      u32 sc = 0; for (u32 i = 0; i < 0x4b000; i += 0x80) sc = sc * 31 + g_fe_scr[i]; sc = sc * 31 + g_fe_scr[0x4b000 - 1];
      o[s][NF] = sc; o[s][NF + 1] = g_fe_fold; o[s][NF + 2] = ret;
      o[s][NF + 3] = ((u32 *)g_fe_heap)[0x40]; o[s][NF + 4] = ((u32 *)g_fe_heap)[0] ^ ((u32 *)g_fe_heap)[1] * 3 ^ ((u32 *)g_fe_heap)[3] * 7;
      o[s][NF + 5] = ((u32 *)g_fe_heap)[1];
    }
    int dd = h[0] != h[1], k0 = -1;
    for (int k = 0; k < NF + 6; k++) if (o[0][k] != o[1][k]) { dd = 1; if (k0 < 0) k0 = k; }
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x word %d %x/%x\n", hk->name, it, h[0], h[1], k0, k0 >= 0 ? o[0][k0] : 0, k0 >= 0 ? o[1][k0] : 0);
    bad += dd;
  }
  for (int k = 0; k < NF; k++) *(u32 *)fl[k] = fsave[k];
  return bad;
}
const Test flyentry_tests[] = {{"fly entry", t_flyentry}, {0}};
#else
const Test flyentry_tests[] = {{0}};
#endif
