/* The replay plaque after an ejection or death: "Replay / Continue". The
   plaque's picture (?REPLAYS.VFX, by language) is read whole into memory
   and its place and keys come from ?REPLAYD.IFF (FORM REPL, chunk DATA:
   x, y, two unused, the replay key, the continue key). The prompt shows
   it and waits for one of the two keys (or alt-x with a modifier down),
   buzzing at any other. Ported from the assembly (WC3W.EXE 430020-430397). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)

#define SND ((u8 *)0x004a9580)
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
typedef void(__cdecl *PresentFn)(u8 *, s32, s32, s32, s32);
#define g_Present NAT(GLOBAL(0x0049f9bc, PresentFn P32))
#define g_KeyCode GLOBAL(0x004a9b80, s32)
#define g_Language GLOBAL(0x004a9720, s32)
#define DATA_DIR ((const char *)0x004aa508)
#define ERRBUF ((char *)0x004aa2a8)
#define Sound_StopAll ORIG(0x00439140, void(__thiscall *)(u8 *, u32))
#define Sound_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Input_PollDevices ORIG(0x004083f0, void(__cdecl *)(void))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define Surface_Clear ORIG(0x004735a8, s32(__cdecl *)(u8 *, s32))
#define Shape_Blit ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define X_LoadData ORIG(0x00430100, void(__thiscall *)(u8 *))

/* the language's file name, or 0 (after the fatal error) */
static const char *lang_name(const char *e, const char *f, const char *g) {
  switch (g_Language) {
    case 0: return e;
    case 2: return f;
    case 1: return g;
  }
  FatalError((const char *)0x004a3234);   /* "Incorrect language defined in ReplayPlaque::load_data()" */
  return 0;
}
/* 00430100. The frame is laid out as the original's (the file at 0, the
   IFF file at 0x80, the two paths at 0x124 and 0x174); its plain file is
   set up inline, as there. */
void __thiscall ReplayPlaque_LoadData(u8 *p) {
  u8 fr[0x1c4];
  u8 *vf = fr, *iff = fr + 0x80;
  char *vpath = (char *)fr + 0x124, *ipath = (char *)fr + 0x174;
  I32(fr, 0x78) = 0; I32(fr, 0x7c) = 0; I32(fr, 0x6c) = 0;
  fr[0x4f] = 0; fr[0] = 0; fr[0x74] = 0;
  const char *n = lang_name((const char *)0x004a3284, (const char *)0x004a3278, (const char *)0x004a326c);   /* ?replayS */
  if (n) Path_Build(vpath, DATA_DIR, n, (const char *)0x004a2218);   /* ".VFX" */
  File_Open(vf, vpath, 1, 1, 0);
  P(p, 8) = Mem_Alloc((u32)I32(vf, 0x64));
  File_Read(vf, P(p, 8), I32(vf, 0x64));
  File_Close(vf);
  IffFile_ctor(iff);
  n = lang_name((const char *)0x004a3228, (const char *)0x004a321c, (const char *)0x004a3210);   /* ?replayD */
  if (n) Path_Build(ipath, DATA_DIR, n, (const char *)0x0049fb18);   /* ".IFF" */
  File_Open(iff, ipath, 1, 1, 0);
  const char *err = 0;
  if (!FindForm(iff, 0x4c504552, 0)) err = (const char *)0x004a318c;   /* REPL: "...REPLAY.IFF is corrupted." */
  else if (!IffFile_FindChunk(iff, 0x41544144, 0)) err = (const char *)0x004a31c4;   /* DATA: "...Could not find DATA chunk..." */
  else {
    I32(p, 0) = File_ReadLong(iff);
    I32(p, 4) = File_ReadLong(iff);
    File_ReadLong(iff); File_ReadLong(iff);
    I32(p, 0x14) = File_ReadLong(iff);
    I32(p, 0x18) = File_ReadLong(iff);
  }
  if (err) {
    crt_sprintf(ERRBUF, err);
    FatalError(ERRBUF);
  }
  Surface_Clear(g_Screen, 0);
  Shape_Blit(g_Screen, P(p, 8), 0, I32(p, 0), I32(p, 4));
  File_dtor(iff);
  File_dtor(vf);
}
/* 00430020: the plaque, 640x480, loaded */
u8 *__thiscall ReplayPlaque_Init(u8 *p) {
  I32(p, 0xc) = 0x27f;
  I32(p, 0x10) = 0x1df;
  X_LoadData(p);
  return p;
}
/* 00430040: 0 replay, 1 continue, 2 alt-x */
s32 __thiscall Prompt_YesNo(u8 *p) {
  s32 r;
  Sound_StopAll(SND, 0);
  Sound_Play(SND, 0xdeaf000d, 0x8000, 6, 0);
  g_Present(g_Screen, 0, 0, I32(p, 0xc), I32(p, 0x10));
  for (;;) {
    Input_PollDevices();
    s32 k = g_KeyCode;
    if (k == I32(p, 0x14)) { r = 0; break; }
    if (k == I32(p, 0x18)) { r = 1; break; }
    if (k == 0x2d && (B(0x004b21d4) || B(0x004b21b8))) { r = 2; break; }
    Sound_Play(SND, 0xdeaf0002, 0x8000, 6, 0);
  }
  Sound_Play(SND, 0xdeaf0001, 0x8000, 6, 0);
  return r;
}
/* 00430380: the picture freed */
void __thiscall ReplayPlaque_Free(u8 *p) {
  Mem_Free(P(p, 8));
  P(p, 8) = 0;
}

