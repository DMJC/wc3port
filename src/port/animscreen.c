/* AnimScreen: a gump screen drawn once into a saved background, with only
   its animated items (kinds 3 and 5) redrawn each frame from their own
   clips of that background. Also the engine-trail draw thunk. Ported from
   the assembly.

   AnimScreen: +0 vtable 0x49ceb0, +8 background surface, +0xc animated
   count, +0x10 their gumps (Mem_Alloc), +0x14 last timer (u64), +0x1c /
   +0x24 / +0x2c times of the redraw / tree draw / vt+4 (u64).
   Gump: +4 next sibling, +0x10 parent, +0x18 first child, +0x24..+0x30
   rectangle (relative to the parent), +0x38 hidden, +0x40 dirty, +0x48
   kind, +0x78 overlaps another animated item, +0x7c its background clip. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)(*(void *P32 *P32 *)(o))[(off) / 4])
#define GumpBase_ctor ORIG(0x00430000, void(__fastcall *)(u8 *))
#define Trail_DrawInner ORIG(0x00436f60, void(__thiscall *)(u8 *, s32))
#define Surface_Create ORIG(0x00475f70, u8 *(__cdecl *)(s32, s32))
#define Surface_Free ORIG(0x00475fe0, void(__cdecl *)(u8 *))
#define Surface_Clear ORIG(0x004735a8, s32(__cdecl *)(u8 *, s32))
#define Surface_Blit ORIG(0x00473687, s32(__cdecl *)(u8 *, s32, s32, u8 *, s32, s32, s32))
#define SurfaceClip_Create ORIG(0x00476000, u8 *(__cdecl *)(u8 *, s32, s32, s32, s32))
#define SurfaceClip_Free ORIG(0x00476070, void(__cdecl *)(u8 *))
#define Surface_FillRect ORIG(0x00421080, void(__cdecl *)(s32, s32, s32, s32, s32))
#define Font_DrawString ORIG(0x004753e1, s32(__cdecl *)(u8 *, s32, s32, u8 *, const char *, const u8 *))
#define Gump_ScreenLeft ORIG(0x004812a0, s32(__fastcall *)(u8 *))
#define Gump_ScreenTop ORIG(0x004812c0, s32(__fastcall *)(u8 *))
#define Gump_DrawTree ORIG(0x004812e0, void(__thiscall *)(u8 *, s32))
#define Timer_Read ORIG(0x0041f520, u64(__cdecl *)(void))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define AssertFail ORIG(0x004702b0, void(__cdecl *)(const char *, const char *, s32))
/* same-file callees by address, so the test can stub them */
#define X_DrawBackground ORIG(0x0044b920, void(__thiscall *)(u8 *, u8 *))
#define X_CountAnimated ORIG(0x0044b9b0, s32(__thiscall *)(u8 *, u8 *))
#define X_CollectAnimated ORIG(0x0044ba30, s32(__thiscall *)(u8 *, u8 *, s32))
#define X_MakeRects ORIG(0x0044bac0, void(__fastcall *)(u8 *))
#define X_MarkOverlaps ORIG(0x0044bb70, void(__fastcall *)(u8 *))
#define X_RedrawAnimated ORIG(0x0044bef0, void(__fastcall *)(u8 *))

#define g_Screen GLOBAL(0x0049f97c, u8 *P32)          /* the screen's clip */
#define g_GumpRootIdx GLOBAL(0x004a7b4c, s32)
#define g_GumpRoots ((u8 *P32 *)0x004b2000)
#define g_AnimRedraw GLOBAL(0x004a4040, s32)
#define g_ShowTimes GLOBAL(0x004a4044, s32)
#define g_TimesColour GLOBAL(0x004a9f88, u8)
#define g_TimesFont GLOBAL(0x004a1158, u8 *P32)
#define g_NoVtDraw GLOBAL(0x004a0fd8, s32)

static u8 *root(void) { return g_GumpRootIdx != -1 ? g_GumpRoots[g_GumpRootIdx] : 0; }

/* 0044b8c0 */
void __thiscall Trail_Draw(u8 *t, s32 a) { if (PTR(t, 0x20)) Trail_DrawInner(PTR(t, 0x20), a); }

