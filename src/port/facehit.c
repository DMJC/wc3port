/* SUPR faces (a face standing for a sub-object): whether a point is in
   the sub-object. With the face type's limit (+3c triangle, +40 quad) set,
   the face's own measure (third method) is compared with it; else a big
   sphere is set up in the sub-object's frame (its orientation and the
   view's into the extent globals, the point made relative to it) and the
   sub-object's extent list asked in turn. Ported from the assembly
   (WC3W.EXE 42c400-42c54f, 43fde0-43ff23; face.c does the same probe for
   the view position). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*((u8 *)(p) + (o)))

#define g_ExtObjOrient ((s32 *)0x004a9bb0)
#define g_ExtViewOrient ((s32 *)0x004a9be8)
#define g_ExtRelPos ((s32 *)0x004a9c10)
#define g_ExtFlag GLOBAL(0x004a099c, u8)
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define ExtentSphere_Init ORIG(0x0040d770, void(__thiscall *)(u8 *, const s32 *, const s32 *, const char *))
#define Matrix3_Copy ORIG(0x0046e130, s32 *(__thiscall *)(s32 *, const s32 *))

static u8 supr_contains(u8 *f, int lim_at, int sub_at, s32 x, s32 y, s32 z) {
  s32 lim = I32(P(f, 4), lim_at);
  if (lim >= 0) return ((s32(__fastcall *)(u8 *))(*(void *P32 *P32 *)f)[2])(f) <= lim;
  u8 hit = 0;
  s32 sph[4] = {0x100, 0, 0, 0};   /* radius, then the centre */
  u8 *ext = op_new(0x24);
  if (ext) {
    I32(ext, 8) = 0; I32(ext, 0xc) = 0; U8(ext, 0x10) = 0;
    I32(ext, 0) = 0x0049b550; I32(ext, 4) = 0; I32(ext, 0) = 0x0049b598;
    ExtentSphere_Init(ext, &sph[0], &sph[1], (const char *)0x004a09c0);   /* "BIGSPHER" */
  }
  u8 *sub = P(f, sub_at);
  u8 *node = *(u8 *P32 *)P(P(sub, 4), 0xb0);
  Matrix3_Copy(g_ExtObjOrient, (s32 *)(P(sub, 8) + 0x34));
  Matrix3_Copy(g_ExtViewOrient, (s32 *)0x004b3568);
  u8 *obj = P(P(f, sub_at), 8);
  s32 rel[3] = {x - I32(obj, 0x28), y - I32(obj, 0x2c), z - I32(obj, 0x30)};
  g_ExtFlag = 0;
  for (int i = 0; i < 3; i++) g_ExtRelPos[i] = rel[i];
  for (; node && !hit; node = P(node, 4)) hit = ((u8(__thiscall *)(u8 *, u8 *))(*(void *P32 *P32 *)node)[1])(node, ext);
  op_delete(ext);
  return hit && P(f, sub_at);
}
/* 0042c400 */
u8 __thiscall SuprTri_ContainsPoint(u8 *f, s32 x, s32 y, s32 z) { return supr_contains(f, 0x3c, 0x18, x, y, z); }
/* 0043fde0 */
u8 __thiscall SuprQuad_ContainsPoint(u8 *f, s32 x, s32 y, s32 z) { return supr_contains(f, 0x40, 0x1c, x, y, z); }

