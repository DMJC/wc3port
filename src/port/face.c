/* Face methods called per frame by PolyApprInst_Draw (vtable +4 clipped
   count, +8 sort depth, +0x14 transform/project, +0x28 offset vertices,
   +0x34 shade override), the per-vertex helpers (Vec3_TransformMatrix34,
   Vec3_DotTo, Point_Project) and the vertex cache. Ported from the
   assembly.

   Face: +0 vtable, +4 FaceMat *, +8 ScreenVertex *sv[nv]. FaceMat: +0
   transform (object-to-view 3x4, then the object-space camera at +0x30),
   +4 no cull, +0xc check clipping, +0xe skipped when g 4a3c88 is set,
   +0x10 normal, +0x1c centroid, +0x28 MeshVertex *v[nv], tri +0x34 flags
   (2: no cull), quad +0x39 no cull, SUPR +0x35 no cull. MeshVertex: +0
   position, +0x18 transform. ScreenVertex (vertex cache entry, 0x1c): +0
   x, +4 y, +8 view position (+0xc depth), +0x15 transformed, +0x16
   projected, +0x17 behind the near plane.

   Back-face test: visible when normal . (centroid + camera) < 0. */
#include "../port.h"
#include "../gfx.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define g_NoTransform GLOBAL(0x004a80a0, u8)
#define g_SkipFlagged GLOBAL(0x004a3c88, u8)
#define g_ObjBeyondNear GLOBAL(0x004a7f98, u8)
#define g_FaceSortDepth GLOBAL(0x004a7f9c, s32)
#define g_NearZ GLOBAL(0x004b3548, s32)
#define VIEW_CX GLOBAL(0x004b3550, s16)
#define VIEW_CY GLOBAL(0x004b3552, s16)
#define SCALE_X GLOBAL(0x004b3554, s32)
#define SCALE_Y GLOBAL(0x004b3558, s32)
#define operator_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define operator_delete ORIG(0x00490810, void(__cdecl *)(void *))
s32 __cdecl Vec3_Dot(const s32 *a, const s32 *b);

/* 0046f3aa: v = M v (rows of 4, translation in column 3), 24.8 */
void __cdecl Vec3_TransformMatrix34(s32 *v, const s32 *m) {
  s32 x = v[0], y = v[1], z = v[2];
  for (int r = 0; r < 3; r++)
    v[r] = (s32)(u32)((u64)((s64)x * m[4 * r] + (s64)y * m[4 * r + 1] + (s64)z * m[4 * r + 2]) >> 8) + m[4 * r + 3];
}
/* 0046d5b0 */
s32 *__cdecl Vec3_DotTo(s32 *out, const s32 *a, const s32 *b) { *out = Vec3_Dot(a, b); return out; }
/* 004889d0: perspective projection; at depth 0x19 or less both 0x7d00 */
void __thiscall Point_Project(u8 *sv, const s32 *v) {
  if (v[1] <= 0x19) { I32(sv, 4) = 0x7d00; I32(sv, 0) = 0x7d00; }
  else {
    I32(sv, 0) = (Int_MulDiv(v[0], SCALE_X, v[1]) >> 8) + VIEW_CX;
    I32(sv, 4) = VIEW_CY - (Int_MulDiv(v[2], SCALE_Y, v[1]) >> 8);
  }
  U8(sv, 0x16) = 1;
}

/* vertex cache: +0 count, +4 entries (0x1c each) */
u8 *__fastcall VertexCacheEntry_Clear(u8 *e) { U8(e, 0x15) = 0; U8(e, 0x16) = 0; U8(e, 0x17) = 0; U8(e, 0x14) = 0; return e; }   /* 00488ac0 */
u32 __thiscall VertexCache_Init(u8 *vc, s32 n) {   /* 00488a60: only once */
  if (!I32(vc, 4)) {
    I32(vc, 0) = n;
    u8 *p = operator_new((u32)n * 0x1c);
    if (p) {
      u8 *e = p;
      for (s32 k = n - 1; k >= 0; k--, e += 0x1c) VertexCacheEntry_Clear(e);
      I32(vc, 4) = (s32)p;
    } else I32(vc, 4) = 0;
  }
  return I32(vc, 4) != 0;
}
void __fastcall VertexCache_Free(u8 *vc) {   /* 00488ae0 */
  if (I32(vc, 4)) { operator_delete(PTR(vc, 4)); I32(vc, 0) = 0; I32(vc, 4) = 0; }
}

