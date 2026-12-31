/* The hint bar (GumpT1F9, vtable 49b940, on the animation gump): the
   hover hints of a screen (TITL form, text by language: +98 rows of +94
   bytes at +9c, each row's x at +a4) drawn centred near the bottom in
   font +90 at y +a0; the hint shown is 4a11c8, redrawn when 4a11c4 is
   set. The delay gump (GumpT1FA, vtable 49b990): its command after DELY
   ticks. Ported from the assembly (WC3W.EXE 415380-4158a1). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define SRC_GC ((const char *)0x004a19d0)
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)
#define HINTS_ON GLOBAL(0x004a11c0, s32)
#define HINT_DIRTY GLOBAL(0x004a11c4, s32)
#define HINT GLOBAL(0x004a11c8, s32)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_ReadString ORIG(0x004839a0, void(__thiscall *)(u8 *, u8 *))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Font_Height ORIG(0x00475218, s32(__cdecl *)(u8 *))
#define Font_GetGlyph ORIG(0x0047522b, s32(__cdecl *)(u8 *, s32))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define Mission_Command45df30 ORIG(0x0045df30, void(__cdecl *)(s32, s32))
#define GumpPlain_ctor ORIG(0x00401360, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define GumpPlain_dtor ORIG(0x004013c0, void(__fastcall *)(u8 *))
#define X_AnimCtor2 ORIG(0x004026d0, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define X_AnimDtor ORIG(0x00402720, void(__fastcall *)(u8 *))
#define X_T1F9Dtor ORIG(0x00415630, void(__fastcall *)(u8 *))
#define X_T1FADtor ORIG(0x00415870, void(__fastcall *)(u8 *))

static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }

/* 00415380 */
u8 *__thiscall GumpT1F9_ctor(u8 *g, u8 *f, u8 *parent, s32 id, u32 mask) {
  X_AnimCtor2(g, parent, id, mask);
  *(u32 *)g = 0x0049b940;
  if (!FindForm(f, 0x4e524353, 0)) { File_Close(f); FatalError((const char *)0x004a1c30, SRC_GC, 0xc17); }
  if (!FindForm(f, 0x4c544954, 0)) { File_Close(f); FatalError((const char *)0x004a1c94, SRC_GC, 0xc1d); }
  if (!((LANGUAGE == 2 && FindChunk(f, 0x5f455246, 0)) || (LANGUAGE == 1 && FindChunk(f, 0x5f524547, 0)) || FindChunk(f, 0x5f474e45, 0))) {
    File_Close(f);
    FatalError((const char *)0x004a1c5c, SRC_GC, 0xc2a);
  }
  I32(g, 0x94) = File_ReadLong(f);
  I32(g, 0x98) = File_ReadLong(f);
  I32(g, 0x94) += 1;
  P(g, 0x9c) = Mem_Alloc(I32(g, 0x98) * I32(g, 0x94));
  for (s32 i = 0; i < I32(g, 0x98); i++) File_ReadString(f, P(g, 0x9c) + I32(g, 0x94) * i);
  iff_skip(f);
  IffFile_ExitForm(f);
  IffFile_ExitForm(f);
  u8 *font = P(FONTS, 0x18);
  P(g, 0x90) = font;
  s32 bottom = I32(*(u8 *P32 *)SCREEN, 8);
  I32(g, 0xa0) = bottom - Font_Height(font) - 10;
  s32 h = Font_Height(P(g, 0x90));
  I32(g, 0x24) = 0;
  I32(g, 0x28) = I32(g, 0xa0);
  I32(g, 0x30) = h + I32(g, 0xa0);
  I32(g, 0x2c) = 0x27f;
  P(g, 0xa4) = Mem_Alloc(I32(g, 0x98) * 4);
  for (s32 i = 0; i < I32(g, 0x98); i++) {
    s32 w = 0, j = 0;
    u8 *row = P(g, 0x9c) + I32(g, 0x94) * i;
    if (row[0]) {
      while (j < I32(g, 0x94)) {
        j++;
        w += Font_GetGlyph(P(g, 0x90), (s8)P(g, 0x9c)[I32(g, 0x94) * i + j - 1]);
        if (!P(g, 0x9c)[I32(g, 0x94) * i + j]) break;
      }
    }
    ((s32 *)P(g, 0xa4))[i] = (I32(*(u8 *P32 *)SCREEN, 4) - w) / 2;
  }
  HINT_DIRTY = 0;
  HINT = -1;
  return g;
}
/* 00415630 */
void __fastcall GumpT1F9_dtor(u8 *g) {
  *(u32 *)g = 0x0049b940;
  if (P(g, 0x9c)) Mem_Free(P(g, 0x9c));
  if (P(g, 0xa4)) Mem_Free(P(g, 0xa4));
  X_AnimDtor(g);
}
/* 00415610 */
u8 *__thiscall GumpT1F9_Destroy(u8 *g, u32 flags) {
  X_T1F9Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00415670 */
void __cdecl Gump_ClearHoverHint(void) {
  HINT = -1;
  HINT_DIRTY = 1;
}
/* 00415690 */
void __cdecl Gump_SetHoverHint(s32 n) {
  if (n == HINT) return;
  HINT_DIRTY = 1;
  HINT = n;
}
/* 004156b0 */
void __thiscall GumpT1F9_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  if (HINT < -1 || I32(g, 0x98) <= HINT) FatalError((const char *)0x004a1cc0, SRC_GC, 0xc9d);
  if (HINTS_ON && HINT != -1) {
    crt_sprintf(buf, (const char *)0x004a05a4, P(g, 0x9c) + I32(g, 0x94) * HINT);
    DrawText(SCREEN, ((s32 *)P(g, 0xa4))[HINT], I32(g, 0xa0), I32(g, 0x90), buf, (u8 *)0x004aa650);
  }
  if (!I32(g, 0x78)) I32(g, 0x40) = 0;
}
/* 00415770 */
void __thiscall GumpT1F9_OnTick(u8 *g, u32 *ev) {
  if (!HINT_DIRTY) return;
  I32(g, 0x40) = 1;
  HINT_DIRTY = 0;
}

