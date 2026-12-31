/* Face materials ("Mat": the per-face data shared by instances) and the
   per-variant face ctors / Init / SetColour / TypeId. Ported from the
   assembly; return values (eax) are kept as the original leaves them.

   Mat: +0 0x4b35e8 (sic: Face_ctor stores a data address), +4 kind
   (Tri: s8 src[7]), +0xc..+0xf cleared, +0x10 normal, +0x1c centroid,
   +0x28.. vertex pointers (3 or 4; a vertex: +0 position, +0xc normal
   sum), Tri +0x34 flags (bit0 src[5] bit0, bit1 cleared), Quad +0x39 0.
   Variant data: Quad from +0x3c, Tri from +0x38 (wire / flat: colour
   byte, remap: palette row pointer, lit: {index, offset, found} from
   PaletteRange_Find, gouraud: offset / index bytes).
   Face (per instance): +4 mat, +8.. the vertex-cache entries, then the
   plane distance (Quad +0x18, Tri +0x14). */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define S8(p, o) (*(s8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define g_PalBase GLOBAL(0x004b369c, s32)
#define g_PalRanges ((u8 *)0x004b3648)
#define FixedMul_ ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedDiv_ ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define Vec3_Cross_ ORIG(0x0046d5e0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Vec3_Normalize_ ORIG(0x0046dc20, s32 *(__fastcall *)(s32 *))
#define LOW8(r, b) (((u32)(r) & ~0xffu) | (u8)(b))

/* 00488ec0 (hooked in palette.c; this copy is tested against it): the first range with start <= c <= start + length, or -1
   (ranges: +0x48 count, +0x4c array of 0x18: +8 start, +0x14 length) */
s32 __thiscall PaletteRange_Find(u8 *pr, s32 c) {
  s32 r = -1;
  int found = 0;
  for (s32 i = 0; i < I32(pr, 0x48) && !found; i++) {
    u8 *e = PTR(pr, 0x4c) + 0x18 * i;
    if (c >= I32(e, 8) && I32(e, 0x14) + I32(e, 8) >= c) { r = i; found = 1; }
  }
  return r;
}
#define PalFind ORIG(0x00488ec0, s32(__thiscall *)(u8 *, s32))

/* 00488b90 */
s32 __fastcall Face_ctor(u8 *m) {
  I32(m, 0) = 0x004b35e8;
  U8(m, 0xc) = U8(m, 0xd) = U8(m, 0xe) = U8(m, 0xf) = 0;
  return 0;
}

/* normal = normalize((v0 - v2) x (v0 - v1)); returns its z */
static s32 normal(u8 *m) {
  const s32 *v0 = (const s32 *)PTR(m, 0x28), *v1 = (const s32 *)PTR(m, 0x2c), *v2 = (const s32 *)PTR(m, 0x30);
  s32 a[3], b[3], c[3];
  for (int k = 0; k < 3; k++) { a[k] = v0[k] - v2[k]; b[k] = v0[k] - v1[k]; }
  s32 *n = Vec3_Normalize_(Vec3_Cross_(c, a, b));
  I32(m, 0x10) = n[0]; I32(m, 0x14) = n[1]; I32(m, 0x18) = n[2];
  return n[2];
}
/* 0048a0e0 / 0048dba0 */
s32 __fastcall QuadMat_ComputeNormal(u8 *m) { return normal(m); }
s32 __fastcall TriMat_ComputeNormal(u8 *m) { return normal(m); }
/* centroid: the vertex sum over n (FixedDiv by n << 8); returns its z */
static s32 centroid(u8 *m, int n) {
  s32 c[3] = {0, 0, 0};
  for (int v = 0; v < n; v++) for (int k = 0; k < 3; k++) c[k] += I32(PTR(m, 0x28 + 4 * v), 4 * k);
  for (int k = 0; k < 3; k++) I32(m, 0x1c + 4 * k) = c[k];
  for (int k = 0; k < 3; k++) I32(m, 0x1c + 4 * k) = FixedDiv_(I32(m, 0x1c + 4 * k), n << 8);
  return I32(m, 0x24);
}
/* 0048a1a0 / 0048dc60 */
s32 __fastcall QuadMat_ComputeCentroid(u8 *m) { return centroid(m, 4); }
s32 __fastcall TriMat_ComputeCentroid(u8 *m) { return centroid(m, 3); }
/* add the normal into each vertex's normal sum; returns the last vertex
   + 0xc */
static u32 add_normal(u8 *m, int n) {
  s32 nv[3] = {I32(m, 0x10), I32(m, 0x14), I32(m, 0x18)};
  u8 *v = 0;
  for (int i = 0; i < n; i++) {
    v = PTR(m, 0x28 + 4 * i) + 0xc;
    for (int k = 0; k < 3; k++) I32(v, 4 * k) += nv[k];
  }
  return (u32)v;
}
/* 0048a250 (src unused) */
u32 __thiscall QuadMat_ctor(u8 *m, u8 *v0, u8 *v1, u8 *v2, u8 *v3, u8 *src) {
  (void)src;
  ORIG(0x00488b90, s32(__fastcall *)(u8 *))(m);
  PTR(m, 0x28) = v0; PTR(m, 0x2c) = v1; PTR(m, 0x30) = v2;
  U8(m, 0x39) = 0;
  PTR(m, 0x34) = v3;
  ORIG(0x0048a0e0, s32(__fastcall *)(u8 *))(m);
  ORIG(0x0048a1a0, s32(__fastcall *)(u8 *))(m);
  return add_normal(m, 4);
}
/* 0048dd00 */
u32 __thiscall TriMat_ctor(u8 *m, u8 *v0, u8 *v1, u8 *v2, u8 *src) {
  ORIG(0x00488b90, s32(__fastcall *)(u8 *))(m);
  PTR(m, 0x28) = v0; PTR(m, 0x2c) = v1; PTR(m, 0x30) = v2;
  I32(m, 4) = S8(src, 7);
  U8(m, 0x34) = (u8)(((U8(m, 0x34) & ~1) | (U8(src, 5) & 1)) & 0xfd);
  ORIG(0x0048dba0, s32(__fastcall *)(u8 *))(m);
  ORIG(0x0048dc60, s32(__fastcall *)(u8 *))(m);
  return add_normal(m, 3);
}
#define QMAT(m, a, b, c, d, s) ORIG(0x0048a250, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(m, a, b, c, d, s)
#define TMAT(m, a, b, c, s) ORIG(0x0048dd00, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *))(m, a, b, c, s)

/* plane distance -dot(mat normal, mat v0) at face + off; with no mat the
   original returns an argument (Quad: the last, Tri: the second) */
static s32 plane(u8 *f, int off) {
  u8 *m = PTR(f, 4);
  const s32 *v0 = (const s32 *)PTR(m, 0x28);
  I32(f, off) = FixedMul_(I32(m, 0x10), v0[0]);
  I32(f, off) += FixedMul_(I32(m, 0x14), v0[1]);
  I32(f, off) = FixedMul_(I32(m, 0x18), v0[2]) + I32(f, off);
  return I32(f, off) = -I32(f, off);
}
/* 0048a310 */
s32 __thiscall Quad_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) {
  PTR(f, 8) = a; PTR(f, 0xc) = b; PTR(f, 4) = m; PTR(f, 0x10) = c; PTR(f, 0x14) = d;
  return m ? plane(f, 0x18) : (s32)d;
}
/* 0048ddc0 */
s32 __thiscall Tri_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) {
  PTR(f, 8) = a; PTR(f, 0xc) = b; PTR(f, 4) = m; PTR(f, 0x10) = c;
  return m ? plane(f, 0x14) : (s32)a;
}
#define QINIT(f, m, a, b, c, d) ORIG(0x0048a310, s32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(f, m, a, b, c, d)
#define TINIT(f, m, a, b, c) ORIG(0x0048ddc0, s32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *))(f, m, a, b, c)

