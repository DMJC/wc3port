/* The game's pointer (vtable 49d140, on PointerBase 4705d0): +14 / +16
   the position (words), +18 / +1c the gump under it (hover id), +20 the
   frame bank (5 frames each), +24 / +28 the position kept as a fraction
   of the screen, +2c / +2e the hotspot, +30 the frame, +34 hidden,
   +38..+44 the rectangle drawn, +48 a save buffer, +4c the shape (SHAP),
   +50 the view and +54 the bitmap under the pointer. Ported from the
   assembly (WC3W.EXE 458960-458f22). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define SRC_PTR ((const char *)0x004a4b84)
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define PointerBase_ctor ORIG(0x004705d0, u8 *(__fastcall *)(u8 *))
#define PointerBase_Show ORIG(0x004705f0, void(__fastcall *)(u8 *))
#define PointerBase_Hide ORIG(0x00470630, void(__fastcall *)(u8 *))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_Read ORIG(0x00483c50, void(__thiscall *)(u8 *, u8 *, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Mouse_SetBounds ORIG(0x004709e0, void(__cdecl *)(s32, s32, s32, s32))
#define Mouse_SetPos ORIG(0x00470930, void(__cdecl *)(s32, s32))
#define FixedMul ORIG(0x00490694, s32(__cdecl *)(s32, s32))
#define FixedDiv ORIG(0x004906c4, s32(__cdecl *)(s32, s32))
#define Shape_FrameSize ORIG(0x00475c7e, u32(__cdecl *)(u8 *, s32))
#define Shape_FrameHotspot ORIG(0x00475ca0, u32(__cdecl *)(u8 *, s32))
#define Shape_FrameCount ORIG(0x00475dfe, s32(__cdecl *)(u8 *))
#define Shape_Draw ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define Surface_Blit ORIG(0x00473687, void(__cdecl *)(u8 *, s32, s32, u8 *, s32, s32, s32))
#define X_SetFrame ORIG(0x00458d00, void(__thiscall *)(u8 *, s32))
#define VSETPOS(p) ((void(__thiscall *)(u8 *, u32, u32, u32, u32))(*(void *P32 *P32 *)(p))[0x14 / 4])

/* 00458960: (f the file at the pointer's form) */
u8 *__thiscall Pointer_ctor(u8 *p, u8 *f, u32 form) {
  PointerBase_ctor(p);
  U16(p, 0x14) = 0;
  *(u32 *)p = 0x0049d140;
  U16(p, 0x16) = 0;
  I32(p, 0x24) = 0;
  I32(p, 0x28) = 0;
  I32(p, 0x34) = 1;
  I32(p, 0x18) = -1;
  I32(p, 0x20) = 1;
  I32(p, 0x1c) = -1;
  if (!FindForm(f, form, 0)) {
    File_Close(f);
    FatalError((const char *)0x004a4b60, SRC_PTR, 0x40);
  }
  if (FindChunk(f, 0x50414853, 0)) {
    u8 *buf = Mem_Alloc(I32(f, 0x90));
    P(p, 0x4c) = buf;
    I32(f, 0x60) = I32(f, 0x94) + 8;
    File_Read(f, buf, I32(f, 0x90));
    I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8;
  } else {
    File_Close(f);
    FatalError((const char *)0x0049f400, SRC_PTR, 0x4b);
  }
  IffFile_ExitForm(f);
  X_SetFrame(p, 0);
  P(p, 0x48) = Mem_Alloc((I32(p, 0x40) - I32(p, 0x38) + 1) * (I32(p, 0x44) - I32(p, 0x3c) + 1));
  POINTER = p;
  u8 *bm = op_new(0x14);
  P(p, 0x54) = bm;
  P(bm, 0) = Mem_Alloc((I32(p, 0x40) - I32(p, 0x38) + 1) * (I32(p, 0x44) - I32(p, 0x3c) + 1));
  bm = P(p, 0x54);
  I32(bm, 4) = I32(p, 0x40) - I32(p, 0x38);
  I32(bm, 8) = I32(p, 0x44) - I32(p, 0x3c);
  I32(bm, 0xc) = 0;
  I32(bm, 0x10) = 0;
  u8 *v = op_new(0x14);
  P(p, 0x50) = v;
  P(v, 0) = P(p, 0x54);
  I32(v, 4) = 0;
  I32(v, 8) = 0;
  I32(v, 0xc) = I32(P(p, 0x54), 4);
  I32(v, 0x10) = I32(P(p, 0x54), 8);
  return p;
}
/* 00458b00 (vtable +0) */
u32 __thiscall Pointer_Field10(u8 *p, u32 a, u32 b) { return *(u32 *)(p + 0x10); }
/* 00458b10 */
void __fastcall Pointer_Hide(u8 *p) {
  if (!I32(p, 0x34)) PointerBase_Hide(p);
  I32(p, 0x34) = 1;
}
/* 00458b30 */
void __fastcall Pointer_Show(u8 *p) {
  if (I32(p, 0x34)) PointerBase_Show(p);
  I32(p, 0x34) = 0;
}
/* 00458b50: to the middle of the screen (the global pointer moved) */
void __fastcall Pointer_Center(u8 *p) {
  u8 *s = SCREEN;
  Mouse_SetBounds(I32(s, 4), I32(s, 8), I32(s, 0xc), I32(s, 0x10));
  s32 x = (I32(SCREEN, 0xc) - I32(SCREEN, 4)) / 2;
  U16(p, 0x14) = (u16)x;
  s32 y = (I32(SCREEN, 0x10) - I32(SCREEN, 8)) / 2;
  U16(p, 0x16) = (u16)y;
  /* (only the words of x and y count: the original passes the upper half
     of a saved register with x) */
  VSETPOS(POINTER)(POINTER, 0, 0, (u16)x, (u32)y);
}
/* 00458bc0: the position as a fraction of the screen */
void __fastcall Pointer_SaveRelPos(u8 *p) {
  u8 *s = SCREEN;
  s32 x0 = I32(s, 4), y0 = I32(s, 8);
  s32 w = (I32(s, 0xc) - x0 + 1) << 16, h = (I32(s, 0x10) - y0 + 1) << 16;
  I32(p, 0x24) = FixedDiv(((s32)U16(p, 0x14) - x0 + 1) << 16, w);
  I32(p, 0x28) = FixedDiv(((s32)U16(p, 0x16) - y0 + 1) << 16, h);
}
static s32 trunc16(s32 v) { return v >= 0 ? v >> 16 : -(-v >> 16); }
/* 00458c20: and back, on a screen that may have changed size */
void __fastcall Pointer_RestoreRelPos(u8 *p) {
  u8 *s = SCREEN;
  Mouse_SetBounds(I32(s, 4), I32(s, 8), I32(s, 0xc), I32(s, 0x10));
  s = SCREEN;
  s32 w = (I32(s, 0xc) - I32(s, 4) + 1) << 16, h = (I32(s, 0x10) - I32(s, 8) + 1) << 16;
  s32 bx = trunc16(FixedMul(I32(p, 0x24), w));
  s32 by = trunc16(FixedMul(I32(p, 0x28), h));
  U16(p, 0x14) = bx ? (u16)(I32(SCREEN, 4) + bx - 1) : (u16)I32(SCREEN, 4);
  U16(p, 0x16) = by ? (u16)(I32(SCREEN, 8) + by - 1) : (u16)I32(SCREEN, 8);
  VSETPOS(POINTER)(POINTER, 0, 0, U16(p, 0x14), U16(p, 0x16));
}
/* 00458d00: frame n of the current bank (-1: the current frame's) */
void __thiscall Pointer_SetFrame(u8 *p, s32 n) {
  if (n == -1) {
    n = I32(p, 0x30);
    if (n > 4) n -= 5;
  }
  if (n < 0 || Shape_FrameCount(P(p, 0x4c)) - 1 < n) FatalError((const char *)0x0049f508, SRC_PTR, 0xf4);
  I32(p, 0x30) = I32(p, 0x20) * 5 + n;
  u32 hs = Shape_FrameHotspot(P(p, 0x4c), I32(p, 0x30));
  U16(p, 0x2e) = (u16)hs;
  U16(p, 0x2c) = (u16)((s32)hs >> 16);
  u32 sz = Shape_FrameSize(P(p, 0x4c), I32(p, 0x30));
  s32 x0 = (s32)U16(p, 0x14) - (s32)U16(p, 0x2c);
  I32(p, 0x38) = x0;
  s32 y0 = (s32)U16(p, 0x16) - (s32)U16(p, 0x2e);
  I32(p, 0x3c) = y0;
  I32(p, 0x44) = (s32)(u16)(sz + 1) + y0;
  I32(p, 0x40) = (s32)(u16)(((s32)sz >> 16) + 1) + x0;
}
/* 00458dc0 (vtable +8): moved, erased from the old place if shown */
void __thiscall Pointer_MoveTo(u8 *p, u32 x, u32 y) {
  if (I32(p, 0x34)) return;
  U16(p, 4) = U16(p, 0x14);
  U16(p, 6) = U16(p, 0x16);
  U16(p, 0x14) = (u16)x;
  U16(p, 0x16) = (u16)y;
  if (p[8]) ((void(__fastcall *)(u8 *))(*(void *P32 *P32 *)p)[0x10 / 4])(p);
}
/* 00458e00 (vtable +0x10): the saved pixels back */
void __fastcall Pointer_Erase(u8 *p) {
  if (!I32(p, 0x34)) Surface_Blit(P(p, 0x50), 0, 0, SCREEN, I32(p, 0x38), I32(p, 0x3c), -1);
}
/* 00458e30 (vtable +4): the pixels under it saved, then drawn */
void __thiscall Pointer_Draw(u8 *p, u8 *clip) {
  if (I32(p, 0x34)) return;
  s32 x0 = (s32)U16(p, 0x14) - (s32)U16(p, 0x2c);
  I32(p, 0x40) = I32(p, 0x40) - I32(p, 0x38) + x0;
  I32(p, 0x38) = x0;
  s32 y0 = (s32)U16(p, 0x16) - (s32)U16(p, 0x2e);
  I32(p, 0x44) = I32(p, 0x44) - I32(p, 0x3c) + y0;
  I32(p, 0x3c) = y0;
  Surface_Blit(SCREEN, x0, y0, P(p, 0x50), 0, 0, -1);
  Shape_Draw(SCREEN, P(p, 0x4c), I32(p, 0x30), U16(p, 0x14), U16(p, 0x16));
}
/* 00458ec0 (vtable +0xc) */
void __thiscall Pointer_Restore(u8 *p, u8 *clip) {
  if (!I32(p, 0x34)) Surface_Blit(P(p, 0x50), 0, 0, SCREEN, I32(p, 0x38), I32(p, 0x3c), -1);
}
/* 00458ef0 (vtable +0x14): placed, the mouse with it */
void __thiscall Pointer_SetPos(u8 *p, u32 a, u32 b, u32 x, u32 y) {
  U16(p, 4) = U16(p, 0x14);
  U16(p, 6) = U16(p, 0x16);
  U16(p, 0x14) = (u16)x;
  U16(p, 0x16) = (u16)y;
  Mouse_SetPos((u16)x, (u16)y);
}