/* the culling test shared by tri, quad and SUPR: true when back-facing */
static int back_facing(u8 *mat) {
  s32 c[3], d;
  u8 *x = PTR(mat, 0);
  for (int i = 0; i < 3; i++) c[i] = I32(mat, 0x1c + 4 * i) + I32(x, 0x30 + 4 * i);
  return *Vec3_DotTo(&d, (s32 *)(mat + 0x10), c) >= 0;
}
static u8 clip_sum(u8 *f, int nv) {
  u8 s = 0;
  for (int i = 0; i < nv; i++) s += U8(PTR(f, 8 + 4 * i), 0x17);
  return s;
}
/* transform and project the face's vertices not yet in the cache */
static void transform_vertices(u8 *f, int nv) {
  u8 *P32 *mv = (u8 *P32 *)(PTR(f, 4) + 0x28);
  for (int i = 0; i < nv; i++) {
    u8 *m = mv[i], *sv = PTR(f, 8 + 4 * i);
    if (U8(sv, 0x15)) continue;
    s32 t[3] = {I32(m, 0), I32(m, 4), I32(m, 8)};
    Vec3_TransformMatrix34(t, (s32 *)PTR(m, 0x18));
    I32(sv, 8) = t[0]; I32(sv, 0xc) = t[1]; I32(sv, 0x10) = t[2];
    U8(sv, 0x15) = 1;
    if (U8(sv, 0x16)) continue;
    if (!g_ObjBeyondNear && I32(sv, 0xc) <= g_NearZ) U8(sv, 0x17) = 1;
    else { Point_Project(sv, t); U8(sv, 0x17) = 0; }
  }
}
/* 0048df10 / 0048a4a0: false when culled; true when the object is all
   beyond the near plane, else (if checked) when not every vertex is
   behind it */
static u8 transform_project(u8 *f, int nv) {
  if (g_NoTransform) return 0;
  u8 *mat = PTR(f, 4);
  if (g_SkipFlagged && U8(mat, 0xe)) return 0;
  int nocull = U8(mat, 4) || (nv == 3 ? U8(mat, 0x34) & 2 : U8(mat, 0x39));
  if (!nocull && back_facing(mat)) return 0;
  transform_vertices(f, nv);
  if (g_ObjBeyondNear) return 1;
  if (!U8(PTR(f, 4), 0xc)) return 0;
  return clip_sum(f, nv) != nv;
}
u8 __fastcall Tri_TransformProject(u8 *f) { return transform_project(f, 3); }
u8 __fastcall Quad_TransformProject(u8 *f) { return transform_project(f, 4); }
/* 0042c070: SUPR back-face test (+0x35 no cull) */
u8 __fastcall SuprTri_IsBackFace(u8 *f) {
  u8 *mat = PTR(f, 4);
  if (U8(mat, 4) || U8(mat, 0x35)) return 0;
  return (u8)back_facing(mat);
}
/* 0043fad0: SuprQuad back-face test (+0x39 no cull) */
u8 __fastcall SuprQuad_IsBackFace(u8 *f) {
  u8 *mat = PTR(f, 4);
  if (U8(mat, 4) || U8(mat, 0x39)) return 0;
  return (u8)back_facing(mat);
}
/* 0042c0e0 / 0043faa0 / 0048e0c0: clockwise on screen (first three vertices) */
u8 __fastcall Face_IsScreenBackFace(u8 *f) {
  u8 *a = PTR(f, 8), *b = PTR(f, 0xc), *c = PTR(f, 0x10);
  s32 bx = I32(b, 0), by = I32(b, 4);
  return (s32)((u32)((I32(a, 4) - by) * (I32(c, 0) - bx)) + (u32)((I32(c, 4) - by) * (bx - I32(a, 0)))) < 0;
}

/* SUPR faces carry a sub-instance (tri +0x18, quad +0x1c; e.g. an
   interior) and a parameter (mat tri +0x3c, quad +0x40). Parameter < 0:
   draw the sub-instance when a 0x100 sphere at the camera ("BIGSPHER")
   hits one of its extents (camera position and orientation relative to
   the sub-instance's object in 4a9bb0 / 4a9be8 / 4a9c10); else when the
   face is visible and no deeper than the parameter. The sub-instance is
   drawn at once (keeping g_ObjBeyondNear), and the face then is not. */
