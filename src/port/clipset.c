/* ClipSetCache: named sets of up to 12 clips, shared by reference count.
   Cache: +0 first set, +4 last. Set (0x1c): +0 name, +0x10 references,
   +0x14 entries (new[] of 12, count in the dword before), +0x18 next.
   Entry (0x38): +4 index (0xff unused), +5 has-file, +8 a dword, +0x18 file
   size, +0x1c file name, +0x2c MemBlock with the file's bytes. A set is
   read from the chunk the IFF stream is in: 19-byte records (index,
   has-file, dword, 13-char name) to the chunk's end, then an optional
   CONT long adds to the references. Ported from the assembly. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_ReadMemBlock ORIG(0x004860a0, void(__thiscall *)(u8 *, u8 *, u32))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define MemBlock_ctor ORIG(0x00484760, void(__fastcall *)(u8 *))
#define MemBlock_dtor ORIG(0x00484780, void(__fastcall *)(u8 *))
#define MemBlock_Alloc ORIG(0x004847c0, void(__thiscall *)(u8 *, u32))
#define MemBlock_Seal ORIG(0x00484830, void(__thiscall *)(u8 *, s32))
#define ClipEntry_ctor_ ORIG(0x00432860, u8 *(__fastcall *)(u8 *))
#define ClipEntry_dtor_ ORIG(0x00432870, void(__fastcall *)(u8 *))
#define ClipSet_ReadEntries_ ORIG(0x00432880, void(__thiscall *)(u8 *, u8 *, u8 *))
#define CLIPS 12

static int str_eq(const char *a, const char *b) {
  for (;; a++, b++) { if (*a != *b) return 0; if (!*a) return 1; }
}
static void str_cpy(char *d, const char *s) { while ((*d++ = *s++)) ; }

/* 00432860 / 00432870 */
u8 *__fastcall ClipEntry_ctor(u8 *e) { MemBlock_ctor(e + 0x2c); return e; }
void __fastcall ClipEntry_dtor(u8 *e) { MemBlock_dtor(e + 0x2c); }

/* 00432720: the set of this name, with one more reference, or 0 */
u8 *__thiscall ClipSetCache_Find(u8 *c, const char *name) {
  for (u8 *s = PTR(c, 0); s; s = PTR(s, 0x18))
    if (str_eq(name, (const char *)s)) { I32(s, 0x10)++; return s; }
  return 0;
}

/* 00432880 */
void __thiscall ClipSet_ReadEntries(u8 *c, u8 *set, u8 *iff) {
  u8 *arr = PTR(set, 0x14);
  (void)c;
  while (I32(iff, 0x90) + I32(iff, 0x94) + 8 > I32(iff, 0x60)) {
    u8 rec[0x14];
    File_Read(iff, rec, 0x13);
    rec[0x13] = 0;   /* a name filling all 13 bytes ran on into stale stack in the original */
    if (rec[0] >= CLIPS) FatalErrorF((const char *)0x004a3398, (const char *)set);
    u8 *e = arr + rec[0] * 0x38;
    U8(e, 4) = rec[0];
    U8(e, 5) = rec[1];
    U32(e, 8) = *(u32 *)(rec + 2);
    str_cpy((char *)e + 0x1c, (const char *)rec + 6);
    U32(e, 0x18) = 0;
    if (!U8(e, 5)) continue;
    u8 f[0x80];
    char path[0x40];
    U32(f, 0x78) = 0; U32(f, 0x7c) = 0; U32(f, 0x6c) = 0; U8(f, 0x4f) = 0; U8(f, 0) = 0; U8(f, 0x74) = 0;   /* File, inline */
    Path_Build(path, (const char *)0x004aa310, (const char *)e + 0x1c, (const char *)0x004a0848);
    File_Open(f, path, 1, 1, 0);
    U32(e, 0x18) = U32(f, 0x64);
    MemBlock_Alloc(e + 0x2c, U32(f, 0x64));
    File_ReadMemBlock(f, e + 0x2c, U32(f, 0x64));
    MemBlock_Seal(e + 0x2c, 1);
    File_Close(f);
    File_dtor(f);
  }
}

