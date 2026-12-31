/* The debug overlays drawn over the flight view: frame rate and the
   music bank's tunes (0x4a271c), and the timing breakdown (0x4a2718). Ported from
   the assembly. */
#include "../port.h"
#include "trace.h"

#define sprintf_ ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define Font_DrawString ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u32))
#define Mem_FreeBytes ORIG(0x00485e40, u32(__cdecl *)(void))   /* (both stubs in this build) */
#define Mem_ToKB ORIG(0x00485e50, s32(__cdecl *)(u32))
#define Heap_Used ORIG(0x00480d4a, s32(__cdecl *)(void))
#define Heap_Free ORIG(0x00480d7e, s32(__cdecl *)(void))
#define X_FrameStats ORIG(0x00420ae0, void(__cdecl *)(void))
#define CLIP GLOBAL(0x0049f97c, u8 *P32)
#define FONT GLOBAL(0x004a2714, u32)
#define G(a) GLOBAL(a, s32)
static void line(s32 x, s32 y, const char *s) { Font_DrawString(CLIP, x, y, FONT, s, 0x004aa1a8); }

/* 00420ae0 */
void __cdecl Debug_DrawFrameStats(void) {
  char s[0x12c];
  if (!GLOBAL(0x004a271c, u8)) return;
  sprintf_(s, (const char *)0x004a297c, (G(0x004ab228) + 0x80) >> 8, G(0x004a26d8));
  line(0, 0xf, s);
  u8 *r = GLOBAL(0x004a3a74, u8 *P32);
  if (!r) return;
  sprintf_(s, (const char *)0x004a2968, *(s32 *)(r + 0xc));
  line(4, *(s32 *)(CLIP + 8) + 4, s);
  sprintf_(s, (const char *)0x004a2954, *(s32 *)(GLOBAL(0x004a3a74, u8 *P32) + 4));
  line(4, *(s32 *)(CLIP + 8) + 0x18, s);
  sprintf_(s, (const char *)0x004a2940, *(s32 *)(GLOBAL(0x004a3a74, u8 *P32) + 8));
  line(4, *(s32 *)(CLIP + 8) + 0x22, s);
}

/* 00420c30 */
void __cdecl Debug_DrawTimingStats(void) {
  char s[0x12c];
  if (GLOBAL(0x004a2718, u8)) {
    X_FrameStats();
    sprintf_(s, (const char *)0x004a2ae8, G(0x004a26e8));
    line(0, 0xa, s);
    s32 t = G(0x004ab630);
    sprintf_(s, (const char *)0x004a2acc, t - G(0x004ab628), G(0x004ab658) - t);
    line(0, 0x14, s);
    t = G(0x004ab640);
    sprintf_(s, (const char *)0x004a2ab0, t - G(0x004ab658), G(0x004ab660) - t);
    line(0, 0x1e, s);
    sprintf_(s, (const char *)0x004a2a94, G(0x004ab638) - G(0x004ab660), G(0x004ab650));
    line(0, 0x28, s);
    sprintf_(s, (const char *)0x004a2a88, G(0x004a2730));
    line(0, 0x32, s);
    u32 swap = Mem_FreeBytes();   /* (the original leaves it pushed: the second value) */
    sprintf_(s, (const char *)0x004a2a60, Mem_ToKB(swap), swap);
    line(0, 0x3c, s);
    sprintf_(s, (const char *)0x004a2a4c, G(0x004a3fe0) - G(0x004a3fd8));
    line(0, 0x46, s);
    sprintf_(s, (const char *)0x004a2a2c, G(0x004a7f90), G(0x004a4b0c));
    line(0, 0x50, s);
    s32 used = Heap_Used();
    sprintf_(s, (const char *)0x004a2a04, used, Heap_Free());
    line(0, 0x5a, s);
    sprintf_(s, (const char *)0x004a29ec, G(0x004a21f8));
    line(0, 0x64, s);
    sprintf_(s, (const char *)0x004a29cc, G(0x004a2ddc), G(0x004a2de0), (u32)GLOBAL(0x004a2de4, u8));
    line(0, 0x6e, s);
    u32 jy = GLOBAL(0x004a9b94, u16), jx = GLOBAL(0x004a9b92, u16);
    s32 dy = (s32)jy - G(0x004a9b98), dx = (s32)jx - G(0x004a9b78);
    s32 qy = (dy < 0 ? -dy : dy) >= 10 ? dy / 15 : 0;
    s32 qx = (dx < 0 ? -dx : dx) >= 10 ? dx / 20 : 0;
    sprintf_(s, (const char *)0x004a2994, jx, jy, qx, qy);
    line(0, 0x78, s);
  }
  G(0x004a4930) = 0;
}

