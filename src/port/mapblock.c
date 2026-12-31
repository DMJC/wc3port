/* Terrain map blocks: the list of loaded blocks (each node holds a block
   and the slot that points at it; blocks unused for longer than the
   list's limit are freed) and the map-block file. Ported from the
   assembly.

   MapBlockList (an SList): +0 vtable 0x49bd28, +4 head, +8 tail, +0xc age
   limit. Node: +0 vtable 0x49bd30, +4 next, +8 block (+4 last use), +0xc
   slot. MapBlock: +0 vtable 0x49bd34, +4 open, +8 / +0x10 from Open, +0xc
   (+0x10)^2 words, +0x14 their count, +0x18 the file. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)(*(void *P32 *P32 *)(o))[(off) / 4])
#define SList_Append ORIG(0x004704a0, void(__thiscall *)(u8 *, u8 *))
#define List_RemoveAndDelete ORIG(0x004704d0, void(__thiscall *)(u8 *, u8 *, u8 *))
#define SList_DeleteAll ORIG(0x00470570, void(__fastcall *)(u8 *))
#define List_Count ORIG(0x004705b0, u32(__fastcall *)(u8 *))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define IffWriteFile_ctor ORIG(0x00484230, void(__fastcall *)(u8 *))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
/* same-file callees by address, so the test can stub them */
#define X_Clear ORIG(0x0041f090, void(__fastcall *)(u8 *))
#define X_ListDtor ORIG(0x0041f0d0, void(__fastcall *)(u8 *))
#define X_BlockDtor ORIG(0x0041f2d0, void(__fastcall *)(u8 *))
#define g_MapBlocks ((u8 *)0x004ab108)

/* 0041f000 (atexit): the global list, once */
void __cdecl MapBlockList_StaticDtor(void) {
  if (GLOBAL(0x004ab118, u8) & 1) return;
  GLOBAL(0x004ab118, u8) |= 1;
  X_ListDtor(g_MapBlocks);
}

/* 0041f020 */
u8 *__fastcall MapBlockList_ctor(u8 *l) {
  I32(l, 0) = 0x0049bd24;
  PTR(l, 8) = 0;
  PTR(l, 4) = 0;
  I32(l, 0) = 0x0049bd28;
  I32(l, 0xc) = 4;
  return l;
}

/* 0041f040 */
u8 *__thiscall SList_DeletingDtor(u8 *l, u32 flags) {
  I32(l, 0) = 0x0049bd24;
  SList_DeleteAll(l);
  if (flags & 1) op_delete(l);
  return l;
}

/* 0041f070 */
u8 *__thiscall MapBlockList_DeletingDtor(u8 *l, u32 flags) {
  X_ListDtor(l);
  if (flags & 1) op_delete(l);
  return l;
}

/* the node's block freed (deleting dtor), its slot cleared, the node
   removed */
static void drop(u8 *l, u8 *n) {
  u8 *b = PTR(n, 8);
  if (b) VT(b, 4, void(__thiscall *)(u8 *, s32))(b, 1);
  PTR(PTR(n, 0xc), 0) = 0;
  List_RemoveAndDelete(l, n, 0);
}

/* 0041f090 */
void __fastcall MapBlockList_Clear(u8 *l) {
  for (u8 *n; (n = PTR(l, 4)) != 0;) drop(l, n);
}

/* 0041f0d0 */
void __fastcall MapBlockList_dtor(u8 *l) {
  I32(l, 0) = 0x0049bd28;
  X_Clear(l);
  I32(l, 0) = 0x0049bd24;
  SList_DeleteAll(l);
}

/* 0041f0f0: a node for the slot's block (a null block is fatal); 1 when
   the list grew */
