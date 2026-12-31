/* The render list (WC3W.EXE RenderList_* / RenderGroup_*), the poly pool
   reset and the 2D render items (dot, shape, line, ellipse). Ported from
   the assembly.

   RenderList: +0 allocation, +4 items, +8 capacity, +0xc count, +0x10
   max groups, +0x14 group count, +0x18 groups (0x2c bytes each), +0x1c
   current group, +0x20 last used slot of the group pointer array (after
   the groups). RenderGroup: +0 count, +0x14 / +0x18 depth range, +0x1c
   key, +0x20 first item, +0x24 sortable, +0x28 list. Items: vtable (+0
   Draw), +4 depth.

   Sorting is far to near: items by depth descending (selection-style
   swaps, or the 4-bit radix sort when its buffer exists), groups by key
   descending (bubble passes). */
#include "../port.h"
#include "../gfx.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define g_RadixBuf GLOBAL(0x004a5a4c, void *P32 *P32)
#define g_PolyPool GLOBAL(0x004a5a68, u8 *P32)
#define g_PolyPoolSize GLOBAL(0x004a5a6c, s32)
#define g_PolyPoolOffset GLOBAL(0x004a5a70, s32)
#define g_PolyCount GLOBAL(0x004a5a74, s32)
#define SCREEN GLOBAL(0x0049f97c, void *P32)
#define Mem_Alloc ORIG(0x00480b0b, void *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *))
#define Surface_PutPixel ORIG(0x00470a28, void(__cdecl *)(void *, s32, s32, u32))
#define Shape_Blit ORIG(0x00471714, void(__cdecl *)(void *, s32, s32, s32, s32))
#define Surface_DrawLine ORIG(0x00470bd9, void(__cdecl *)(void *, s32, s32, s32, s32, s32, u32))
#define Surface_DrawEllipse ORIG(0x00473c20, void(__cdecl *)(void *, s32, s32, s32, s32, s32))
#define Surface_FillEllipse ORIG(0x00473f61, void(__cdecl *)(void *, s32, s32, s32, s32, s32))

static void *P32 *group_ptrs(u8 *rl) { return (void *P32 *)(PTR(rl, 0x18) + (u32)I32(rl, 0x10) * 0x2c); }
static u32 depth(void *item) { return (u32)I32(item, 4); }

/* 0046fd60: draw the group's items in list order */
void __fastcall RenderGroup_Draw(u8 *g) {
  void *P32 *it = (void *P32 *)PTR(PTR(g, 0x28), 4) + I32(g, 0x20);
  for (s32 i = 0; i < I32(g, 0); i++, it++) ((void(__fastcall *)(void *))(**(void *P32 *P32 *)*it))(*it);
}
/* 004701f8: radix sort, 8 passes of 4 bits, buckets of 0x400 in buf
   (a full bucket spills into the next, sic); gathered high digit first */
void __cdecl RenderGroup_RadixSort(void *P32 *items, void *P32 *buf, s32 n) {
  for (u32 shift = 0; shift < 0x20; shift += 4) {
    u16 cnt[16];
    for (int i = 0; i < 16; i++) cnt[i] = 0;
    void *P32 *p = items;
    s32 k = n;
    do {
      void *item = *p++;
      u32 b = (depth(item) >> shift) & 0xf;
      while ((s16)cnt[b] >= 0x400) b = (b + 1) & 0xf;
      u32 slot = cnt[b] + b * 0x400;
      cnt[b]++;
      buf[(u16)(slot << 2) >> 2] = item;
    } while (--k);
    p = items;
    for (s32 b = 15; b >= 0; b--)
      for (u16 j = 0; j != cnt[b]; j++) *p++ = buf[b * 0x400 + j];
  }
}
/* 0046fd90: sort a sortable group far to near; range and key from its
   first and last items */