/* 00420fe0: the timing overlay in the stats font, then the terrain's
   own (vt +0x24) */
#define FontRef_Get ORIG(0x00459250, u32(__fastcall *)(u8 *))
#define X_TimingStats ORIG(0x00420c30, void(__cdecl *)(void))
void __cdecl Debug_DrawOverlay(void) {
  if (!GLOBAL(0x004a2718, u8)) return;
  FONT = FontRef_Get((u8 *)0x004ab128);
  X_TimingStats();
  u8 *t = GLOBAL(0x004a2708, u8 *P32);
  if (t) ((void(__fastcall *)(u8 *))(*(void *P32 *P32 *)t)[0x24 / 4])(t);
}

const Hook debugstats_hooks[] = {
  {0x00420fe0, (void *)Debug_DrawOverlay, "FUN_00420fe0"},
  {0x00420ae0, (void *)Debug_DrawFrameStats, "Debug_DrawFrameStats"},
  {0x00420c30, (void *)Debug_DrawTimingStats, "Debug_DrawTimingStats"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every global the overlays read randomised; sprintf and the
   font stubbed so each string's format and arguments are logged */
static u32 g_ds_n;
static u32 g_ds_fold;
static s32 ds_sprintf(u32 ecx, const u32 *a) {   /* the format and as many arguments as it takes */
  const char *f = (const char *)a[1];
  u32 n = 0;
  for (int i = 0; f[i]; i++) if (f[i] == '%') { if (f[i + 1] == '%') i++; else n++; }
  g_ds_fold = g_ds_fold * 31 + a[1];
  for (u32 k = 0; k < n; k++) g_ds_fold = g_ds_fold * 31 + a[2 + k];
  return 0;
}
static s32 ds_rand(u32 ecx, const u32 *a) { g_ds_n = g_ds_n * 1103515245u + 12345u; return (s32)((g_ds_n >> 8) % 5000); }   /* (the same on both sides) */
static s32 ds_font(u32 ecx, const u32 *a) { return 0x00ab0000 + (s32)(g_ds_n++); }
static u8 g_ds_clip[0x40], g_ds_rs[0x40], g_ds_tvt[0x40], g_ds_ter[0x10];
static int t_debugstats(void) {
  static const u32 gl[] = {0x4a26d8, 0x4ab228, 0x4a26e8, 0x4ab630, 0x4ab658, 0x4ab628, 0x4ab640, 0x4ab660, 0x4ab638, 0x4ab650,
                           0x4a2730, 0x4a3fe0, 0x4a3fd8, 0x4a4b0c, 0x4a7f90, 0x4a21f8, 0x4a2ddc, 0x4a2de0, 0x4a2de4, 0x4a9b94,
                           0x4a9b98, 0x4a9b78, 0x4a4930, 0x4a2714};
  enum { NG = sizeof gl / sizeof gl[0] };
  u32 gsave[NG]; for (int k = 0; k < NG; k++) gsave[k] = *(u32 *)gl[k];
  u32 sv[6] = {GLOBAL(0x0049f97c, u32), GLOBAL(0x004a3a74, u32), GLOBAL(0x004a2708, u32), GLOBAL(0x004a271c, u8), GLOBAL(0x004a2718, u8), 0};
  static const TraceDef defs[] = {
    {0x00490820, 1, 0, 1, 0, 0, ds_sprintf}, {0x004753e1, 6, 0, 1}, {0x00485e40, 0, 0, 1, 0, 0, ds_rand}, {0x00485e50, 1, 0, 1, 0, 0, ds_rand},
    {0x00480d4a, 0, 0, 1, 0, 0, ds_rand}, {0x00480d7e, 0, 0, 1, 0, 0, ds_rand}, {0x00459250, 0, 1, 0, 0, 0, ds_font},
    {0x00420ae0, 0, 0, 1}, {0x00420c30, 0, 0, 1}, {0, 0, 1, 0},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  int bad = 0;
  for (int it = 0; it < 3000; it++) {
    const Hook *hk = &debugstats_hooks[it % 3];
    u32 x = hk->addr, gv[NG];
    for (int k = 0; k < NG; k++) gv[k] = rng_next() % 7 ? rng_next() % 0x20000 - 0x8000 : rng_next();
    gv[19] = rng_next() & 0xffff;   /* (the joystick words beside it are kept) */
    u32 cy = rng_next() % 400, rs[3] = {rng_next(), rng_next(), rng_next()}, flags = rng_next(), seed = rng_next();
    u32 h[2], o[2][3];
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < NG; k++) if (k == 19) *(u16 *)gl[k] = (u16)gv[k]; else if (k == 18) *(u8 *)gl[k] = (u8)gv[k]; else *(u32 *)gl[k] = gv[k];
      *(u32 *)(g_ds_clip + 8) = cy;
      for (int k = 0; k < 3; k++) *(u32 *)(g_ds_rs + 4 + 4 * k) = rs[k];
      GLOBAL(0x0049f97c, u8 *P32) = g_ds_clip;
      GLOBAL(0x004a3a74, u8 *P32) = (flags & 1) ? g_ds_rs : 0;
      GLOBAL(0x004a2708, u8 *P32) = (flags & 2) ? g_ds_ter : 0;
      GLOBAL(0x004a271c, u8) = (u8)((flags & 4) ? 0 : flags >> 8);
      GLOBAL(0x004a2718, u8) = (u8)((flags & 8) ? 0 : flags >> 16);
      g_ds_n = seed & 0xff; g_ds_fold = 0;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      trace_begin(wd, ND);
      *(void *P32 *)g_ds_ter = g_ds_tvt; *(void *P32 *)(g_ds_tvt + 0x24) = g_trace_thunks[ND - 1];
      ((void(__cdecl *)(void))(s ? hk->fn : (void *)x))();
      trace_end();
      h[s] = trace_hash();
      o[s][0] = GLOBAL(0x004a4930, u32); o[s][1] = GLOBAL(0x004a2714, u32); o[s][2] = g_ds_fold;
    }
    int dd = h[0] != h[1] || o[0][0] != o[1][0] || o[0][1] != o[1][1] || o[0][2] != o[1][2];
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x 4930 %x/%x font %x/%x\n", hk->name, it, h[0], h[1], o[0][0], o[1][0], o[0][1], o[1][1]);
    bad += dd;
  }
  for (int k = 0; k < NG; k++) if (k == 19) *(u16 *)gl[k] = (u16)gsave[k]; else if (k == 18) *(u8 *)gl[k] = (u8)gsave[k]; else *(u32 *)gl[k] = gsave[k];
  GLOBAL(0x0049f97c, u32) = sv[0]; GLOBAL(0x004a3a74, u32) = sv[1]; GLOBAL(0x004a2708, u32) = sv[2];
  GLOBAL(0x004a271c, u8) = (u8)sv[3]; GLOBAL(0x004a2718, u8) = (u8)sv[4];
  return bad;
}
const Test debugstats_tests[] = {{"debug overlays", t_debugstats}, {0}};
#else
const Test debugstats_tests[] = {{0}};
#endif