/* lit colour {index, offset, found} (0048afd0 / 0048e980) */
static s32 lit_colour(u8 *lc, u8 c) {
  s32 r = PalFind(g_PalRanges, c);
  U8(lc, 1) = r != -1 ? (u8)(c - U8(PTR(g_PalRanges, 0x4c), 0x18 * r + 8)) : 0;
  if (r == -1) { U8(lc, 0) = c; U8(lc, 2) = 0; }
  else { U8(lc, 0) = (u8)r; U8(lc, 2) = 1; }
  return r;
}
s32 __thiscall QuadMatLit_SetColour(u8 *lc, u32 c) { return lit_colour(lc, (u8)c); }
s32 __thiscall TriMatLit_SetColour(u8 *lc, u32 c) { return lit_colour(lc, (u8)c); }
/* gouraud: +off+1 offset, +off range index or 0 (0048b360 / 0048c080 /
   0048ed00) */
static s32 gouraud_colour(u8 *m, int off, u8 c) {
  s32 r = PalFind(g_PalRanges, c);
  U8(m, off + 1) = r != -1 ? (u8)(c - U8(PTR(g_PalRanges, 0x4c), 0x18 * r + 8)) : 0;
  U8(m, off) = r == -1 ? 0 : (u8)r;
  return r;
}
s32 __thiscall QuadMatGouraud_SetColour(u8 *m, u32 c) { return gouraud_colour(m, 0x3c, (u8)c); }
s32 __thiscall QuadMatTexGouraud_SetColour(u8 *m, u32 c) { return gouraud_colour(m, 0x3c, (u8)c); }
s32 __thiscall TriMatGouraud_SetColour(u8 *m, u32 c) { return gouraud_colour(m, 0x38, (u8)c); }

/* Quad variant ctors (v0..v3, src; colour src[1]) */
/* 0048ab10 / 0048acc0 */
u32 __thiscall QuadMatWire_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s) {
  u32 r = QMAT(m, a, b, c, d, s);
  U8(m, 0x3c) = U8(s, 1);
  return LOW8(r, U8(s, 1));
}
u32 __thiscall QuadMatFlat_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s) {
  return ORIG(0x0048ab10, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(m, a, b, c, d, s);
}
/* 0048ae30 */
u32 __thiscall QuadMatRemap_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s) {
  QMAT(m, a, b, c, d, s);
  I32(m, 0x3c) = ((u32)U8(s, 1) << 8) + g_PalBase;
  return (u32)g_PalBase;
}
/* 0048b1d0 / 0048bd80 */
u32 __thiscall QuadMatLit_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s) {
  QMAT(m, a, b, c, d, s);
  return (u32)ORIG(0x0048afd0, s32(__thiscall *)(u8 *, u32))(m + 0x3c, U8(s, 1));
}
/* 0048b3b0 / 0048c0d0 */
u32 __thiscall QuadMatGouraud_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s) {
  QMAT(m, a, b, c, d, s);
  return (u32)ORIG(0x0048b360, s32(__thiscall *)(u8 *, u32))(m, U8(s, 1));
}
u32 __thiscall QuadMatTexGouraud_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s) {
  QMAT(m, a, b, c, d, s);
  return (u32)ORIG(0x0048c080, s32(__thiscall *)(u8 *, u32))(m, U8(s, 1));
}
/* Tri variant ctors (v0..v2, src; colour src[4]) */
/* 0048e540 / 0048e6d0 */
u32 __thiscall TriMatWire_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s) {
  u32 r = TMAT(m, a, b, c, s);
  U8(m, 0x38) = U8(s, 4);
  return r;
}
u32 __thiscall TriMatFlat_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s) {
  return ORIG(0x0048e540, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *))(m, a, b, c, s);
}
/* 0048e820: a negative colour gives no palette row */
u32 __thiscall TriMatRemap_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s) {
  u32 r = TMAT(m, a, b, c, s);
  if (S8(s, 4) < 0) { I32(m, 0x38) = 0; return LOW8(r, U8(s, 4)); }
  return (u32)(I32(m, 0x38) = (S8(s, 4) << 8) + g_PalBase);
}
/* 0048eb80 / 0048ed50 */
u32 __thiscall TriMatLit_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s) {
  TMAT(m, a, b, c, s);
  return (u32)ORIG(0x0048e980, s32(__thiscall *)(u8 *, u32))(m + 0x38, U8(s, 4));
}
u32 __thiscall TriMatGouraud_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s) {
  TMAT(m, a, b, c, s);
  return (u32)ORIG(0x0048ed00, s32(__thiscall *)(u8 *, u32))(m, U8(s, 4));
}

/* Face Inits: copy the lit colour (and a flag bit into bit 2) from the
   mat, or clear bit 0 (gouraud) */
static u32 lit_init(u8 *f, u8 *m, s32 r, int fo, int mo, int fl) {
  U8(f, fl) = (u8)((U8(f, fl) & ~4) | ((U8(m, mo + 2) << 2) & 4));
  U8(f, fo) = U8(m, mo);
  U8(f, fo + 1) = U8(m, mo + 1);
  return LOW8(r, U8(m, mo));
}
/* 0048b210 / 0048bdc0 */
u32 __thiscall QuadFlatLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) { return lit_init(f, m, QINIT(f, m, a, b, c, d), 0x20, 0x3c, 0x23); }
u32 __thiscall QuadTexLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) { return lit_init(f, m, QINIT(f, m, a, b, c, d), 0x34, 0x3c, 0x37); }
/* 0048b3f0 / 0048c110 */
u32 __thiscall QuadGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) { s32 r = QINIT(f, m, a, b, c, d); U8(f, 0x20) &= 0xfe; return (u32)r; }
u32 __thiscall QuadTexGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) { s32 r = QINIT(f, m, a, b, c, d); U8(f, 0x38) &= 0xfe; return (u32)r; }
/* 0048ebb0 / 0048ed80 */
u32 __thiscall TriFlatLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { return lit_init(f, m, TINIT(f, m, a, b, c), 0x1c, 0x38, 0x1f); }
u32 __thiscall TriGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { s32 r = TINIT(f, m, a, b, c); U8(f, 0x1b) &= 0xfe; return LOW8(r, U8(f, 0x1b)); }


/* ---- the remaining per-type mats and Inits: SUPR triangles and quads,
   and the textured lit / gouraud triangles (types 7, 8, 10: none of them
   in the shipped models) ---- */
