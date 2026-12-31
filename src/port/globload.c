/* The game's globals file: its PATH form's sixteen chunks into the game's
   tables, then the fonts (six colour maps from INFO and the named shapes
   of the DATA form), the world's tick and the mouse pointer; and the sound
   bank (the music's file opened, the bank object made anew, its track
   kept when the new bank has it). Ported from the assembly (WC3W.EXE
   40e9f0-40f67c). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)

#define BANK GLOBAL(0x004a3a74, u8 *P32)
#define SRC ((const char *)0x004a0dd8)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define IffFile_ctor ORIG(0x004834e0, u8 *(__fastcall *)(u8 *))
#define Path_Make ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_ExitForm ORIG(0x00483950, void(__fastcall *)(u8 *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define X_LoadFonts ORIG(0x0040f140, void(__thiscall *)(u8 *, u8 *))
#define X_LoadWorld ORIG(0x0040f410, void(__thiscall *)(u8 *, u8 *))
#define Pointer_Create ORIG(0x0040f680, u8 *(__stdcall *)(u8 *))
#define Snd_Stop ORIG(0x00438b60, void(__fastcall *)(u8 *))
#define Snd_Open ORIG(0x00438980, void(__thiscall *)(u8 *, const char *, s32))
#define Snd_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, s32, s32, s32, s32))
#define Bank_ctor ORIG(0x00444d90, u8 *(__fastcall *)(u8 *))
#define Bank_Load ORIG(0x00444b90, void(__thiscall *)(u8 *, u8 *))

/* the chunk read where it starts */
static void read_chunk(u8 *f, void *dst) {
  I32(f, 0x60) = I32(f, 0x94) + 8;
  File_Read(f, dst, I32(f, 0x90));
}
/* past the chunk (to an even length) */
static void skip_chunk(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }

