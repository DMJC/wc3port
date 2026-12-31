/* The radio's message and sound set caches, shared by reference count
   like the clip sets (clipset.c). Cache: +0 first, +4 last.
   Message set (0x20): +0 name, +0x10 references, +0x14 the chunk's bytes
   (Mem_Alloc), +0x18 their size, +0x1c next.
   Sound set (0x1c): +0 name, +0x10 references, +0x14 entries (new[] of
   0x81, count in the dword before), +0x18 next. Sound entry (0x18): +0
   size, +4 index | flags, +8 MemBlock with the sample. A sound set is read
   as 8-byte records (index, size, then the sample) to the chunk's end.
   Either set then takes an optional CONT long onto its references.
   Ported from the assembly. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_ReadMemBlock ORIG(0x004860a0, void(__thiscall *)(u8 *, u8 *, u32))
#define MemBlock_ctor ORIG(0x00484760, void(__fastcall *)(u8 *))
#define MemBlock_dtor ORIG(0x00484780, void(__fastcall *)(u8 *))
#define MemBlock_Alloc ORIG(0x004847c0, void(__thiscall *)(u8 *, u32))
#define MemBlock_Seal ORIG(0x00484830, void(__thiscall *)(u8 *, s32))
#define SoundEntry_ctor_ ORIG(0x00432540, u8 *(__fastcall *)(u8 *))
#define SoundEntry_dtor_ ORIG(0x00432550, void(__fastcall *)(u8 *))
#define SoundSet_ReadEntries_ ORIG(0x00432560, void(__thiscall *)(u8 *, u8 *, u32, u8 *))
#define SOUNDS 0x81

static int str_eq(const char *a, const char *b) {
  for (;; a++, b++) { if (*a != *b) return 0; if (!*a) return 1; }
}
static void str_cpy(char *d, const char *s) { while ((*d++ = *s++)) ; }
static u8 *find(u8 *c, const char *name, u32 next) {
  for (u8 *s = PTR(c, 0); s; s = PTR(s, next))
    if (str_eq(name, (const char *)s)) { I32(s, 0x10)++; return s; }
  return 0;
}
static void append(u8 *c, u8 *s, u32 next) {
  if (!PTR(c, 0)) PTR(c, 0) = s;
  if (PTR(c, 4)) PTR(PTR(c, 4), next) = s;
  PTR(c, 4) = s;
}
/* one reference fewer: the set unlinked if it was the last (0 if not) */
static u8 *unref(u8 *c, u8 *set, u32 next) {
  u8 *prev = PTR(c, 0), *s = prev;
  if (!prev) return 0;
  while (s && s != set) { prev = s; s = PTR(s, next); }
  if (--I32(s, 0x10)) return 0;
  u8 *nx = PTR(s, next);
  if (PTR(c, 0) == s) { prev = 0; PTR(c, 0) = nx; }
  else PTR(prev, next) = nx;
  if (PTR(c, 4) == s) PTR(c, 4) = prev;
  return s;
}

u8 *__thiscall MsgSetCache_Find(u8 *c, const char *name) { return find(c, name, 0x1c); }   /* 00432230 */
/* 00432280: a new set holding the stream's chunk (the allocation unchecked) */
u8 *__thiscall MsgSetCache_Load(u8 *c, const char *name, u8 *iff) {
  u8 *s = op_new(0x20);
  str_cpy((char *)s, name);
  I32(s, 0x10) = 1;
  PTR(s, 0x1c) = 0;
  append(c, s, 0x1c);
  PTR(s, 0x14) = 0;
  I32(s, 0x18) = 0;
  s32 n = I32(iff, 0x90);
  if (n > 0) {
    PTR(s, 0x14) = Mem_Alloc((u32)n);
    I32(s, 0x18) = I32(iff, 0x90);
    I32(iff, 0x60) = I32(iff, 0x94) + 8;
    File_Read(iff, PTR(s, 0x14), U32(iff, 0x90));
  }
  if (IffFile_FindChunk(iff, 0x544e4f43, 0)) I32(s, 0x10) += File_ReadLong(iff);
  return s;
}
void __thiscall MsgSetCache_Release(u8 *c, u8 *set) {                                              /* 00432350 */
  u8 *s = unref(c, set, 0x1c);
  if (!s) return;
  Mem_Free(PTR(s, 0x14));
  PTR(s, 0x14) = 0;
  op_delete(s);
}
void __fastcall MsgSetCache_FreeAll(u8 *c) {                                                         /* 004323b0 */
  for (u8 *s = PTR(c, 0); s;) {
    u8 *t = s;
    Mem_Free(PTR(s, 0x14));
    PTR(s, 0x14) = 0;
    s = PTR(s, 0x1c);
    op_delete(t);
  }
  PTR(c, 0) = 0;
  PTR(c, 4) = 0;
}