void __fastcall RenderGroup_Sort(u8 *g) {
  s32 n = I32(g, 0);
  if (!n || !U8(g, 0x24)) return;
  u8 *rl = PTR(g, 0x28);
  if (n > 1) {
    void *P32 *a = (void *P32 *)PTR(rl, 4) + I32(g, 0x20);
    if (g_RadixBuf) RenderGroup_RadixSort(a, g_RadixBuf, n);
    else
      for (void *P32 *e = a + n, *P32 *i = a; i != e; i++)
        for (void *P32 *j = i; j != e; j++) {
          void *x = *j, *y = *i;
          if ((s32)depth(x) > (s32)depth(y)) { *i = x; *j = y; }
        }
  }
  void *P32 *items = (void *P32 *)PTR(rl, 4);
  u32 lo = depth(items[I32(g, 0x20)]), hi = depth(items[I32(g, 0) + I32(g, 0x20) - 1]);
  I32(g, 0x14) = (s32)lo;
  I32(g, 0x18) = (s32)hi;
  I32(g, 0x1c) = (s32)((hi + lo) >> 1);
}
/* 0046fe50 */
void __thiscall RenderGroup_Init(u8 *g, u8 *rl) {
  I32(g, 0) = 0;
  I32(g, 0x28) = (s32)rl;
  I32(g, 0x1c) = 0;
  U8(g, 0x24) = 1;
  I32(g, 0x20) = I32(rl, 0xc);
}
/* 0046fed0: draw the groups in pointer-array order */
void __fastcall RenderList_Draw(u8 *rl) {
  void *P32 *g = group_ptrs(rl);
  for (u32 i = 0; i < (u32)I32(rl, 0x14); i++) RenderGroup_Draw(g[i]);
}
/* 00470050: empty, one open group */
void __fastcall RenderList_Clear(u8 *rl) {
  I32(rl, 0xc) = 0;
  I32(rl, 0x14) = 1;
  I32(rl, 0x1c) = I32(rl, 0x18);
  RenderGroup_Init(PTR(rl, 0x18), rl);
  void *P32 *g = group_ptrs(rl);
  I32(rl, 0x20) = (s32)g;
  *g = PTR(rl, 0x1c);
}
/* 0046ff10: one allocation for items, groups and group pointers; the
   radix buffer once a list with groups exists (max groups 0 becomes 0,
   not 1: the 1 is overwritten, sic) */
void __thiscall RenderList_Init(u8 *rl, u32 capacity, u32 unused, u32 groups) {
  (void)unused;
  if (!groups) I32(rl, 0x10) = 1;
  I32(rl, 0x10) = (s32)groups;
  I32(rl, 8) = (s32)capacity;
  u8 *m = Mem_Alloc((capacity + groups * 12) * 4);
  I32(rl, 0) = (s32)m;
  I32(rl, 4) = (s32)m;
  I32(rl, 0x18) = (s32)(m + (u32)I32(rl, 8) * 4);
  RenderList_Clear(rl);
  if (groups && !g_RadixBuf) g_RadixBuf = Mem_Alloc(0xfffc);
}
/* 00470010 */
void __fastcall RenderList_Free(u8 *rl) {
  if (I32(rl, 0)) { Mem_Free(PTR(rl, 0)); I32(rl, 0) = 0; }
  if (g_RadixBuf) { Mem_Free(g_RadixBuf); g_RadixBuf = 0; }
}
/* 0046ff80: sort the open group, then the group pointers by key, far to
   near (bubble passes until one makes no swap) */