#define g_ExtObjOrient ((s32 *)0x004a9bb0)
#define g_ExtViewOrient ((s32 *)0x004a9be8)
#define g_ExtRelPos ((s32 *)0x004a9c10)
#define g_ExtFlag GLOBAL(0x004a099c, u8)
#define VIEW_POS ((s32 *)0x004b355c)
#define ExtentSphere_Init ORIG(0x0040d770, void(__thiscall *)(u8 *, const s32 *, const s32 *, const char *))
#define Matrix3_Copy_ ORIG(0x0046e130, s32 *(__thiscall *)(s32 *, const s32 *))
static u8 supr_transform_project(u8 *f, int nv) {
  int sub_at = nv == 3 ? 0x18 : 0x1c;
  u8 res = 0;
  if (!g_NoTransform && !(nv == 3 ? SuprTri_IsBackFace(f) : SuprQuad_IsBackFace(f))) {
    transform_vertices(f, nv);
    if (U8(PTR(f, 4), nv == 3 ? 0x35 : 0x39) && Face_IsScreenBackFace(f)) return 0;
    res = 1;
  }
  s32 param = I32(PTR(f, 4), nv == 3 ? 0x3c : 0x40);
  u8 *sub;
  if (param < 0) {
    s32 radius = 0x100, pos[3] = {0, 0, 0};
    u8 *ext = operator_new(0x24);
    if (ext) {
      I32(ext, 8) = 0; I32(ext, 0xc) = 0; U8(ext, 0x10) = 0;
      I32(ext, 0) = 0x0049b550; I32(ext, 4) = 0; I32(ext, 0) = 0x0049b598;
      ExtentSphere_Init(ext, &radius, pos, (const char *)0x004a09c0);   /* "BIGSPHER" */
    }
    sub = PTR(f, sub_at);
    u8 *node = *(u8 *P32 *)PTR(PTR(sub, 4), 0xb0);
    Matrix3_Copy_(g_ExtObjOrient, (s32 *)(PTR(sub, 8) + 0x34));
    Matrix3_Copy_(g_ExtViewOrient, (s32 *)0x004b3568);
    u8 *obj = PTR(PTR(f, sub_at), 8);
    for (int i = 0; i < 3; i++) g_ExtRelPos[i] = VIEW_POS[i] - I32(obj, 0x28 + 4 * i);
    g_ExtFlag = 0;
    u8 hit = 0;
    for (; node && !hit; node = PTR(node, 4)) hit = ((u8(__thiscall *)(u8 *, u8 *))(*(void *P32 *P32 *)node)[1])(node, ext);
    operator_delete(ext);
    if (!hit || !(sub = PTR(f, sub_at))) return clip_sum(f, nv) == nv ? 0 : res;
  } else {
    if (!res) return 0;
    if (((s32(__fastcall *)(u8 *))(*(void *P32 *P32 *)f)[2])(f) > param) return res;
    if (!(sub = PTR(f, sub_at))) return 0;
  }
  u8 keep = g_ObjBeyondNear;
  ((void(__fastcall *)(u8 *))(*(void *P32 *P32 *)sub)[1])(sub);
  g_ObjBeyondNear = keep;
  return 0;
}
u8 __fastcall SuprTri_TransformProject(u8 *f) { return supr_transform_project(f, 3); }
u8 __fastcall SuprQuad_TransformProject(u8 *f) { return supr_transform_project(f, 4); }

/* sort depth: the deepest vertex */
static s32 sort_depth(u8 *f, int nv) {   /* also returned (eax), used by SUPR */
  s32 d = I32(PTR(f, 8), 0xc);
  for (int i = 1; i < nv; i++) if (I32(PTR(f, 8 + 4 * i), 0xc) > d) d = I32(PTR(f, 8 + 4 * i), 0xc);
  g_FaceSortDepth = d;
  return d;
}
s32 __fastcall Tri_SetSortDepth(u8 *f) { return sort_depth(f, 3); }
s32 __fastcall Quad_SetSortDepth(u8 *f) { return sort_depth(f, 4); }
u8 __fastcall Tri_ClippedCount(u8 *f) { return clip_sum(f, 3); }
u8 __fastcall Quad_ClippedCount(u8 *f) { return clip_sum(f, 4); }
/* the mesh vertex pointers move by d bytes (the mesh was relocated) */
void __thiscall Tri_OffsetVertices(u8 *f, s32 d) { for (int i = 0; i < 3; i++) I32(PTR(f, 4), 0x28 + 4 * i) += d; }
void __thiscall Quad_OffsetVertices(u8 *f, s32 d) { for (int i = 0; i < 4; i++) I32(PTR(f, 4), 0x28 + 4 * i) += d; }
/* shade overrides: the instance shade stored in the face */
void __thiscall TriTexV_SetShadeOverride(u8 *f, s32 s) { I32(f, 0x24) = s; }   /* 0048f140 (vtables only) */
void __thiscall TriTex_SetShadeOverride(u8 *f, s32 s) { I32(f, 0x28) = s; }
void __thiscall QuadTex_SetShadeOverride(u8 *f, s32 s) { I32(f, 0x30) = s; }
void __thiscall SuprTriTexV_SetShadeOverride(u8 *f, s32 s) { I32(f, 0x28) = s; }
void __thiscall SuprTriTex_SetShadeOverride(u8 *f, s32 s) { I32(f, 0x2c) = s; }
void __thiscall SuprQuadTex_SetShadeOverride(u8 *f, s32 s) { I32(f, 0x34) = s; }