/* 0044b8e0 */
u8 *__fastcall AnimScreen_ctor(u8 *a) {
  GumpBase_ctor(a);
  I32(a, 0) = 0x0049ceb0;
  u8 *s = PTR(g_Screen, 0);
  PTR(a, 8) = Surface_Create(I32(s, 4) + 1, I32(s, 8) + 1);
  PTR(a, 0x10) = 0;
  return a;
}

/* 0044b920: the tree's static items (kind 2) drawn at their screen
   positions; hidden subtrees skipped */
void __thiscall AnimScreen_DrawBackground(u8 *a, u8 *g) {
  if (!g) { AssertFail((const char *)0x004a404c, (const char *)0x004a4080, 0x7c); return; }
  if (I32(g, 0x38)) return;
  if (I32(g, 0x48) == 2) {
    s32 l = PTR(g, 0x10) ? Gump_ScreenLeft(PTR(g, 0x10)) : 0;
    s32 t = PTR(g, 0x10) ? Gump_ScreenTop(PTR(g, 0x10)) : 0;
    VT(g, 4, void(__thiscall *)(u8 *, s32, s32))(g, I32(g, 0x24) + l, I32(g, 0x28) + t);
  }
  for (u8 *c = PTR(g, 0x18); c; c = PTR(c, 4)) AnimScreen_DrawBackground(a, c);
}

/* 0044b9b0: the visible items of kinds 3 and 5 */
s32 __thiscall AnimScreen_CountAnimated(u8 *a, u8 *g) {
  if (!g) { AssertFail((const char *)0x004a40a4, (const char *)0x004a4080, 0xa0); return 0; }
  if (I32(g, 0x38)) return 0;
  s32 n = I32(g, 0x48) == 3 || I32(g, 0x48) == 5;
  for (u8 *c = PTR(g, 0x18); c; c = PTR(c, 4)) n += AnimScreen_CountAnimated(a, c);
  return n;
}

/* 0044ba30: them into the list from index i, up to the count; returns
   the next index */
s32 __thiscall AnimScreen_CollectAnimated(u8 *a, u8 *g, s32 i) {
  if (!g) { AssertFail((const char *)0x004a40d0, (const char *)0x004a4080, 0xc9); return 0; }
  if (I32(g, 0x38)) return i;
  if ((I32(g, 0x48) == 3 || I32(g, 0x48) == 5) && I32(a, 0xc) > i) ((u8 *P32 *)PTR(a, 0x10))[i++] = g;
  for (u8 *c = PTR(g, 0x18); c && I32(a, 0xc) > i; c = PTR(c, 4)) i = AnimScreen_CollectAnimated(a, c, i);
  return i;
}

/* 0044bac0: each animated item's clip of the background (its rectangle
   at its parent's screen position), replacing the old one */
void __fastcall AnimScreen_MakeRects(u8 *a) {
  for (s32 k = 0; k < I32(a, 0xc); k++) {
    u8 *g = ((u8 *P32 *)PTR(a, 0x10))[k];
    s32 l = PTR(g, 0x10) ? Gump_ScreenLeft(PTR(g, 0x10)) : 0;
    s32 t = PTR(g, 0x10) ? Gump_ScreenTop(PTR(g, 0x10)) : 0;
    if (PTR(g, 0x7c)) { SurfaceClip_Free(PTR(g, 0x7c)); PTR(g, 0x7c) = 0; }
    PTR(g, 0x7c) = SurfaceClip_Create(PTR(a, 8), I32(g, 0x24) + l, I32(g, 0x28) + t, I32(g, 0x2c) + l, I32(g, 0x30) + t);
  }
}

/* an item's rectangle moved to its own screen position (asked of the
   item, not its parent) */
