/* Hit testing: the face hit methods (vtable +0x38 .. +0x58), Vec3_Normalize
   / Negate / ScaleInPlace, and PolyApprInst_HitTest. Ported from the
   assembly. Face: +4 mat (+0x10 normal, +0x28 vertex pointers), +8 screen
   vertex pointers, plane distance at +0x14 (tri) / +0x18 (quad). */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VTF(o, T) ((T)((*(void *P32 *P32 *)o)[0]))
s32 __cdecl FixedMul(s32 a, s32 b);
s32 __cdecl FixedDiv(s32 a, s32 b);
s32 *__cdecl Vec3_MulMatrix(s32 *v, const s32 *m);
s32 *__cdecl Vec3_MulMatrixT(s32 *v, const s32 *m);
s32 *__cdecl Vec3_DotTo(s32 *out, const s32 *a, const s32 *b);
u8 __thiscall Vec3_ShiftUpToRange(s32 *v, s32 limit, u32 step);
s32 *__thiscall Vec3_Length(const s32 *v, s32 *out);
#define g_VertexCache GLOBAL(0x004b35e4, u8 *P32)
#define g_HitPoint ((s32 *)0x004b18c8)
#define FAR 0xfffffa

/* 0046dc80: unit length (scaled up into range first); a zero vector stays */
s32 *__fastcall Vec3_Normalize(s32 *v) {
  s32 len;
  Vec3_ShiftUpToRange(v, 0x10, 1);
  Vec3_Length(v, &len);
  if (len) { v[0] = FixedDiv(v[0], len); v[1] = FixedDiv(v[1], len); v[2] = FixedDiv(v[2], len); }
  return v;
}
/* 0046dce0 */
s32 *__fastcall Vec3_Negate(s32 *v) { v[0] = -v[0]; v[1] = -v[1]; v[2] = -v[2]; return v; }
/* 0046dd00 (returns the last product, sic) */
s32 __thiscall Vec3_ScaleInPlace(s32 *v, s32 s) { v[0] = FixedMul(s, v[0]); v[1] = FixedMul(s, v[1]); return v[2] = FixedMul(s, v[2]); }

/* +0x38: signed distance of pt behind the face's plane, if its projection
   onto the plane is inside the vertex box grown by 0x100; else FAR.
   out = the face normal (written whenever pt is behind). */
static s32 face_hit_point(u8 *f, const s32 *pt, s32 *out, int n, int dofs) {
  u8 *m = PTR(f, 4);
  s32 nx = I32(m, 0x10), ny = I32(m, 0x14), nz = I32(m, 0x18);
  s32 d = FixedMul(nx, pt[0]) + FixedMul(ny, pt[1]) + FixedMul(nz, pt[2]) + I32(f, dofs);
  if (d >= 0) return FAR;
  s32 lo[3] = {FAR, FAR, FAR}, hi[3] = {-FAR, -FAR, -FAR};
  s32 h0 = FixedMul(-nx, d) + pt[0], h1 = FixedMul(-ny, d) + pt[1], h2 = FixedMul(-nz, d) + pt[2];
  out[0] = nx; out[1] = ny; out[2] = nz;
  for (int i = 0; i < n; i++) {
    const s32 *v = (const s32 *)PTR(m, 0x28 + 4 * i);
    for (int k = 0; k < 3; k++) {
      if (lo[k] > v[k]) lo[k] = v[k] - 0x100;
      if (hi[k] < v[k]) hi[k] = v[k] + 0x100;
    }
  }
  if (h0 < lo[0] || h0 > hi[0]) return FAR;
  if (h1 < lo[1] || h1 > hi[1]) return FAR;
  if (h2 < lo[2] || h2 > hi[2]) return FAR;
  return d;
}
/* 0048e120 / 0042c140, 0048a700 / 0043fbb0 */
s32 __thiscall Tri_HitTestPoint(u8 *f, const s32 *pt, s32 *out) { return face_hit_point(f, pt, out, 3, 0x14); }
s32 __thiscall Quad_HitTestPoint(u8 *f, const s32 *pt, s32 *out) { return face_hit_point(f, pt, out, 4, 0x18); }
/* +0x3c: 0048e100 / 0048a6e0 copy the point; the SUPR ones (0042c110 /
   0043fb80) and the base (00425240) give zero */