u8 __thiscall MapBlockList_Add(u8 *l, u8 *P32 *slot) {
  u32 before = List_Count(l);
  u8 *n = op_new(0x10);
  if (n) {
    I32(n, 0) = 0x0049bd2c;
    PTR(n, 4) = 0;
    I32(n, 0) = 0x0049bd30;
    PTR(n, 8) = *slot;
    PTR(n, 0xc) = (u8 *)slot;
  }
  SList_Append(l, n);
  if (!*slot) FatalError((const char *)0x004a2684);
  return before < List_Count(l);
}

/* 0041f170, 0041f190: the node's deleting dtors (two copies) */
u8 *__thiscall MapBlockNode_DeletingDtor(u8 *n, u32 flags) {
  I32(n, 0) = 0x0049bd2c;
  if (flags & 1) op_delete(n);
  return n;
}
u8 *__thiscall MapBlockNode_DeletingDtor2(u8 *n, u32 flags) {
  I32(n, 0) = 0x0049bd2c;
  if (flags & 1) op_delete(n);
  return n;
}

/* 0041f1b0: blocks not used since now - limit dropped (the block is read
   before its null check) */
void __thiscall MapBlockList_Expire(u8 *l, s32 now) {
  u8 *prev = 0, *n = 0;
  for (;;) {
    n = n ? PTR(n, 4) : PTR(l, 4);
    if (!n) return;
    if (now - I32(PTR(n, 8), 4) > I32(l, 0xc)) {
      u8 *b = PTR(n, 8);
      if (b) VT(b, 4, void(__thiscall *)(u8 *, s32))(b, 1);
      PTR(PTR(n, 0xc), 0) = 0;
      u8 *dead = n;
      n = prev;
      List_RemoveAndDelete(l, dead, 0);
    } else prev = n;
  }
}

/* 0041f210 */
u8 *__fastcall MapBlock_ctor(u8 *b) {
  IffWriteFile_ctor(b + 0x18);
  I32(b, 0) = 0x0049bd34;
  U8(b, 4) = 0;
  PTR(b, 0xc) = 0;
  I32(b, 0x10) = 0;
  return b;
}

/* 0041f230 */
u8 *__thiscall MapBlock_DeletingDtor(u8 *b, u32 flags) {
  X_BlockDtor(b);
  if (flags & 1) op_delete(b);
  return b;
}

/* 0041f250: once: the size and a cleared size^2 table; the file opened */
void __thiscall MapBlock_Open(u8 *b, s32 a, s32 size, const char *name) {
  if (U8(b, 4)) return;
  I32(b, 8) = a;
  I32(b, 0x10) = size;
  I32(b, 0x14) = size * size;
  PTR(b, 0xc) = Mem_Alloc((u32)(size * size) << 2);
  if (!PTR(b, 0xc)) FatalError((const char *)0x004a26a0);
  for (s32 k = 0; k < I32(b, 0x14); k++) I32(PTR(b, 0xc), 4 * k) = 0;
  File_Open(b + 0x18, name, 1, 1, 0);
  U8(b, 4) = 1;
}

/* 0041f2d0: the table; every loaded block dropped */
void __fastcall MapBlock_dtor(u8 *b) {
  I32(b, 0) = 0x0049bd34;
  Mem_Free(PTR(b, 0xc));
  PTR(b, 0xc) = 0;
  X_Clear(g_MapBlocks);
  File_dtor(b + 0x18);
}