/* 00415790 */
u8 *__thiscall GumpT1FA_ctor(u8 *g, u8 *f, u8 *parent, s32 id, u32 mask) {
  GumpPlain_ctor(g, parent, id, mask);
  I32(g, 0x54) = 0;
  *(u32 *)g = 0x0049b990;
  if (!FindForm(f, 0x594c4544, 0)) { File_Close(f); FatalError((const char *)0x004a1d10, SRC_GC, 0xcc7); }
  if (FindChunk(f, 0x4b434954, 0)) { I32(g, 0x54) = File_ReadLong(f); iff_skip(f); }
  else { File_Close(f); FatalError((const char *)0x004a1ce4, SRC_GC, 0xcd1); }
  IffFile_ExitForm(f);
  return g;
}
/* 00415870 */
void __fastcall GumpT1FA_dtor(u8 *g) { *(u32 *)g = 0x0049b990; GumpPlain_dtor(g); }
/* 00415850 */
u8 *__thiscall GumpT1FA_Destroy(u8 *g, u32 flags) {
  X_T1FADtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00415880 */
void __thiscall GumpT1FA_OnTick(u8 *g, u32 *ev) {
  s32 v = I32(g, 0x54);
  if (v) { I32(g, 0x54) = v - 1; return; }
  if (I32(g, 0x44) != -1) Mission_Command45df30(I32(g, 0x44), -1);
}

const Hook gumphint_hooks[] = {
  {0x00415380, (void *)GumpT1F9_ctor, "GumpT1F9_ctor"},
  {0x00415610, (void *)GumpT1F9_Destroy, "GumpT1F9_Destroy"},
  {0x00415630, (void *)GumpT1F9_dtor, "GumpT1F9_dtor"},
  {0x00415670, (void *)Gump_ClearHoverHint, "Gump_ClearHoverHint"},
  {0x00415690, (void *)Gump_SetHoverHint, "Gump_SetHoverHint"},
  {0x004156b0, (void *)GumpT1F9_Draw, "GumpT1F9_Draw"},
  {0x00415770, (void *)GumpT1F9_OnTick, "GumpT1F9_OnTick"},
  {0x00415790, (void *)GumpT1FA_ctor, "GumpT1FA_ctor"},
  {0x00415850, (void *)GumpT1FA_Destroy, "GumpT1FA_Destroy"},
  {0x00415870, (void *)GumpT1FA_dtor, "GumpT1FA_dtor"},
  {0x00415880, (void *)GumpT1FA_OnTick, "GumpT1FA_OnTick"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gh_seed, g_gh_fold, g_gh_ev[8];
static u8 g_gh_g[0xb0], g_gh_f[0xa0], g_gh_fonts[0x20], g_gh_bm[0x10], *g_gh_scr, g_gh_parent[4], g_gh_mem[2][0x200];
static int g_gh_na;
static u32 gh_rand(void) { g_gh_seed = g_gh_seed * 1103515245u + 12345u; return g_gh_seed >> 8; }
static s32 gh_r(s32 lo, s32 hi) { return lo + (s32)(gh_rand() % (u32)(hi - lo + 1)); }
static u32 gh_word(void) { return ((gh_rand() << 8) ^ gh_rand()) | 0x10000000u; }
static u32 gh_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gh_mix(u32 v) { g_gh_fold = g_gh_fold * 31 + v; }
static s32 gh_fold_n(u32 ecx, const u32 *a, int n) { u32 v = gh_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gh_canon(a[i]); gh_mix(v); return (s32)gh_word(); }
static s32 gh_f0(u32 ecx, const u32 *a) { return gh_fold_n(ecx, a, 0); }
static s32 gh_f1(u32 ecx, const u32 *a) { return gh_fold_n(ecx, a, 1); }
static s32 gh_f2(u32 ecx, const u32 *a) { return gh_fold_n(ecx, a, 2); }
static s32 gh_this3(u32 ecx, const u32 *a) { gh_fold_n(ecx, a, 3); return (s32)ecx; }
static s32 gh_find(u32 ecx, const u32 *a) { gh_mix(gh_canon(ecx) + 3 * a[0] + 5 * a[1]); return gh_rand() % 5 ? 1 : 0; }
static int g_gh_nl;
/* the row size, then the row count, small; other reads any value */
static s32 gh_long(u32 ecx, const u32 *a) { gh_mix(gh_canon(ecx)); I32(ecx, 0x90) = gh_r(0, 0x30); I32(ecx, 0x94) = gh_r(0, 999); int k = g_gh_nl++; return k == 0 ? gh_r(0, 15) : k == 1 ? gh_r(0, 12) : gh_r(-5, 200); }
static s32 gh_str(u32 ecx, const u32 *a) {
  gh_mix(gh_canon(ecx) + 3 * gh_canon(a[0]));
  u8 *d = (u8 *)a[0];
  int n = gh_r(0, 6);
  for (int i = 0; i < n; i++) d[i] = (u8)('a' + gh_r(0, 25));
  d[n] = 0;
  return 0;
}
static s32 gh_fatal(u32 ecx, const u32 *a) { gh_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gh_alloc(u32 ecx, const u32 *a) { gh_mix(a[0]); return (s32)g_gh_mem[g_gh_na++ & 1]; }
static s32 gh_height(u32 ecx, const u32 *a) { gh_mix(a[0]); return gh_r(4, 20); }
static s32 gh_glyph(u32 ecx, const u32 *a) { gh_mix(a[0] + 3 * a[1]); return gh_r(0, 12); }
static s32 gh_sprintf(u32 ecx, const u32 *a) { gh_mix(gh_canon(a[0]) + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gh_text(u32 ecx, const u32 *a) { gh_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * gh_canon(a[4]) + 13 * a[5]); return 0; }
static u32 gh_state(void) {
  u32 h = ((u32)HINT * 31 + (u32)HINT_DIRTY) * 31 + (u32)g_gh_na;
  for (int i = 0; i < 0xb0; i += 4) h = h * 31 + *(u32 *)(g_gh_g + i);
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_gh_f + i);
  for (int k = 0; k < 2; k++) for (int i = 0; i < 0x200; i += 4) h = h * 31 + *(u32 *)(g_gh_mem[k] + i);
  return h;
}
static int t_gumphint(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gh_fatal}, {0x00490810, 1, 0, 1, 0, 0, gh_f1}, {0x00480b0b, 1, 0, 1, 0, 0, gh_alloc},
    {0x00480c92, 1, 0, 1, 0, 0, gh_f1}, {0x00490820, 3, 0, 1, 0, 0, gh_sprintf}, {0x004835b0, 2, 1, 0, 0, 0, gh_find},
    {0x00483830, 2, 1, 0, 0, 0, gh_find}, {0x00483e70, 0, 1, 0, 0, 0, gh_long}, {0x004839a0, 1, 1, 0, 0, 0, gh_str},
    {0x00483b10, 0, 1, 0, 0, 0, gh_f0}, {0x00483950, 0, 1, 0, 0, 0, gh_f0}, {0x00475218, 1, 0, 1, 0, 0, gh_height},
    {0x0047522b, 2, 0, 1, 0, 0, gh_glyph}, {0x004753e1, 6, 0, 1, 0, 0, gh_text}, {0x0045df30, 2, 0, 1, 0, 0, gh_f2},
    {0x00401360, 3, 1, 0, 0, 0, gh_this3}, {0x004013c0, 0, 1, 0, 0, 0, gh_f0}, {0x004026d0, 3, 1, 0, 0, 0, gh_this3},
    {0x00402720, 0, 1, 0, 0, 0, gh_f0}, {0x00415630, 0, 1, 0, 0, 0, gh_f0}, {0x00415870, 0, 1, 0, 0, 0, gh_f0},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumphint_hooks / sizeof gumphint_hooks[0] - 1 };
  static TraceDef wd[ND];
  u32 keep[6] = {(u32)SCREEN, (u32)FONTS, (u32)HINTS_ON, (u32)HINT_DIRTY, (u32)HINT, (u32)LANGUAGE};
  int bad = 0;
  for (int it = 0; it < 4400; it++) {
    const Hook *hk = &gumphint_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gh_seed = seed; g_gh_fold = 0; g_gh_na = 0; g_gh_nl = 0;
      for (int i = 0; i < 0xb0; i += 4) *(u32 *)(g_gh_g + i) = gh_rand() & 1 ? (u32)gh_r(-1, 9) : gh_word();
      I32(g_gh_g, 0x94) = gh_r(1, 16); I32(g_gh_g, 0x98) = gh_r(0, 10);
      for (int k = 0; k < 2; k++) for (int i = 0; i < 0x200; i++) g_gh_mem[k][i] = gh_rand() & 3 ? (u8)('a' + gh_r(0, 25)) : 0;
      P(g_gh_g, 0x9c) = g_gh_mem[0]; P(g_gh_g, 0xa4) = g_gh_mem[1];
      if (x == 0x00415630 && (gh_rand() & 1)) P(g_gh_g, 0x9c) = 0;
      for (int i = 0; i < 0xa0; i += 4) *(u32 *)(g_gh_f + i) = gh_word();
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_gh_fonts + i) = gh_word();
      I32(g_gh_bm, 4) = gh_rand() % 4 ? gh_r(300, 660) : gh_r(0, 41);   /* (narrow: the centring halves negative widths) */ I32(g_gh_bm, 8) = gh_r(190, 500);
      g_gh_scr = g_gh_bm; SCREEN = (u8 *)&g_gh_scr; FONTS = g_gh_fonts;
      HINTS_ON = gh_rand() & 1 ? (s32)gh_word() : 0; HINT_DIRTY = gh_rand() & 1 ? (s32)gh_word() : 0;
      HINT = gh_rand() & 3 ? gh_r(-1, I32(g_gh_g, 0x98) - 1) : gh_r(-3, 12);
      if (HINT > I32(g_gh_g, 0x98) || HINT < -1) HINT = -1;   /* (past the rows the original indexes further; one past stays in the buffers) */
      LANGUAGE = gh_r(0, 3);
      for (int i = 0; i < 8; i++) g_gh_ev[i] = gh_word();
      s32 a0 = gh_r(-1, 9);
      u32 w1 = gh_word();
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00415380: case 0x00415790: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, s32, u32))fn)(g_gh_g, g_gh_f, g_gh_parent, a0, w1); break;
        case 0x00415610: case 0x00415850: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_gh_g, (u32)gh_r(0, 3)); break;
        case 0x00415630: case 0x00415870: ((void(__fastcall *)(u8 *))fn)(g_gh_g); break;
        case 0x00415670: ((void(__cdecl *)(void))fn)(); break;
        case 0x00415690: ((void(__cdecl *)(s32))fn)(gh_rand() & 1 ? HINT : gh_r(-1, 9)); break;
        case 0x004156b0: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_gh_g, gh_r(0, 300), gh_r(0, 200)); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gh_g, g_gh_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gh_state(); rv[s] = r; fo[s] = g_gh_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  SCREEN = (u8 *)keep[0]; FONTS = (u8 *)keep[1]; HINTS_ON = (s32)keep[2]; HINT_DIRTY = (s32)keep[3]; HINT = (s32)keep[4]; LANGUAGE = (s32)keep[5];
  return bad;
}
const Test gumphint_tests[] = {{"hint bar", t_gumphint}, {0}};
#else
const Test gumphint_tests[] = {{0}};
#endif