const Hook face_hooks[] = {
  {0x0046f3aa, (void *)Vec3_TransformMatrix34, "Vec3_TransformMatrix34"}, {0x0046d5b0, (void *)Vec3_DotTo, "Vec3_DotTo"},
  {0x004889d0, (void *)Point_Project, "Point_Project"}, {0x00488ac0, (void *)VertexCacheEntry_Clear, "VertexCacheEntry_Clear"},
  {0x00488a60, (void *)VertexCache_Init, "VertexCache_Init"}, {0x00488ae0, (void *)VertexCache_Free, "VertexCache_Free"},
  {0x0048df10, (void *)Tri_TransformProject, "Tri_TransformProject"}, {0x0048a4a0, (void *)Quad_TransformProject, "Quad_TransformProject"},
  {0x0042c070, (void *)SuprTri_IsBackFace, "SuprTri_IsBackFace"}, {0x0043fad0, (void *)SuprQuad_IsBackFace, "FUN_0043fad0"},
  {0x0042c0e0, (void *)Face_IsScreenBackFace, "SuprTri_IsScreenBackFace"}, {0x0043faa0, (void *)Face_IsScreenBackFace, "FUN_0043faa0"},
  {0x0048e0c0, (void *)Face_IsScreenBackFace, "FUN_0048e0c0"},
  {0x0042bdd0, (void *)SuprTri_TransformProject, "SuprTri_TransformProject"}, {0x0043f800, (void *)SuprQuad_TransformProject, "SuprQuad_TransformProject"},
  {0x0048de90, (void *)Tri_SetSortDepth, "Tri_SetSortDepth"}, {0x0048a400, (void *)Quad_SetSortDepth, "Quad_SetSortDepth"},
  {0x0042bd70, (void *)Tri_SetSortDepth, "SuprTri_SetSortDepth"}, {0x0043f790, (void *)Quad_SetSortDepth, "SuprQuad_SetSortDepth"},
  {0x0048de70, (void *)Tri_ClippedCount, "Tri_ClippedCount"}, {0x0048a3d0, (void *)Quad_ClippedCount, "Quad_ClippedCount"},
  {0x0042bd50, (void *)Tri_ClippedCount, "SuprTri_ClippedCount"}, {0x0043f770, (void *)Quad_ClippedCount, "SuprQuad_ClippedCount"},
  {0x0048dee0, (void *)Tri_OffsetVertices, "Tri_OffsetVertices"}, {0x0048a460, (void *)Quad_OffsetVertices, "Quad_OffsetVertices"},
  {0x0048f140, (void *)TriTexV_SetShadeOverride, "FUN_0048f140"}, {0x0048f1b0, (void *)TriTex_SetShadeOverride, "TriTex_SetShadeOverride"},
  {0x0048b860, (void *)QuadTex_SetShadeOverride, "QuadTex_SetShadeOverride"},
  {0x0042cff0, (void *)SuprTriTexV_SetShadeOverride, "SuprTriTexV_SetShadeOverride"},
  {0x0042dac0, (void *)SuprTriTex_SetShadeOverride, "SuprTriTex_SetShadeOverride"},
  {0x00440af0, (void *)SuprQuadTex_SetShadeOverride, "SuprQuadTex_SetShadeOverride"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early: originals through ORIG) */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
typedef struct {
  u8 face[0x40], mat[0x40], mv[4][0x1c], sv[4][0x1c];
  s32 xf[16];   /* 3x4 + camera at +0x30 */
} TFace;
static TFace g_tf[2];
static void tf_link(TFace *t, int nv, const int *svmap) {
  I32(t->face, 4) = (s32)t->mat;
  for (int i = 0; i < nv; i++) { I32(t->face, 8 + 4 * i) = (s32)t->sv[svmap[i]]; I32(t->mat, 0x28 + 4 * i) = (s32)t->mv[i]; I32(t->mv[i], 0x18) = (s32)t->xf; }
  I32(t->mat, 0) = (s32)t->xf;
}
typedef struct { u8 nt, sf, bn; s32 nz; s16 cx, cy; s32 sx, sy, fsd; } FGlob;
static void fg_save(FGlob *g) { g->nt = g_NoTransform; g->sf = g_SkipFlagged; g->bn = g_ObjBeyondNear; g->nz = g_NearZ; g->cx = VIEW_CX; g->cy = VIEW_CY; g->sx = SCALE_X; g->sy = SCALE_Y; g->fsd = g_FaceSortDepth; }
static void fg_load(const FGlob *g) { g_NoTransform = g->nt; g_SkipFlagged = g->sf; g_ObjBeyondNear = g->bn; g_NearZ = g->nz; VIEW_CX = g->cx; VIEW_CY = g->cy; SCALE_X = g->sx; SCALE_Y = g->sy; g_FaceSortDepth = g->fsd; }
static s32 rmag(int bits) { return fr(-(1 << bits), 1 << bits); }
static int t_transform(void) {
  FGlob save; fg_save(&save);
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    int nv = fr(3, 4);
    FGlob g = {(u8)(fr(0, 15) == 0), (u8)fr(0, 1), (u8)(fr(0, 5) == 0), fr(-0x40, 0x400), (s16)fr(0, 640), (s16)fr(0, 480), fr(0x100, 0x1000), fr(0x100, 0x1000), 0};
    TFace *a = &g_tf[0];
    u8 *p = (u8 *)a; for (u32 i = 0; i < sizeof *a; i++) p[i] = (u8)rng_next();
    /* matrix: small rotation-ish entries, translation; camera, normal, centroid */
    int big = fr(0, 3) == 0;
    for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) a->xf[4 * r + c] = rmag(big ? 10 : 8); a->xf[4 * r + 3] = rmag(big ? 18 : 14); }
    for (int i = 0; i < 3; i++) a->xf[12 + i] = rmag(16);
    for (int i = 0; i < 3; i++) { I32(a->mat, 0x10 + 4 * i) = rmag(fr(0, 1) ? 8 : 24); I32(a->mat, 0x1c + 4 * i) = rmag(16); }
    if (fr(0, 7) == 0) { for (int i = 0; i < 3; i++) I32(a->mat, 0x1c + 4 * i) = -a->xf[12 + i]; }   /* dot exactly 0 */
    U8(a->mat, 4) = fr(0, 7) == 0; U8(a->mat, 0xc) = (u8)fr(0, 1); U8(a->mat, 0xe) = (u8)fr(0, 1);
    U8(a->mat, 0x34) = (u8)rng_next(); U8(a->mat, 0x39) = fr(0, 3) == 0 ? (u8)fr(1, 255) : 0;
    for (int i = 0; i < 4; i++) {
      for (int c = 0; c < 3; c++) I32(a->mv[i], 4 * c) = rmag(big ? 16 : 12);
      U8(a->sv[i], 0x15) = fr(0, 3) == 0; U8(a->sv[i], 0x16) = fr(0, 5) == 0; U8(a->sv[i], 0x17) = (u8)fr(0, 1);
      I32(a->sv[i], 0xc) = fr(-0x100, 0x1000);
    }
    int svmap[4] = {0, 1, 2, 3};
    if (fr(0, 3) == 0) svmap[fr(1, nv - 1)] = 0;   /* shared cache entry */
    if (fr(0, 2) == 0) {   /* the near boundary: a vertex exactly at the near distance */
      s32 t[3] = {I32(a->mv[0], 0), I32(a->mv[0], 4), I32(a->mv[0], 8)};
      Vec3_TransformMatrix34(t, a->xf);
      g.nz = t[1] + fr(-1, 0);
    }
    /* the projection must not overflow: x, z within 2^20 is safe for scale < 2^12 */
    for (int s = 0; s < 2; s++) {
      if (s) { u8 *q = (u8 *)&g_tf[1]; for (u32 i = 0; i < sizeof *a; i++) q[i] = p[i]; }
      tf_link(&g_tf[s], nv, svmap);
    }
    s32 r[2];
    for (int s = 0; s < 2; s++) {
      fg_load(&g);
      u8 *f = g_tf[s].face;
      if (s) r[s] = nv == 3 ? Tri_TransformProject(f) : Quad_TransformProject(f);
      else r[s] = (nv == 3 ? ORIG(0x48df10, u8(__fastcall *)(u8 *)) : ORIG(0x48a4a0, u8(__fastcall *)(u8 *)))(f);
      r[s] &= 0xff;
    }
    int d = r[0] != r[1];
    for (int i = 0; i < 4; i++) for (int k = 0; k < 0x1c; k++) d |= (g_tf[0].sv[i][k] != g_tf[1].sv[i][k]) << 1;
    if (d) { if (bad < 5) log_fmt("  transform case %d nv %d: %s (%d vs %d)\n", it, nv, d & 1 ? "result" : "vertices", r[0], r[1]); bad++; }
  }
  fg_load(&save);
  return bad;
}
static int t_facesmall(void) {
  FGlob save; fg_save(&save);
  int bad = 0;
  for (int it = 0; it < 20000; it++) {
    TFace *a = &g_tf[0];
    u8 *p = (u8 *)a; for (u32 i = 0; i < sizeof *a; i++) p[i] = (u8)rng_next();
    for (int i = 0; i < 4; i++) { I32(a->sv[i], 0xc) = fr(0, 1) ? fr(-5, 5) : (s32)rng_next(); U8(a->sv[i], 0x17) = (u8)fr(0, 2); }
    for (int i = 0; i < 3; i++) { I32(a->mat, 0x10 + 4 * i) = (s32)rng_next(); I32(a->mat, 0x1c + 4 * i) = (s32)rng_next(); }
    U8(a->mat, 4) = fr(0, 3) == 0; U8(a->mat, 0x35) = fr(0, 3) == 0;
    int svmap[4] = {fr(0, 3), fr(0, 3), fr(0, 3), fr(0, 3)};
    for (int s = 0; s < 2; s++) {
      if (s) { u8 *q = (u8 *)&g_tf[1]; for (u32 i = 0; i < sizeof *a; i++) q[i] = p[i]; }
      tf_link(&g_tf[s], 4, svmap);
    }
    int k = fr(0, 20);
    s32 arg = (s32)rng_next() & (fr(0, 1) ? 0xfff : -1);
    s32 r[2], fsd[2];
    static const u32 addr[18] = {0x48de90, 0x48a400, 0x42bd70, 0x43f790, 0x48de70, 0x48a3d0, 0x42bd50, 0x43f770, 0x42c070,
                                 0x48dee0, 0x48a460, 0x48f140, 0x48f1b0, 0x48b860, 0x42cff0, 0x42dac0, 0x440af0, 0};
    void *port[18] = {(void *)Tri_SetSortDepth, (void *)Quad_SetSortDepth, (void *)Tri_SetSortDepth, (void *)Quad_SetSortDepth,
                      (void *)Tri_ClippedCount, (void *)Quad_ClippedCount, (void *)Tri_ClippedCount, (void *)Quad_ClippedCount, (void *)SuprTri_IsBackFace,
                      (void *)Tri_OffsetVertices, (void *)Quad_OffsetVertices, (void *)TriTexV_SetShadeOverride, (void *)TriTex_SetShadeOverride,
                      (void *)QuadTex_SetShadeOverride, (void *)SuprTriTexV_SetShadeOverride, (void *)SuprTriTex_SetShadeOverride,
                      (void *)SuprQuadTex_SetShadeOverride, 0};
    static u8 psv[2][0x1c];
    s32 pv[3] = {rmag(20), fr(0, 3) ? fr(-0x40, 0x100000) : fr(0x18, 0x1a), rmag(20)}, pm[12];
    for (int i = 0; i < 12; i++) pm[i] = (s32)rng_next() >> fr(0, 16);
    s16 pcx = (s16)rng_next(), pcy = (s16)rng_next(); s32 psx = fr(0, 0xfff), psy = fr(0, 0xfff);
    if (k >= 18) for (int i = 0; i < 4; i++) if (fr(0, 3)) {   /* small screen coordinates: collinear and sign cases */
      s32 x = fr(-20, 20), y = fr(-20, 20);
      for (int t = 0; t < 2; t++) { I32(g_tf[t].sv[i], 0) = x; I32(g_tf[t].sv[i], 4) = y; }
    }
    if (k == 9 || k == 10) for (int i = 0; i < 4; i++) { s32 q = (s32)rng_next(); I32(g_tf[0].mat, 0x28 + 4 * i) = q; I32(g_tf[1].mat, 0x28 + 4 * i) = q; }
    for (int s = 0; s < 2; s++) {
      u8 *f = g_tf[s].face;
      g_FaceSortDepth = 0x5a5a;
      if (k == 17) {   /* Point_Project and the vector helpers */
        s32 v[3] = {pv[0], pv[1], pv[2]}, m[12], o = 0;
        for (int i = 0; i < 12; i++) m[i] = pm[i];
        VIEW_CX = pcx; VIEW_CY = pcy; SCALE_X = psx; SCALE_Y = psy;
        u8 *pp = psv[s];
        for (int i = 0; i < 0x1c; i++) pp[i] = 0xcc;
        if (s) { Point_Project(pp, v); Vec3_TransformMatrix34(v, m); o = *Vec3_DotTo(&o, v, m); }
        else { ORIG(0x4889d0, void(__thiscall *)(u8 *, const s32 *))(pp, v); ORIG(0x46f3aa, void(__cdecl *)(s32 *, const s32 *))(v, m);
               o = *ORIG(0x46d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))(&o, v, m); }
        r[s] = o ^ v[0] * 3 ^ v[1] * 5 ^ v[2] * 7;
      } else if (k >= 18) {
        static const u32 a2[3] = {0x42c0e0, 0x43faa0, 0x43fad0};
        void *p2[3] = {(void *)Face_IsScreenBackFace, (void *)Face_IsScreenBackFace, (void *)SuprQuad_IsBackFace};
        r[s] = ((u8(__fastcall *)(u8 *))(s ? p2[k - 18] : (void *)a2[k - 18]))(f) & 0xff;
      } else if (k <= 3) { ((void(__fastcall *)(u8 *))(s ? port[k] : (void *)addr[k]))(f); r[s] = 0; }
      else if (k <= 8) r[s] = ((u8(__fastcall *)(u8 *))(s ? port[k] : (void *)addr[k]))(f) & 0xff;
      else { ((void(__thiscall *)(u8 *, s32))(s ? port[k] : (void *)addr[k]))(f, arg); r[s] = 0; }
      fsd[s] = g_FaceSortDepth;
    }
    int d = r[0] != r[1] || fsd[0] != fsd[1];
    for (int i = 0; i < 0x1c; i++) d |= (psv[0][i] != psv[1][i]) << 2;
    for (u32 i = 0; i < sizeof(TFace); i += 4) {
      u32 x = *(u32 *)((u8 *)&g_tf[0] + i), y = *(u32 *)((u8 *)&g_tf[1] + i);
      int same = x == y || (x - (u32)&g_tf[0] == y - (u32)&g_tf[1] && x - (u32)&g_tf[0] < sizeof(TFace));   /* or pointers to the same twin field */
      d |= !same << 1;
    }
    if (d) { if (bad < 5) log_fmt("  face method %d case %d: %d\n", k, it, d); bad++; }
  }
  fg_load(&save);
  return bad;
}
/* SUPR: shared fake sub-instance, extent list and stubs; face twins */
static u32 g_slog[48], g_slog_n;
static void slog(u32 v) { if (g_slog_n < 48) g_slog[g_slog_n] = v; g_slog_n++; }
static u8 g_hitres[4];
static u8 __fastcall st_hit(u8 *node, u32 edx, u8 *ext) {
  (void)edx;   /* thiscall(node, ext) via fastcall */
  int i = U8(node, 8);
  slog(0x100 + i);
  if (ext) { slog((u32)I32(ext, 0)); slog((u32)I32(ext, 0x14)); for (int k = 0; k < 3; k++) slog((u32)I32(ext, 0x18 + 4 * k)); slog((u32)I32(ext, 8)); slog((u32)I32(ext, 0x10) & 0xff); }
  slog(g_ExtFlag); slog((u32)g_ExtRelPos[0]); slog((u32)g_ExtObjOrient[4]); slog((u32)g_ExtViewOrient[8]);
  return g_hitres[i];
}
static void __fastcall st_subdraw(u8 *sub) { slog(0x200); slog(g_ObjBeyondNear); g_ObjBeyondNear = (u8)(U8(sub, 0xc) ^ 0x5a); }
static void *g_hitvt[2] = {0, (void *)st_hit}, *g_subvt[2] = {0, (void *)st_subdraw};
static void *g_sfvt[2][3];
static int t_supr(void) {
  FGlob save; fg_save(&save);
  s32 keep[22]; for (int i = 0; i < 9; i++) { keep[i] = g_ExtObjOrient[i]; keep[9 + i] = g_ExtViewOrient[i]; } for (int i = 0; i < 3; i++) keep[18 + i] = g_ExtRelPos[i]; keep[21] = g_ExtFlag;
  s32 vpos[3] = {VIEW_POS[0], VIEW_POS[1], VIEW_POS[2]};
  static u8 sub[0x10], appr[0xb4], obj[0x58], nodes[3][0xc];
  static u8 *head;
  int bad = 0;
  g_sfvt[0][2] = (void *)0x42bd70; g_sfvt[1][2] = (void *)0x43f790;
  for (int it = 0; it < 30000; it++) {
    int nv = fr(3, 4), sub_at = nv == 3 ? 0x18 : 0x1c;
    FGlob g = {(u8)(fr(0, 15) == 0), (u8)fr(0, 1), (u8)(fr(0, 5) == 0), fr(-0x40, 0x400), (s16)fr(0, 640), (s16)fr(0, 480), fr(0x100, 0x1000), fr(0x100, 0x1000), 0};
    TFace *a = &g_tf[0];
    u8 *p = (u8 *)a; for (u32 i = 0; i < sizeof *a; i++) p[i] = (u8)rng_next();
    for (int r = 0; r < 3; r++) { for (int c = 0; c < 3; c++) a->xf[4 * r + c] = rmag(8); a->xf[4 * r + 3] = rmag(14); }
    for (int i = 0; i < 3; i++) a->xf[12 + i] = rmag(16);
    for (int i = 0; i < 3; i++) { I32(a->mat, 0x10 + 4 * i) = rmag(fr(0, 1) ? 8 : 24); I32(a->mat, 0x1c + 4 * i) = rmag(16); }
    U8(a->mat, 4) = fr(0, 7) == 0; U8(a->mat, 0x35) = fr(0, 2) == 0 ? (u8)fr(1, 255) : 0; U8(a->mat, 0x39) = fr(0, 2) == 0 ? (u8)fr(1, 255) : 0;
    for (int i = 0; i < 4; i++) {
      for (int c = 0; c < 3; c++) I32(a->mv[i], 4 * c) = rmag(12);
      U8(a->sv[i], 0x15) = fr(0, 3) == 0; U8(a->sv[i], 0x16) = fr(0, 5) == 0; U8(a->sv[i], 0x17) = (u8)fr(0, 1);
      I32(a->sv[i], 0xc) = fr(-0x100, 0x1000);
    }
    /* parameter: negative (extent test) or near the sort depth */
    s32 param = fr(0, 2) == 0 ? -fr(1, 5) : fr(0, 1) ? fr(-0x100, 0x1000) : I32(a->sv[fr(0, nv - 1)], 0xc) + fr(-1, 1);
    I32(a->mat, nv == 3 ? 0x3c : 0x40) = param;
    int svmap[4] = {0, 1, 2, 3};
    for (int s = 0; s < 2; s++) {
      if (s) { u8 *q = (u8 *)&g_tf[1]; for (u32 i = 0; i < sizeof *a; i++) q[i] = p[i]; }
      tf_link(&g_tf[s], nv, svmap);
      I32(g_tf[s].face, 0) = (s32)g_sfvt[nv - 3];
      I32(g_tf[s].face, sub_at) = fr(0, 7) || s || param < 0 ? (s32)sub : 0;   /* null on the extent path crashes (original too) */
    }
    I32(g_tf[1].face, sub_at) = I32(g_tf[0].face, sub_at);
    /* the shared sub-instance */
    I32(sub, 0) = (s32)g_subvt; I32(sub, 4) = (s32)appr; I32(sub, 8) = (s32)obj; U8(sub, 0xc) = (u8)rng_next();
    I32(appr, 0xb0) = (s32)&head;
    int nn = fr(0, 3);
    head = nn ? nodes[0] : 0;
    for (int i = 0; i < 3; i++) { I32(nodes[i], 0) = (s32)g_hitvt; I32(nodes[i], 4) = i + 1 < nn ? (s32)nodes[i + 1] : 0; U8(nodes[i], 8) = (u8)i; g_hitres[i] = fr(0, 2) == 0; }
    for (int i = 0; i < 0x58; i += 4) I32(obj, i) = rmag(20);
    for (int i = 0; i < 3; i++) VIEW_POS[i] = rmag(20);
    s32 r[2], gl[2][24]; u32 lg[2][48], ln[2];
    for (int s = 0; s < 2; s++) {
      fg_load(&g);
      for (int i = 0; i < 9; i++) g_ExtObjOrient[i] = g_ExtViewOrient[i] = 0x11; for (int i = 0; i < 3; i++) g_ExtRelPos[i] = 0x22; g_ExtFlag = 0x33;
      g_slog_n = 0;
      u8 *f = g_tf[s].face;
      if (s) r[s] = nv == 3 ? SuprTri_TransformProject(f) : SuprQuad_TransformProject(f);
      else r[s] = (nv == 3 ? ORIG(0x42bdd0, u8(__fastcall *)(u8 *)) : ORIG(0x43f800, u8(__fastcall *)(u8 *)))(f);
      r[s] &= 0xff;
      for (int i = 0; i < 9; i++) { gl[s][i] = g_ExtObjOrient[i]; gl[s][9 + i] = g_ExtViewOrient[i]; } for (int i = 0; i < 3; i++) gl[s][18 + i] = g_ExtRelPos[i];
      gl[s][21] = g_ExtFlag; gl[s][22] = g_ObjBeyondNear; gl[s][23] = g_FaceSortDepth;
      ln[s] = g_slog_n; for (int i = 0; i < 48; i++) lg[s][i] = g_slog[i];
    }
    int d = r[0] != r[1];
    for (int i = 0; i < 4; i++) for (int k = 0; k < 0x1c; k++) d |= (g_tf[0].sv[i][k] != g_tf[1].sv[i][k]) << 1;
    for (int i = 0; i < 24; i++) d |= (gl[0][i] != gl[1][i]) << 2;
    d |= (ln[0] != ln[1]) << 3;
    for (u32 i = 0; i < ln[0] && i < 48; i++) d |= (lg[0][i] != lg[1][i]) << 3;
    if (d) { if (bad < 5) log_fmt("  supr case %d nv %d param %d: %d (%d vs %d)\n", it, nv, param, d, r[0], r[1]); bad++; }
  }
  fg_load(&save);
  for (int i = 0; i < 9; i++) { g_ExtObjOrient[i] = keep[i]; g_ExtViewOrient[i] = keep[9 + i]; } for (int i = 0; i < 3; i++) g_ExtRelPos[i] = keep[18 + i]; g_ExtFlag = (u8)keep[21];
  for (int i = 0; i < 3; i++) VIEW_POS[i] = vpos[i];
  return bad;
}
const Test face_tests[] = {{"face transform/project", t_transform}, {"face SUPR transform/project", t_supr}, {"face small methods, projection", t_facesmall}, {0}};
/* late: operator_new / delete need the game's heap */
static int t_vcache(void) {
  int bad = 0;
  for (int it = 0; it < 300; it++) {
    s32 n = fr(0, 2) ? fr(1, 3000) : fr(1, 4);   /* 0 or less: operator_new error dialog (original too) */
    int pre = fr(0, 5) == 0;
    u32 r[2]; s32 c[2]; u8 cs[2][8];
    for (int s = 0; s < 2; s++) {
      s32 vc[2] = {0x77, pre ? 0x1234 : 0};
      r[s] = (s ? VertexCache_Init((u8 *)vc, n) : ORIG(0x488a60, u32(__thiscall *)(u8 *, s32))((u8 *)vc, n)) & 0xff;
      c[s] = vc[0];
      cs[s][0] = vc[1] == 0x1234;
      if (!pre && vc[1] && n > 0) {
        u8 *e = (u8 *)vc[1];
        u32 sum = 0; for (s32 i = 0; i < n; i++) sum += U8(e, i * 0x1c + 0x14) + U8(e, i * 0x1c + 0x15) + U8(e, i * 0x1c + 0x16) + U8(e, i * 0x1c + 0x17);
        cs[s][1] = sum != 0;
      } else cs[s][1] = 2;
      if (!pre) { if (s) VertexCache_Free((u8 *)vc); else ORIG(0x488ae0, void(__fastcall *)(u8 *))((u8 *)vc); }
      cs[s][2] = vc[0] == 0 && (pre || vc[1] == 0);
    }
    bad += r[0] != r[1] || c[0] != c[1] || cs[0][0] != cs[1][0] || cs[0][1] != cs[1][1] || cs[0][2] != cs[1][2];
  }
  return bad;
}
const Test face_late_tests[] = {{"VertexCache_Init/Free", t_vcache}, {0}};
#else
const Test face_tests[] = {{0}};
const Test face_late_tests[] = {{0}};
#endif
