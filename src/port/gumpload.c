/* Loading a screen's gumps from GUMP forms into a node list (node: +0
   next, +4 prev, +8 the gump), and Angle_Atan2 next to it. Ported from the
   assembly (WC3W.EXE 468870-468c33), and the gump factory Gump_Create
   (40aeb0-40b586). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define SRC_GL ((const char *)0x004a566c)

#define FatalError ORIG(0x004702b0, u32(__cdecl *)(const char *, ...))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Gump_FindById ORIG(0x00481680, u8 *(__thiscall *)(u8 *, s32))
#define Gump_Create ORIG(0x0040aeb0, u8 *(__thiscall *)(u8 *, u8 *, u8 *, s32, s32, u8 *))
#define Angle_Atan2Raw ORIG(0x0046fb40, s32 *(__cdecl *)(s32 *, s32 *, s32 *))
#define X_NodeDtor ORIG(0x00468870, u32(__fastcall *)(u8 *))
#define X_Append ORIG(0x00468920, u8 *(__thiscall *)(u8 *P32 *, u8 *))
#define X_FindById ORIG(0x004689b0, u8 *(__thiscall *)(u8 *P32 *, s32))

static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }

/* 00468870: the node's gump destroyed */
u32 __fastcall GumpNode_dtor(u8 *n) {
  u8 *g = P(n, 8);
  if (g) return ((u32(__thiscall *)(u8 *, u32))(*(void *P32 *P32 *)g)[0])(g, 1);
  return FatalError((const char *)0x004a5628, SRC_GL, 0x33);
}
/* 004688a0 */
u8 *P32 *__fastcall GumpNodeList_ctor(u8 *P32 *l) { *l = 0; return l; }
/* 004688c0: every node and its gump (from the head on, each node freed
   when the walk has passed it) */
void __fastcall GumpNodeList_Free(u8 *P32 *l) {
  if (!*l) return;
  while (P(*l, 0)) {
    u8 *n = P(*l, 0);
    *l = n;
    u8 *prev = P(n, 4);
    if (prev) { X_NodeDtor(prev); op_delete(prev); }
  }
  u8 *n = *l;
  if (n) { X_NodeDtor(n); op_delete(n); }
  *l = 0;
}
/* 00468920 */
u8 *__thiscall GumpNodeList_Append(u8 *P32 *l, u8 *g) {
  if (!g) {
    FatalError((const char *)0x004a5690, SRC_GL, 0x78);
    return 0;   /* (the original returns an unset local) */
  }
  if (!*l) {
    u8 *n = Mem_Alloc(0xc);
    P(n, 8) = g;
    P(n, 0) = 0;
    P(n, 4) = 0;
    *l = n;
    return n;
  }
  u8 *last = *l;
  while (P(last, 0)) last = P(last, 0);
  u8 *n = Mem_Alloc(0xc);
  P(last, 0) = n;
  P(n, 4) = last;
  n = P(last, 0);
  P(n, 0) = 0;
  P(n, 8) = g;
  return n;
}
/* 004689b0: the gump with that id in any of the trees */
u8 *__thiscall GumpNodeList_FindById(u8 *P32 *l, s32 id) {
  u8 *r = 0;
  for (u8 *n = *l; n && !r; n = P(n, 0)) r = Gump_FindById(P(n, 8), id);
  return r;
}
/* 004689e0: one GUMP form (f; f2 the resource file) made into a gump,
   under its BKGD gump or under parent; one with neither starts a tree */