s32 *__thiscall Face_GetHitPoint(u8 *f, s32 *out, const s32 *in) { (void)f; out[0] = in[0]; out[1] = in[1]; out[2] = in[2]; return out; }
s32 *__thiscall Face_GetHitPointZero(u8 *f, s32 *out, const s32 *in) { (void)f; (void)in; out[0] = out[1] = out[2] = 0; return out; }
/* +0x48: dot of the face normal with v */
s32 __thiscall Face_PlaneDot(u8 *f, const s32 *v) { s32 r; Vec3_DotTo(&r, (const s32 *)(PTR(f, 4) + 0x10), v); return r; }
/* +0x4c: does the face use cache vertex idx (records of 0x1c) */
static u32 uses(u8 *f, u8 *p, int n) { for (int i = 0; i < n; i++) if (PTR(f, 8 + 4 * i) == p) return 1; return 0; }
u32 __thiscall Tri_UsesVertex(u8 *f, s32 idx) { return uses(f, g_VertexCache + idx * 0x1c, 3); }
u32 __thiscall Quad_UsesVertex(u8 *f, s32 idx) { return uses(f, g_VertexCache + idx * 0x1c, 4); }
/* +0x50: the same in a given cache */
u32 __thiscall Tri_UsesVertexIn(u8 *f, u8 *base, s32 idx) { return uses(f, base + idx * 0x1c, 3); }
u32 __thiscall Quad_UsesVertexIn(u8 *f, u8 *base, s32 idx) { return uses(f, base + idx * 0x1c, 4); }
/* +0x54: marks the first vertex n times (the pointer never advances, sic) */
void __fastcall Tri_MarkVertices(u8 *f) { U8(PTR(PTR(f, 4), 0x28), 0x1c) = 1; }
/* +0x58: the largest distance from vertex 0 to the others */
static s32 radius(u8 *f, int n) {
  u8 *m = PTR(f, 4);
  const s32 *v0 = (const s32 *)PTR(m, 0x28);
  s32 best = 0;
  for (int i = 1; i < n; i++) {
    const s32 *v = (const s32 *)PTR(m, 0x28 + 4 * i);
    s32 dv[3] = {v0[0] - v[0], v0[1] - v[1], v0[2] - v[2]}, len;
    Vec3_Length(dv, &len);
    if (len > best) best = len;
  }
  return best;
}
s32 __fastcall Tri_Radius(u8 *f) { return radius(f, 3); }
s32 __fastcall Quad_Radius(u8 *f) { return radius(f, 4); }

/* 00488120: does `shot` hit this instance? The shot's point is
   pos + vel * scale (shot +0x28, +0x40, [[+0x20]+4]+4) in the object's
   frame (this +8: +0x28 pos, +0x34 orientation). The nearest visible model
   vertex picks the faces (those using it); the first one the point is
   behind is hit. Returns 1 with: *normal, *depth, *energy (if it was 0:
   |dot(dir, normal)| * 100, else FixedMul(|dot|, (face mat byte +0xf +
   100) << 8)), and g_HitPoint = the face's hit point in world space. On a
   miss *energy = 0. Every face that uses the vertex gets vt +0x34 (1). */