static const struct { u32 id, dst, fmt, line; } g_chunks[16] = {
  {0x544c4150, 0x004aa118, 0x004a0d14, 0x135}, {0x444c5257, 0x004a9eb0, 0x004a0ce0, 0x13e},
  {0x534a424f, 0x004aa430, 0x004a0cac, 0x147}, {0x44474b42, 0x004a9e68, 0x004a0c70, 0x151},
  {0x4b434f43, 0x004a9e20, 0x004a0c38, 0x15a}, {0x50414557, 0x004aa358, 0x004a0c00, 0x163},
  {0x41524554, 0x004aa3a0, 0x004a0bcc, 0x16c}, {0x534d5854, 0x004aa088, 0x004a0b98, 0x175},
  {0x574f4c46, 0x004aa4c0, 0x004a0b60, 0x17e}, {0x49564f4d, 0x004aa0d0, 0x004a0b2c, 0x187},
  {0x4c464e49, 0x004aa310, 0x004a0af8, 0x190}, {0x464f5250, 0x004a9ef8, 0x004a0ac0, 0x199},
  {0x534f5250, 0x004aa478, 0x004a0a84, 0x1a2}, {0x4c544e49, 0x004aa3e8, 0x004a0a50, 0x1ab},
  {0x444e4f53, 0x004a9f40, 0x004a0a1c, 0x1b4}, {0x504f4653, 0x004aa508, 0x004a09e4, 0x1be},
};
/* 0040e9f0 */
void __thiscall Globals_Load(u8 *g) {
  u8 f[0xa4];
  char path[0x50];
  IffFile_ctor(f);
  Path_Make(path, (const char *)0x004a0df8, (const char *)0x004a0dfc, (const char *)0x0049fb18);
  if (!File_Open(f, path, 1, 1, 0)) { File_Close(f); FatalError((const char *)0x004a0dac, path, SRC, 0x122); }
  if (!FindForm(f, 0x424f4c47, 0)) { File_Close(f); FatalError((const char *)0x004a0d7c, path, SRC, 0x127); }
  if (!FindForm(f, 0x48544150, 0)) { File_Close(f); FatalError((const char *)0x004a0d4c, path, SRC, 0x12c); }
  for (int k = 0; k < 16; k++) {
    if (FindChunk(f, g_chunks[k].id, 0)) read_chunk(f, (void *)g_chunks[k].dst);
    else { File_Close(f); FatalError((const char *)g_chunks[k].fmt, path, SRC, g_chunks[k].line); }
  }
  IffFile_ExitForm(f);
  X_LoadFonts(g, f);
  X_LoadWorld(g, f);
  Pointer_Create(f);
  File_dtor(f);
}
/* 0040f140: the colour maps and the font shapes (count at +54, table at +58) */
void __thiscall Globals_LoadFonts(u8 *g, u8 *f) {
  static const u32 maps[6] = {0x004a9f88, 0x004aa850, 0x004aa950, 0x004a9c20, 0x004aa1a8, 0x004a9d20};
  I32(g, 0x58) = 0;
  if (!FindForm(f, 0x544e4f46, 0)) FatalError((const char *)0x004a0e88);
  if (!FindChunk(f, 0x4f464e49, 0)) FatalError((const char *)0x004a0e5c);
  for (int i = 0; i < 0x100; i++) ((u8 *)0x004aa550)[i] = (u8)i;
  for (int k = 0; k < 6; k++) {
    u8 v = (u8)File_ReadLong(f), *m = (u8 *)maps[k];
    for (int i = 0; i < 0xff; i++) m[i] = v;
    m[0xff] = 0xff;
  }
  for (int i = 0; i < 0xff; i++) ((u8 *)0x004aa650)[i] = 0;
  ((u8 *)0x004aa650)[0xff] = 0xff;
  for (int i = 0; i < 0xff; i++) ((u8 *)0x004aa750)[i] = 0;
  ((u8 *)0x004aa750)[0xff] = 0xff;
  I32(g, 0x54) = File_ReadLong(f);
  u8 *names = Mem_Alloc((u32)(I32(g, 0x54) * 5));
  P(g, 0x58) = op_new((u32)I32(g, 0x54) << 2);
  File_Read(f, names, I32(g, 0x54) * 5);
  skip_chunk(f);
  if (!FindForm(f, 0x41544144, 0)) FatalError((const char *)0x004a0e30);
  u8 *nm = names;
  for (s32 i = 0; i < I32(g, 0x54); i++, nm += 5) {
    if (!FindChunk(f, *(u32 *)nm, 0)) FatalError((const char *)0x004a0e04, nm);
    ((u8 *P32 *)P(g, 0x58))[i] = Mem_Alloc((u32)I32(f, 0x90));
    File_Read(f, ((u8 *P32 *)P(g, 0x58))[i], I32(f, 0x90));
    skip_chunk(f);
  }
  IffFile_ExitForm(f);
  IffFile_ExitForm(f);
  Mem_Free(names);
}
/* 0040f410: the world's tick (read and not kept) */
void __thiscall Globals_LoadWorld(u8 *g, u8 *f) {
  if (FindForm(f, 0x444c5257, 0)) {
    if (FindChunk(f, 0x4b434954, 0)) File_ReadLong(f);
    else FatalError((const char *)0x004a0ed4, f, SRC, 0x25a);
  } else FatalError((const char *)0x004a0ea8, f, SRC, 0x25f);
  IffFile_ExitForm(f);
}
/* 0040f4a0: the sound bank (1: the first, else the second, with a sound in
   the mission editor's mode) */