/* 00432770: a new set, read from the stream, appended (one reference) */
u8 *__thiscall ClipSetCache_Load(u8 *c, const char *name, u8 *iff) {
  u8 *s = op_new(0x1c);
  str_cpy((char *)s, name);
  I32(s, 0x10) = 1;
  PTR(s, 0x18) = 0;
  if (!PTR(c, 0)) PTR(c, 0) = s;
  if (PTR(c, 4)) PTR(PTR(c, 4), 0x18) = s;
  PTR(c, 4) = s;
  u8 *a = op_new(4 + CLIPS * 0x38);
  if (a) {
    U32(a, 0) = CLIPS;
    for (int i = 0; i < CLIPS; i++) ClipEntry_ctor_(a + 4 + i * 0x38);
    PTR(s, 0x14) = a + 4;
  } else PTR(s, 0x14) = 0;
  for (int i = 0; i < CLIPS; i++) U8(PTR(s, 0x14), 4 + i * 0x38) = 0xff;
  ClipSet_ReadEntries_(c, s, iff);
  if (IffFile_FindChunk(iff, 0x544e4f43, 0)) I32(s, 0x10) += File_ReadLong(iff);
  return s;
}

static void free_entries(u8 *s) {
  u8 *arr = PTR(s, 0x14);
  if (!arr) return;
  for (s32 k = I32(arr, -4) - 1; k >= 0; k--) ClipEntry_dtor_(arr + k * 0x38);
  op_delete(arr - 4);
}

/* 00432a10: one reference fewer; the last frees the set */
void __thiscall ClipSetCache_Release(u8 *c, u8 *set) {
  u8 *prev = PTR(c, 0), *s = prev;
  if (!prev) return;
  while (s && s != set) { prev = s; s = PTR(s, 0x18); }
  if (--I32(s, 0x10)) return;
  u8 *next = PTR(s, 0x18);
  if (PTR(c, 0) == s) { prev = 0; PTR(c, 0) = next; }
  else PTR(prev, 0x18) = next;
  if (PTR(c, 4) == s) PTR(c, 4) = prev;
  free_entries(s);
  PTR(s, 0x14) = 0;
  op_delete(s);
}

/* 00432aa0 */
void __fastcall ClipSetCache_FreeAll(u8 *c) {
  for (u8 *s = PTR(c, 0); s;) {
    u8 *t = s;
    free_entries(s);
    PTR(s, 0x14) = 0;
    s = PTR(s, 0x18);
    op_delete(t);
  }
  PTR(c, 0) = 0;
  PTR(c, 4) = 0;
}

/* 00432b30 .. 00432b90: static initialisers (the caches start empty) */
void __cdecl ClipSet_StaticInit0(void) { GLOBAL(0x004ab668, u32) = 0; }
void __cdecl ClipSet_StaticInit1(void) { GLOBAL(0x004ab7a8, u32) = 0; GLOBAL(0x004ab7ac, u32) = 0; }
void __cdecl ClipSet_StaticInit2(void) { GLOBAL(0x004ab798, u32) = 0; GLOBAL(0x004ab79c, u32) = 0; }
void __cdecl ClipSet_StaticInit3(void) { GLOBAL(0x004ab790, u32) = 0; GLOBAL(0x004ab794, u32) = 0; }