/* the shot's point (pos + vel * scale) in the object's frame */
static void shot_local(u8 *self, u8 *shot, s32 *p) {
  s32 s = I32(PTR(PTR(shot, 0x20), 4), 4);
  p[0] = FixedMul(I32(shot, 0x40), s); p[1] = FixedMul(I32(shot, 0x44), s); p[2] = FixedMul(I32(shot, 0x48), s);
  u8 *obj = PTR(self, 8);
  for (int k = 0; k < 3; k++) p[k] = p[k] + I32(shot, 0x28 + 4 * k) - I32(obj, 0x28 + 4 * k);
  Vec3_MulMatrix(p, (const s32 *)(obj + 0x34));
}
/* the nearest visible model vertex (-1: none within FAR) */
static s32 nearest_vertex(u8 *self, const s32 *p) {
  u8 *model = PTR(self, 4);
  s32 nv = I16(model, 0xa), best = FAR, vi = -1;
  u8 *v = PTR(model, 0xc);
  for (s32 i = 0; i < nv; i++, v += 0x20) {
    if (!U8(v, 0x1c)) continue;
    s32 dv[3] = {p[0] - I32(v, 0), p[1] - I32(v, 4), p[2] - I32(v, 8)}, len;
    Vec3_Length(dv, &len);
    if (len < best) { best = len; vi = i; }
  }
  return vi;
}
/* energy from the angle of approach, and g_HitPoint in world space */
static void hit_finish(u8 *self, u8 *shot, u8 *hit, s32 *energy, s32 *p) {
  u8 *obj = PTR(self, 8);
  s32 t[3], a[3], b[3];
  s32 *r = ((s32 *(__thiscall *)(u8 *, s32 *))(*(void *P32 *P32 *)shot)[0x20 / 4])(shot, t);
  a[0] = r[0]; a[1] = r[1]; a[2] = r[2];
  r = ((s32 *(__thiscall *)(u8 *, s32 *))(*(void *P32 *P32 *)obj)[0x20 / 4])(obj, t);
  b[0] = r[0]; b[1] = r[1]; b[2] = r[2];
  a[0] -= b[0]; a[1] -= b[1]; a[2] -= b[2];
  Vec3_Normalize(a);
  void *P32 *vt = *(void *P32 *P32 *)hit;
  s32 dot = ((s32(__thiscall *)(u8 *, s32 *))vt[0x48 / 4])(hit, a);
  if (dot < 0) dot = -dot;
  if (*energy) *energy = FixedMul(dot, (U8(PTR(hit, 4), 0xf) + 100) << 8);
  else *energy = dot * 100;
  r = ((s32 *(__thiscall *)(u8 *, s32 *, s32 *))vt[0x3c / 4])(hit, t, p);
  g_HitPoint[0] = r[0]; g_HitPoint[1] = r[1]; g_HitPoint[2] = r[2];
  Vec3_MulMatrixT(g_HitPoint, (const s32 *)(obj + 0x34));
  for (int k = 0; k < 3; k++) g_HitPoint[k] += I32(obj, 0x28 + 4 * k);
}
#define FACE_VT(f, o, T) ((T)((*(void *P32 *P32 *)(f))[(o) / 4]))
u8 __thiscall PolyApprInst_HitTest(u8 *self, u8 *shot, s32 *energy, s32 *normal, s32 *depth) {
  s32 p[3];
  shot_local(self, shot, p);
  s32 vi = nearest_vertex(self, p);
  u8 *model = PTR(self, 4), *base = PTR(self, 0x18), *hit = 0;
  s32 nf = I16(model, 0x4c);
  const u16 *offs = (const u16 *)PTR(model, 0x2c);
  for (s32 i = 0; i < nf; i++) {
    u8 *f = base + offs[i];
    if (!FACE_VT(f, 0x4c, u8(__thiscall *)(u8 *, s32))(f, vi)) continue;
    s32 n[3];
    s32 d = FACE_VT(f, 0x38, s32(__thiscall *)(u8 *, s32 *, s32 *))(f, p, n);
    FACE_VT(f, 0x34, void(__thiscall *)(u8 *, s32))(f, 1);
    if (d < 0) { normal[0] = n[0]; normal[1] = n[1]; normal[2] = n[2]; *depth = d; hit = f; break; }
  }
  if (!hit) { *energy = 0; return 0; }
  hit_finish(self, shot, hit, energy, p);
  return 1;
}

/* 0043ea90: first the SUPR faces near the shot (vt +0x44 (x, y, z)) test
   their sub-instances (vt +0x40, same arguments as here) with the global
   orientation 0x4b3568 set to the shot's: a hit there returns 1 at once
   (leaving the orientation set, sic); a near SUPR face without a hit
   restores it and returns 0. Otherwise as PolyApprInst_HitTest, except
   that every face first gets vt +0x34 (0), and a SUPR face using the
   nearest vertex ends the test as a miss. */
s32 *__thiscall Matrix3_Copy(s32 *dst, const s32 *src);
#define g_ShotOrient ((s32 *)0x004b3568)
u8 __thiscall SuprApprInst_HitTest(u8 *self, u8 *shot, s32 *energy, s32 *normal, s32 *depth) {
  u8 *model = PTR(self, 4), *base = PTR(self, 0x18);
  const u16 *offs = (const u16 *)PTR(model, 0x2c);
  s32 nf = I16(model, 0x4c), save[9];
  u8 near_ = 0;
  Matrix3_Copy(save, g_ShotOrient);
  Matrix3_Copy(g_ShotOrient, (const s32 *)(shot + 0x34));
  for (s32 i = 0; i < nf; i++) {
    u8 *f = base + offs[i];
    if (!FACE_VT(f, 0x44, u8(__thiscall *)(u8 *, s32, s32, s32))(f, I32(shot, 0x28), I32(shot, 0x2c), I32(shot, 0x30))) continue;
    near_ = 1;
    if (FACE_VT(f, 0x40, u8(__thiscall *)(u8 *, u8 *, s32 *, s32 *, s32 *))(f, shot, energy, normal, depth)) return 1;
  }
  Matrix3_Copy(g_ShotOrient, save);
  if (near_) { *energy = 0; return 0; }
  s32 p[3];
  shot_local(self, shot, p);
  s32 vi = nearest_vertex(self, p);
  u8 *hit = 0;
  for (s32 i = 0; i < nf; i++) {
    u8 *f = base + offs[i];
    FACE_VT(f, 0x34, void(__thiscall *)(u8 *, s32))(f, 0);
    if (!FACE_VT(f, 0x4c, u8(__thiscall *)(u8 *, s32))(f, vi)) continue;
    if (FACE_VT(f, 0x30, u8(__thiscall *)(u8 *))(f)) { *energy = 0; return 0; }
    s32 n[3];
    s32 d = FACE_VT(f, 0x38, s32(__thiscall *)(u8 *, s32 *, s32 *))(f, p, n);
    if (d < 0) { normal[0] = n[0]; normal[1] = n[1]; normal[2] = n[2]; *depth = d; hit = f; break; }
  }
  if (!hit) { *energy = 0; return 0; }
  hit_finish(self, shot, hit, energy, p);
  return 1;
}