void __fastcall RenderList_Sort(u8 *rl) {
  if (!I32(rl, 0x14)) return;
  RenderGroup_Sort(PTR(rl, 0x1c));
  void *P32 *last = (void *P32 *)PTR(rl, 0x20);
  for (u32 pass = (u32)I32(rl, 0x14); pass; pass--) {
    int swapped = 0;
    for (void *P32 *p = group_ptrs(rl); p != last; p++) {
      void *a = p[0], *b = p[1];
      if ((u32)I32(b, 0x1c) > (u32)I32(a, 0x1c)) { p[0] = b; p[1] = a; swapped = 1; }
    }
    if (!swapped) break;
  }
}
/* 00470090: close (sort) the open group and open a new one */
void __thiscall RenderList_PushGroup(u8 *rl, u32 key, u32 sortable) {
  if (I32(rl, 0x10) != 1) RenderGroup_Sort(PTR(rl, 0x1c));
  u32 max = (u32)I32(rl, 0x10);
  if (max == 1) return;
  u32 n = (u32)I32(rl, 0x14) + 1;
  I32(rl, 0x14) = (s32)n;
  if (n > max) FatalError((const char *)0x004a5a50);   /* "Group list overflow" */
  u8 *g = PTR(rl, 0x1c) + 0x2c;
  I32(rl, 0x1c) = (s32)g;
  RenderGroup_Init(g, rl);
  void *P32 *top = (void *P32 *)PTR(rl, 0x20) + 1;
  I32(rl, 0x20) = (s32)top;
  *top = PTR(rl, 0x1c);
  g = PTR(rl, 0x1c);
  I32(g, 0x1c) = (s32)key;
  U8(g, 0x24) = (u8)sortable;
  I32(g, 0x14) = (s32)key;
  I32(g, 0x18) = (s32)key;
}

/* 00470110 / 00470130 / 00470150: the poly pool (items allocated
   downwards from its end each frame) */
void __cdecl RasterArena_Reset(void) { g_PolyCount = 0; g_PolyPoolOffset = g_PolyPoolSize; }
void __cdecl RasterArena_Init(s32 size) { g_PolyPoolSize = size; g_PolyPool = Mem_Alloc((u32)size); RasterArena_Reset(); }
void __cdecl PolyPool_Free(void) { Mem_Free(g_PolyPool); }

/* 2D render items on the screen surface */
void __fastcall DotSprite_Draw(u8 *it) {   /* 0046fc90: colour +0xc at +0x10,+0x14; 2x2 unless +0x18 */
  Surface_PutPixel(SCREEN, I32(it, 0x10), I32(it, 0x14), U8(it, 0xc));
  if (U8(it, 0x18)) return;
  Surface_PutPixel(SCREEN, I32(it, 0x10) + 1, I32(it, 0x14), U8(it, 0xc));
  Surface_PutPixel(SCREEN, I32(it, 0x10), I32(it, 0x14) + 1, U8(it, 0xc));
  Surface_PutPixel(SCREEN, I32(it, 0x10) + 1, I32(it, 0x14) + 1, U8(it, 0xc));
}
void __fastcall ShapeSprite_Draw(u8 *it) {   /* 00470160 */
  Shape_Blit(SCREEN, I32(it, 0xc), I32(it, 0x10), I32(it, 0x14), I32(it, 0x18));
}
void __fastcall LineSprite_Draw(u8 *it) {   /* 00470190 (no Ghidra function) */
  Surface_DrawLine(SCREEN, I32(it, 0xc), I32(it, 0x10), I32(it, 0x14), I32(it, 0x18), 0, U8(it, 0x1c));
}
void __fastcall EllipseSprite_Draw(u8 *it) {   /* 004701c0: +0x20 filled */
  if (U8(it, 0x20)) Surface_FillEllipse(SCREEN, I32(it, 0xc), I32(it, 0x10), I32(it, 0x18), I32(it, 0x1c), I32(it, 0x14));
  else Surface_DrawEllipse(SCREEN, I32(it, 0xc), I32(it, 0x10), I32(it, 0x18), I32(it, 0x1c), I32(it, 0x14));
}