#define SMAT(m, a, b, c, s, e) ORIG(0x0042b870, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(m, a, b, c, s, e)
#define SQMAT(m, a, b, c, d, s, e) ORIG(0x0043f2a0, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(m, a, b, c, d, s, e)
#define STINIT(f, m, a, b, c) ORIG(0x0042bca0, s32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *))(f, m, a, b, c)
#define SQINIT(f, m, a, b, c, d) ORIG(0x0043f6b0, s32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(f, m, a, b, c, d)
/* colour setters, copies of the Tri / Quad ones at other offsets */
s32 __thiscall SuprMatLit_SetColour(u8 *lc, u32 c) { return lit_colour(lc, (u8)c); }   /* 0042c9b0 / 00440400 */
s32 __thiscall SuprTriMatGouraud_SetColour(u8 *m, u32 c) { return gouraud_colour(m, 0x40, (u8)c); }   /* 0042cce0 / 0042dee0 */
s32 __thiscall SuprQuadMatGouraud_SetColour(u8 *m, u32 c) { return gouraud_colour(m, 0x44, (u8)c); }   /* 00440770 / 00441680 */
s32 __thiscall TriMatTexGouraud_SetColour(u8 *m, u32 c) { return gouraud_colour(m, 0x38, (u8)c); }   /* 0048fc90 */
#define CALLC(a, m, c) (u32)ORIG(a, s32(__thiscall *)(u8 *, u32))(m, c)
/* SUPR triangle mats (v0..v2, src, supr; colour src[4]) */
/* 0042c5e0 / 0042c750 */
u32 __thiscall SuprTriMatWire_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s, u8 *e) {
  u32 r = SMAT(m, a, b, c, s, e);
  U8(m, 0x40) = U8(s, 4);
  return r;
}
u32 __thiscall SuprTriMatFlat_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s, u8 *e) {
  return ORIG(0x0042c5e0, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(m, a, b, c, s, e);
}
/* 0042c840 */
u32 __thiscall SuprTriMatRemap_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s, u8 *e) {
  u32 r = SMAT(m, a, b, c, s, e);
  if (S8(s, 4) < 0) { I32(m, 0x40) = 0; return LOW8(r, U8(s, 4)); }
  return (u32)(I32(m, 0x40) = (S8(s, 4) << 8) + g_PalBase);
}
/* 0042c970 / 0042dad0 */
u32 __thiscall SuprTriMatLit_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s, u8 *e) {
  SMAT(m, a, b, c, s, e);
  return CALLC(0x0042c9b0, m + 0x40, U8(s, 4));
}
u32 __thiscall SuprTriMatTexLit_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s, u8 *e) {
  SMAT(m, a, b, c, s, e);
  return CALLC(0x0042c9b0, m + 0x40, U8(s, 4));
}
/* 0042cd30 / 0042df30 */
u32 __thiscall SuprTriMatGouraud_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s, u8 *e) {
  SMAT(m, a, b, c, s, e);
  return CALLC(0x0042cce0, m, U8(s, 4));
}
u32 __thiscall SuprTriMatTexGouraud_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s, u8 *e) {
  SMAT(m, a, b, c, s, e);
  return CALLC(0x0042dee0, m, U8(s, 4));
}
/* SUPR triangle Inits: 0042cba0 reads the colour at +0x38 (where the
   SUPR mat keeps its sub-appearance: as in the original) */
u32 __thiscall SuprTriFlatLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { return lit_init(f, m, STINIT(f, m, a, b, c), 0x20, 0x38, 0x23); }
u32 __thiscall SuprTriGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { s32 r = STINIT(f, m, a, b, c); U8(f, 0x1f) &= 0xfe; return (u32)r; }   /* 0042cd70 */
u32 __thiscall SuprVTriTexLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { return lit_init(f, m, STINIT(f, m, a, b, c), 0x2c, 0x40, 0x2f); }   /* 0042db10 */
u32 __thiscall SuprTriTexLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { return lit_init(f, m, STINIT(f, m, a, b, c), 0x30, 0x40, 0x33); }   /* 0042dc30 */
u32 __thiscall SuprVTriTexGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { s32 r = STINIT(f, m, a, b, c); U8(f, 0x2f) &= 0xfe; return (u32)r; }   /* 0042df70 */
u32 __thiscall SuprTriTexGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { s32 r = STINIT(f, m, a, b, c); U8(f, 0x33) &= 0xfe; return (u32)r; }   /* 0042e040 */
/* textured lit / gouraud triangles (0048f840 / 0048fce0) and their Inits */
u32 __thiscall TriMatTexLit_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s) {
  TMAT(m, a, b, c, s);
  return CALLC(0x0048e980, m + 0x38, U8(s, 4));
}
u32 __thiscall TriMatTexGouraud_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *s) {
  TMAT(m, a, b, c, s);
  return CALLC(0x0048fc90, m, U8(s, 4));
}
u32 __thiscall VTriTexLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { return lit_init(f, m, TINIT(f, m, a, b, c), 0x28, 0x38, 0x2b); }   /* 0048f870 */
u32 __thiscall TriTexLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { return lit_init(f, m, TINIT(f, m, a, b, c), 0x2c, 0x38, 0x2f); }   /* 0048f9a0 */
u32 __thiscall VTriTexGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { s32 r = TINIT(f, m, a, b, c); U8(f, 0x2b) &= 0xfe; return LOW8(r, U8(f, 0x2b)); }   /* 0048fd10 */
u32 __thiscall TriTexGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) { s32 r = TINIT(f, m, a, b, c); U8(f, 0x2f) &= 0xfe; return LOW8(r, U8(f, 0x2f)); }   /* 0048fea0 */
/* SUPR quad mats (v0..v3, src, supr; colour src[1]) */
/* 00440040 / 004401f0 */
u32 __thiscall SuprQuadMatWire_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s, u8 *e) {
  u32 r = SQMAT(m, a, b, c, d, s, e);
  U8(m, 0x44) = U8(s, 1);
  return r;
}
u32 __thiscall SuprQuadMatFlat_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s, u8 *e) {
  return ORIG(0x00440040, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(m, a, b, c, d, s, e);
}
/* 004402e0 */
u32 __thiscall SuprQuadMatRemap_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s, u8 *e) {
  u32 r = SQMAT(m, a, b, c, d, s, e);
  I32(m, 0x44) = ((u32)U8(s, 1) << 8) + g_PalBase;
  return LOW8(r, U8(s, 1));
}
/* 004405f0 / 004413c0 */
u32 __thiscall SuprQuadMatLit_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s, u8 *e) {
  SQMAT(m, a, b, c, d, s, e);
  return CALLC(0x00440400, m + 0x44, U8(s, 1));
}
u32 __thiscall SuprQuadMatTexLit_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s, u8 *e) {
  SQMAT(m, a, b, c, d, s, e);
  return CALLC(0x00440400, m + 0x44, U8(s, 1));
}
/* 004407c0 / 004416d0 */
u32 __thiscall SuprQuadMatGouraud_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s, u8 *e) {
  SQMAT(m, a, b, c, d, s, e);
  return CALLC(0x00440770, m, U8(s, 1));
}
u32 __thiscall SuprQuadMatTexGouraud_ctor(u8 *m, u8 *a, u8 *b, u8 *c, u8 *d, u8 *s, u8 *e) {
  SQMAT(m, a, b, c, d, s, e);
  return CALLC(0x00441680, m, U8(s, 1));
}
/* SUPR quad Inits: 00440630 / 00441400 lit, 00440800 / 00441710 gouraud */
u32 __thiscall SuprQuadFlatLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) { return lit_init(f, m, SQINIT(f, m, a, b, c, d), 0x24, 0x44, 0x27); }
u32 __thiscall SuprQuadTexLit_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) { return lit_init(f, m, SQINIT(f, m, a, b, c, d), 0x38, 0x44, 0x3b); }
u32 __thiscall SuprQuadGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) { s32 r = SQINIT(f, m, a, b, c, d); U8(f, 0x24) &= 0xfe; return (u32)r; }
u32 __thiscall SuprQuadTexGouraud_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) { s32 r = SQINIT(f, m, a, b, c, d); U8(f, 0x3c) &= 0xfe; return (u32)r; }