u8 *__thiscall SoundSetCache_Find(u8 *c, const char *name) { return find(c, name, 0x18); }   /* 00432400 */
u8 *__fastcall SoundEntry_ctor(u8 *e) { MemBlock_ctor(e + 8); return e; }                    /* 00432540 */
void __fastcall SoundEntry_dtor(u8 *e) { MemBlock_dtor(e + 8); }                             /* 00432550 */
/* 00432560: index 0x81 passes the check, one past the array, as in the original */
void __thiscall SoundSet_ReadEntries(u8 *c, u8 *set, u32 flags, u8 *iff) {
  u8 *arr = PTR(set, 0x14);
  (void)c;
  while (I32(iff, 0x90) + I32(iff, 0x94) + 8 > I32(iff, 0x60)) {
    s32 rec[2];
    File_Read(iff, rec, 8);
    if (rec[0] > SOUNDS) FatalErrorF((const char *)0x004a336c, (const char *)set);
    u8 *e = arr + rec[0] * 0x18;
    I32(e, 0) = rec[1];
    U32(e, 4) = (u32)rec[0] | flags;
    MemBlock_Alloc(e + 8, U32(e, 0));
    File_ReadMemBlock(iff, e + 8, U32(e, 0));
    MemBlock_Seal(e + 8, 1);
  }
}
/* 00432450: a new set read from the stream (a failed entries allocation
   is written through anyway) */
u8 *__thiscall SoundSetCache_Load(u8 *c, const char *name, u32 flags, u8 *iff) {
  u8 *s = op_new(0x1c);
  str_cpy((char *)s, name);
  I32(s, 0x10) = 1;
  PTR(s, 0x18) = 0;
  append(c, s, 0x18);
  u8 *a = op_new(4 + SOUNDS * 0x18);
  if (a) {
    U32(a, 0) = SOUNDS;
    for (int i = 0; i < SOUNDS; i++) SoundEntry_ctor_(a + 4 + i * 0x18);
    PTR(s, 0x14) = a + 4;
  } else PTR(s, 0x14) = 0;
  for (int i = 0; i < SOUNDS; i++) U32(PTR(s, 0x14), i * 0x18) = 0;
  SoundSet_ReadEntries_(c, s, flags, iff);
  if (IffFile_FindChunk(iff, 0x544e4f43, 0)) I32(s, 0x10) += File_ReadLong(iff);
  return s;
}
static void free_sounds(u8 *s) {
  u8 *arr = PTR(s, 0x14);
  if (!arr) return;
  for (s32 k = I32(arr, -4) - 1; k >= 0; k--) SoundEntry_dtor_(arr + k * 0x18);
  op_delete(arr - 4);
}
void __thiscall SoundSetCache_Release(u8 *c, u8 *set) {                                            /* 00432610 */
  u8 *s = unref(c, set, 0x18);
  if (!s) return;
  free_sounds(s);
  PTR(s, 0x14) = 0;
  op_delete(s);
}
void __fastcall SoundSetCache_FreeAll(u8 *c) {                                                      /* 004326a0 */
  for (u8 *s = PTR(c, 0); s;) {
    u8 *t = s;
    free_sounds(s);
    PTR(s, 0x14) = 0;
    s = PTR(s, 0x18);
    op_delete(t);
  }
  PTR(c, 0) = 0;
  PTR(c, 4) = 0;
}