const Hook render_hooks[] = {
  {0x0046fd60, (void *)RenderGroup_Draw, "RenderGroup_Draw"}, {0x0046fd90, (void *)RenderGroup_Sort, "RenderGroup_Sort"},
  {0x0046fe50, (void *)RenderGroup_Init, "RenderGroup_Init"}, {0x0046fed0, (void *)RenderList_Draw, "RenderList_Draw"},
  {0x0046ff10, (void *)RenderList_Init, "RenderList_Init"}, {0x0046ff80, (void *)RenderList_Sort, "RenderList_Sort"},
  {0x00470010, (void *)RenderList_Free, "FUN_00470010"}, {0x00470050, (void *)RenderList_Clear, "RenderList_Clear"},
  {0x00470090, (void *)RenderList_PushGroup, "RenderList_PushGroup"}, {0x004701f8, (void *)RenderGroup_RadixSort, "RenderGroup_RadixSort"},
  {0x00470110, (void *)RasterArena_Reset, "RasterArena_Reset"}, {0x00470130, (void *)RasterArena_Init, "RasterArena_Init"},
  {0x00470150, (void *)PolyPool_Free, "PolyPool_Free"}, {0x0046fc90, (void *)DotSprite_Draw, "DotSprite_Draw"},
  {0x00470160, (void *)ShapeSprite_Draw, "ShapeSprite_Draw"}, {0x00470190, (void *)LineSprite_Draw, "LineSprite_Draw"},
  {0x004701c0, (void *)EllipseSprite_Draw, "EllipseSprite_Draw"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early: originals through ORIG) */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define NIT 1600
static u8 g_ritems[NIT][8];
static void *g_rbuf[2][0xfffc / 4];
static u32 rnd_depth(int mode) { return mode == 0 ? rng_next() : mode == 1 ? (u32)fr(0, 300) : mode == 2 ? rng_next() & 0xf0f0 : (u32)fr(0, 3) << 4; }
void __thiscall RenderList_Add(void *rl, void *item);
#define RenderList_Add_port RenderList_Add
static int t_radix(void) {
  static void *a[NIT], *b[NIT];
  int bad = 0;
  for (int it = 0; it < 400; it++) {
    int mode = fr(0, 3), n = fr(0, 3) ? fr(2, 64) : fr(2, NIT);
    for (int i = 0; i < NIT; i++) I32(g_ritems[i], 4) = (s32)rnd_depth(mode);
    for (int i = 0; i < n; i++) a[i] = b[i] = g_ritems[fr(0, NIT - 1)];
    RenderGroup_RadixSort(a, g_rbuf[0], n);
    ORIG(0x4701f8, void(__cdecl *)(void *P32 *, void *P32 *, s32))(b, g_rbuf[1], n);
    for (int i = 0; i < n; i++) bad += a[i] != b[i];
  }
  return bad;
}
/* list op sequences on twin lists */
#define CAP 48
#define MAXG 8
typedef struct { u8 rl[0x24]; void *P32 items[CAP]; u8 groups[MAXG][0x2c]; void *P32 gptr[MAXG]; } TList;
static TList g_tl[2];
static void tl_init(TList *t, u32 cap, u32 maxg) {
  I32(t->rl, 0) = I32(t->rl, 4) = (s32)t->items; I32(t->rl, 8) = (s32)cap; I32(t->rl, 0x10) = (s32)maxg;
  I32(t->rl, 0x18) = (s32)t->groups;   /* group pointers follow maxg groups: keep them in t->groups/gptr */
}
static s32 rel(TList *t, void *p) {
  u8 *q = p;
  if (q >= (u8 *)t && q < (u8 *)(t + 1)) return 0x40000000 + (s32)(q - (u8 *)t);
  return (s32)p;
}
static const char *tl_diff(s32 *at) {
  TList *a = &g_tl[0], *b = &g_tl[1];
  for (int i = 0; i < 0x24; i += 4) if (rel(a, PTR(a->rl, i)) != rel(b, PTR(b->rl, i))) { *at = i; return "list"; }
  for (int i = 0; i < CAP; i++) if (a->items[i] != b->items[i]) { *at = i; return "items"; }
  for (int g = 0; g < MAXG; g++) for (int i = 0; i < 0x2c; i += 4) if (rel(a, PTR(a->groups[g], i)) != rel(b, PTR(b->groups[g], i))) { *at = g * 0x100 + i; return "group"; }
  for (int g = 0; g < MAXG; g++) if (rel(a, a->gptr[g]) != rel(b, b->gptr[g])) { *at = g; return "group ptrs"; }
  return 0;
}
static int t_listops(void) {
  int bad = 0;
  void *P32 *rb = g_RadixBuf;
  for (int it = 0; it < 3000; it++) {
    u32 maxg = (u32)fr(1, MAXG - 1), cap = (u32)fr(0, CAP);
    int mode = fr(0, 3);
    for (int i = 0; i < 200; i++) I32(g_ritems[i], 4) = (s32)rnd_depth(mode);
    for (int s = 0; s < 2; s++) {
      u8 *p = (u8 *)&g_tl[s]; for (u32 i = 0; i < sizeof(TList); i++) p[i] = 0xcd;
      tl_init(&g_tl[s], cap, maxg);
    }
    /* group pointer array sits right after maxg groups */
    g_RadixBuf = fr(0, 1) ? 0 : g_rbuf[0];
    for (int s = 0; s < 2; s++) { if (s) RenderList_Clear(g_tl[1].rl); else ORIG(0x470050, void(__fastcall *)(u8 *))(g_tl[0].rl); }
    const char *what = tl_diff(&(s32){0}); s32 at = 0;
    int ops = fr(1, 80), op = 0, k = 0;
    for (k = 0; k < ops && !what; k++) {
      op = fr(0, 9);
      u32 groups_used = (u32)I32(g_tl[0].rl, 0x14);
      if (op == 9 && groups_used >= maxg) op = 0;
      void *item = fr(0, 15) ? g_ritems[fr(0, 199)] : 0;
      u32 key = rnd_depth(mode), so = (u32)fr(0, 3) ? 1 : 0;
      int ot = fr(0, 1);   /* original first or second: both orders */
      for (int s0 = 0; s0 < 2; s0++) {
        int s = s0 ^ ot;
        u8 *rl = g_tl[s].rl;
        if (op <= 6) { if (s) RenderList_Add_port(rl, item); else ORIG(0x46fe80, void(__thiscall *)(void *, void *))(rl, item); }
        else if (op == 7) { if (s) RenderList_Sort(rl); else ORIG(0x46ff80, void(__fastcall *)(u8 *))(rl); }
        else if (op == 8) { if (s) RenderGroup_Sort(PTR(rl, 0x1c)); else ORIG(0x46fd90, void(__fastcall *)(u8 *))(PTR(rl, 0x1c)); }
        else { if (s) RenderList_PushGroup(rl, key, so); else ORIG(0x470090, void(__thiscall *)(u8 *, u32, u32))(rl, key, so); }
      }
      what = tl_diff(&at);
    }
    if (what) { if (bad < 5) log_fmt("  list ops case %d op %d (%d): %s at %x maxg %u cap %u\n", it, k, op, what, at, maxg, cap); bad++; }
  }
  g_RadixBuf = rb;
  return bad;
}
/* drawing: items whose Draw logs their index; sprites with the
   primitives recorded */
static u32 g_rlog[64], g_rlog_n;
static void rlog(u32 v) { if (g_rlog_n < 64) g_rlog[g_rlog_n] = v; g_rlog_n++; }
static void __fastcall item_draw(u8 *it) { rlog(0x100 | U8(it, 4)); }
static void *g_ivt[1] = {(void *)item_draw};
static void __cdecl rec_pp(void *s, s32 x, s32 y, u32 c) { rlog(1); rlog((u32)s); rlog((u32)x); rlog((u32)y); rlog(c); }
static void __cdecl rec_shape(void *s, s32 a, s32 b, s32 c, s32 d) { rlog(2); rlog((u32)s); rlog((u32)a); rlog((u32)b); rlog((u32)c); rlog((u32)d); }
static void __cdecl rec_line(void *s, s32 a, s32 b, s32 c, s32 d, s32 e, u32 f) { rlog(3); rlog((u32)s); rlog((u32)a); rlog((u32)b); rlog((u32)c); rlog((u32)d); rlog((u32)e); rlog(f); }
static void __cdecl rec_de(void *s, s32 a, s32 b, s32 c, s32 d, s32 e) { rlog(4); rlog((u32)s); rlog((u32)a); rlog((u32)b); rlog((u32)c); rlog((u32)d); rlog((u32)e); }
static void __cdecl rec_fe(void *s, s32 a, s32 b, s32 c, s32 d, s32 e) { rlog(5); rlog((u32)s); rlog((u32)a); rlog((u32)b); rlog((u32)c); rlog((u32)d); rlog((u32)e); }
static int t_rdraw(void) {
  static u8 save[5][5];
  static const u32 prim[5] = {0x470a28, 0x471714, 0x470bd9, 0x473c20, 0x473f61};
  void *rec[5] = {(void *)rec_pp, (void *)rec_shape, (void *)rec_line, (void *)rec_de, (void *)rec_fe};
  for (int i = 0; i < 5; i++) port_redirect(prim[i], rec[i], save[i]);
  static u8 dr[32][8], sp[0x24];
  static u32 l0[64];
  int bad = 0;
  for (int it = 0; it < 4000; it++) {
    u32 n0;
    /* list draw: random groups over the item array */
    TList *t = &g_tl[0];
    u32 maxg = (u32)fr(1, MAXG - 1);
    tl_init(t, CAP, maxg);
    for (int i = 0; i < 32; i++) { I32(dr[i], 0) = (s32)g_ivt; dr[i][4] = (u8)i; }
    for (int i = 0; i < CAP; i++) t->items[i] = dr[fr(0, 31)];
    u32 ng = (u32)fr(0, (s32)maxg);
    I32(t->rl, 0x14) = (s32)ng;
    void *P32 *gp = (void *P32 *)(PTR(t->rl, 0x18) + maxg * 0x2c);
    for (u32 g = 0; g < maxg; g++) {
      u8 *G = t->groups[fr(0, (s32)maxg - 1)];
      gp[g] = G;
      I32(t->groups[g], 0) = fr(-1, 6); I32(t->groups[g], 0x20) = fr(0, CAP - 7); I32(t->groups[g], 0x28) = (s32)t->rl;
    }
    for (int s = 0; s < 2; s++) {
      g_rlog_n = 0;
      if (s) RenderList_Draw(t->rl); else ORIG(0x46fed0, void(__fastcall *)(u8 *))(t->rl);
      if (!s) { n0 = g_rlog_n; for (int i = 0; i < 64; i++) l0[i] = g_rlog[i]; }
    }
    int d = n0 != g_rlog_n;
    for (u32 i = 0; i < n0 && i < 64; i++) d |= l0[i] != g_rlog[i];
    /* sprites */
    for (int i = 0; i < 0x24; i++) sp[i] = (u8)rng_next();
    static const u32 sa[4] = {0x46fc90, 0x470160, 0x470190, 0x4701c0};
    void (__fastcall *sf[4])(u8 *) = {DotSprite_Draw, ShapeSprite_Draw, LineSprite_Draw, EllipseSprite_Draw};
    int k = fr(0, 3);
    if (fr(0, 1)) sp[k == 0 ? 0x18 : 0x20] = 0;
    for (int s = 0; s < 2; s++) {
      g_rlog_n = 0;
      if (s) sf[k](sp); else ORIG(sa[k], void(__fastcall *)(u8 *))(sp);
      if (!s) { n0 = g_rlog_n; for (int i = 0; i < 64; i++) l0[i] = g_rlog[i]; }
    }
    d |= (n0 != g_rlog_n) << 1;
    for (u32 i = 0; i < n0 && i < 64; i++) d |= (l0[i] != g_rlog[i]) << 1;
    if (d) { if (bad < 5) log_fmt("  draw case %d: %s differs (sprite %d)\n", it, d & 1 ? "list draw" : "sprite", k); bad++; }
  }
  for (int i = 0; i < 5; i++) port_redirect(prim[i], 0, save[i]);
  return bad;
}
/* init / free / arena on real allocations: layout relative to the block */
static int t_rinit(void) {
  int bad = 0;
  void *P32 *rb = g_RadixBuf;
  u8 *pp = g_PolyPool; s32 ps = g_PolyPoolSize, po = g_PolyPoolOffset, pc = g_PolyCount;
  for (int it = 0; it < 200; it++) {
    u8 rl[2][0x24]; s32 vals[2][9]; int hadbuf[2];
    u32 cap = (u32)fr(0, 4000), ug = rng_next(), mg = (u32)(fr(0, 2) ? fr(1, 40) : 1);   /* 0 groups overruns the block (original too) */
    void *P32 *startbuf = fr(0, 1) ? (void *P32 *)1 : 0;
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < 0x24; i++) rl[s][i] = 0xcd;
      g_RadixBuf = startbuf ? Mem_Alloc(0x10) : 0;   /* a real block: RenderList_Free frees it */
      void *P32 *before = g_RadixBuf;
      if (s) RenderList_Init(rl[s], cap, ug, mg); else ORIG(0x46ff10, void(__thiscall *)(u8 *, u32, u32, u32))(rl[s], cap, ug, mg);
      u8 *m = PTR(rl[s], 0);
      for (int i = 0; i < 9; i++) { u8 *v = PTR(rl[s], 4 * i); vals[s][i] = v >= m && v <= m + 0x100000 ? (s32)(v - m) + 0x40000000 : (s32)v; }
      hadbuf[s] = g_RadixBuf != before;
      vals[s][1] ^= 0;   /* +4 == +0 relative */
      u8 *g = PTR(rl[s], 0x18);
      static const int gf[] = {0, 0x1c, 0x20, 0x28};   /* the fields Init writes (+0x24 byte below) */
      vals[s][0] ^= U8(g, 0x24) << 20;
      for (int q = 0; q < 4; q++) { int i = gf[q]; u8 *v = PTR(g, i);
        vals[s][0] ^= (v == rl[s] ? 0x7777 : (s32)(v >= m && v <= m + 0x100000 ? v - m : (s32)v)) * (i + 1); }
      if (s) RenderList_Free(rl[s]); else ORIG(0x470010, void(__fastcall *)(u8 *))(rl[s]);
      hadbuf[s] |= (I32(rl[s], 0) != 0) << 1 | (g_RadixBuf != 0) << 2;
    }
    for (int i = 0; i < 9; i++) bad += vals[0][i] != vals[1][i];
    bad += hadbuf[0] != hadbuf[1];
    s32 sz = fr(0x100, 0x10000);
    for (int s = 0; s < 2; s++) {
      g_PolyCount = 5; g_PolyPoolOffset = 7;
      if (s) RasterArena_Init(sz); else ORIG(0x470130, void(__cdecl *)(s32))(sz);
      bad += g_PolyPoolSize != sz || g_PolyPoolOffset != sz || g_PolyCount != 0 || !g_PolyPool;
      g_PolyCount = 9; g_PolyPoolOffset = 3;
      if (s) RasterArena_Reset(); else ORIG(0x470110, void(__cdecl *)(void))();
      bad += g_PolyPoolOffset != sz || g_PolyCount != 0;
      if (s) PolyPool_Free(); else ORIG(0x470150, void(__cdecl *)(void))();
    }
  }
  g_RadixBuf = rb; g_PolyPool = pp; g_PolyPoolSize = ps; g_PolyPoolOffset = po; g_PolyCount = pc;
  return bad;
}
const Test render_tests[] = {{"RenderGroup_RadixSort", t_radix}, {"render list ops", t_listops}, {"render list / item draw", t_rdraw}, {0}};
/* late: needs the game's memory manager */
const Test render_late_tests[] = {{"RenderList_Init/Free, poly pool", t_rinit}, {0}};
#else
const Test render_tests[] = {{0}};
const Test render_late_tests[] = {{0}};
#endif