/* ---- Supr faces: a Tri / Quad carrying a sub-appearance (SuprTriMat
   +0x38, SuprQuadMat +0x3c) whose instance the face holds (SuprTri +0x18,
   SuprQuad +0x1c). Normal, centroid and plane are the Tri / Quad ones. */
/* 0042b740 / 0042b7e0 / 0043f130 / 0043f1e0 */
s32 __fastcall SuprTriMat_ComputeNormal(u8 *m) { return normal(m); }
s32 __fastcall SuprTriMat_ComputeCentroid(u8 *m) { return centroid(m, 3); }
s32 __fastcall SuprQuadMat_ComputeNormal(u8 *m) { return normal(m); }
s32 __fastcall SuprQuadMat_ComputeCentroid(u8 *m) { return centroid(m, 4); }
typedef void(__thiscall *DelF)(void *, u32);
typedef void *(__thiscall *SubF)(void *, void *);
typedef u32(__thiscall *HitF)(void *, u32, u32, u32, u32);
static void release_sub(u8 *o, int off) { u8 *x = PTR(o, off); if (x) ((DelF)(*(void *P32 *P32 *)x)[0])(x, 1); }
/* 0042b730 / 0043f1d0 */
void __fastcall SuprTriMat_ReleaseSubAppr(u8 *m) { release_sub(m, 0x38); }
void __fastcall SuprQuadMat_ReleaseSubAppr(u8 *m) { release_sub(m, 0x3c); }
/* 0042bc60 / 0043f670 */
void __fastcall SuprTri_Release(u8 *f) { release_sub(f, 0x18); ORIG(0x0042b730, void(__fastcall *)(u8 *))(PTR(f, 4)); }
void __fastcall SuprQuad_Release(u8 *f) { release_sub(f, 0x1c); ORIG(0x0043f1d0, void(__fastcall *)(u8 *))(PTR(f, 4)); }
/* 0042bc80 / 0043f690: the sub-appearance's CreateInstance (vt 4) */
void *__thiscall SuprTri_CreateSubInstance(u8 *f, void *own) {
  u8 *a = PTR(PTR(f, 4), 0x38);
  return PTR(f, 0x18) = ((SubF)(*(void *P32 *P32 *)a)[1])(a, own);
}
void *__thiscall SuprQuad_CreateSubInstance(u8 *f, void *own) {
  u8 *a = PTR(PTR(f, 4), 0x3c);
  return PTR(f, 0x1c) = ((SubF)(*(void *P32 *P32 *)a)[1])(a, own);
}
/* 0042bca0: Tri_Init's body */
s32 __thiscall SuprTri_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c) {
  PTR(f, 8) = a; PTR(f, 0xc) = b; PTR(f, 4) = m; PTR(f, 0x10) = c;
  return m ? plane(f, 0x14) : (s32)a;
}
/* 0043f6b0: Quad_Init's, and no sub-instance yet */
s32 __thiscall SuprQuad_Init(u8 *f, u8 *m, u8 *a, u8 *b, u8 *c, u8 *d) {
  PTR(f, 8) = a; PTR(f, 0xc) = b; PTR(f, 4) = m; PTR(f, 0x10) = c; PTR(f, 0x14) = d;
  PTR(f, 0x1c) = 0;
  return m ? plane(f, 0x18) : (s32)d;
}
/* 0043ff30: the sub-instance's hit test (vt 0x20), else al = 0 (the
   upper bytes are the caller's eax: callers read al) */
u32 __thiscall SuprQuad_HitTestSubInstance(u8 *f, u32 a, u32 b, u32 c, u32 d) {
  u8 *x = PTR(f, 0x1c);
  if (!x) return 0;
  return ((HitF)(*(void *P32 *P32 *)x)[8])(x, a, b, c, d);
}

/* ---- PolyApprInst ctor / dtors */
/* 004884d0 */
u8 *__thiscall PolyApprInst_ctor(u8 *pi, u8 *appr, void *own) {
  I32(pi, 0) = 0x0049c0b0;
  ORIG(0x0048d350, void(__thiscall *)(void *, void *, void *))(pi, appr, own);
  I32(pi, 0x1c) = 0x0049b3dc;
  U8(pi, 0x34) = 0;
  ORIG(0x0046dff0, s32(__fastcall *)(u8 *))(pi + 0x3c);
  ORIG(0x0046dff0, s32(__fastcall *)(u8 *))(pi + 0x6c);
  U8(pi, 0xd) = 1;
  *(u16 *)(pi + 0xa4) = 0;
  I32(pi, 0) = 0x0049d680;
  U8(pi, 0x28) = U8(appr, 0x88);
  ORIG(0x00487bd0, s32(__fastcall *)(u8 *))(pi);
  *(u16 *)(pi + 0x14) = *(u16 *)(appr + 0x18);
  I32(pi, 0x18) = I32(appr, 0x14);
  ORIG(0x00487c10, void(__fastcall *)(u8 *))(pi);
  return pi;
}
/* 00488550 */
void __fastcall PolyApprInst_dtor(u8 *pi) {
  I32(pi, 0x18) = 0;
  I32(pi, 0) = 0x0049d680;
  ORIG(0x0048d340, void(__fastcall *)(u8 *))(pi);
}
/* 004884b0 */
u8 *__thiscall PolyApprInst_DeletingDtor(u8 *pi, u32 flags) {
  ORIG(0x00488550, void(__fastcall *)(u8 *))(pi);
  if (flags & 1) ORIG(0x00490810, void(__cdecl *)(void *))(pi);
  return pi;
}

/* type ids and vertex counts */
#define RET(name, v) static s32 __fastcall name(void *f) { (void)f; return v; }
RET(ret1, 1) RET(ret2, 2) RET(ret4, 4) RET(ret5, 5) RET(ret6, 6) RET(ret7, 7) RET(ret8, 8) RET(ret9, 9)