static void screen_rect(u8 *g, s32 *r) {
  r[0] = I32(g, 0x24); r[1] = I32(g, 0x28); r[2] = I32(g, 0x2c); r[3] = I32(g, 0x30);
  if (Gump_ScreenLeft(g) != r[0] || Gump_ScreenTop(g) != r[1]) {
    s32 dx = Gump_ScreenLeft(g) - r[0];
    s32 dy = Gump_ScreenTop(g) - r[1];
    r[0] += dx; r[1] += dy; r[2] += dx; r[3] += dy;
  }
}
/* 0044bb70: +0x78 set on every pair of animated items that overlap */
void __fastcall AnimScreen_MarkOverlaps(u8 *a) {
  u8 *P32 *l = (u8 *P32 *)PTR(a, 0x10);
  for (s32 k = 0; k < I32(a, 0xc); k++) I32(l[k], 0x78) = 0;
  for (s32 i = 0; I32(a, 0xc) - 1 > i; i++) {
    s32 r[4], q[4];
    screen_rect(l[i], r);
    for (s32 j = i + 1; I32(a, 0xc) > j; j++) {
      screen_rect(l[j], q);
      s32 top = r[1] > q[1] ? r[1] : q[1];
      s32 bot = r[3] < q[3] ? r[3] : q[3];
      s32 rgt = r[2] < q[2] ? r[2] : q[2];
      s32 lft = r[0] > q[0] ? r[0] : q[0];
      if (rgt - lft + 1 > 0 && bot - top + 1 > 0) { I32(l[i], 0x78) = 1; I32(l[j], 0x78) = 1; }
    }
  }
}

/* 0044bd40: the screen cleared, the static items drawn and kept as the
   background (remade when the screen size changed); the animated items
   listed, clipped and checked for overlaps */
void __fastcall AnimScreen_Capture(u8 *a) {
  u8 *s = PTR(g_Screen, 0), *b = PTR(a, 8);
  if (b && (I32(s, 4) != I32(b, 4) || I32(s, 8) != I32(b, 8))) { Surface_Free(b); PTR(a, 8) = 0; }
  if (!PTR(a, 8)) PTR(a, 8) = Surface_Create(I32(s, 4) + 1, I32(s, 8) + 1);
  Surface_Clear(g_Screen, 0);
  X_DrawBackground(a, root());
  b = PTR(a, 8);
  u32 n = (u32)(I32(b, 4) + 1) * (u32)(I32(b, 8) + 1);
  u8 *d = PTR(b, 0);
  const u8 *p = PTR(s, 0);
  for (u32 k = 0; k < n; k++) d[k] = p[k];
  if (PTR(a, 0x10)) { Mem_Free(PTR(a, 0x10)); PTR(a, 0x10) = 0; }
  I32(a, 0xc) = X_CountAnimated(a, root());
  if (I32(a, 0xc) <= 0) { PTR(a, 0x10) = 0; return; }
  PTR(a, 0x10) = Mem_Alloc((u32)I32(a, 0xc) << 2);
  X_CollectAnimated(a, root(), 0);
  X_MakeRects(a);
  X_MarkOverlaps(a);
}

/* 0044be70 */
void __fastcall AnimScreen_FreeBuffer(u8 *a) {
  if (PTR(a, 8)) { Surface_Free(PTR(a, 8)); PTR(a, 8) = 0; }
}

/* 0044be90 */
void __cdecl AnimScreen_EnableRedraw(void) { g_AnimRedraw = 1; }

/* 0044bef0: each dirty animated item's background put back on the screen
   (and no longer dirty when hidden) */
void __fastcall AnimScreen_RedrawAnimated(u8 *a) {
  for (s32 k = 0; k < I32(a, 0xc); k++) {
    u8 *g = ((u8 *P32 *)PTR(a, 0x10))[k];
    if (!I32(g, 0x40)) continue;
    if (I32(g, 0x38)) I32(g, 0x40) = 0;
    u8 *c = PTR(g, 0x7c);
    Surface_Blit(c, 0, 0, g_Screen, I32(c, 4), I32(c, 8), -1);
  }
}

/* 0044bf40 (vtable 0x49ceb0 +0): a frame: the animated backgrounds, the
   gump tree, the optional timing lines, then vt+4 unless disabled; each
   stage timed */