/* 00431610: as PolyApprInst_HitTest, but every face first gets vt +0x34
   (0), and the vertex test is vt +0x50 (the appearance's face vertex cache
   [model +0xb8], index) */
u8 __thiscall SuprFaceApprInst_HitTest(u8 *self, u8 *shot, s32 *energy, s32 *normal, s32 *depth) {
  s32 p[3];
  shot_local(self, shot, p);
  s32 vi = nearest_vertex(self, p);
  u8 *model = PTR(self, 4), *base = PTR(self, 0x18), *hit = 0;
  s32 nf = I16(model, 0x4c);
  const u16 *offs = (const u16 *)PTR(model, 0x2c);
  for (s32 i = 0; i < nf; i++) {
    u8 *f = base + offs[i];
    FACE_VT(f, 0x34, void(__thiscall *)(u8 *, s32))(f, 0);
    if (!FACE_VT(f, 0x50, u8(__thiscall *)(u8 *, u8 *, s32))(f, PTR(PTR(self, 4), 0xb8), vi)) continue;
    s32 n[3];
    s32 d = FACE_VT(f, 0x38, s32(__thiscall *)(u8 *, s32 *, s32 *))(f, p, n);
    FACE_VT(f, 0x34, void(__thiscall *)(u8 *, s32))(f, 1);
    if (d < 0) { normal[0] = n[0]; normal[1] = n[1]; normal[2] = n[2]; *depth = d; hit = f; break; }
  }
  if (!hit) { *energy = 0; return 0; }
  hit_finish(self, shot, hit, energy, p);
  return 1;
}