u8 *__thiscall Gump_Load(u8 *P32 *l, u8 *f, u8 *f2, u8 *parent) {
  if (!FindForm(f, 0x504d5547, 1)) return 0;
  s32 id = 0, type = 0;   /* (left unset by the original when the chunk is missing) */
  if (FindChunk(f, 0x5f44495f, 0)) { id = File_ReadLong(f); iff_skip(f); }
  else { File_Close(f); File_Close(f2); FatalError((const char *)0x004a577c, SRC_GL, 0xce); }
  if (X_FindById(l, id)) { File_Close(f); File_Close(f2); FatalError((const char *)0x004a5758, id, SRC_GL, 0xd5); }
  if (FindChunk(f, 0x45505954, 0)) { type = File_ReadLong(f); iff_skip(f); }
  else { File_Close(f); File_Close(f2); FatalError((const char *)0x004a5724, SRC_GL, 0xe0); }
  u8 *under;
  if (FindChunk(f, 0x44474b42, 0)) {
    s32 bk = File_ReadLong(f);
    iff_skip(f);
    under = X_FindById(l, bk);
    if (!under) { File_Close(f); File_Close(f2); FatalError((const char *)0x004a56ec, bk, SRC_GL, 0xf1); }
  } else under = parent;
  u8 *g = Gump_Create((u8 *)l, f, f2, type, id, under);
  if (!g) { File_Close(f); File_Close(f2); FatalError((const char *)0x004a56ac, type, SRC_GL, 0xfc); }
  if (!under) X_Append(l, g);
  IffFile_ExitForm(f);
  return g;
}
/* 00468be0: the angle of (x, y), the left half turned round */
s32 *__cdecl Angle_Atan2(s32 *out, s32 *y, s32 *x) {
  s32 t;
  *out = *Angle_Atan2Raw(&t, y, x);
  if ((s16)((u16 *)x)[1] < 0) {
    if ((s16)((u16 *)y)[1] < 0) *out -= 0xb400;
    else *out += 0xb400;
  }
  return out;
}


/* ---- 0040aeb0: the gump factory, by the form's TYPE: (size, constructor,
   its arguments: F the form's file, R the resource file, P the parent,
   I the id, then up to two constants) */
enum { A_END, A_F, A_R, A_P, A_I, A_K };
typedef struct { s32 type; u32 size, ctor; u8 args[6]; u32 k[2]; } GumpKind;
static const GumpKind g_gump_kinds[] = {
  {0, 0x78, 0x00402540, {A_F, A_R, A_I}},
  {1, 0x78, 0x004025a0, {A_F, A_R, A_P, A_I}},
  {2, 0xa0, 0x00402a40, {A_F, A_R, A_P, A_I, A_K}, {2}},
  {3, 0xa0, 0x00412e00, {A_F, A_R, A_P, A_I, A_K, A_K}, {2, 0x5f544f48}},
  {4, 0xa8, 0x00402ea0, {A_F, A_R, A_P, A_I, A_K, A_K}, {0x400, 0x4d494e41}},
  {5, 0xac, 0x00403340, {A_F, A_R, A_P, A_I, A_K, A_K}, {0x400, 0x4d494e41}},
  {6, 0xb0, 0x00413e70, {A_F, A_R, A_P, A_I, A_K}, {0x300}},
  {7, 0xb4, 0x00413fd0, {A_F, A_R, A_P, A_I, A_K}, {0x300}},
  {8, 0xb4, 0x004131c0, {A_F, A_R, A_P, A_I, A_K}, {0x402}},
  {9, 0xb8, 0x00413510, {A_F, A_R, A_P, A_I, A_K}, {0x402}},
  {10, 0xc0, 0x00413860, {A_F, A_R, A_P, A_I, A_K}, {0x402}},
  {11, 0xcc, 0x00413ac0, {A_F, A_R, A_P, A_I, A_K, A_K}, {0x402, 0x52474946}},
  {500, 0x74, 0x00401b00, {A_F, A_R, A_P, A_I, A_K}, {2}},
  {501, 0x54, 0x00401360, {A_P, A_I, A_K}, {0}},
  {502, 0x68, 0x004013d0, {A_F, A_R, A_P, A_I, A_K, A_K}, {0x300, 0x444e4f53}},
  {503, 0x54, 0x00411570, {A_P, A_I}},
  {504, 0x54, 0x004120e0, {A_P, A_I}},
  {505, 0xa8, 0x00415380, {A_F, A_P, A_I, A_K}, {0x400}},
  {506, 0x58, 0x00415790, {A_F, A_P, A_I, A_K}, {0x400}},
  {507, 0x54, 0x00460e30, {A_P, A_I, A_K}, {0x300}},
  {508, 0xb8, 0x004615d0, {A_F, A_R, A_P, A_I, A_K}, {0x402}},
  {509, 0xb4, 0x00461cb0, {A_F, A_R, A_P, A_I, A_K}, {0x400}},
  {510, 0x120, 0x00409c40, {A_F, A_P, A_I}},
  {511, 0xa8, 0x004158b0, {A_F, A_P, A_I, A_K}, {0}},
  {512, 0xa0, 0x00415f90, {A_F, A_R, A_P, A_I, A_K}, {0x302}},
  {513, 0x54, 0x00416230, {A_P, A_I, A_K}, {0x700}},
  {514, 0x198, 0x00416b80, {A_F, A_P, A_I}},
  {515, 0xf4, 0x00417f10, {A_F, A_P, A_I, A_K}, {0x480}},
  {516, 0xcc, 0x00418400, {A_F, A_R, A_P, A_I}},
  {517, 0x94, 0x00418750, {A_F, A_P, A_I, A_K}, {1}},
};
typedef u8 *(__thiscall *Ctor2)(u8 *, u32, u32);
typedef u8 *(__thiscall *Ctor3)(u8 *, u32, u32, u32);
typedef u8 *(__thiscall *Ctor4)(u8 *, u32, u32, u32, u32);
typedef u8 *(__thiscall *Ctor5)(u8 *, u32, u32, u32, u32, u32);
typedef u8 *(__thiscall *Ctor6)(u8 *, u32, u32, u32, u32, u32, u32);
u8 *__thiscall Gump_CreateKind(u8 *list, u8 *f, u8 *f2, s32 type, s32 id, u8 *parent) {
  const GumpKind *k = 0;
  for (u32 i = 0; i < sizeof g_gump_kinds / sizeof g_gump_kinds[0]; i++) if (g_gump_kinds[i].type == type) k = &g_gump_kinds[i];
  if (!k) return 0;   /* (an unknown type: no message) */
  u8 *g = op_new(k->size);
  if (g) {
    u32 a[6];
    int n = 0, nk = 0;
    for (; n < 6 && k->args[n]; n++) {
      switch (k->args[n]) {
        case A_F: a[n] = (u32)f; break;
        case A_R: a[n] = (u32)f2; break;
        case A_P: a[n] = (u32)parent; break;
        case A_I: a[n] = (u32)id; break;
        default: a[n] = k->k[nk++]; break;
      }
    }
    void *c = (void *)k->ctor;
    switch (n) {
      case 2: g = ((Ctor2)c)(g, a[0], a[1]); break;
      case 3: g = ((Ctor3)c)(g, a[0], a[1], a[2]); break;
      case 4: g = ((Ctor4)c)(g, a[0], a[1], a[2], a[3]); break;
      case 5: g = ((Ctor5)c)(g, a[0], a[1], a[2], a[3], a[4]); break;
      default: g = ((Ctor6)c)(g, a[0], a[1], a[2], a[3], a[4], a[5]); break;
    }
  }
  if (!g) { FatalError((const char *)0x004a07ac, type, (const char *)0x004a07ec, 0xc3); return 0; }
  return g;
}