void __fastcall AnimScreen_Frame(u8 *a) {
  if (g_GumpRootIdx == -1 || !g_GumpRoots[g_GumpRootIdx]) AssertFail((const char *)0x004a414c, (const char *)0x004a4080, 0x1d1);
  u64 *last = (u64 *)(a + 0x14);
  u64 t = Timer_Read();
  *(u64 *)(a + 0x1c) = t - *last;
  *last = t;
  if (g_AnimRedraw && PTR(a, 8) && I32(a, 0xc) > 0) X_RedrawAnimated(a);
  Gump_DrawTree(root(), 0);
  *(u64 *)(a + 0x24) = Timer_Read() - *last;
  if (g_ShowTimes) {
    char buf[0x48];
    Surface_FillRect(2, 2, 100, 0x23, g_TimesColour);
    crt_sprintf(buf, (const char *)0x004a4138, U32(a, 0x1c));
    Font_DrawString(g_Screen, 4, 6, g_TimesFont, buf, (const u8 *)0x004aa650);
    crt_sprintf(buf, (const char *)0x004a4124, U32(a, 0x24));
    Font_DrawString(g_Screen, 4, 0xf, g_TimesFont, buf, (const u8 *)0x004aa650);
    crt_sprintf(buf, (const char *)0x004a4114, U32(a, 0x2c));
    Font_DrawString(g_Screen, 4, 0x18, g_TimesFont, buf, (const u8 *)0x004aa650);
  }
  *last = Timer_Read();
  if (!g_NoVtDraw) VT(a, 4, void(__fastcall *)(u8 *))(a);
  t = Timer_Read();
  *(u64 *)(a + 0x2c) = t - *last;
  *last = t;
}