const Hook mapblock_hooks[] = {
  {0x0041f000, (void *)MapBlockList_StaticDtor, "MapBlockList_StaticDtor"},
  {0x0041f020, (void *)MapBlockList_ctor, "MapBlockList_ctor"},
  {0x0041f040, (void *)SList_DeletingDtor, "SList_DeletingDtor"},
  {0x0041f070, (void *)MapBlockList_DeletingDtor, "MapBlockList_DeletingDtor"},
  {0x0041f090, (void *)MapBlockList_Clear, "MapBlockList_Clear"},
  {0x0041f0d0, (void *)MapBlockList_dtor, "MapBlockList_dtor"},
  {0x0041f0f0, (void *)MapBlockList_Add, "MapBlockList_Add"},
  {0x0041f170, (void *)MapBlockNode_DeletingDtor, "FUN_0041f170"},
  {0x0041f190, (void *)MapBlockNode_DeletingDtor2, "FUN_0041f190"},
  {0x0041f1b0, (void *)MapBlockList_Expire, "MapBlockList_Expire"},
  {0x0041f210, (void *)MapBlock_ctor, "MapBlock_ctor"},
  {0x0041f230, (void *)MapBlock_DeletingDtor, "MapBlock_DeletingDtor"},
  {0x0041f250, (void *)MapBlock_Open, "MapBlock_Open"},
  {0x0041f2d0, (void *)MapBlock_dtor, "MapBlock_dtor"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a list of nodes with blocks and slots in an arena (the list
   helpers run for real; their node deletes reach the stubbed operator
   delete) */
static u8 g_mb_ar[0x1000] __attribute__((aligned(16)));
enum { M_LIST = 0x40, M_VT = 0x60, M_BLK = 0x80, M_NODES = 0x200 /* 16 x 0x10 */, M_OBJS = 0x300 /* 16 x 0x10 */, M_SLOTS = 0x400, M_HEAP = 0x600 };
static u32 g_mb_seed, g_mb_n, g_mb_heap;
static u32 mbh(u32 k) { u32 h = g_mb_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; return h ^ (h >> 16); }
static s32 mbr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 mb_new(u32 ecx, const u32 *a) {
  if (!(mbh(g_mb_n++) & 7)) return 0;
  if (g_mb_heap + 0x40 > sizeof g_mb_ar) g_mb_heap = M_HEAP;
  u8 *p = g_mb_ar + g_mb_heap; g_mb_heap += 0x40; return (s32)p;
}
static s32 mb_alloc(u32 ecx, const u32 *a) { return a[0] || (mbh(0x100 + g_mb_n++) & 1) ? (s32)(g_mb_ar + M_HEAP + 0x400) : 0; }   /* (null only when nothing is written through it) */
static int t_mapblock(void) {
  int bad = 0;
  static const TraceDef defs[] = {
    {0x004702b0, 1, 0, 1}, {0x00480b0b, 1, 0, 1, 0, 0, mb_alloc}, {0x00480c92, 1, 0, 1}, {0x00483a00, 4, 1, 0}, {0x00484090, 0, 1, 0},
    {0x00484230, 0, 1, 0}, {0x00490810, 1, 0, 1}, {0x00491080, 1, 0, 1, 0, 0, mb_new},
    {0x0041f090, 0, 1, 0}, {0x0041f0d0, 0, 1, 0}, {0x0041f2d0, 0, 1, 0},
    {0, 1, 1, 0},   /* a block's vt+4 (1) */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  static u8 save[sizeof g_mb_ar], mout[2][sizeof g_mb_ar];
  u8 gsave = GLOBAL(0x004ab118, u8);
  enum { NH = sizeof mapblock_hooks / sizeof mapblock_hooks[0] - 1 };
  for (int it = 0; it < 20000; it++) {
    const Hook *hk = &mapblock_hooks[it % NH];
    u32 x = hk->addr;
    rng_fill(g_mb_ar, sizeof g_mb_ar);
    #define MB(o) (g_mb_ar + (o))
    u8 *l = MB(M_LIST);
    int nn = mbr(0, 3) ? mbr(0, 12) : 0;
    PTR(l, 4) = nn ? MB(M_NODES) : 0; PTR(l, 8) = nn ? MB(M_NODES + 0x10 * (nn - 1)) : 0;
    I32(l, 0xc) = mbr(0, 3) ? mbr(-2, 20) : (s32)rng_next();
    for (int k = 0; k < nn; k++) {
      u8 *n = MB(M_NODES + 0x10 * k), *o = MB(M_OBJS + 0x10 * k);
      I32(n, 0) = 0x0049bd30; PTR(n, 4) = k + 1 < nn ? MB(M_NODES + 0x10 * (k + 1)) : 0;
      PTR(n, 8) = mbr(0, 5) || x == 0x0041f1b0 ? o : 0;   /* (Expire reads the block unchecked) */
      PTR(n, 0xc) = MB(M_SLOTS + 4 * k);
      PTR(o, 0) = MB(M_VT); I32(o, 4) = mbr(0, 40);
    }
    PTR(MB(M_SLOTS), 0x40) = mbr(0, 4) ? MB(M_OBJS + 0x10 * mbr(0, 15)) : 0;   /* the slot Add takes */
    u8 *b = MB(M_BLK);
    U8(b, 4) = (u8)(mbr(0, 3) == 0);
    s32 now = mbr(0, 3) ? mbr(-5, 60) : (s32)rng_next(), size = mbr(0, 3) ? mbr(0, 12) : mbr(-2, 0);
    u32 flags = rng_next(), a = rng_next(), seed = rng_next();
    u8 guard = (u8)rng_next();
    for (u32 i = 0; i < sizeof g_mb_ar; i++) save[i] = g_mb_ar[i];
    u32 ret[2] = {0, 0}, h[2], go[2];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_mb_ar; i++) g_mb_ar[i] = save[i];
      GLOBAL(0x004ab118, u8) = guard;
      g_mb_seed = seed; g_mb_n = 0; g_mb_heap = M_HEAP;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(wd, ND);
      PTR(MB(M_VT), 4) = (u8 *)g_trace_thunks[ND - 1];
      switch (x) {
        case 0x0041f000: ((void(__cdecl *)(void))fn)(); break;
        case 0x0041f020: case 0x0041f210: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(x == 0x0041f020 ? l : b) - (u32)g_mb_ar; break;
        case 0x0041f040: case 0x0041f070: ret[s] = (u32)((u8 *(__thiscall *)(u8 *, u32))fn)(l, flags) - (u32)g_mb_ar; break;
        case 0x0041f170: case 0x0041f190: ret[s] = (u32)((u8 *(__thiscall *)(u8 *, u32))fn)(MB(M_NODES), flags) - (u32)g_mb_ar; break;
        case 0x0041f230: ret[s] = (u32)((u8 *(__thiscall *)(u8 *, u32))fn)(b, flags) - (u32)g_mb_ar; break;
        case 0x0041f090: case 0x0041f0d0: ((void(__fastcall *)(u8 *))fn)(l); break;
        case 0x0041f0f0: ret[s] = ((u8(__thiscall *)(u8 *, u8 *P32 *))fn)(l, (u8 *P32 *)MB(M_SLOTS + 0x40)); break;
        case 0x0041f1b0: ((void(__thiscall *)(u8 *, s32))fn)(l, now); break;
        case 0x0041f250: ((void(__thiscall *)(u8 *, s32, s32, const char *))fn)(b, (s32)a, size, (const char *)0x00ab1000); break;
        default: ((void(__fastcall *)(u8 *))fn)(b); break;
      }
      trace_end();
      h[s] = trace_hash();
      go[s] = GLOBAL(0x004ab118, u8);
      for (u32 i = 0; i < sizeof g_mb_ar; i++) mout[s][i] = g_mb_ar[i];
    }
    if (x == 0x0041f0f0) ret[0] &= 0xff, ret[1] &= 0xff;
    int dd = h[0] != h[1] || ret[0] != ret[1] || go[0] != go[1], md = 0;
    for (u32 i = 0; i < sizeof g_mb_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= md != 0;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], md ? md - 1 : 0);
    bad += dd;
  }
  GLOBAL(0x004ab118, u8) = gsave;
  return bad;
}
const Test mapblock_tests[] = {{"map blocks", t_mapblock}, {0}};
#else
const Test mapblock_tests[] = {{0}};
#endif