void __thiscall Audio_LoadBank(u8 *g, s32 which) {
  u8 f[0xa4];
  char path[0x50];
  u32 track = 0xffffffffu;
  if (!B(0x004a3a48)) return;
  IffFile_ctor(f);
  Path_Make(path, (const char *)0x004a0df8, (const char *)0x004a0f5c, (const char *)0x0049fb18);
  if (!File_Open(f, path, 1, 1, 0)) { File_Close(f); FatalError((const char *)0x004a0dac, path, SRC, 0x453); }
  if (!FindForm(f, GLOBAL(0x004a0f54, u32), 0)) { File_Close(f); FatalError((const char *)0x004a0f28, path, SRC, 0x458); }
  if (BANK) track = (u32)I32(BANK, 8);
  u8 *snd = g + 8;
  Snd_Stop(snd);
  u8 *b = op_new(0x1338);
  BANK = b ? Bank_ctor(b) : 0;
  s32 v = I32(g, 0x3c);
  if (which == 1) {
    Snd_Open(snd, (const char *)0x004a0f1c, v);
    FindChunk(f, GLOBAL(0x004a0f14, u32), 0);
    Bank_Load(BANK, f);
  } else {
    Snd_Open(snd, (const char *)0x004a0f0c, v);
    FindChunk(f, GLOBAL(0x004a0f04, u32), 0);
    Bank_Load(BANK, f);
    if (B(0x0049f718)) Snd_Play(snd, (s32)0xdeaf0038, 0x8000, 6, 0);
  }
  if (track < 0x22 && I32(BANK, track * 0x90 + 0x98)) I32(BANK, 8) = (s32)track;
  File_Close(f);
  File_dtor(f);
}