const Hook radioset_hooks[] = {
  {0x00432230, (void *)MsgSetCache_Find, "MsgSetCache_Find"}, {0x00432280, (void *)MsgSetCache_Load, "MsgSetCache_Load"},
  {0x00432350, (void *)MsgSetCache_Release, "MsgSetCache_Release"}, {0x004323b0, (void *)MsgSetCache_FreeAll, "MsgSetCache_FreeAll"},
  {0x00432400, (void *)SoundSetCache_Find, "SoundSetCache_Find"}, {0x00432450, (void *)SoundSetCache_Load, "SoundSetCache_Load"},
  {0x00432540, (void *)SoundEntry_ctor, "SoundEntry_ctor"}, {0x00432550, (void *)SoundEntry_dtor, "SoundEntry_dtor"},
  {0x00432560, (void *)SoundSet_ReadEntries, "SoundSet_ReadEntries"}, {0x00432610, (void *)SoundSetCache_Release, "SoundSetCache_Release"},
  {0x004326a0, (void *)SoundSetCache_FreeAll, "SoundSetCache_FreeAll"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: random caches of either kind in a side heap */
typedef struct {
  u8 cache[8], iff[0xa0], stream[0x100];
  char names[4][16];
  u8 heap[0x5000];
} RSide;
static RSide g_rs[2];
static int g_rsd;
static u32 g_rlog[2][1024], g_rln[2], g_rpos[2], g_rheap[2], g_rfail, g_rmask;
static void rlog(u32 v) { if (g_rln[g_rsd] < 1024) g_rlog[g_rsd][g_rln[g_rsd]] = v; g_rln[g_rsd]++; }
static u32 roff(const void *p) {
  const u8 *b = (const u8 *)&g_rs[g_rsd];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(RSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u8 rbyte(void) { return g_rs[g_rsd].stream[g_rpos[g_rsd]++ & 0xff]; }
static u8 *heap_take(u32 n) {
  u32 at = (g_rheap[g_rsd] + 3) & ~3u;
  if (at + n + 0x40 > sizeof g_rs[0].heap) return 0;
  g_rheap[g_rsd] = at + n;
  return g_rs[g_rsd].heap + at;
}
static u8 *__cdecl rr_new(u32 n) {
  rlog(0x200); rlog(n);
  int f = g_rfail & 1; g_rfail >>= 1;
  if (f && n != 0x1c && n != 0x20 && n != 4 + SOUNDS * 0x18) return 0;   /* neither is checked */
  return heap_take(n);
}
static u8 *__cdecl rr_alloc(u32 n) { rlog(0x204); rlog(n); return heap_take(n); }
static void __cdecl rr_delete(void *p) { rlog(0x210); rlog(roff(p)); }
static void __cdecl rr_free(void *p) { rlog(0x214); rlog(roff(p)); }
static void __cdecl rr_fatal(const char *f, const char *a) { rlog(0x220); rlog((u32)f); rlog(roff(a)); }
static s32 __thiscall rr_find(u8 *f, u32 tag, s32 next) { rlog(0x230); rlog(roff(f)); rlog(tag); rlog((u32)next); return (g_rmask >> 3) & 1; }
static u32 __thiscall rr_read(u8 *f, void *d, u32 n) {
  rlog(0x260); rlog(roff(f)); { u32 o = roff(d); rlog(o & 0x80000000u ? o : 0x57ac0000u); } rlog(n);   /* a stack buffer differs per side */
  for (u32 i = 0; i < n && i < 0x100; i++) ((u8 *)d)[i] = rbyte();
  if (n == 8) { ((s32 *)d)[0] = rbyte() % 0x83; ((s32 *)d)[1] = rbyte(); }   /* index 0x82 is the error path */
  I32(f, 0x60) += (s32)n;
  return n;
}
static s32 __fastcall rr_long(u8 *f) { rlog(0x270); rlog(roff(f)); return (s32)rbyte() - 100; }
static void __thiscall rr_rdmb(u8 *f, u8 *mb, u32 n) { rlog(0x280); rlog(roff(f)); rlog(roff(mb)); rlog(n); }
static void __fastcall rr_mb(u8 *m) { rlog(0x2a0); rlog(roff(m)); U32(m, 0) = 0x1111; }
static void __fastcall rr_mbd(u8 *m) { rlog(0x2a8); rlog(roff(m)); U32(m, 4) = 0x2222; }
static void __thiscall rr_mballoc(u8 *m, u32 n) { rlog(0x2b0); rlog(roff(m)); rlog(n); }
static void __thiscall rr_mbseal(u8 *m, s32 n) { rlog(0x2b8); rlog(roff(m)); rlog((u32)n); }
static s32 rr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void r_build(RSide *S, int snd) {
  rng_fill(S, sizeof(RSide));
  for (int i = 0; i < 4; i++) { int n = rr(1, 14); for (int j = 0; j < n; j++) S->names[i][j] = (char)('a' + rr(0, 25)); S->names[i][n] = 0; }
  u32 next = snd ? 0x18 : 0x1c, hp = 0;
  u8 *prev = 0;
  PTR(S->cache, 0) = 0; PTR(S->cache, 4) = 0;
  int n = rr(0, 4);
  for (int k = 0; k < n; k++) {
    u8 *s = S->heap + hp; hp += 0x20;
    str_cpy((char *)s, S->names[rr(0, 3)]);
    I32(s, 0x10) = rr(1, 3);
    PTR(s, next) = 0;
    if (rr(0, 5)) {
      u8 *a = S->heap + hp;
      if (snd) { hp += 4 + SOUNDS * 0x18; U32(a, 0) = (u32)rr(0, SOUNDS); PTR(s, 0x14) = a + 4; }
      else { hp += 0x40; PTR(s, 0x14) = a; }
    } else PTR(s, 0x14) = 0;
    if (prev) PTR(prev, next) = s; else PTR(S->cache, 0) = s;
    prev = s;
  }
  PTR(S->cache, 4) = rr(0, 7) ? prev : (n ? PTR(S->cache, 0) : 0);
  g_rheap[S == &g_rs[0] ? 0 : 1] = hp;
  I32(S->iff, 0x90) = rr(-2, 0x40); I32(S->iff, 0x94) = 0x100; I32(S->iff, 0x60) = 0x108;
}
static u8 *r_nth(RSide *S, int k, u32 next) { u8 *s = PTR(S->cache, 0); while (s && k--) s = PTR(s, next); return s; }
static u32 r_op(int op, int s, RSide *S, u32 a) {
#define C1(ad, Ty, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define CV(ad, Ty, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  switch (op) {
    case 0: return roff((void *)C1(0x00432230, u8 *(__thiscall *)(u8 *, const char *), MsgSetCache_Find, S->cache, S->names[a % 4]));
    case 1: return roff((void *)C1(0x00432280, u8 *(__thiscall *)(u8 *, const char *, u8 *), MsgSetCache_Load, S->cache, S->names[a % 4], S->iff));
    case 2: { u8 *set = r_nth(S, (int)(a % 4), 0x1c); if (!set) return 0;
      CV(0x00432350, void(__thiscall *)(u8 *, u8 *), MsgSetCache_Release, S->cache, set); return 0; }
    case 3: CV(0x004323b0, void(__fastcall *)(u8 *), MsgSetCache_FreeAll, S->cache); return 0;
    case 4: return roff((void *)C1(0x00432400, u8 *(__thiscall *)(u8 *, const char *), SoundSetCache_Find, S->cache, S->names[a % 4]));
    case 5: return roff((void *)C1(0x00432450, u8 *(__thiscall *)(u8 *, const char *, u32, u8 *), SoundSetCache_Load, S->cache, S->names[a % 4], a >> 8 & 0xff00, S->iff));
    case 6: return roff((void *)C1(0x00432540, u8 *(__fastcall *)(u8 *), SoundEntry_ctor, S->heap + 0x100));
    case 7: CV(0x00432550, void(__fastcall *)(u8 *), SoundEntry_dtor, S->heap + 0x100); return 0;
    case 8: { u8 *set = r_nth(S, (int)(a % 4), 0x18); if (!set || !PTR(set, 0x14)) return 0;
      CV(0x00432560, void(__thiscall *)(u8 *, u8 *, u32, u8 *), SoundSet_ReadEntries, S->cache, set, a >> 8 & 0xff00, S->iff); return 0; }
    case 9: { u8 *set = r_nth(S, (int)(a % 4), 0x18); if (!set) return 0;
      CV(0x00432610, void(__thiscall *)(u8 *, u8 *), SoundSetCache_Release, S->cache, set); return 0; }
    case 10: CV(0x004326a0, void(__fastcall *)(u8 *), SoundSetCache_FreeAll, S->cache); return 0;
  }
  return 0;
}
static int t_radioset(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)rr_new}, {0x490810, (void *)rr_delete}, {0x480b0b, (void *)rr_alloc}, {0x480c92, (void *)rr_free},
    {0x4702b0, (void *)rr_fatal}, {0x483830, (void *)rr_find}, {0x483c50, (void *)rr_read}, {0x483e70, (void *)rr_long},
    {0x4860a0, (void *)rr_rdmb}, {0x484760, (void *)rr_mb}, {0x484780, (void *)rr_mbd}, {0x4847c0, (void *)rr_mballoc},
    {0x484830, (void *)rr_mbseal}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 22000; it++) {
    int op = it % 11;
    r_build(&g_rs[0], op >= 4);
    g_rmask = rng_next();
    u32 fail = rr(0, 3) ? 0 : rng_next(), a = rng_next(), r[2];
    const u8 *A = (const u8 *)&g_rs[0]; u8 *B = (u8 *)&g_rs[1];
    for (u32 i = 0; i + 4 <= sizeof(RSide); i += 4) {
      u32 x = *(const u32 *)(A + i);
      if (x >= (u32)A && x < (u32)A + sizeof(RSide)) x = x - (u32)A + (u32)B;
      *(u32 *)(B + i) = x;
    }
    g_rheap[1] = g_rheap[0];
    for (int s = 0; s < 2; s++) {
      g_rsd = s; g_rln[s] = 0; g_rpos[s] = 0; g_rfail = fail;
      r[s] = r_op(op, s, &g_rs[s], a);
    }
    int ld = g_rln[0] != g_rln[1];
    for (u32 i = 0; !ld && i < g_rln[0] && i < 1024; i++) ld = g_rlog[0][i] != g_rlog[1][i];
    int md = 0;
    for (u32 i = 0; i < sizeof(RSide); i++) {
      if (A[i] != B[i] && i % 4 == 0) {
        u32 p = *(const u32 *)(A + i), q = *(const u32 *)(B + i);
        if (p >= (u32)A && p < (u32)A + sizeof(RSide) && p - (u32)A == q - (u32)B) { i += 3; continue; }
      }
      if (A[i] != B[i]) { md = (int)i + 1; break; }
    }
    int d = ld || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) mem %x ret %x/%x\n", op, it, ld, g_rln[0], g_rln[1], md, r[0], r[1]);
    if (d && md && bad < 8) { u32 o = (u32)(md - 1) & ~3u; log_fmt("    A %x %x %x B %x %x %x heap %x ret %x\n", *(const u32 *)(A + o - 4), *(const u32 *)(A + o), *(const u32 *)(A + o + 4), *(const u32 *)(B + o - 4), *(const u32 *)(B + o), *(const u32 *)(B + o + 4), g_rheap[0], r[0]); }
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  return bad;
}
const Test radioset_tests[] = {{"radio sets", t_radioset}, {0}};
#else
const Test radioset_tests[] = {{0}};
#endif