const Hook gumpload_hooks[] = {
  {0x00468870, (void *)GumpNode_dtor, "GumpNode_dtor"},
  {0x004688a0, (void *)GumpNodeList_ctor, "GumpNodeList_ctor"},
  {0x004688c0, (void *)GumpNodeList_Free, "GumpNodeList_Free"},
  {0x00468920, (void *)GumpNodeList_Append, "GumpNodeList_Append"},
  {0x004689b0, (void *)GumpNodeList_FindById, "GumpNodeList_FindById"},
  {0x004689e0, (void *)Gump_Load, "Gump_Load"},
  {0x00468be0, (void *)Angle_Atan2, "Angle_Atan2"},
  {0x0040aeb0, (void *)Gump_CreateKind, "Gump_Create"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gl_seed, g_gl_fold;
static int g_gl_np;
static u8 g_gl_f[0xa0], g_gl_f2[0xa0], g_gl_nodes[6][0xc], g_gl_gumps[4][8], g_gl_pool[4][0x10];
static u32 g_gl_vt[2];
static u8 *g_gl_list, g_gl_obj[0x200];
static s32 g_gl_v[4];
static u32 gl_rand(void) { g_gl_seed = g_gl_seed * 1103515245u + 12345u; return g_gl_seed >> 8; }
static s32 gl_r(s32 lo, s32 hi) { return lo + (s32)(gl_rand() % (u32)(hi - lo + 1)); }
static u32 gl_word(void) { return ((gl_rand() << 8) ^ gl_rand()) | 0x10000000u; }
static u32 gl_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gl_mix(u32 v) { g_gl_fold = g_gl_fold * 31 + v; }
static s32 gl_fatal(u32 ecx, const u32 *a) {
  gl_mix(a[0] + 3 * a[1] + 5 * a[2]);
  if (a[0] == 0x004a5758 || a[0] == 0x004a56ec || a[0] == 0x004a56ac) gl_mix(a[3]);
  return (s32)gl_word();
}
static s32 gl_fold0t(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx)); return (s32)gl_word(); }
static s32 gl_fold1(u32 ecx, const u32 *a) { gl_mix(gl_canon(a[0])); return 0; }
static s32 gl_alloc(u32 ecx, const u32 *a) { gl_mix(a[0]); return (s32)g_gl_pool[g_gl_np++ & 3]; }
/* the chunks _ID_ and TYPE are always there (a missing one leaves the
   original reading an unset local) */