const Hook pointer_hooks[] = {
  {0x00458960, (void *)Pointer_ctor, "Pointer_ctor"},
  {0x00458b00, (void *)Pointer_Field10, "Pointer_Field10"},
  {0x00458b10, (void *)Pointer_Hide, "Pointer_Hide"},
  {0x00458b30, (void *)Pointer_Show, "Pointer_Show"},
  {0x00458b50, (void *)Pointer_Center, "Pointer_Center"},
  {0x00458bc0, (void *)Pointer_SaveRelPos, "Pointer_SaveRelPos"},
  {0x00458c20, (void *)Pointer_RestoreRelPos, "Pointer_RestoreRelPos"},
  {0x00458d00, (void *)Pointer_SetFrame, "Pointer_SetFrame"},
  {0x00458dc0, (void *)Pointer_MoveTo, "Pointer_MoveTo"},
  {0x00458e00, (void *)Pointer_Erase, "Pointer_Erase"},
  {0x00458e30, (void *)Pointer_Draw, "Pointer_Draw"},
  {0x00458ec0, (void *)Pointer_Restore, "Pointer_Restore"},
  {0x00458ef0, (void *)Pointer_SetPos, "Pointer_SetPos"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_pt_seed, g_pt_fold;
static u8 g_pt_p[0x60], g_pt_f[0xa0], g_pt_scr[0x14], g_pt_pool[3][0x40], g_pt_other[0x20];
static u32 g_pt_vt[8];
static u32 pt_rand(void) { g_pt_seed = g_pt_seed * 1103515245u + 12345u; return g_pt_seed >> 8; }
static s32 pt_r(s32 lo, s32 hi) { return lo + (s32)(pt_rand() % (u32)(hi - lo + 1)); }
static u32 pt_word(void) { return ((pt_rand() << 8) ^ pt_rand()) | 0x10000000u; }
static u32 pt_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void pt_mix(u32 v) { g_pt_fold = g_pt_fold * 31 + v; }
static s32 pt_fatal(u32 ecx, const u32 *a) { pt_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 pt_fold0t(u32 ecx, const u32 *a) { pt_mix(pt_canon(ecx)); return (s32)pt_word(); }
static s32 pt_this0(u32 ecx, const u32 *a) { pt_mix(pt_canon(ecx)); return (s32)ecx; }
static s32 pt_find(u32 ecx, const u32 *a) { pt_mix(pt_canon(ecx) + 3 * a[0] + 5 * a[1]); return pt_rand() % 6 ? 1 : 0; }
static s32 pt_read(u32 ecx, const u32 *a) { pt_mix(pt_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * (u32)I32(ecx, 0x60)); return 0; }
static int g_pt_np;
static s32 pt_alloc(u32 ecx, const u32 *a) { pt_mix(a[0]); return (s32)g_pt_pool[g_pt_np++ % 3]; }
static s32 pt_fold1(u32 ecx, const u32 *a) { pt_mix(pt_canon(a[0])); return (s32)pt_word(); }
static s32 pt_fold2(u32 ecx, const u32 *a) { pt_mix(a[0] + 3 * a[1]); return (s32)pt_word(); }
static s32 pt_fold4(u32 ecx, const u32 *a) { pt_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3]); return 0; }
static s32 pt_fold5(u32 ecx, const u32 *a) { pt_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[4]); return 0; }
static s32 pt_fold7(u32 ecx, const u32 *a) { pt_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[4] + 13 * a[5] + 17 * a[6]); return 0; }
static s32 pt_mul(u32 ecx, const u32 *a) { pt_mix(a[0] + 3 * a[1]); return (s32)(((s64)(s32)a[0] * (s32)a[1] + 0x8000) >> 16); }
#define crt_alldiv ORIG(0x00490890, s64(__stdcall *)(s64, s64))
static s32 pt_div(u32 ecx, const u32 *a) { pt_mix(a[0] + 3 * a[1]); return a[1] ? (s32)crt_alldiv((s64)(s32)a[0] << 16, (s64)(s32)a[1]) : 0; }
static s32 pt_size(u32 ecx, const u32 *a) { pt_mix(a[0] + 3 * a[1]); return (s32)pt_word() ^ (pt_rand() & 1 ? 0x80000000u : 0); }
static s32 pt_count(u32 ecx, const u32 *a) { pt_mix(a[0]); return pt_r(-1, 12); }
static s32 pt_setpos(u32 ecx, const u32 *a) { pt_mix(pt_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * (a[2] & 0xffff) + 11 * (a[3] & 0xffff)); return 0; }
static u32 pt_state(void) {
  u32 h = g_pt_np;
  for (int i = 0; i < 0x60; i += 4) h = h * 31 + *(u32 *)(g_pt_p + i);
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_pt_f + i);
  for (int k = 0; k < 3; k++) for (int i = 0; i < 0x40; i += 4) h = h * 31 + *(u32 *)(g_pt_pool[k] + i);
  for (int i = 0; i < 0x20; i += 4) h = h * 31 + *(u32 *)(g_pt_other + i);
  return h * 31 + (u32)POINTER;
}
static int t_pointer(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, pt_fatal}, {0x00491080, 1, 0, 1, 0, 0, pt_alloc}, {0x00480b0b, 1, 0, 1, 0, 0, pt_alloc},
    {0x004705d0, 0, 1, 0, 0, 0, pt_this0}, {0x004705f0, 0, 1, 0, 0, 0, pt_fold0t}, {0x00470630, 0, 1, 0, 0, 0, pt_fold0t},
    {0x004835b0, 2, 1, 0, 0, 0, pt_find}, {0x00483830, 2, 1, 0, 0, 0, pt_find}, {0x00483c50, 2, 1, 0, 0, 0, pt_read},
    {0x00483b10, 0, 1, 0, 0, 0, pt_fold0t}, {0x00483950, 0, 1, 0, 0, 0, pt_fold0t}, {0x004709e0, 4, 0, 1, 0, 0, pt_fold4},
    {0x00470930, 2, 0, 1, 0, 0, pt_fold2}, {0x00490694, 2, 0, 1, 0, 0, pt_mul}, {0x004906c4, 2, 0, 1, 0, 0, pt_div},
    {0x00475c7e, 2, 0, 1, 0, 0, pt_size}, {0x00475ca0, 2, 0, 1, 0, 0, pt_size}, {0x00475dfe, 1, 0, 1, 0, 0, pt_count},
    {0x00471714, 5, 0, 1, 0, 0, pt_fold5}, {0x00473687, 7, 0, 1, 0, 0, pt_fold7}, {0x00458d00, 1, 1, 0, 0, 0, pt_fold1},
    {0, 4, 1, 0, 0, 0, pt_setpos}, {0, 0, 1, 0, 0, 0, pt_fold0t},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof pointer_hooks / sizeof pointer_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_pt_vt[0x14 / 4] = (u32)g_trace_thunks[ND - 2];
  g_pt_vt[0x10 / 4] = (u32)g_trace_thunks[ND - 1];
  u8 *keep_ptr = POINTER, *keep_scr = SCREEN;
  int bad = 0;
  for (int it = 0; it < 5200; it++) {
    const Hook *hk = &pointer_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_pt_seed = seed; g_pt_fold = 0; g_pt_np = 0;
      for (int i = 0; i < 0x60; i += 4) *(u32 *)(g_pt_p + i) = pt_rand() & 1 ? (u32)pt_r(-1, 300) : pt_word();
      *(u32 *P32 *)g_pt_p = g_pt_vt;
      I32(g_pt_p, 0x34) = pt_rand() & 1; g_pt_p[8] = (u8)(pt_rand() & 1);
      I32(g_pt_p, 0x30) = pt_r(-1, 12); I32(g_pt_p, 0x20) = pt_r(0, 3);
      I32(g_pt_p, 0x24) = pt_r(0, 0x10000); I32(g_pt_p, 0x28) = pt_rand() & 3 ? pt_r(0, 0x10000) : (s32)pt_word();
      for (int i = 0; i < 0xa0; i += 4) *(u32 *)(g_pt_f + i) = pt_word();
      I32(g_pt_f, 0x90) = pt_r(0, 0x40); I32(g_pt_f, 0x94) = pt_r(0, 999);
      for (int k = 0; k < 3; k++) for (int i = 0; i < 0x40; i += 4) *(u32 *)(g_pt_pool[k] + i) = pt_word();
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_pt_other + i) = pt_word();
      *(u32 *P32 *)g_pt_other = g_pt_vt;
      I32(g_pt_scr, 4) = pt_r(-2, 10); I32(g_pt_scr, 8) = pt_r(-2, 10); I32(g_pt_scr, 0xc) = pt_rand() % 8 ? pt_r(200, 660) : pt_r(-25, 9); I32(g_pt_scr, 0x10) = pt_rand() % 8 ? pt_r(100, 500) : pt_r(-25, 9);   /* (some inverted: the halving is signed) */
      SCREEN = g_pt_scr;
      POINTER = pt_rand() & 1 ? g_pt_p : g_pt_other;
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00458960: r = ((u32(__thiscall *)(u8 *, u8 *, u32))fn)(g_pt_p, g_pt_f, pt_word()) - (u32)g_pt_p; break;
        case 0x00458b00: r = ((u32(__thiscall *)(u8 *, u32, u32))fn)(g_pt_p, pt_word(), pt_word()); break;
        case 0x00458d00: ((void(__thiscall *)(u8 *, s32))fn)(g_pt_p, pt_r(-1, 9)); break;
        case 0x00458dc0: ((void(__thiscall *)(u8 *, u32, u32))fn)(g_pt_p, pt_word(), pt_word()); break;
        case 0x00458e30: case 0x00458ec0: ((void(__thiscall *)(u8 *, u8 *))fn)(g_pt_p, g_pt_scr); break;
        case 0x00458ef0: ((void(__thiscall *)(u8 *, u32, u32, u32, u32))fn)(g_pt_p, pt_word(), pt_word(), pt_word(), pt_word()); break;
        default: ((void(__fastcall *)(u8 *))fn)(g_pt_p); break;
      }
      trace_end();
      /* (the move's x / y count as words: Center's x has a stale upper half) */
      for (u32 i = 0; i < g_trace_n && i < TRACE_LOG; i++) if (g_trace_log[i].id == ND - 2) { g_trace_log[i].a[2] &= 0xffff; g_trace_log[i].a[3] &= 0xffff; }
      h[s] = trace_hash(); st[s] = pt_state(); rv[s] = r; fo[s] = g_pt_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  POINTER = keep_ptr; SCREEN = keep_scr;
  return bad;
}
const Test pointer_tests[] = {{"pointer", t_pointer}, {0}};
#else
const Test pointer_tests[] = {{0}};
#endif