const Hook facehit_hooks[] = {
  {0x0042c400, (void *)SuprTri_ContainsPoint, "SuprTri_ContainsPoint"},
  {0x0043fde0, (void *)SuprQuad_ContainsPoint, "SuprQuad_ContainsPoint"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test */
static u32 g_fh_seed, g_fh_fold;
static u8 g_fh_face[0x40], g_fh_type[0x48], g_fh_sub[0x10], g_fh_subtype[0xb8], g_fh_obj[0x60], g_fh_ext[0x30], g_fh_nodes[4][8];
static u8 *g_fh_head;
static u32 g_fh_vt[4], g_fh_nvt[4];
static u32 fh_rand(void) { g_fh_seed = g_fh_seed * 1103515245u + 12345u; return g_fh_seed >> 8; }
static s32 fh_r(s32 lo, s32 hi) { return lo + (s32)(fh_rand() % (u32)(hi - lo + 1)); }
static u32 fh_word(void) { return ((fh_rand() << 8) ^ fh_rand()) | 0x10000000u; }
static u32 fh_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void fh_mix(u32 v) { g_fh_fold = g_fh_fold * 31 + v; }
static s32 fh_new(u32 ecx, const u32 *a) { fh_mix(a[0]); return fh_rand() % 5 ? (s32)g_fh_ext : 0; }
static s32 fh_f1(u32 ecx, const u32 *a) { fh_mix(fh_canon(a[0])); return 0; }
static s32 fh_sphere(u32 ecx, const u32 *a) {   /* the radius and centre it is given */
  fh_mix(ecx);
  for (int i = 0; i < 4; i++) fh_mix(((u32 *)a[0])[i]);
  fh_mix(a[2]);
  return 0;
}
static s32 fh_copy(u32 ecx, const u32 *a) { fh_mix(ecx * 3 + a[0]); return (s32)ecx; }
static s32 fh_measure(u32 ecx, const u32 *a) { fh_mix(ecx + 9); return fh_rand() & 1 ? fh_r(-3, 3) : (s32)fh_word(); }
static s32 fh_node(u32 ecx, const u32 *a) {   /* the extents seen at the call */
  fh_mix(ecx * 5 + fh_canon(a[0]) + GLOBAL(0x004a9c10, u32) * 3 + GLOBAL(0x004a9c14, u32) * 7 + GLOBAL(0x004a9c18, u32) + GLOBAL(0x004a099c, u8));
  return (s32)(fh_word() & 0xffffff00u) | (fh_rand() % 4 ? 0 : (s32)(fh_rand() & 0xff));
}
static int t_facehit(void) {
  static const TraceDef defs[] = {
    {0x00491080, 1, 0, 1, 0, 0, fh_new}, {0x00490810, 1, 0, 1, 0, 0, fh_f1}, {0x0040d770, 3, 1, 0, 0, 0, fh_sphere},
    {0x0046e130, 1, 1, 0, 0, 0, fh_copy}, {0, 0, 1, 0, 0, 0, fh_measure}, {0, 1, 1, 0, 0, 0, fh_node},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  u32 keepw[3] = {GLOBAL(0x004a9c10, u32), GLOBAL(0x004a9c14, u32), GLOBAL(0x004a9c18, u32)};
  u8 keepf = GLOBAL(0x004a099c, u8);
  g_fh_vt[2] = (u32)g_trace_thunks[4];
  g_fh_nvt[1] = (u32)g_trace_thunks[5];
  int bad = 0;
  for (int it = 0; it < 4000; it++) {
    u32 x = it & 1 ? 0x0043fde0 : 0x0042c400, seed = rng_next(), h[2], st[2], fo[2], rv[2];
    int quad = x == 0x0043fde0;
    void *port = quad ? (void *)SuprQuad_ContainsPoint : (void *)SuprTri_ContainsPoint;
    for (int s = 0; s < 2; s++) {
      g_fh_seed = seed; g_fh_fold = 0;
      for (u32 i = 0; i < sizeof g_fh_face; i += 4) *(u32 *)(g_fh_face + i) = fh_word();
      for (u32 i = 0; i < sizeof g_fh_type; i += 4) *(u32 *)(g_fh_type + i) = fh_word();
      for (u32 i = 0; i < sizeof g_fh_obj; i += 4) *(u32 *)(g_fh_obj + i) = fh_rand() & 1 ? (u32)fh_r(-0x10000, 0x10000) : fh_word();
      for (u32 i = 0; i < sizeof g_fh_ext; i += 4) *(u32 *)(g_fh_ext + i) = fh_word();
      *(u32 *P32 *)g_fh_face = g_fh_vt;
      P(g_fh_face, 4) = g_fh_type;
      I32(g_fh_type, quad ? 0x40 : 0x3c) = fh_rand() % 3 ? -1 - fh_r(0, 5) : fh_r(0, 9);
      P(g_fh_face, quad ? 0x1c : 0x18) = g_fh_sub;
      P(g_fh_sub, 4) = g_fh_subtype; P(g_fh_sub, 8) = g_fh_obj;
      int n = fh_r(0, 4);
      g_fh_head = n ? g_fh_nodes[0] : 0;
      for (int k = 0; k < 4; k++) { *(u32 *P32 *)g_fh_nodes[k] = g_fh_nvt; P(g_fh_nodes[k], 4) = k + 1 < n ? g_fh_nodes[k + 1] : 0; }
      P(g_fh_subtype, 0xb0) = (u8 *)&g_fh_head;
      GLOBAL(0x004a9c10, u32) = fh_word(); GLOBAL(0x004a9c14, u32) = fh_word(); GLOBAL(0x004a9c18, u32) = fh_word();
      GLOBAL(0x004a099c, u8) = (u8)fh_rand();
      s32 px = fh_r(-0x20000, 0x20000), py = fh_r(-0x20000, 0x20000), pz = fh_r(-0x20000, 0x20000);
      trace_begin(defs, ND);
      void *fn = s ? port : (void *)x;
      u32 r = ((u8(__thiscall *)(u8 *, s32, s32, s32))fn)(g_fh_face, px, py, pz);
      trace_end();
      u32 sh = GLOBAL(0x004a9c10, u32) * 3 + GLOBAL(0x004a9c14, u32) * 5 + GLOBAL(0x004a9c18, u32) * 7 + GLOBAL(0x004a099c, u8);
      for (u32 i = 0; i < sizeof g_fh_ext; i++) sh = sh * 31 + g_fh_ext[i];
      for (u32 i = 0; i < sizeof g_fh_face; i++) sh = sh * 31 + g_fh_face[i];
      h[s] = trace_hash(); st[s] = sh; fo[s] = g_fh_fold; rv[s] = r & 0xff;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1] || rv[0] != rv[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x fold %x/%x ret %x/%x\n", quad ? "SuprQuad_ContainsPoint" : "SuprTri_ContainsPoint", it, h[0], h[1], g_trace_n, st[0], st[1], fo[0], fo[1], rv[0], rv[1]);
    bad += dd;
  }
  GLOBAL(0x004a9c10, u32) = keepw[0]; GLOBAL(0x004a9c14, u32) = keepw[1]; GLOBAL(0x004a9c18, u32) = keepw[2];
  GLOBAL(0x004a099c, u8) = keepf;
  return bad;
}
const Test facehit_tests[] = {{"supr face point test", t_facehit}, {0}};
#else
const Test facehit_tests[] = {{0}};
#endif