const Hook hit_hooks[] = {
  {0x0046dc80, (void *)Vec3_Normalize, "Vec3_Normalize"}, {0x0046dce0, (void *)Vec3_Negate, "Vec3_Negate"},
  {0x0046dd00, (void *)Vec3_ScaleInPlace, "Vec3_ScaleInPlace"},
  {0x0048e120, (void *)Tri_HitTestPoint, "Tri_HitTestPoint"}, {0x0042c140, (void *)Tri_HitTestPoint, "SuprTri_HitTestPoint"},
  {0x0048a700, (void *)Quad_HitTestPoint, "Quad_HitTestPoint"}, {0x0043fbb0, (void *)Quad_HitTestPoint, "SuprQuad_HitTestPoint"},
  {0x0048e100, (void *)Face_GetHitPoint, "Tri_GetHitPoint"}, {0x0048a6e0, (void *)Face_GetHitPoint, "Quad_GetHitPoint"},
  {0x0042c110, (void *)Face_GetHitPointZero, "SuprTri_GetHitPoint"}, {0x0043fb80, (void *)Face_GetHitPointZero, "SuprQuad_GetHitPoint"},
  {0x0048e4b0, (void *)Face_PlaneDot, "Tri_PlaneDot"}, {0x0048aa70, (void *)Face_PlaneDot, "Quad_PlaneDot"},
  {0x0042c3d0, (void *)Face_PlaneDot, "SuprTri_PlaneDot"}, {0x0043ffa0, (void *)Face_PlaneDot, "SuprQuad_PlaneDot"},
  {0x0048e430, (void *)Tri_UsesVertex, "Tri_UsesVertex"}, {0x0042c390, (void *)Tri_UsesVertex, "SuprTri_UsesVertex"},
  {0x0048a9f0, (void *)Quad_UsesVertex, "Quad_UsesVertex"}, {0x0043ff60, (void *)Quad_UsesVertex, "SuprQuad_UsesVertex"},
  {0x0048e470, (void *)Tri_UsesVertexIn, "Tri_UsesVertexIn"}, {0x0048aa30, (void *)Quad_UsesVertexIn, "Quad_UsesVertexIn"},
  {0x0048e410, (void *)Tri_MarkVertices, "Tri_MarkVertices"}, {0x0048a6c0, (void *)Tri_MarkVertices, "Quad_MarkVertices"},
  {0x0042c370, (void *)Tri_MarkVertices, "SuprTri_MarkVertices"}, {0x0043fb60, (void *)Tri_MarkVertices, "SuprQuad_MarkVertices"},
  {0x0048e390, (void *)Tri_Radius, "FUN_0048e390"}, {0x0048a970, (void *)Quad_Radius, "FUN_0048a970"},
  {0x00488120, (void *)PolyApprInst_HitTest, "PolyApprInst_HitTest"}, {0x0043ea90, (void *)SuprApprInst_HitTest, "SuprApprInst_HitTest"},
  {0x00431610, (void *)SuprFaceApprInst_HitTest, "SuprFaceApprInst_HitTest"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early) */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 rbig(void) { switch (rng_next() & 3) { case 0: return 0; case 1: return fr(-0x100, 0x100); case 2: return fr(-0x10000, 0x10000); default: return (s32)rng_next() >> fr(1, 12); } }
static int t_hitvec(void) {
  int bad = 0;
  for (int i = 0; i < 30000; i++) {
    s32 a[3], b[3], s = rbig();
    for (int k = 0; k < 3; k++) a[k] = b[k] = rbig();
    if (a[0] == (s32)0x80000000) continue;
    int w = i % 3; s32 *r0, *r1, x0 = 0, x1 = 0;
    if (w == 0) { r0 = ORIG(0x46dc80, s32 *(__fastcall *)(s32 *))(a); r1 = Vec3_Normalize(b); }
    else if (w == 1) { r0 = ORIG(0x46dce0, s32 *(__fastcall *)(s32 *))(a); r1 = Vec3_Negate(b); }
    else { x0 = ORIG(0x46dd00, s32(__thiscall *)(s32 *, s32))(a, s); x1 = Vec3_ScaleInPlace(b, s); r0 = a; r1 = b; }
    bad += r0 != a || r1 != b || x0 != x1 || a[0] != b[0] || a[1] != b[1] || a[2] != b[2];
  }
  return bad;
}

/* twin faces: identical contents, separate vertex buffers (MarkVertices writes) */
static u8 g_hf[2][0x20], g_hm[2][0x40], g_hv[2][4][0x20];
static void hf_build(int quad) {
  s32 c[3] = {rbig(), rbig(), rbig()}, sp = fr(0, 3) ? 0x800 : 0x40000;
  for (int i = 0; i < 0x20; i++) g_hf[0][i] = (u8)rng_next();
  for (int i = 0; i < 0x40; i++) g_hm[0][i] = (u8)rng_next();
  for (int v = 0; v < 4; v++) for (int i = 0; i < 0x20; i++) g_hv[0][v][i] = (u8)rng_next();
  for (int v = 0; v < 4; v++) for (int k = 0; k < 3; k++) I32(g_hv[0][v], 4 * k) = c[k] + fr(-sp, sp);
  for (int k = 0; k < 3; k++) I32(g_hm[0], 0x10 + 4 * k) = fr(0, 3) ? fr(-0x100, 0x100) : rbig();
  I32(g_hf[0], quad ? 0x18 : 0x14) = fr(0, 3) ? fr(-0x10000, 0x10000) : rbig();
  for (int i = 0; i < 4; i++) I32(g_hf[0], 8 + 4 * i) = (s32)(g_VertexCache + fr(0, 7) * 0x1c + (fr(0, 5) ? 0 : 4));
  for (int s = 1; s < 2; s++) {
    for (int i = 0; i < 0x20; i++) g_hf[s][i] = g_hf[0][i];
    for (int i = 0; i < 0x40; i++) g_hm[s][i] = g_hm[0][i];
    for (int v = 0; v < 4; v++) for (int i = 0; i < 0x20; i++) g_hv[s][v][i] = g_hv[0][v][i];
  }
  for (int s = 0; s < 2; s++) {
    I32(g_hf[s], 4) = (s32)g_hm[s];
    for (int v = 0; v < 4; v++) I32(g_hm[s], 0x28 + 4 * v) = (s32)g_hv[s][v];
  }
}
typedef s32(__thiscall *HitFn)(u8 *, const s32 *, s32 *);
static int t_hitface(void) {
  int bad = 0;
  static const u32 hp[4][2] = {{0x48e120, 0}, {0x42c140, 0}, {0x48a700, 1}, {0x43fbb0, 1}};
  for (int it = 0; it < 40000; it++) {
    int w = it % 4, quad = hp[w][1];
    hf_build(quad);
    /* a point near a vertex, nudged along the normal either way */
    s32 pt[3], o[2][3], r[2];
    int vv = fr(0, quad ? 3 : 2);
    for (int k = 0; k < 3; k++) pt[k] = fr(0, 7) ? I32(g_hv[0][vv], 4 * k) + fr(-0x400, 0x400) : rbig();
    if (fr(0, 3) == 0) {
      /* boundary: zero normal (the hit point is pt), pt on a box edge, d 0 or -1 */
      s32 pd = fr(-1, 0);
      for (int s = 0; s < 2; s++) { for (int k = 0; k < 3; k++) I32(g_hm[s], 0x10 + 4 * k) = 0; I32(g_hf[s], quad ? 0x18 : 0x14) = pd; }
      for (int k = 0; k < 3; k++) {
        s32 lo = 0x7fffffff, hi = -0x7fffffff;
        for (int v = 0; v < (quad ? 4 : 3); v++) { s32 c = I32(g_hv[0][v], 4 * k); if (c < lo) lo = c; if (c > hi) hi = c; }
        pt[k] = (fr(0, 1) ? lo - 0x100 : hi + 0x100) + fr(-1, 1);
      }
    }
    for (int s = 0; s < 2; s++) for (int k = 0; k < 3; k++) o[s][k] = 0x5a5a5a5a;
    r[0] = ORIG(hp[w][0], HitFn)(g_hf[0], pt, o[0]);
    r[1] = quad ? Quad_HitTestPoint(g_hf[1], pt, o[1]) : Tri_HitTestPoint(g_hf[1], pt, o[1]);
    int d = r[0] != r[1];
    for (int k = 0; k < 3; k++) d |= o[0][k] != o[1][k];
    /* the other methods on the same face */
    static const u32 gp[4] = {0x48e100, 0x42c110, 0x48a6e0, 0x43fb80};
    s32 *p0 = ORIG(gp[w], s32 *(__thiscall *)(u8 *, s32 *, const s32 *))(g_hf[0], o[0], pt);
    s32 *p1 = (w & 1 ? Face_GetHitPointZero : Face_GetHitPoint)(g_hf[1], o[1], pt);
    d |= (p0 == o[0]) != (p1 == o[1]);
    for (int k = 0; k < 3; k++) d |= o[0][k] != o[1][k];
    static const u32 dp[4] = {0x48e4b0, 0x42c3d0, 0x48aa70, 0x43ffa0};
    d |= ORIG(dp[w], s32(__thiscall *)(u8 *, const s32 *))(g_hf[0], pt) != Face_PlaneDot(g_hf[1], pt);
    static const u32 up[4] = {0x48e430, 0x42c390, 0x48a9f0, 0x43ff60};
    for (s32 idx = -1; idx < 9; idx++) {
      u32 a = ORIG(up[w], u32(__thiscall *)(u8 *, s32))(g_hf[0], idx), b = quad ? Quad_UsesVertex(g_hf[1], idx) : Tri_UsesVertex(g_hf[1], idx);
      d |= a != b;
      if (!(w & 1)) {
        u32 c = ORIG(quad ? 0x48aa30 : 0x48e470, u32(__thiscall *)(u8 *, u8 *, s32))(g_hf[0], g_VertexCache, idx);
        u32 e = quad ? Quad_UsesVertexIn(g_hf[1], g_VertexCache, idx) : Tri_UsesVertexIn(g_hf[1], g_VertexCache, idx);
        d |= (u8)c != (u8)e;   /* al only: eax keeps the address bits */
      }
    }
    static const u32 mp[4] = {0x48e410, 0x42c370, 0x48a6c0, 0x43fb60};
    ORIG(mp[w], void(__fastcall *)(u8 *))(g_hf[0]); Tri_MarkVertices(g_hf[1]);
    for (int v = 0; v < 4; v++) for (int i = 0; i < 0x20; i++) d |= g_hv[0][v][i] != g_hv[1][v][i];
    if (!(w & 1)) d |= ORIG(quad ? 0x48a970 : 0x48e390, s32(__fastcall *)(u8 *))(g_hf[0]) != (quad ? Quad_Radius : Tri_Radius)(g_hf[1]);
    if (d) { if (bad < 5) log_fmt("  hit face case %d (%x): %x vs %x\n", it, hp[w][0], r[0], r[1]); bad++; }
  }
  return bad;
}

/* PolyApprInst_HitTest with stub faces: each side logs a hash of every call */
static u32 g_hh;
static void hh(u32 v) { g_hh = (g_hh ^ v) * 0x01000193u; }
static s32 *__thiscall st_pos(u8 *o, s32 *out) { hh(0x20); out[0] = I32(o, 0x28) ^ 0x55; out[1] = I32(o, 0x2c) + 7; out[2] = I32(o, 0x30) - 9; return out; }
static u8 __thiscall sf_uses(u8 *f, s32 idx) { hh(0x4c00 | U8(f, 0x1f)); hh((u32)idx); return U8(f, 8) == 0xff || (s32)U8(f, 8) == idx; }
static s32 __thiscall sf_hit(u8 *f, s32 *pt, s32 *out) { hh(0x3800 | U8(f, 0x1f)); for (int k = 0; k < 3; k++) { hh((u32)pt[k]); out[k] = pt[k] ^ I32(f, 0x14); } return I32(f, 0xc); }
static void __thiscall sf_flag(u8 *f, s32 a) { hh(0x3400 | U8(f, 0x1f)); hh((u32)a); }
static s32 __thiscall sf_dot(u8 *f, s32 *v) { hh(0x4800 | U8(f, 0x1f)); for (int k = 0; k < 3; k++) hh((u32)v[k]); return I32(f, 0x10); }
static s32 *__thiscall sf_point(u8 *f, s32 *out, s32 *in) { hh(0x3c00 | U8(f, 0x1f)); for (int k = 0; k < 3; k++) out[k] = in[k] + I32(f, 0x18) * k; return out; }
static u8 __thiscall sf_near(u8 *f, s32 x, s32 y, s32 z) { hh(0x4400 | U8(f, 0x1f)); hh((u32)x); hh((u32)y); hh((u32)z); return U8(f, 0x1d) < 0x10; }
static u8 __thiscall sf_sub(u8 *f, u8 *shot, s32 *e, s32 *n, s32 *d) {
  hh(0x4000 | U8(f, 0x1f)); hh((u32)shot); hh((u32)*e);
  for (int k = 0; k < 9; k++) hh((u32)g_ShotOrient[k]);
  *e += 3; n[1] ^= 5; *d = I32(f, 0x10);
  return U8(f, 0x1e) < 0x80;
}
static u8 __thiscall sf_usesin(u8 *f, u8 *base, s32 idx) { hh(0x5000 | U8(f, 0x1f)); hh((u32)base); hh((u32)idx); return U8(f, 8) == 0xff || (s32)U8(f, 8) == idx; }
static u8 __thiscall sf_supr(u8 *f) { hh(0x3000 | U8(f, 0x1f)); return U8(f, 0x1b) < 0x20; }
static void *g_svt[0x60 / 4], *g_fvt[0x60 / 4];
static int t_hittest_any(int supr) {
  int bad = 0;
  static u8 shot[0x60], p1[8], p2[8], obj[0x60], model[0xc0], verts[16][0x20], faces[12][0x20], fmat[0x10];
  static u16 offs[12];
  g_svt[0x20 / 4] = (void *)st_pos;
  g_fvt[0x4c / 4] = (void *)sf_uses; g_fvt[0x38 / 4] = (void *)sf_hit; g_fvt[0x34 / 4] = (void *)sf_flag;
  g_fvt[0x48 / 4] = (void *)sf_dot; g_fvt[0x3c / 4] = (void *)sf_point;
  g_fvt[0x44 / 4] = (void *)sf_near; g_fvt[0x40 / 4] = (void *)sf_sub; g_fvt[0x30 / 4] = (void *)sf_supr; g_fvt[0x50 / 4] = (void *)sf_usesin;
  s32 osave[9]; for (int k = 0; k < 9; k++) osave[k] = g_ShotOrient[k];
  s32 save[3] = {g_HitPoint[0], g_HitPoint[1], g_HitPoint[2]};
  for (int it = 0; it < 20000; it++) {
    for (int i = 0; i < 0x60; i++) shot[i] = (u8)rng_next();
    for (int i = 0; i < 0x60; i++) obj[i] = (u8)rng_next();
    for (int i = 0; i < 0x10; i++) fmat[i] = (u8)rng_next();
    I32(shot, 0) = (s32)g_svt; I32(obj, 0) = (s32)g_svt;
    I32(shot, 0x20) = (s32)p1; I32(p1, 4) = (s32)p2; I32(p2, 4) = fr(0, 0x200);
    for (int k = 0; k < 3; k++) { I32(shot, 0x28 + 4 * k) = fr(-0x8000, 0x8000); I32(shot, 0x40 + 4 * k) = fr(-0x400, 0x400); I32(obj, 0x28 + 4 * k) = fr(-0x8000, 0x8000); }
    for (int k = 0; k < 9; k++) I32(obj, 0x34 + 4 * k) = fr(-0x100, 0x100);
    s32 nv = fr(0, 3) ? fr(1, 16) : fr(-2, 0), nf = fr(0, 7) ? fr(1, 12) : fr(-1, 0);
    I32(model, 0xb8) = (s32)rng_next();
    I16(model, 0xa) = (s16)nv; I32(model, 0xc) = (s32)verts; I16(model, 0x4c) = (s16)nf; I32(model, 0x2c) = (s32)offs;
    for (int v = 0; v < 16; v++) { for (int k = 0; k < 3; k++) I32(verts[v], 4 * k) = fr(-0x4000, 0x4000); U8(verts[v], 0x1c) = fr(0, 3) != 0; }
    if (fr(0, 1)) for (int v = 8; v < 16; v++) for (int k = 0; k < 3; k++) I32(verts[v], 4 * k) = I32(verts[v - 8], 4 * k);   /* equal distances */
    for (int f = 0; f < 12; f++) {
      for (int i = 0; i < 0x20; i++) faces[f][i] = (u8)rng_next();
      I32(faces[f], 0) = (s32)g_fvt; I32(faces[f], 4) = (s32)fmat; U8(faces[f], 0x1f) = (u8)f;
      U8(faces[f], 8) = (u8)(fr(0, 2) == 0 ? 0xff : fr(0, 15));
      if (fr(0, 2)) I32(faces[f], 0xc) = fr(0, 1) ? 0 : fr(1, 100);
      offs[f] = (u16)(fr(0, 11) * 0x20);
      if (fr(0, 1)) U8(faces[f], 0x1d) = 0xff;   /* fewer near SUPR faces */
      if (fr(0, 1)) U8(faces[f], 0x1b) = 0xff;
    }
    u8 self[0x20];
    I32(self, 4) = (s32)model; I32(self, 8) = (s32)obj; I32(self, 0x18) = (s32)faces;
    s32 e0 = fr(0, 1) ? 0 : fr(1, 0x1000), en[2] = {e0, e0}, nm[2][3], dp[2] = {0x77, 0x77}, gp[2][3];
    u32 h[2]; u8 r[2];
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 3; k++) { nm[s][k] = 0x66; g_HitPoint[k] = 0x44; }
      for (int k = 0; k < 9; k++) g_ShotOrient[k] = 0x1000 + k;
      g_hh = 0x811c9dc5u;
      if (supr == 2) r[s] = s ? SuprFaceApprInst_HitTest(self, shot, &en[s], nm[s], &dp[s])
                         : ORIG(0x431610, u8(__thiscall *)(u8 *, u8 *, s32 *, s32 *, s32 *))(self, shot, &en[s], nm[s], &dp[s]);
      else if (supr) r[s] = s ? SuprApprInst_HitTest(self, shot, &en[s], nm[s], &dp[s])
                         : ORIG(0x43ea90, u8(__thiscall *)(u8 *, u8 *, s32 *, s32 *, s32 *))(self, shot, &en[s], nm[s], &dp[s]);
      else r[s] = s ? PolyApprInst_HitTest(self, shot, &en[s], nm[s], &dp[s])
                    : ORIG(0x488120, u8(__thiscall *)(u8 *, u8 *, s32 *, s32 *, s32 *))(self, shot, &en[s], nm[s], &dp[s]);
      h[s] = g_hh;
      for (int k = 0; k < 9; k++) hh((u32)g_ShotOrient[k]);
      h[s] = g_hh;
      for (int k = 0; k < 3; k++) gp[s][k] = g_HitPoint[k];
    }
    int d = r[0] != r[1] || h[0] != h[1] || en[0] != en[1] || dp[0] != dp[1];
    for (int k = 0; k < 3; k++) d |= nm[0][k] != nm[1][k] || gp[0][k] != gp[1][k];
    if (d) { if (bad < 5) log_fmt("  hittest case %d: r %d/%d e %x/%x\n", it, r[0], r[1], en[0], en[1]); bad++; }
  }
  for (int k = 0; k < 3; k++) g_HitPoint[k] = save[k];
  for (int k = 0; k < 9; k++) g_ShotOrient[k] = osave[k];
  return bad;
}
static int t_hittest(void) { return t_hittest_any(0); }
static int t_hittest_supr(void) { return t_hittest_any(1); }
static int t_hittest_sface(void) { return t_hittest_any(2); }
const Test hit_tests[] = {{"hit vectors", t_hitvec}, {"hit face methods", t_hitface}, {"hit PolyApprInst", t_hittest}, {"hit SuprApprInst", t_hittest_supr}, {"hit SuprFaceApprInst", t_hittest_sface}, {0}};
#else
const Test hit_tests[] = {{0}};
#endif