const Hook facemat_hooks[] = {
  {0x0042c9b0, (void *)SuprMatLit_SetColour, "SuprTriMatLit_SetColour"}, {0x00440400, (void *)SuprMatLit_SetColour, "SuprQuadMatLit_SetColour"},
  {0x0042cce0, (void *)SuprTriMatGouraud_SetColour, "SuprTriMatGouraud_SetColour"}, {0x0042dee0, (void *)SuprTriMatGouraud_SetColour, "SuprTriMatTexGouraud_SetColour"},
  {0x00440770, (void *)SuprQuadMatGouraud_SetColour, "SuprQuadMatGouraud_SetColour"}, {0x00441680, (void *)SuprQuadMatGouraud_SetColour, "SuprQuadMatTexGouraud_SetColour"},
  {0x0048fc90, (void *)TriMatTexGouraud_SetColour, "TriMatTexGouraud_SetColour"},
  {0x0042c5e0, (void *)SuprTriMatWire_ctor, "SuprTriMatWire_ctor"}, {0x0042c750, (void *)SuprTriMatFlat_ctor, "SuprTriMatFlat_ctor"},
  {0x0042c840, (void *)SuprTriMatRemap_ctor, "SuprTriMatRemap_ctor"}, {0x0042c970, (void *)SuprTriMatLit_ctor, "SuprTriMatLit_ctor"},
  {0x0042dad0, (void *)SuprTriMatTexLit_ctor, "SuprTriMatTexLit_ctor"}, {0x0042cd30, (void *)SuprTriMatGouraud_ctor, "SuprTriMatGouraud_ctor"},
  {0x0042df30, (void *)SuprTriMatTexGouraud_ctor, "SuprTriMatTexGouraud_ctor"},
  {0x0042cba0, (void *)SuprTriFlatLit_Init, "SuprTriFlatLit_Init"}, {0x0042cd70, (void *)SuprTriGouraud_Init, "SuprTriGouraud_Init"},
  {0x0042db10, (void *)SuprVTriTexLit_Init, "SuprVTriTexLit_Init"}, {0x0042dc30, (void *)SuprTriTexLit_Init, "SuprTriTexLit_Init"},
  {0x0042df70, (void *)SuprVTriTexGouraud_Init, "SuprVTriTexGouraud_Init"}, {0x0042e040, (void *)SuprTriTexGouraud_Init, "SuprTriTexGouraud_Init"},
  {0x0048f840, (void *)TriMatTexLit_ctor, "TriMatTexLit_ctor"}, {0x0048fce0, (void *)TriMatTexGouraud_ctor, "TriMatTexGouraud_ctor"},
  {0x0048f870, (void *)VTriTexLit_Init, "VTriTexLit_Init"}, {0x0048f9a0, (void *)TriTexLit_Init, "TriTexLit_Init"},
  {0x0048fd10, (void *)VTriTexGouraud_Init, "VTriTexGouraud_Init"}, {0x0048fea0, (void *)TriTexGouraud_Init, "TriTexGouraud_Init"},
  {0x00440040, (void *)SuprQuadMatWire_ctor, "SuprQuadMatWire_ctor"}, {0x004401f0, (void *)SuprQuadMatFlat_ctor, "SuprQuadMatFlat_ctor"},
  {0x004402e0, (void *)SuprQuadMatRemap_ctor, "SuprQuadMatRemap_ctor"}, {0x004405f0, (void *)SuprQuadMatLit_ctor, "SuprQuadMatLit_ctor"},
  {0x004413c0, (void *)SuprQuadMatTexLit_ctor, "SuprQuadMatTexLit_ctor"}, {0x004407c0, (void *)SuprQuadMatGouraud_ctor, "SuprQuadMatGouraud_ctor"},
  {0x004416d0, (void *)SuprQuadMatTexGouraud_ctor, "SuprQuadMatTexGouraud_ctor"},
  {0x00440630, (void *)SuprQuadFlatLit_Init, "SuprQuadFlatLit_Init"}, {0x00441400, (void *)SuprQuadTexLit_Init, "SuprQuadTexLit_Init"},
  {0x00440800, (void *)SuprQuadGouraud_Init, "SuprQuadGouraud_Init"}, {0x00441710, (void *)SuprQuadTexGouraud_Init, "SuprQuadTexGouraud_Init"},
  {0x00488b90, (void *)Face_ctor, "Face_ctor"},
  {0x0048a0e0, (void *)QuadMat_ComputeNormal, "QuadMat_ComputeNormal"}, {0x0048dba0, (void *)TriMat_ComputeNormal, "TriMat_ComputeNormal"},
  {0x0048a1a0, (void *)QuadMat_ComputeCentroid, "QuadMat_ComputeCentroid"}, {0x0048dc60, (void *)TriMat_ComputeCentroid, "TriMat_ComputeCentroid"},
  {0x0048a250, (void *)QuadMat_ctor, "QuadMat_ctor"}, {0x0048dd00, (void *)TriMat_ctor, "TriMat_ctor"},
  {0x0048a310, (void *)Quad_Init, "Quad_Init"}, {0x0048ddc0, (void *)Tri_Init, "Tri_Init"},
  {0x0048afd0, (void *)QuadMatLit_SetColour, "QuadMatLit_SetColour"}, {0x0048e980, (void *)TriMatLit_SetColour, "TriMatLit_SetColour"},
  {0x0048b360, (void *)QuadMatGouraud_SetColour, "QuadMatGouraud_SetColour"}, {0x0048c080, (void *)QuadMatTexGouraud_SetColour, "QuadMatTexGouraud_SetColour"},
  {0x0048ed00, (void *)TriMatGouraud_SetColour, "TriMatGouraud_SetColour"},
  {0x0048ab10, (void *)QuadMatWire_ctor, "QuadMatWire_ctor"}, {0x0048acc0, (void *)QuadMatFlat_ctor, "QuadMatFlat_ctor"},
  {0x0048ae30, (void *)QuadMatRemap_ctor, "QuadMatRemap_ctor"}, {0x0048b1d0, (void *)QuadMatLit_ctor, "QuadMatLit_ctor"},
  {0x0048bd80, (void *)QuadMatLit_ctor, "QuadMatTexLit_ctor"}, {0x0048b3b0, (void *)QuadMatGouraud_ctor, "QuadMatGouraud_ctor"},
  {0x0048c0d0, (void *)QuadMatTexGouraud_ctor, "QuadMatTexGouraud_ctor"},
  {0x0048e540, (void *)TriMatWire_ctor, "TriMatWire_ctor"}, {0x0048e6d0, (void *)TriMatFlat_ctor, "TriMatFlat_ctor"},
  {0x0048e820, (void *)TriMatRemap_ctor, "TriMatRemap_ctor"}, {0x0048eb80, (void *)TriMatLit_ctor, "TriMatLit_ctor"},
  {0x0048ed50, (void *)TriMatGouraud_ctor, "TriMatGouraud_ctor"},
  {0x0048b210, (void *)QuadFlatLit_Init, "QuadFlatLit_Init"}, {0x0048bdc0, (void *)QuadTexLit_Init, "QuadTexLit_Init"},
  {0x0048b3f0, (void *)QuadGouraud_Init, "QuadGouraud_Init"}, {0x0048c110, (void *)QuadTexGouraud_Init, "QuadTexGouraud_Init"},
  {0x0048ebb0, (void *)TriFlatLit_Init, "TriFlatLit_Init"}, {0x0048ed80, (void *)TriGouraud_Init, "TriGouraud_Init"},
  {0x0048a490, (void *)ret4, "FUN_0048a490"}, {0x0048acf0, (void *)ret1, "QuadFlat_TypeId"}, {0x0048ae70, (void *)ret2, "QuadRemap_TypeId"},
  {0x0048b270, (void *)ret4, "QuadFlatLit_TypeId"}, {0x0048b560, (void *)ret5, "QuadGouraud_TypeId"}, {0x0048b800, (void *)ret6, "QuadTex_TypeId"},
  {0x0048bee0, (void *)ret7, "QuadTexLit_TypeId"}, {0x0048c2d0, (void *)ret8, "QuadTexGouraud_TypeId"}, {0x0048c5a0, (void *)ret9, "QuadTexRemap_TypeId"},
  {0x0048e6f0, (void *)ret1, "TriFlat_TypeId"}, {0x0048e870, (void *)ret2, "TriRemap_TypeId"}, {0x0048ec10, (void *)ret4, "TriFlatLit_TypeId"},
  {0x0048eeb0, (void *)ret5, "TriGouraud_TypeId"}, {0x0043f7f0, (void *)ret4, "FUN_0043f7f0"},
  {0x0042b740, (void *)SuprTriMat_ComputeNormal, "SuprTriMat_ComputeNormal"}, {0x0042b7e0, (void *)SuprTriMat_ComputeCentroid, "SuprTriMat_ComputeCentroid"},
  {0x0043f130, (void *)SuprQuadMat_ComputeNormal, "SuprQuadMat_ComputeNormal"}, {0x0043f1e0, (void *)SuprQuadMat_ComputeCentroid, "SuprQuadMat_ComputeCentroid"},
  {0x0042b730, (void *)SuprTriMat_ReleaseSubAppr, "SuprTriMat_ReleaseSubAppr"}, {0x0043f1d0, (void *)SuprQuadMat_ReleaseSubAppr, "SuprQuadMat_ReleaseSubAppr"},
  {0x0042bc60, (void *)SuprTri_Release, "SuprTri_Release"}, {0x0043f670, (void *)SuprQuad_Release, "SuprQuad_Release"},
  {0x0042bc80, (void *)SuprTri_CreateSubInstance, "SuprTri_CreateSubInstance"}, {0x0043f690, (void *)SuprQuad_CreateSubInstance, "SuprQuad_CreateSubInstance"},
  {0x0042bca0, (void *)SuprTri_Init, "SuprTri_Init"}, {0x0043f6b0, (void *)SuprQuad_Init, "SuprQuad_Init"},
  {0x0043ff30, (void *)SuprQuad_HitTestSubInstance, "SuprQuad_HitTestSubInstance"},
  {0x004884d0, (void *)PolyApprInst_ctor, "PolyApprInst_ctor"}, {0x00488550, (void *)PolyApprInst_dtor, "PolyApprInst_dtor"},
  {0x004884b0, (void *)PolyApprInst_DeletingDtor, "PolyApprInst_DeletingDtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests (early) */
#include "trace.h"
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
typedef u32(__thiscall *Q6)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *);
typedef u32(__thiscall *T5)(u8 *, u8 *, u8 *, u8 *, u8 *);
typedef s32(__thiscall *C1)(u8 *, u32);
typedef s32(__fastcall *F0)(u8 *);
static const struct { u32 a; void *P32 p; int kind; } g_fm[] = {
  {0x48ec0, 0, 0},
  {0x48a0e0, (void *)QuadMat_ComputeNormal, 1}, {0x48dba0, (void *)TriMat_ComputeNormal, 1},
  {0x48a1a0, (void *)QuadMat_ComputeCentroid, 1}, {0x48dc60, (void *)TriMat_ComputeCentroid, 1},
  {0x488b90, (void *)Face_ctor, 1}, {0x48a490, (void *)ret4, 1}, {0x48c5a0, (void *)ret9, 1},
  {0x48a250, (void *)QuadMat_ctor, 2}, {0x48ab10, (void *)QuadMatWire_ctor, 2}, {0x48acc0, (void *)QuadMatFlat_ctor, 2},
  {0x48ae30, (void *)QuadMatRemap_ctor, 2}, {0x48b1d0, (void *)QuadMatLit_ctor, 2}, {0x48bd80, (void *)QuadMatLit_ctor, 2},
  {0x48b3b0, (void *)QuadMatGouraud_ctor, 2}, {0x48c0d0, (void *)QuadMatTexGouraud_ctor, 2},
  {0x48a310, (void *)Quad_Init, 2}, {0x48b210, (void *)QuadFlatLit_Init, 2}, {0x48bdc0, (void *)QuadTexLit_Init, 2},
  {0x48b3f0, (void *)QuadGouraud_Init, 2}, {0x48c110, (void *)QuadTexGouraud_Init, 2},
  {0x48dd00, (void *)TriMat_ctor, 3}, {0x48e540, (void *)TriMatWire_ctor, 3}, {0x48e6d0, (void *)TriMatFlat_ctor, 3},
  {0x48e820, (void *)TriMatRemap_ctor, 3}, {0x48eb80, (void *)TriMatLit_ctor, 3}, {0x48ed50, (void *)TriMatGouraud_ctor, 3},
  {0x48ddc0, (void *)Tri_Init, 3}, {0x48ebb0, (void *)TriFlatLit_Init, 3}, {0x48ed80, (void *)TriGouraud_Init, 3},
  {0x48afd0, (void *)QuadMatLit_SetColour, 4}, {0x48e980, (void *)TriMatLit_SetColour, 4},
  {0x48b360, (void *)QuadMatGouraud_SetColour, 4}, {0x48c080, (void *)QuadMatTexGouraud_SetColour, 4},
  {0x48ed00, (void *)TriMatGouraud_SetColour, 4},
  {0x42b740, (void *)SuprTriMat_ComputeNormal, 1}, {0x42b7e0, (void *)SuprTriMat_ComputeCentroid, 1},
  {0x43f130, (void *)SuprQuadMat_ComputeNormal, 1}, {0x43f1e0, (void *)SuprQuadMat_ComputeCentroid, 1}, {0x43f7f0, (void *)ret4, 1},
  {0x42bca0, (void *)SuprTri_Init, 3}, {0x43f6b0, (void *)SuprQuad_Init, 2},
  {0x42c9b0, (void *)SuprMatLit_SetColour, 4}, {0x440400, (void *)SuprMatLit_SetColour, 4},
  {0x42cce0, (void *)SuprTriMatGouraud_SetColour, 4}, {0x42dee0, (void *)SuprTriMatGouraud_SetColour, 4},
  {0x440770, (void *)SuprQuadMatGouraud_SetColour, 4}, {0x441680, (void *)SuprQuadMatGouraud_SetColour, 4},
  {0x48fc90, (void *)TriMatTexGouraud_SetColour, 4},
  {0x48f840, (void *)TriMatTexLit_ctor, 3}, {0x48fce0, (void *)TriMatTexGouraud_ctor, 3},
  {0x48f870, (void *)VTriTexLit_Init, 13}, {0x48f9a0, (void *)TriTexLit_Init, 13},
  {0x48fd10, (void *)VTriTexGouraud_Init, 13}, {0x48fea0, (void *)TriTexGouraud_Init, 13},
  {0x42cba0, (void *)SuprTriFlatLit_Init, 13}, {0x42cd70, (void *)SuprTriGouraud_Init, 13},
  {0x42db10, (void *)SuprVTriTexLit_Init, 13}, {0x42dc30, (void *)SuprTriTexLit_Init, 13},
  {0x42df70, (void *)SuprVTriTexGouraud_Init, 13}, {0x42e040, (void *)SuprTriTexGouraud_Init, 13},
  {0x440630, (void *)SuprQuadFlatLit_Init, 12}, {0x441400, (void *)SuprQuadTexLit_Init, 12},
  {0x440800, (void *)SuprQuadGouraud_Init, 12}, {0x441710, (void *)SuprQuadTexGouraud_Init, 12},
  {0x42c5e0, (void *)SuprTriMatWire_ctor, 5}, {0x42c750, (void *)SuprTriMatFlat_ctor, 5},
  {0x42c840, (void *)SuprTriMatRemap_ctor, 5}, {0x42c970, (void *)SuprTriMatLit_ctor, 5},
  {0x42dad0, (void *)SuprTriMatTexLit_ctor, 5}, {0x42cd30, (void *)SuprTriMatGouraud_ctor, 5},
  {0x42df30, (void *)SuprTriMatTexGouraud_ctor, 5},
  {0x440040, (void *)SuprQuadMatWire_ctor, 6}, {0x4401f0, (void *)SuprQuadMatFlat_ctor, 6},
  {0x4402e0, (void *)SuprQuadMatRemap_ctor, 6}, {0x4405f0, (void *)SuprQuadMatLit_ctor, 6},
  {0x4413c0, (void *)SuprQuadMatTexLit_ctor, 6}, {0x4407c0, (void *)SuprQuadMatGouraud_ctor, 6},
  {0x4416d0, (void *)SuprQuadMatTexGouraud_ctor, 6},
};
#define NFM (int)(sizeof g_fm / sizeof g_fm[0])
static int t_facemat(void) {
  int bad = 0;
  static u8 vxb[2][0x100] __attribute__((aligned(256)));   /* each side 4 vertices of 0x18 at the same place in a 256-byte block: LOW8 pointer returns compare as offsets */
  u8 (*vx[2])[0x18] = {(u8 (*)[0x18])vxb[0], (u8 (*)[0x18])vxb[1]};
  static u8 obj[2][0x48], src[8], mat[0x48], ranges[8 * 0x18], obj0[0x48], vx0[4][0x18];
  s32 sv_cnt = I32(g_PalRanges, 0x48), sv_arr = I32(g_PalRanges, 0x4c), sv_pb = g_PalBase;
  for (int it = 0; it < 60000; it++) {
    int w = it % NFM;
    for (int k = 0; k < 0x48; k++) obj0[k] = (u8)rng_next();
    for (int v = 0; v < 4; v++) for (int k = 0; k < 0x18; k++) vx0[v][k] = (u8)rng_next();
    for (int v = 0; v < 4; v++) for (int k = 0; k < 3; k++) I32(vx0[v], 4 * k) = fr(-0x10000, 0x10000);
    for (int k = 0; k < 8; k++) src[k] = (u8)rng_next();
    for (int k = 0; k < 0x48; k++) mat[k] = (u8)rng_next();
    for (int k = 0; k < 3; k++) I32(mat, 0x10 + 4 * k) = fr(-0x100, 0x100);
    PTR(mat, 0x28) = vx[0][0];   /* the Init reads mat v0 (side 0's copy, unchanged by Init) */
    int nr = fr(0, 8);
    for (int r = 0; r < 8; r++) { I32(ranges, 0x18 * r + 8) = fr(0, 255); I32(ranges, 0x18 * r + 0x14) = fr(-4, 40); }
    I32(g_PalRanges, 0x48) = nr; I32(g_PalRanges, 0x4c) = (s32)ranges; g_PalBase = (s32)rng_next();
    u8 *mm = fr(0, 7) || (g_fm[w].a != 0x48a310 && g_fm[w].a != 0x48ddc0 && g_fm[w].a != 0x42bca0 && g_fm[w].a != 0x43f6b0) ? mat : 0;   /* the lit / gouraud Inits read the mat unchecked */
    u32 col = rng_next();
    if (g_fm[w].kind == 1) { for (int k = 0; k < 4; k++) PTR(obj0, 0x28 + 4 * k) = 0; }
    u32 rv[2], th[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 0x48; k++) obj[s][k] = obj0[k];
      for (int v = 0; v < 4; v++) for (int k = 0; k < 0x18; k++) vx[s][v][k] = vx0[v][k];
      if (g_fm[w].kind == 1) for (int k = 0; k < 4; k++) PTR(obj[s], 0x28 + 4 * k) = vx[s][k];
      void *fn = s ? g_fm[w].p : (void *)(g_fm[w].a == 0x48ec0 ? 0x488ec0 : g_fm[w].a);
      switch (g_fm[w].kind) {
        case 0: rv[s] = (u32)(s ? PaletteRange_Find(g_PalRanges, (s32)(col & 0x1ff) - 0x80) : PalFind(g_PalRanges, (s32)(col & 0x1ff) - 0x80)); break;
        case 1: rv[s] = (u32)((F0)fn)(obj[s]); break;
        case 2: rv[s] = g_fm[w].a == 0x48a310 || g_fm[w].a == 0x43f6b0 || (g_fm[w].a >= 0x48b210 && (g_fm[w].a == 0x48b210 || g_fm[w].a == 0x48bdc0 || g_fm[w].a == 0x48b3f0 || g_fm[w].a == 0x48c110))
                      ? ((Q6)fn)(obj[s], mm, vx[s][0], vx[s][1], vx[s][2], vx[s][3])
                      : ((Q6)fn)(obj[s], vx[s][0], vx[s][1], vx[s][2], vx[s][3], src); break;
        case 3: rv[s] = g_fm[w].a == 0x48ddc0 || g_fm[w].a == 0x48ebb0 || g_fm[w].a == 0x48ed80 || g_fm[w].a == 0x42bca0
                      ? ((T5)fn)(obj[s], mm, vx[s][0], vx[s][1], vx[s][2])
                      : ((T5)fn)(obj[s], vx[s][0], vx[s][1], vx[s][2], src); break;
        case 12: rv[s] = ((Q6)fn)(obj[s], mat, vx[s][0], vx[s][1], vx[s][2], vx[s][3]); break;
        case 13: rv[s] = ((T5)fn)(obj[s], mat, vx[s][0], vx[s][1], vx[s][2]); break;
        case 5: case 6: {   /* the SUPR mat ctor (it loads a file) traced: its args and a random eax */
          static TraceDef sd[1];
          sd[0].addr = g_fm[w].kind == 5 ? 0x42b870 : 0x43f2a0; sd[0].nargs = g_fm[w].kind == 5 ? 5 : 6; sd[0].thiscall = 1; sd[0].ret = (s32)col;
          /* both sides on side 0's buffers, so the traced pointers match */
          static u8 so[0x48], sv[4][0x18];
          if (s) {
            for (int k = 0; k < 0x48; k++) obj[0][k] = obj[1][k];
            for (int v = 0; v < 4; v++) for (int k = 0; k < 0x18; k++) vx[0][v][k] = vx[1][v][k];
          }
          trace_begin(sd, 1);
          if (g_fm[w].kind == 5) rv[s] = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))fn)(obj[0], vx[0][0], vx[0][1], vx[0][2], src, src + 2);
          else rv[s] = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))fn)(obj[0], vx[0][0], vx[0][1], vx[0][2], vx[0][3], src, src + 2);
          trace_end();
          th[s] = trace_hash();
          if (!s) {
            for (int k = 0; k < 0x48; k++) so[k] = obj[0][k];
            for (int v = 0; v < 4; v++) for (int k = 0; k < 0x18; k++) sv[v][k] = vx[0][v][k];
          } else {
            for (int k = 0; k < 0x48; k++) { obj[1][k] = obj[0][k]; obj[0][k] = so[k]; }
            for (int v = 0; v < 4; v++) for (int k = 0; k < 0x18; k++) { vx[1][v][k] = vx[0][v][k]; vx[0][v][k] = sv[v][k]; }
          }
          break;
        }
        default: rv[s] = (u32)((C1)fn)(obj[s], col); break;
      }
    }
    /* pointers into each side's own buffers: compare as offsets */
    int d = th[0] != th[1];
    if (rv[0] != rv[1]) {
      u32 o0 = rv[0] - (u32)vx[0], o1 = rv[1] - (u32)vx[1];
      d = !(o0 < 0x100 && o0 == o1);   /* also LOW8(vertex pointer, colour): within the side's 0x100 */
    }
    for (int k = 0; k < 0x48; k += 4) {   /* words: pointers into the vertices compare as offsets */
      if (I32(obj[0], k) == I32(obj[1], k)) continue;
      u32 a = I32(obj[0], k) - (u32)vx[0], b = I32(obj[1], k) - (u32)vx[1];
      if (a < (4 * 0x18) && a == b) continue;
      d = 1;
    }
    for (int v = 0; v < 4; v++) for (int k = 0; k < 0x18; k++) d |= vx[0][v][k] != vx[1][v][k];
    if (d) { if (bad < 8) log_fmt("  facemat case %d (%x): %x %x\n", it, g_fm[w].a, rv[0], rv[1]); bad++; }
  }
  I32(g_PalRanges, 0x48) = sv_cnt; I32(g_PalRanges, 0x4c) = sv_arr; g_PalBase = sv_pb;
  return bad;
}
static int t_suprm(void) {
  int bad = 0;
  static u8 f[0x20], m[0x48], sub[8], sa[8], pi[0xb0], appr[0x90], f0[0x20], m0[0x48], pi0[0xb0], fo[2][0x20], mo[2][0x48], po[2][0xb0];
  static void *vt[12];
  static TraceDef defs[] = {{0, 1, 1, 0}, {0, 1, 1, 0}, {0, 4, 1, 0}, {0x48d350, 2, 1, 0}, {0x487bd0, 0, 1, 0, 7}, {0x487c10, 0, 1, 0},
                            {0x48d340, 0, 1, 0}, {0x490810, 1, 0, 1}, {0x42b730, 0, 1, 0}, {0x43f1d0, 0, 1, 0}};
  vt[0] = g_trace_thunks[0]; vt[1] = g_trace_thunks[1]; vt[8] = g_trace_thunks[2];
  I32(sub, 0) = (s32)vt; I32(sa, 0) = (s32)vt;
  for (int it = 0; it < 30000; it++) {
    int w = it % 13;
    for (int k = 0; k < 0x20; k++) f0[k] = (u8)rng_next();
    for (int k = 0; k < 0x48; k++) m0[k] = (u8)rng_next();
    for (int k = 0; k < 0xb0; k++) pi0[k] = (u8)rng_next();
    for (int k = 0; k < 0x90; k++) appr[k] = (u8)rng_next();
    PTR(f0, 4) = m;
    PTR(f0, 0x18) = fr(0, 2) ? sub : 0; PTR(f0, 0x1c) = fr(0, 2) ? sub : 0;
    PTR(m0, 0x38) = fr(0, 2) ? sa : 0; PTR(m0, 0x3c) = fr(0, 2) ? sa : 0;
    if (w == 2 || w == 4) PTR(m0, 0x38) = sa;
    if (w == 3 || w == 5) PTR(m0, 0x3c) = sa;
    defs[1].ret = (s32)rng_next(); defs[2].ret = (s32)rng_next();
    u32 a1 = rng_next(), a2 = rng_next(), a3 = rng_next(), a4 = rng_next(), h[2], rv[2];
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 0x20; k++) f[k] = f0[k];
      for (int k = 0; k < 0x48; k++) m[k] = m0[k];
      for (int k = 0; k < 0xb0; k++) pi[k] = pi0[k];
      trace_begin(defs, w == 4 || w == 5 ? 8 : 10);   /* never redirect the function under test */
      rv[s] = 0;
      switch (w) {
        case 0: if (s) SuprTri_Release(f); else ORIG(0x42bc60, void(__fastcall *)(u8 *))(f); break;
        case 1: if (s) SuprQuad_Release(f); else ORIG(0x43f670, void(__fastcall *)(u8 *))(f); break;
        case 2: rv[s] = (u32)(s ? SuprTri_CreateSubInstance(f, (void *)a1) : ORIG(0x42bc80, void *(__thiscall *)(u8 *, void *))(f, (void *)a1)); break;
        case 3: rv[s] = (u32)(s ? SuprQuad_CreateSubInstance(f, (void *)a1) : ORIG(0x43f690, void *(__thiscall *)(u8 *, void *))(f, (void *)a1)); break;
        case 4: if (s) SuprTriMat_ReleaseSubAppr(m); else ORIG(0x42b730, void(__fastcall *)(u8 *))(m); break;
        case 5: if (s) SuprQuadMat_ReleaseSubAppr(m); else ORIG(0x43f1d0, void(__fastcall *)(u8 *))(m); break;
        case 6: rv[s] = 0xff & (s ? SuprQuad_HitTestSubInstance(f, a1, a2, a3, a4) : ORIG(0x43ff30, u32(__thiscall *)(u8 *, u32, u32, u32, u32))(f, a1, a2, a3, a4)); break;
        case 7: case 8: rv[s] = (u32)(s ? PolyApprInst_ctor(pi, appr, (void *)a1) : ORIG(0x4884d0, u8 *(__thiscall *)(u8 *, u8 *, void *))(pi, appr, (void *)a1)); break;
        case 9: if (s) PolyApprInst_dtor(pi); else ORIG(0x488550, void(__fastcall *)(u8 *))(pi); break;
        default: rv[s] = (u32)(s ? PolyApprInst_DeletingDtor(pi, a2 & 3) : ORIG(0x4884b0, u8 *(__thiscall *)(u8 *, u32))(pi, a2 & 3)); break;
      }
      trace_end();
      h[s] = trace_hash();
      for (int k = 0; k < 0x20; k++) fo[s][k] = f[k];
      for (int k = 0; k < 0x48; k++) mo[s][k] = m[k];
      for (int k = 0; k < 0xb0; k++) po[s][k] = pi[k];
    }
    int d = h[0] != h[1] || rv[0] != rv[1];
    for (int k = 0; k < 0x20; k++) d |= fo[0][k] != fo[1][k];
    for (int k = 0; k < 0x48; k++) d |= mo[0][k] != mo[1][k];
    for (int k = 0; k < 0xb0; k++) d |= po[0][k] != po[1][k];
    if (d) { if (bad < 6) log_fmt("  suprm case %d (%d): %x %x\n", it, w, rv[0], rv[1]); bad++; }
  }
  return bad;
}
const Test facemat_tests[] = {{"face materials", t_facemat}, {"supr faces / PolyApprInst ctor", t_suprm}, {0}};
#else
const Test facemat_tests[] = {{0}};
#endif