const Hook replay_hooks[] = {
  {0x00430020, (void *)ReplayPlaque_Init, "ReplayPlaque_Init"},
  {0x00430040, (void *)Prompt_YesNo, "Prompt_YesNo"},
  {0x00430100, (void *)ReplayPlaque_LoadData, "ReplayPlaque_LoadData"},
  {0x00430380, (void *)ReplayPlaque_Free, "ReplayPlaque_Free"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: each function with its callees stubbed. File objects are
   folded by their place in the frame (relative to the first file opened),
   so the frame layout is checked too. */
static u32 g_rp_seed, g_rp_fold, g_rp_base, g_rp_polls;
static u8 g_rp_plaque[0x20], g_rp_mem[0x10];
static u32 rp_rand(void) { g_rp_seed = g_rp_seed * 1103515245u + 12345u; return g_rp_seed >> 8; }
static u32 rp_word(void) { return ((rp_rand() << 8) ^ rp_rand()) | 0x10000000u; }
static void rp_mix(u32 v) { g_rp_fold = g_rp_fold * 31 + v; }
static u32 rp_rel(u32 v) { u32 d = v - g_rp_base; return d + 0x400 < 0x800 ? d : v; }   /* in the frame: its offset */
static s32 rp_ret(u32 ecx, const u32 *a) { rp_mix(rp_rel(ecx) + 1); return (s32)rp_word(); }
static s32 rp_bool(u32 ecx, const u32 *a) { rp_mix(rp_rel(ecx) * 3 + a[0] * 5 + a[1]); return rp_rand() % 6 ? (s32)(rp_rand() % 3 + 1) : 0; }
static s32 rp_open(u32 ecx, const u32 *a) {
  if (!g_rp_base) g_rp_base = ecx;
  rp_mix(rp_rel(ecx) * 7 + rp_rel(a[0]) * 3 + a[1] * 5 + a[2] * 11 + a[3]);
  if (ecx == g_rp_base)   /* the plain file: the fields set up inline */
    rp_mix(I32(ecx, 0x6c) * 3 + I32(ecx, 0x78) * 5 + I32(ecx, 0x7c) * 7 + *(u8 *)ecx * 11 + *(u8 *)(ecx + 0x4f) * 13 + *(u8 *)(ecx + 0x74));
  I32(ecx, 0x64) = rp_rand() % 5 ? (s32)(rp_rand() % 0x10000) : (s32)rp_word();
  return 1;
}
static s32 rp_alloc(u32 ecx, const u32 *a) { rp_mix(a[0]); return rp_rand() % 4 ? (s32)g_rp_mem : 0; }
static s32 rp_read(u32 ecx, const u32 *a) { rp_mix(rp_rel(ecx) * 3 + a[0] * 7 + a[1]); return a[1]; }
static s32 rp_path(u32 ecx, const u32 *a) {   /* the path written, as Path_Build would */
  if (!g_rp_base) g_rp_base = ecx - 0x124;   /* (the frame's first path) */
  rp_mix(rp_rel(ecx) * 7 + a[0] * 3 + a[1] * 5 + a[2]);
  *(char *)ecx = (char)('a' + rp_rand() % 26);
  ((char *)ecx)[1] = 0;
  return 0;
}
static s32 rp_ctor(u32 ecx, const u32 *a) {
  if (!g_rp_base) g_rp_base = ecx - 0x80;
  rp_mix(rp_rel(ecx) + 0x77);
  return 0;
}
static s32 rp_f1(u32 ecx, const u32 *a) { rp_mix(rp_rel(ecx) + a[0] * 13); return (s32)rp_word(); }
static s32 rp_f2(u32 ecx, const u32 *a) { rp_mix(rp_rel(ecx) + a[0] * 13 + a[1] * 3); return (s32)rp_word(); }
static s32 rp_f4(u32 ecx, const u32 *a) { rp_mix(rp_rel(ecx) + a[0] * 13 + a[1] * 3 + a[2] * 7 + a[3]); return (s32)rp_word(); }
static s32 rp_f5(u32 ecx, const u32 *a) { rp_mix(a[0] * 13 + a[1] * 3 + a[2] * 7 + a[3] * 11 + a[4]); return 0; }
static s32 rp_poll(u32 ecx, const u32 *a) {   /* the next key: the plaque's two, alt-x, others; at last a plaque key */
  u32 k = rp_rand() % 8;
  g_KeyCode = ++g_rp_polls > 40 ? I32(g_rp_plaque, 0x14 + 4 * (rp_rand() & 1)) : k == 0 ? I32(g_rp_plaque, 0x14) : k == 1 ? I32(g_rp_plaque, 0x18) : k < 4 ? 0x2d : (s32)(rp_rand() % 0x60);
  B(0x004b21d4) = rp_rand() % 4 == 0;
  B(0x004b21b8) = rp_rand() % 4 == 0;
  rp_mix(0x99);
  return 0;
}
static void __attribute__((noinline)) rp_dirty(void) {   /* garbage where the next frame goes */
  volatile u8 junk[0x400];
  for (int i = 0; i < 0x400; i++) junk[i] = (u8)(0x5a + i);
}
static int t_replay(void) {
  static const TraceDef defs[] = {
    {0x00439140, 1, 1, 0, 0, 0, rp_f1}, {0x00438f60, 4, 1, 0, 0, 0, rp_f4}, {0x004083f0, 0, 0, 1, 0, 0, rp_poll},
    {0x00489980, 3, 1, 0, 0, 0, rp_path}, {0x00483a00, 4, 1, 0, 0, 0, rp_open}, {0x00483c50, 2, 1, 0, 0, 0, rp_read},
    {0x00483b10, 0, 1, 0, 0, 0, rp_ret}, {0x00484090, 0, 1, 0, 0, 0, rp_ret}, {0x00483e70, 0, 1, 0, 0, 0, rp_ret},
    {0x004834e0, 0, 1, 0, 0, 0, rp_ctor}, {0x004835b0, 2, 1, 0, 0, 0, rp_bool}, {0x00483830, 2, 1, 0, 0, 0, rp_bool},
    {0x00480b0b, 1, 0, 1, 0, 0, rp_alloc}, {0x00490820, 2, 0, 1, 0, 0, rp_f2}, {0x004702b0, 1, 0, 1, 0, 0, rp_f1},
    {0x004735a8, 2, 0, 1, 0, 0, rp_f2}, {0x00471714, 5, 0, 1, 0, 0, rp_f5}, {0x00430100, 0, 1, 0, 0, 0, rp_ret},
    {0x00480c92, 1, 0, 1, 0, 0, rp_f1},
    {0, 5, 0, 1, 0, 0, rp_f5},   /* the present pointer */
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof replay_hooks / sizeof replay_hooks[0] - 1 };
  static TraceDef wd[ND];
  u32 keepw[3] = {GLOBAL(0x0049f9bc, u32), (u32)g_KeyCode, (u32)g_Language};
  u8 keepb[2] = {B(0x004b21d4), B(0x004b21b8)};
  int bad = 0;
  for (int it = 0; it < 3000; it++) {
    const Hook *hk = &replay_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], fo[2], rv[2];
    for (int s = 0; s < 2; s++) {
      g_rp_seed = seed; g_rp_fold = 0; g_rp_base = 0; g_rp_polls = 0;
      for (u32 i = 0; i < sizeof g_rp_plaque; i += 4) *(u32 *)(g_rp_plaque + i) = rp_word();
      I32(g_rp_plaque, 0x14) = (s32)(rp_rand() % 0x60); I32(g_rp_plaque, 0x18) = (s32)(rp_rand() % 0x60);
      g_Language = rp_rand() % 5 ? (s32)(rp_rand() % 3) : (s32)(rp_rand() % 6);
      g_KeyCode = (s32)rp_word();
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      GLOBAL(0x0049f9bc, u32) = (u32)g_trace_thunks[ND - 1];
      rp_dirty();
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = ((u32(__thiscall *)(u8 *))fn)(g_rp_plaque);
      trace_end();
      u32 sh = (u32)g_KeyCode * 3 + B(0x004b21d4) * 5 + B(0x004b21b8);
      for (u32 i = 0; i < sizeof g_rp_plaque; i++) sh = sh * 31 + g_rp_plaque[i];
      h[s] = trace_hash(); st[s] = sh; fo[s] = g_rp_fold; rv[s] = x == 0x00430020 ? r == (u32)g_rp_plaque : x == 0x00430040 ? r : 0;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1] || rv[0] != rv[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x fold %x/%x ret %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], fo[0], fo[1], rv[0], rv[1]);
    bad += dd;
  }
  GLOBAL(0x0049f9bc, u32) = keepw[0]; g_KeyCode = (s32)keepw[1]; g_Language = (s32)keepw[2];
  B(0x004b21d4) = keepb[0]; B(0x004b21b8) = keepb[1];
  return bad;
}
const Test replay_tests[] = {{"replay plaque", t_replay}, {0}};
#else
const Test replay_tests[] = {{0}};
#endif