const Hook clipset_hooks[] = {
  {0x00432720, (void *)ClipSetCache_Find, "ClipSetCache_Find"}, {0x00432770, (void *)ClipSetCache_Load, "ClipSetCache_Load"},
  {0x00432860, (void *)ClipEntry_ctor, "ClipEntry_ctor"}, {0x00432870, (void *)ClipEntry_dtor, "ClipEntry_dtor"},
  {0x00432880, (void *)ClipSet_ReadEntries, "ClipSet_ReadEntries"}, {0x00432a10, (void *)ClipSetCache_Release, "ClipSetCache_Release"},
  {0x00432aa0, (void *)ClipSetCache_FreeAll, "ClipSetCache_FreeAll"}, {0x00432b30, (void *)ClipSet_StaticInit0, "ClipSet_StaticInit0"},
  {0x00432b50, (void *)ClipSet_StaticInit1, "ClipSet_StaticInit1"}, {0x00432b70, (void *)ClipSet_StaticInit2, "ClipSet_StaticInit2"},
  {0x00432b90, (void *)ClipSet_StaticInit3, "ClipSet_StaticInit3"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: caches with random sets in a side heap, every routine
   against the original, all callees recorded */
typedef struct {
  u8 cache[8], iff[0xa0], stream[0x100];
  char names[4][16];
  u8 heap[0x1800];
} CSide;
static CSide g_cs[2];
static int g_csd;
static u32 g_clog[2][768], g_cln[2], g_cpos[2], g_cheap[2], g_cfail, g_cmask, g_cstk;
static void clog(u32 v) { if (g_cln[g_csd] < 768) g_clog[g_csd][g_cln[g_csd]] = v; g_cln[g_csd]++; }
static u32 coff(const void *p) {
  const u8 *b = (const u8 *)&g_cs[g_csd];
  if ((u32)p < g_cstk && (u32)p > g_cstk - 0x20000) return 0x57ac0000u;
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(CSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static void cstr(const char *n) { u32 w = 0; for (int i = 0; i < 16 && n[i]; i++) w = w * 31 + (u8)n[i]; clog(w); }
static u8 cbyte(void) { return g_cs[g_csd].stream[g_cpos[g_csd]++ & 0xff]; }
static u8 *__cdecl cr_new(u32 n) {
  clog(0x200); clog(n);
  int f = g_cfail & 1; g_cfail >>= 1;
  if (f && n != 0x1c && n != 4 + CLIPS * 0x38) return 0;   /* the original checks neither */
  u32 at = (g_cheap[g_csd] + 3) & ~3u;
  if (at + n + 0x40 > sizeof g_cs[0].heap) return 0;
  g_cheap[g_csd] = at + n;
  return g_cs[g_csd].heap + at;
}
static void __cdecl cr_delete(void *p) { clog(0x210); clog(coff(p)); }
static void __cdecl cr_fatal(const char *f, const char *a) { clog(0x220); clog((u32)f); clog(coff(a)); }
static s32 __thiscall cr_find(u8 *f, u32 tag, s32 next) { clog(0x230); clog(coff(f)); clog(tag); clog((u32)next); return (g_cmask >> 3) & 1; }
static s32 __thiscall cr_open(u8 *f, const char *p, s32 a, s32 b, s32 c) {
  clog(0x240); clog(coff(f)); cstr(p); clog((u32)a); clog((u32)b); clog((u32)c);
  /* the fields the inline constructor set */
  clog(U32(f, 0x78)); clog(U32(f, 0x7c)); clog(U32(f, 0x6c)); clog(U8(f, 0x4f) | U8(f, 0) << 8 | U8(f, 0x74) << 16);
  U32(f, 0x64) = cbyte();   /* the size */
  return 1;
}
static void __fastcall cr_close(u8 *f) { clog(0x250); clog(coff(f)); }
static void __fastcall cr_fdtor(u8 *f) { clog(0x258); clog(coff(f)); clog(U32(f, 0x64)); }
static u32 __thiscall cr_read(u8 *f, void *d, u32 n) {
  clog(0x260); clog(coff(f)); clog(n);
  for (u32 i = 0; i < n; i++) {
    u8 b = cbyte();
    if (i == 0) b %= 13;   /* the index: 12 is out of range (the error path) */
    if (i == 1) b &= (u8)(g_cmask >> 4) & 1;
    if (i >= 6) b = b % 5 && i < 0x12 ? (u8)('A' + b % 26) : 0;
    ((u8 *)d)[i] = b;
  }
  I32(f, 0x60) += (s32)n;
  return n;
}
static s32 __fastcall cr_long(u8 *f) { clog(0x270); clog(coff(f)); return (s32)cbyte() - 100; }
static void __thiscall cr_rdmb(u8 *f, u8 *mb, u32 n) { clog(0x280); clog(coff(f)); clog(coff(mb)); clog(n); }
static void __thiscall cr_path(char *out, const char *a, const char *b, const char *c) {
  clog(0x290); clog((u32)a); cstr(b); clog((u32)c);
  for (int i = 0; i < 15 && (out[i] = b[i]); i++) ;
  out[15] = 0;
}
static void __fastcall cr_mb(u8 *m) { clog(0x2a0); clog(coff(m)); U32(m, 0) ^= 0x1111; }
static void __fastcall cr_mbd(u8 *m) { clog(0x2a8); clog(coff(m)); U32(m, 4) ^= 0x2222; }
static void __thiscall cr_mballoc(u8 *m, u32 n) { clog(0x2b0); clog(coff(m)); clog(n); }
static void __thiscall cr_mbseal(u8 *m, s32 n) { clog(0x2b8); clog(coff(m)); clog((u32)n); }
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
/* a random cache: up to 4 sets (names from a pool of 4, maybe twice), each
   with an entries array or none */
static void c_build(CSide *S) {
  rng_fill(S, sizeof(CSide));
  for (int i = 0; i < 4; i++) { int n = fr(1, 14); for (int j = 0; j < n; j++) S->names[i][j] = (char)('a' + fr(0, 25)); S->names[i][n] = 0; }
  u32 hp = 0;
  u8 *prev = 0;
  PTR(S->cache, 0) = 0; PTR(S->cache, 4) = 0;
  int n = fr(0, 4);
  for (int k = 0; k < n; k++) {
    u8 *s = S->heap + hp; hp += 0x1c;
    str_cpy((char *)s, S->names[fr(0, 3)]);
    I32(s, 0x10) = fr(1, 3);
    PTR(s, 0x18) = 0;
    if (fr(0, 5)) {
      u8 *a = S->heap + hp; hp += 4 + CLIPS * 0x38;
      U32(a, 0) = (u32)fr(0, CLIPS);
      PTR(s, 0x14) = a + 4;
    } else PTR(s, 0x14) = 0;
    if (prev) PTR(prev, 0x18) = s; else PTR(S->cache, 0) = s;
    prev = s;
  }
  PTR(S->cache, 4) = fr(0, 7) ? prev : (n ? PTR(S->cache, 0) : 0);
  g_cheap[S == &g_cs[0] ? 0 : 1] = hp;
  I32(S->iff, 0x90) = fr(0, 0x40); I32(S->iff, 0x94) = 0x100; I32(S->iff, 0x60) = 0x108;
}
static u8 *c_nth(CSide *S, int k) { u8 *s = PTR(S->cache, 0); while (s && k--) s = PTR(s, 0x18); return s; }
static u32 c_op(int op, int s, CSide *S, u32 a) {
#define C1(ad, Ty, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define CV(ad, Ty, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  switch (op) {
    case 0: return coff((void *)C1(0x00432720, u8 *(__thiscall *)(u8 *, const char *), ClipSetCache_Find, S->cache, S->names[a % 4]));
    case 1: return coff((void *)C1(0x00432770, u8 *(__thiscall *)(u8 *, const char *, u8 *), ClipSetCache_Load, S->cache, S->names[a % 4], S->iff));
    case 2: {
      u8 *set = c_nth(S, (int)(a % 4));
      if (!set || !PTR(set, 0x14)) return 0;
      CV(0x00432880, void(__thiscall *)(u8 *, u8 *, u8 *), ClipSet_ReadEntries, S->cache, set, S->iff);
      return 0; }
    case 3: {   /* release a set that is in the list (the original reads a null otherwise) */
      u8 *set = c_nth(S, (int)(a % 4));
      if (!set) return 0;
      CV(0x00432a10, void(__thiscall *)(u8 *, u8 *), ClipSetCache_Release, S->cache, set);
      return 0; }
    case 4: CV(0x00432aa0, void(__fastcall *)(u8 *), ClipSetCache_FreeAll, S->cache); return 0;
    case 5: return coff((void *)C1(0x00432860, u8 *(__fastcall *)(u8 *), ClipEntry_ctor, S->heap + 0x100));
    case 6: CV(0x00432870, void(__fastcall *)(u8 *), ClipEntry_dtor, S->heap + 0x100); return 0;
    case 7: {
      static const u32 ad[4] = {0x00432b30, 0x00432b50, 0x00432b70, 0x00432b90};
      static void (*const pf[4])(void) = {ClipSet_StaticInit0, ClipSet_StaticInit1, ClipSet_StaticInit2, ClipSet_StaticInit3};
      int k = (int)(a % 4);
      if (s) pf[k](); else ORIG(ad[k], void(__cdecl *)(void))();
      return 0; }
  }
  return 0;
}
static int t_clipset(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)cr_new}, {0x490810, (void *)cr_delete}, {0x4702b0, (void *)cr_fatal}, {0x483830, (void *)cr_find},
    {0x483a00, (void *)cr_open}, {0x483b10, (void *)cr_close}, {0x484090, (void *)cr_fdtor}, {0x483c50, (void *)cr_read},
    {0x483e70, (void *)cr_long}, {0x4860a0, (void *)cr_rdmb}, {0x489980, (void *)cr_path}, {0x484760, (void *)cr_mb},
    {0x484780, (void *)cr_mbd}, {0x4847c0, (void *)cr_mballoc}, {0x484830, (void *)cr_mbseal}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u32 gl[7], gsave[7];
  static const u32 ga[7] = {0x004ab668, 0x004ab7a8, 0x004ab7ac, 0x004ab798, 0x004ab79c, 0x004ab790, 0x004ab794};
  for (int i = 0; i < 7; i++) gsave[i] = GLOBAL(ga[i], u32);
  u8 here; g_cstk = (u32)&here + 0x1000;
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 16000; it++) {
    int op = it % 8;
    c_build(&g_cs[0]);
    g_cmask = rng_next();
    u32 fail = fr(0, 3) ? 0 : rng_next() & ~2u, a = rng_next(), r[2];
    for (int i = 0; i < 7; i++) gl[i] = rng_next();
    const u8 *A = (const u8 *)&g_cs[0]; u8 *B = (u8 *)&g_cs[1];
    for (u32 i = 0; i + 4 <= sizeof(CSide); i += 4) {
      u32 x = *(const u32 *)(A + i);
      if (x >= (u32)A && x < (u32)A + sizeof(CSide)) x = x - (u32)A + (u32)B;
      *(u32 *)(B + i) = x;
    }
    g_cheap[1] = g_cheap[0];
    u32 gres[2][7];
    for (int s = 0; s < 2; s++) {
      g_csd = s; g_cln[s] = 0; g_cpos[s] = 0; g_cfail = fail;
      for (int i = 0; i < 7; i++) GLOBAL(ga[i], u32) = gl[i];
      r[s] = c_op(op, s, &g_cs[s], a);
      for (int i = 0; i < 7; i++) gres[s][i] = GLOBAL(ga[i], u32);
    }
    int ld = g_cln[0] != g_cln[1];
    for (u32 i = 0; !ld && i < g_cln[0] && i < 768; i++) ld = g_clog[0][i] != g_clog[1][i];
    int gd = 0;
    for (int i = 0; i < 7; i++) if (gres[0][i] != gres[1][i]) gd = i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(CSide); i++) {
      if (A[i] != B[i] && i % 4 == 0) {
        u32 p = *(const u32 *)(A + i), q = *(const u32 *)(B + i);
        if (p >= (u32)A && p < (u32)A + sizeof(CSide) && p - (u32)A == q - (u32)B) { i += 3; continue; }
      }
      if (A[i] != B[i]) { md = (int)i + 1; break; }
    }
    int d = ld || gd || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %d mem %d ret %x/%x\n", op, it, ld, g_cln[0], g_cln[1], gd, md, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (int i = 0; i < 7; i++) GLOBAL(ga[i], u32) = gsave[i];
  return bad;
}
const Test clipset_tests[] = {{"clip sets", t_clipset}, {0}};
#else
const Test clipset_tests[] = {{0}};
#endif