const Hook globload_hooks[] = {
  {0x0040e9f0, (void *)Globals_Load, "Globals_Load"},
  {0x0040f140, (void *)Globals_LoadFonts, "Globals_LoadFonts"},
  {0x0040f410, (void *)Globals_LoadWorld, "Globals_LoadWorld"},
  {0x0040f4a0, (void *)Audio_LoadBank, "Audio_LoadBank"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gb_seed, g_gb_fold;
static u8 g_gb_g[0x60], g_gb_f[0xa4], g_gb_pool[6][0x40], g_gb_bank[0x1400], g_gb_bank2[0x1400];
static int g_gb_np;
static u32 gb_rand(void) { g_gb_seed = g_gb_seed * 1103515245u + 12345u; return g_gb_seed >> 8; }
static s32 gb_r(s32 lo, s32 hi) { return lo + (s32)(gb_rand() % (u32)(hi - lo + 1)); }
static u32 gb_word(void) { return ((gb_rand() << 8) ^ gb_rand()) | 0x10000000u; }
static u32 gb_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gb_mix(u32 v) { g_gb_fold = g_gb_fold * 31 + v; }
static s32 gb_fold_n(u32 ecx, const u32 *a, int n) { u32 v = gb_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gb_canon(a[i]); gb_mix(v); return (s32)gb_word(); }
static s32 gb_f0(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 0); }
static s32 gb_f1(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 1); }
static s32 gb_f2(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 2); }
static s32 gb_f4(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 4); }
static s32 gb_this(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx)); return (s32)ecx; }
static s32 gb_fatal(u32 ecx, const u32 *a) {
  static const u32 one[] = {0x004a0e88, 0x004a0e5c, 0x004a0e30};
  int n = 4;
  for (int i = 0; i < 3; i++) if (a[0] == one[i]) n = 1;
  if (a[0] == 0x004a0e04) n = 2;
  u32 v = 0;
  for (int i = 0; i < n; i++) v = v * 7 + gb_canon(a[i]);
  gb_mix(v);
  return 0;
}
static s32 gb_path(u32 ecx, const u32 *a) { gb_fold_n(ecx, a, 3); char *d = (char *)ecx; for (int i = 0; i < 6; i++) d[i] = (char)('a' + gb_r(0, 25)); d[6] = 0; return 0; }
static s32 gb_open(u32 ecx, const u32 *a) { gb_fold_n(ecx, a, 4); for (const char *q = (const char *)a[0]; *q; q++) gb_mix((u8)*q); return gb_rand() % 6 ? 1 : 0; }
static s32 gb_find(u32 ecx, const u32 *a) {
  gb_fold_n(ecx, a, 2);
  I32(ecx, 0x90) = gb_r(0, 0x30); I32(ecx, 0x94) = gb_r(0, 999);
  return gb_rand() % 8 ? (s32)gb_word() : 0;
}
static int gb_in_pool(u32 p) { return p - (u32)g_gb_pool < sizeof g_gb_pool; }
static s32 gb_read(u32 ecx, const u32 *a) {
  gb_fold_n(ecx, a, 2);
  gb_mix((u32)I32(ecx, 0x60));
  if (gb_in_pool(a[0])) for (s32 i = 0; i < a[1] && i < 0x40 && gb_in_pool(a[0] + (u32)i); i++) ((u8 *)a[0])[i] = (u8)gb_rand();
  return (s32)a[1];
}
static s32 gb_long(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3); return gb_rand() & 1 ? gb_r(0, 6) : (s32)(gb_word() & 0xffffff00u) | gb_r(0, 6) ; }
static s32 gb_count(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 5); return gb_r(0, 6); }
static s32 gb_alloc(u32 ecx, const u32 *a) { gb_mix(a[0]); return (s32)g_gb_pool[g_gb_np++ % 6]; }
static s32 gb_new(u32 ecx, const u32 *a) { gb_mix(a[0]); if (a[0] == 0x1338) return GLOBAL(0x004a3a74, u32) || gb_rand() % 3 ? (s32)g_gb_bank2 : 0; return (s32)g_gb_pool[g_gb_np++ % 6]; }
static u32 g_gb_nlong;
/* the count (the seventh long) small, the colour levels anything */
static s32 gb_readlong(u32 ecx, const u32 *a) { return ++g_gb_nlong == 7 ? gb_count(ecx, a) : gb_long(ecx, a); }
static const u32 g_gb_tabs[] = {0x004aa550, 0x004a9f88, 0x004aa850, 0x004aa950, 0x004a9c20, 0x004aa1a8, 0x004a9d20, 0x004aa650, 0x004aa750};
enum { GB_NT = sizeof g_gb_tabs / 4 };
static u32 gb_state(void) {
  u32 h = (u32)g_gb_np * 7 + B(0x004a3a48) + 3u * B(0x0049f718) + 5u * GLOBAL(0x004a3a74, u32);
  for (int k = 0; k < GB_NT; k++) for (int i = 0; i < 0x100; i++) h = h * 31 + ((u8 *)g_gb_tabs[k])[i];
  for (int i = 0; i < 0x60; i++) h = h * 31 + g_gb_g[i];
  for (int i = 0; i < 0xa4; i++) h = h * 31 + g_gb_f[i];
  for (int k = 0; k < 6; k++) for (int i = 0; i < 0x40; i++) h = h * 31 + g_gb_pool[k][i];
  for (int i = 0; i < 0x1400; i += 4) h = h * 31 + *(u32 *)(g_gb_bank + i);
  for (int i = 0; i < 0x1400; i += 4) h = h * 31 + *(u32 *)(g_gb_bank2 + i);
  return h;
}
static int t_globload(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 1, 0, 1, 0, 0, gb_fatal}, {0x004834e0, 0, 1, 0, 0, 0, gb_this}, {0x00489980, 3, 1, 0, 0, 0, gb_path},
    {0x00483a00, 4, 1, 0, 0, 0, gb_open}, {0x00483b10, 0, 1, 0, 0, 0, gb_f0}, {0x00483c50, 2, 1, 0, 0, 0, gb_read},
    {0x00483e70, 0, 1, 0, 0, 0, gb_readlong}, {0x00484090, 0, 1, 0, 0, 0, gb_f0}, {0x004835b0, 2, 1, 0, 0, 0, gb_find},
    {0x00483830, 2, 1, 0, 0, 0, gb_find}, {0x00483950, 0, 1, 0, 0, 0, gb_f0}, {0x00480b0b, 1, 0, 1, 0, 0, gb_alloc},
    {0x00480c92, 1, 0, 1, 0, 0, gb_f1}, {0x00491080, 1, 0, 1, 0, 0, gb_new}, {0x0040f140, 1, 1, 0, 0, 0, gb_f1},
    {0x0040f410, 1, 1, 0, 0, 0, gb_f1}, {0x0040f680, 1, 0, 0, 0, 0, gb_f1}, {0x00438b60, 0, 1, 0, 0, 0, gb_f0},
    {0x00438980, 2, 1, 0, 0, 0, gb_f2}, {0x00438f60, 4, 1, 0, 0, 0, gb_f4}, {0x00444d90, 0, 1, 0, 0, 0, gb_this},
    {0x00444b90, 1, 1, 0, 0, 0, gb_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof globload_hooks / sizeof globload_hooks[0] - 1 };
  static TraceDef wd[ND];
  static u8 keept[GB_NT][0x100];
  for (int k = 0; k < GB_NT; k++) for (int i = 0; i < 0x100; i++) keept[k][i] = ((u8 *)g_gb_tabs[k])[i];
  u8 keepb0 = B(0x004a3a48), keepb1 = B(0x0049f718);
  u32 keepbank = GLOBAL(0x004a3a74, u32);
  int bad = 0;
  for (int it = 0; it < 2400; it++) {
    const Hook *hk = &globload_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gb_seed = seed; g_gb_fold = 0; g_gb_np = 0; g_gb_nlong = 0;
      for (int k = 0; k < GB_NT; k++) for (int i = 0; i < 0x100; i++) ((u8 *)g_gb_tabs[k])[i] = (u8)gb_rand();
      for (int i = 0; i < 0x60; i += 4) *(u32 *)(g_gb_g + i) = gb_word();
      for (int i = 0; i < 0xa4; i += 4) *(u32 *)(g_gb_f + i) = gb_word();
      I32(g_gb_f, 0x90) = gb_r(0, 0x30); I32(g_gb_f, 0x94) = gb_r(0, 999);
      for (int k = 0; k < 6; k++) for (int i = 0; i < 0x40; i++) g_gb_pool[k][i] = (u8)gb_rand();
      for (int i = 0; i < 0x1400; i += 4) *(u32 *)(g_gb_bank + i) = gb_rand() & 1 ? 0 : gb_word();
      for (int i = 0; i < 0x1400; i += 4) *(u32 *)(g_gb_bank2 + i) = gb_rand() & 1 ? 0 : gb_word();   /* the new bank */
      I32(g_gb_bank, 8) = gb_rand() & 1 ? (gb_rand() & 1 ? gb_r(0x21, 0x23) : gb_r(0, 0x23)) : (s32)gb_word();
      B(0x004a3a48) = gb_rand() % 4 ? 1 : 0;
      B(0x0049f718) = gb_rand() & 1;
      GLOBAL(0x004a3a74, u8 *P32) = gb_rand() & 1 ? g_gb_bank : 0;
      s32 which = gb_rand() & 1 ? 1 : gb_r(-1, 3);
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      switch (x) {
        case 0x0040e9f0: ((void(__thiscall *)(u8 *))fn)(g_gb_g); break;
        case 0x0040f140: case 0x0040f410: ((void(__thiscall *)(u8 *, u8 *))fn)(g_gb_g, g_gb_f); break;
        case 0x0040f4a0: ((void(__thiscall *)(u8 *, s32))fn)(g_gb_g, which); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gb_state(); fo[s] = g_gb_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int k = 0; k < GB_NT; k++) for (int i = 0; i < 0x100; i++) ((u8 *)g_gb_tabs[k])[i] = keept[k][i];
  B(0x004a3a48) = keepb0; B(0x0049f718) = keepb1; GLOBAL(0x004a3a74, u32) = keepbank;
  return bad;
}
const Test globload_tests[] = {{"globals loading", t_globload}, {0}};
#else
const Test globload_tests[] = {{0}};
#endif