const Hook animscreen_hooks[] = {
  {0x0044b8c0, (void *)Trail_Draw, "FUN_0044b8c0"},
  {0x0044b8e0, (void *)AnimScreen_ctor, "AnimScreen_ctor"},
  {0x0044b920, (void *)AnimScreen_DrawBackground, "AnimScreen_DrawBackground"},
  {0x0044b9b0, (void *)AnimScreen_CountAnimated, "AnimScreen_CountAnimated"},
  {0x0044ba30, (void *)AnimScreen_CollectAnimated, "AnimScreen_CollectAnimated"},
  {0x0044bac0, (void *)AnimScreen_MakeRects, "AnimScreen_MakeRects"},
  {0x0044bb70, (void *)AnimScreen_MarkOverlaps, "AnimScreen_MarkOverlaps"},
  {0x0044bd40, (void *)AnimScreen_Capture, "AnimScreen_Capture"},
  {0x0044be70, (void *)AnimScreen_FreeBuffer, "AnimScreen_FreeBuffer"},
  {0x0044be90, (void *)AnimScreen_EnableRedraw, "FUN_0044be90"},
  {0x0044bef0, (void *)AnimScreen_RedrawAnimated, "FUN_0044bef0"},
  {0x0044bf40, (void *)AnimScreen_Frame, "AnimScreen_Frame"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: an AnimScreen, a random gump tree, surfaces and clips in one
   arena restored per side; screen positions from a hash of the gump */
#define AS_AR 0x8000
enum { A_OBJ = 0x100, A_VT = 0x180, A_LIST = 0x200, A_SCR = 0x300, A_SURF = 0x340, A_BG = 0x380, A_NODES = 0x400 /* 16 x 0x100 */, A_HEAP = 0x1400, A_PIX = 0x4000 };
static u8 g_as_ar[AS_AR] __attribute__((aligned(256))), g_as_ar0[AS_AR], g_as_out[2][AS_AR];
static u32 g_as_seed, g_as_n, g_as_heap, g_as_t;
static u32 ash(u32 k) { u32 h = g_as_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ (h >> 15); }
static s32 asr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 as_pos(u32 g, u32 k) {   /* the gump's rectangle origin, or moved */
  u32 h = ash(g * 4 + k);
  s32 base = g - (u32)g_as_ar < AS_AR ? I32(g, 0x24 + 4 * k) : 0;
  return (h & 3) ? base : base + (s32)(h >> 8 & 0x1f) - 0x10;
}
static s32 as_left(u32 ecx, const u32 *a) { return as_pos(ecx, 0); }
static s32 as_top(u32 ecx, const u32 *a) { return as_pos(ecx, 1); }
static s32 as_alloc(u32 ecx, const u32 *a) {
  u32 n = (a[0] + 15) & ~15u;
  if (g_as_heap + n > A_PIX) g_as_heap = A_HEAP;
  u8 *p = g_as_ar + g_as_heap;
  g_as_heap += n;
  return (s32)p;
}
static s32 as_surf(u32 ecx, const u32 *a) {   /* (w, h): a surface header and pixels */
  u8 *s = (u8 *)as_alloc(0, (const u32[]){0x20});
  PTR(s, 0) = g_as_ar + A_PIX + 0x1000;
  I32(s, 4) = (s32)a[0] - 1; I32(s, 8) = (s32)a[1] - 1;
  return (s32)s;
}
static s32 as_clip(u32 ecx, const u32 *a) {   /* (surface, x0, y0, x1, y1) */
  u8 *c = (u8 *)as_alloc(0, (const u32[]){0x20});
  for (int i = 0; i < 5; i++) I32(c, 4 * i) = (s32)a[i];
  return (s32)c;
}
static s32 as_count(u32 ecx, const u32 *a) { return (s32)(ash(0x500 + g_as_n++) % 7) - 1; }
static s32 as_timer(u32 ecx, const u32 *a) { g_as_t += ash(0x600 + g_as_n++) & 0xffff; return (s32)g_as_t; }
static s32 as_r(u32 ecx, const u32 *a) { return (s32)ash(0x700 + g_as_n++); }

static int t_animscreen(void) {
  int bad = 0;
  const TraceDef common[] = {
    {0x004812a0, 0, 1, 0, 0, 0, as_left}, {0x004812c0, 0, 1, 0, 0, 0, as_top}, {0x004702b0, 3, 0, 1},
    {0x00476000, 5, 0, 1, 0, 0, as_clip}, {0x00476070, 1, 0, 1}, {0x00475f70, 2, 0, 1, 0, 0, as_surf}, {0x00475fe0, 1, 0, 1},
    {0x004735a8, 2, 0, 1}, {0x00473687, 7, 0, 1}, {0x00480b0b, 1, 0, 1, 0, 0, as_alloc}, {0x00480c92, 1, 0, 1},
    {0x0044b920, 1, 1, 0}, {0x0044b9b0, 1, 1, 0, 0, 0, as_count}, {0x0044ba30, 2, 1, 0, 0, 0, as_r}, {0x0044bac0, 0, 1, 0},
    {0x0044bb70, 0, 1, 0}, {0x0044bef0, 0, 1, 0}, {0x00430000, 0, 1, 0}, {0x00436f60, 1, 1, 0},
    {0x0041f520, 0, 0, 1, 0, 0, as_timer}, {0x004812e0, 1, 1, 0}, {0x00421080, 5, 0, 1}, {0x00490820, 3, 0, 1}, {0x004753e1, 6, 0, 1},
    {0, 2, 1, 0}, {0, 0, 1, 0},   /* the gumps' vt+4 (x, y); the screen's vt+4 */
  };
  enum { NC = sizeof common / sizeof common[0] };
  TraceDef defs[NC];
  static const u32 rg[][2] = {{0x49f97c, 4}, {0x4a7b4c, 4}, {0x4b2000, 16}, {0x4a4040, 4}, {0x4a4044, 4}, {0x4a9f88, 1}, {0x4a1158, 4}, {0x4a0fd8, 4}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 41 };
  static u8 gsave[NG], gin[NG], gout[2][NG];
  #define AG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *gp = (u8 *)rg[r][0] + i; body; } }
  AG(gsave[o] = *gp);
  static const u32 xs[] = {0x44b8c0, 0x44b8e0, 0x44b920, 0x44b9b0, 0x44ba30, 0x44bac0, 0x44bb70, 0x44bd40, 0x44be70, 0x44be90, 0x44bef0, 0x44bf40};
  for (int it = 0; it < 24000; it++) {
    u32 x = xs[it % 12];
    rng_fill(g_as_ar0, A_PIX);
    for (u32 k = A_PIX; k < AS_AR; k++) g_as_ar0[k] = (u8)k;
    #define AB(o) (g_as_ar + (o))
    #define AB0(o) (g_as_ar0 + (o))
    /* the gump tree: node 0 the root; each later node a child of an
       earlier one (appended to its parent's children) */
    int nn = asr(0, 3) ? asr(1, 16) : 1;
    for (int k = 0; k < nn; k++) {
      u8 *g = AB0(A_NODES + 0x100 * k);
      PTR(g, 0) = AB(A_VT); PTR(g, 4) = 0; PTR(g, 0x18) = 0;
      I32(g, 0x38) = asr(0, 5) == 0; I32(g, 0x40) = asr(0, 1);
      I32(g, 0x48) = (s32[]){2, 3, 5, 1, 4}[asr(0, 4)];
      I32(g, 0x24) = asr(-20, 300); I32(g, 0x28) = asr(-20, 200);
      I32(g, 0x2c) = I32(g, 0x24) + asr(-2, 60); I32(g, 0x30) = I32(g, 0x28) + asr(-2, 60);
      PTR(g, 0x7c) = asr(0, 2) || x == 0x44bef0 ? AB(A_HEAP + 0x20 * asr(0, 40)) : 0;   /* (Redraw reads it unchecked) */
      if (k == 0) { PTR(g, 0x10) = asr(0, 1) ? 0 : AB(A_OBJ); continue; }
      int par = asr(0, k - 1);
      u8 *pg = AB0(A_NODES + 0x100 * par);
      PTR(g, 0x10) = AB(A_NODES + 0x100 * par);
      if (!PTR(pg, 0x18)) PTR(pg, 0x18) = AB(A_NODES + 0x100 * k);
      else { u8 *c = PTR(pg, 0x18) - g_as_ar + g_as_ar0; while (PTR(c, 4)) c = PTR(c, 4) - g_as_ar + g_as_ar0; PTR(c, 4) = AB(A_NODES + 0x100 * k); }
    }
    /* clips the animated items already have (for Redraw) */
    for (int k = 0; k < 41; k++) {
      u8 *c = AB0(A_HEAP + 0x20 * k);
      PTR(c, 0) = AB(A_BG); I32(c, 4) = asr(-10, 300); I32(c, 8) = asr(-10, 200);
    }
    /* the object, its list (a random selection of nodes) and the screen */
    u8 *a0 = AB0(A_OBJ);
    PTR(a0, 0) = AB(A_VT);
    int cnt = asr(0, 3) ? asr(0, nn) : asr(-1, 2);
    I32(a0, 0xc) = cnt;
    PTR(a0, 0x10) = x == 0x44bd40 && asr(0, 2) == 0 ? 0 : AB(A_LIST);   /* (the others read the list unchecked) */
    for (int k = 0; k < 16; k++) PTR(AB0(A_LIST), 4 * k) = AB(A_NODES + 0x100 * asr(0, nn - 1));
    s32 sw = asr(1, 24), sh = asr(1, 24);
    PTR(AB0(A_SCR), 0) = AB(A_SURF);
    PTR(AB0(A_SURF), 0) = AB(A_PIX); I32(AB0(A_SURF), 4) = sw - 1; I32(AB0(A_SURF), 8) = sh - 1;
    PTR(a0, 8) = asr(0, 3) ? AB(A_BG) : 0;
    PTR(AB0(A_BG), 0) = AB(A_PIX + 0x800);
    I32(AB0(A_BG), 4) = asr(0, 1) ? sw - 1 : asr(0, 23); I32(AB0(A_BG), 8) = asr(0, 1) ? sh - 1 : asr(0, 23);
    if (x == 0x44b8c0) PTR(a0, 0x20) = asr(0, 2) ? AB(A_NODES) : 0;
    s32 targ = asr(-3, 20);
    int start = asr(0, nn), ridx = asr(0, 4) ? asr(0, 3) : -1;
    u8 *g_arg = asr(0, 8) ? AB(A_NODES + 0x100 * asr(0, nn - 1)) : 0;
    AG((void)gp; gin[o] = (u8)rng_next());
    {
      u32 o = 0;
      *(u32 *)(gin + o) = (u32)AB(A_SCR); o += 4;
      *(s32 *)(gin + o) = ridx; o += 4;
      for (int k = 0; k < 4; k++, o += 4) *(u32 *)(gin + o) = asr(0, 4) ? (u32)AB(A_NODES + 0x100 * asr(0, nn - 1)) : 0;
      *(s32 *)(gin + o) = asr(0, 1); o += 4;
      *(s32 *)(gin + o) = asr(0, 1); o += 4;
      o += 1;
      o += 4;
      *(s32 *)(gin + o) = asr(0, 1); o += 4;
    }
    u32 seed = rng_next(), t0 = rng_next(), tedx = rng_next() & 0xff;
    s32 rv[2];
    u32 h[2];
    for (int s = 0; s < 2; s++) {
      for (u32 k = 0; k < AS_AR; k++) g_as_ar[k] = g_as_ar0[k];
      AG(*gp = gin[o]);
      g_as_seed = seed; g_as_n = 0; g_as_heap = A_HEAP + 0x600; g_as_t = t0;
      for (int k = 0; k < NC; k++) {
        defs[k] = common[k];
        if (defs[k].addr == x) defs[k].addr = 0;
        if (defs[k].addr == 0x41f520) defs[k].edx = (s32)tedx;
      }
      trace_begin(defs, NC);
      PTR(AB(A_VT), 4) = (u8 *)g_trace_thunks[x == 0x44bf40 ? NC - 1 : NC - 2];
      u8 *a = AB(A_OBJ);
      switch (x) {
        case 0x44b8c0: if (s) Trail_Draw(a, targ); else ORIG(0x44b8c0, void(__thiscall *)(u8 *, s32))(a, targ); rv[s] = 0; break;
        case 0x44b8e0: rv[s] = (s32)(s ? AnimScreen_ctor(a) : ORIG(0x44b8e0, u8 *(__fastcall *)(u8 *))(a)); break;
        case 0x44b920: if (s) AnimScreen_DrawBackground(a, g_arg); else ORIG(0x44b920, void(__thiscall *)(u8 *, u8 *))(a, g_arg); rv[s] = 0; break;
        case 0x44b9b0: rv[s] = s ? AnimScreen_CountAnimated(a, g_arg) : ORIG(0x44b9b0, s32(__thiscall *)(u8 *, u8 *))(a, g_arg); break;
        case 0x44ba30: rv[s] = s ? AnimScreen_CollectAnimated(a, g_arg, start) : ORIG(0x44ba30, s32(__thiscall *)(u8 *, u8 *, s32))(a, g_arg, start); break;
        case 0x44bac0: if (s) AnimScreen_MakeRects(a); else ORIG(0x44bac0, void(__fastcall *)(u8 *))(a); rv[s] = 0; break;
        case 0x44bb70: if (s) AnimScreen_MarkOverlaps(a); else ORIG(0x44bb70, void(__fastcall *)(u8 *))(a); rv[s] = 0; break;
        case 0x44bd40: if (s) AnimScreen_Capture(a); else ORIG(0x44bd40, void(__fastcall *)(u8 *))(a); rv[s] = 0; break;
        case 0x44be70: if (s) AnimScreen_FreeBuffer(a); else ORIG(0x44be70, void(__fastcall *)(u8 *))(a); rv[s] = 0; break;
        case 0x44be90: if (s) AnimScreen_EnableRedraw(); else ORIG(0x44be90, void(__cdecl *)(void))(); rv[s] = 0; break;
        case 0x44bef0: if (s) AnimScreen_RedrawAnimated(a); else ORIG(0x44bef0, void(__fastcall *)(u8 *))(a); rv[s] = 0; break;
        default: if (s) AnimScreen_Frame(a); else ORIG(0x44bf40, void(__fastcall *)(u8 *))(a); rv[s] = 0; break;
      }
      trace_end();
      h[s] = trace_hash();
      AG(gout[s][o] = *gp);
      for (u32 k = 0; k < AS_AR; k++) g_as_out[s][k] = g_as_ar[k];
    }
    int d = h[0] != h[1] || rv[0] != rv[1], gd = 0, md = 0;
    AG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)gp);
    for (u32 k = 0; k < AS_AR; k++) if (g_as_out[0][k] != g_as_out[1][k]) { md = (int)k + 1; break; }
    d |= gd || md;
    if (d) { if (bad < 8) log_fmt("  anim screen %d (%x): hash %x/%x rv %x/%x global %x mem %x\n", it, x, h[0], h[1], rv[0], rv[1], gd, md ? md - 1 : 0); bad++; }
  }
  AG(*gp = gsave[o]);
  return bad;
}
const Test animscreen_tests[] = {{"anim screen", t_animscreen}, {0}};
#else
const Test animscreen_tests[] = {{0}};
#endif