static s32 gl_find(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * a[0] + 5 * a[1]); return a[0] == 0x5f44495f || a[0] == 0x45505954 || gl_rand() % 5 ? 1 : 0; }
static s32 gl_long(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx)); I32(ecx, 0x90) = gl_r(0, 0x30); I32(ecx, 0x94) = gl_r(0, 999); return gl_r(-1, 9); }
static s32 gl_byid(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * a[0]); return gl_rand() % 3 ? 0 : (s32)g_gl_gumps[gl_rand() & 3]; }
static s32 gl_create(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * gl_canon(a[0]) + 5 * gl_canon(a[1]) + 7 * a[2] + 11 * a[3] + 13 * a[4]); return gl_rand() % 6 ? (s32)g_gl_gumps[gl_rand() & 3] : 0; }
static s32 gl_atan(u32 ecx, const u32 *a) { gl_mix(gl_canon(a[0]) + 3 * *(u32 *)a[1] + 5 * *(u32 *)a[2]); *(s32 *)a[0] = (s32)gl_word(); return (s32)a[0]; }
static s32 gl_this1(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * a[0]); return (s32)gl_word(); }
static s32 gl_ctorn(u32 ecx, const u32 *a, int n) { u32 v = gl_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gl_canon(a[i]); gl_mix(v); return gl_rand() % 8 ? (s32)ecx : 0; }
static s32 gl_ctor2(u32 ecx, const u32 *a) { return gl_ctorn(ecx, a, 2); }
static s32 gl_ctor3(u32 ecx, const u32 *a) { return gl_ctorn(ecx, a, 3); }
static s32 gl_ctor4(u32 ecx, const u32 *a) { return gl_ctorn(ecx, a, 4); }
static s32 gl_ctor5(u32 ecx, const u32 *a) { return gl_ctorn(ecx, a, 5); }
static s32 gl_ctor6(u32 ecx, const u32 *a) { return gl_ctorn(ecx, a, 6); }
static s32 gl_new(u32 ecx, const u32 *a) { gl_mix(a[0]); return gl_rand() % 10 ? (s32)g_gl_obj : 0; }
static s32 gl_append(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * a[0]); return (s32)g_gl_pool[0]; }
static u32 gl_state(void) {
  u32 h = (u32)g_gl_np * 7 + (u32)g_gl_list;
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_gl_f + i) + 3 * *(u32 *)(g_gl_f2 + i);
  for (int k = 0; k < 6; k++) for (int i = 0; i < 0xc; i += 4) h = h * 31 + *(u32 *)(g_gl_nodes[k] + i);
  for (int k = 0; k < 4; k++) for (int i = 0; i < 0x10; i += 4) h = h * 31 + *(u32 *)(g_gl_pool[k] + i);
  for (int k = 0; k < 4; k++) h = h * 31 + (u32)g_gl_v[k];
  return h;
}
static int t_gumpload(void) {
  static TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gl_fatal}, {0x00490810, 1, 0, 1, 0, 0, gl_fold1}, {0x00480b0b, 1, 0, 1, 0, 0, gl_alloc},
    {0x004835b0, 2, 1, 0, 0, 0, gl_find}, {0x00483830, 2, 1, 0, 0, 0, gl_find}, {0x00483e70, 0, 1, 0, 0, 0, gl_long},
    {0x00483b10, 0, 1, 0, 0, 0, gl_fold0t}, {0x00483950, 0, 1, 0, 0, 0, gl_fold0t}, {0x00481680, 1, 1, 0, 0, 0, gl_byid},
    {0x0040aeb0, 5, 1, 0, 0, 0, gl_create}, {0x00491080, 1, 0, 1, 0, 0, gl_new},
    {1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1},{1}, {0x0046fb40, 3, 0, 1, 0, 0, gl_atan}, {0x00468870, 0, 1, 0, 0, 0, gl_fold0t},
    {0x00468920, 1, 1, 0, 0, 0, gl_append}, {0x004689b0, 1, 1, 0, 0, 0, gl_byid},
    {0, 1, 1, 0, 0, 0, gl_this1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpload_hooks / sizeof gumpload_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_gl_vt[0] = (u32)g_trace_thunks[ND - 1];
  { static s32 (*const by_n[7])(u32, const u32 *) = {0, 0, gl_ctor2, gl_ctor3, gl_ctor4, gl_ctor5, gl_ctor6};
    int j = 0; while (defs[j].addr != 1) j++;
    for (u32 i = 0; i < sizeof g_gump_kinds / sizeof g_gump_kinds[0]; i++, j++) {
      const GumpKind *k = &g_gump_kinds[i]; int n = 0; while (n < 6 && k->args[n]) n++;
      TraceDef d = {k->ctor, (u8)n, 1, 0, 0, 0, by_n[n]}; defs[j] = d;
    } }
  int bad = 0;
  for (int it = 0; it < 8000; it++) {
    const Hook *hk = &gumpload_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gl_seed = seed; g_gl_fold = 0; g_gl_np = 0;
      for (int i = 0; i < 0xa0; i += 4) { *(u32 *)(g_gl_f + i) = gl_word(); *(u32 *)(g_gl_f2 + i) = gl_word(); }
      for (int k = 0; k < 4; k++) { *(u32 *P32 *)g_gl_gumps[k] = g_gl_vt; *(u32 *)(g_gl_gumps[k] + 4) = gl_word(); }
      for (int k = 0; k < 4; k++) for (int i = 0; i < 0x10; i += 4) *(u32 *)(g_gl_pool[k] + i) = gl_word();
      /* a chain of 0..6 nodes */
      int nn = gl_r(0, 6);
      for (int k = 0; k < 6; k++) {
        P(g_gl_nodes[k], 0) = k + 1 < nn ? g_gl_nodes[k + 1] : 0;
        P(g_gl_nodes[k], 4) = k ? g_gl_nodes[k - 1] : 0;
        P(g_gl_nodes[k], 8) = gl_rand() % 5 ? g_gl_gumps[gl_rand() & 3] : 0;
      }
      g_gl_list = nn ? g_gl_nodes[0] : 0;
      for (int k = 0; k < 4; k++) g_gl_v[k] = gl_rand() & 1 ? gl_r(-3, 3) << 16 : (s32)gl_word() ^ (gl_rand() & 1 ? 0x80000000u : 0);
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      u8 *ga = gl_rand() % 6 ? g_gl_gumps[gl_rand() & 3] : 0;
      u8 *par = gl_rand() & 1 ? g_gl_gumps[gl_rand() & 3] : 0;
      s32 a0 = gl_r(-1, 9);
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00468870: r = ((u32(__fastcall *)(u8 *))fn)(g_gl_nodes[gl_r(0, 5)]); break;
        case 0x004688a0: case 0x004688c0: r = ((u32(__fastcall *)(u8 *P32 *))fn)(&g_gl_list); break;
        case 0x00468920: r = ((u32(__thiscall *)(u8 *P32 *, u8 *))fn)(&g_gl_list, ga); if (!ga) r = 0; break;
        case 0x004689b0: r = ((u32(__thiscall *)(u8 *P32 *, s32))fn)(&g_gl_list, a0); break;
        case 0x004689e0: r = ((u32(__thiscall *)(u8 *P32 *, u8 *, u8 *, u8 *))fn)(&g_gl_list, g_gl_f, g_gl_f2, par); break;
        case 0x0040aeb0: { static const s32 tys[] = {-1, 12, 499, 518, 1000}; s32 ty = gl_rand() & 7 ? g_gump_kinds[gl_rand() % 30].type : tys[gl_rand() % 5];
          r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, s32, s32, u8 *))fn)((u8 *)&g_gl_list, g_gl_f, g_gl_f2, ty, a0, par); break; }
        case 0x00468be0: r = ((u32(__cdecl *)(s32 *, s32 *, s32 *))fn)(&g_gl_v[0], &g_gl_v[1], &g_gl_v[2]); break;
      }
      trace_end();
      if (x == 0x004688c0) r = 0;
      if (x == 0x004688a0) r = r == (u32)&g_gl_list;
      h[s] = trace_hash(); st[s] = gl_state(); rv[s] = r; fo[s] = g_gl_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  return bad;
}
const Test gumpload_tests[] = {{"gump load", t_gumpload}, {0}};
#else
const Test gumpload_tests[] = {{0}};
#endif
