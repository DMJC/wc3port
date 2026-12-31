/* terrain.c: the terrain renderer (TerrainView: a grid of height samples
   around the viewer, drawn as two TerrainTri per cell).

   TerrainView (0x80): +0x04 far clip, +0x08 near clip, +0x0c cell size,
   +0x14 grid (vertices per side), +0x18 half grid, +0x20 height pointers,
   +0x28 vertices (0x20 each), +0x30 tri count, +0x34 tris (0x2c each),
   +0x38 / +0x3c per-row visible span start / length, +0x40 / +0x42
   origin (cells, s16), +0x44 cleared each Draw.
   TerrainVertex (0x20): +0 / +4 screen x / y, +8 view position, +0x15
   projected, +0x16, +0x17 clip (0 in view, 1 too near, 2 too far), +0x1c
   height sample.
   TerrainTri (0x2c): vt (vt 0x18 makes its drawable face), +8 vertices
   [3], +0x27 "near" (drawn even when back-facing), +0x28, +0x29 highlight.
*/
#include "../port.h"
#include "../win32.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define S16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define VIEW_W GLOBAL(0x004b354c, s16)
#define VIEW_H GLOBAL(0x004b354e, s16)
#define VIEW_CX GLOBAL(0x004b3550, s16)
#define VIEW_CY GLOBAL(0x004b3552, s16)
#define VIEW_SX GLOBAL(0x004b3554, s32)
#define VIEW_SY GLOBAL(0x004b3558, s32)
#define VIEW_POS (&GLOBAL(0x004b355c, s32))
#define VIEW_ORIENT (&GLOBAL(0x004b3568, s32))
#define VIEW_NEAR GLOBAL(0x004b3548, s32)
#define VIEW_FOV GLOBAL(0x004b3590, s32)
#define g_FlatTerrain GLOBAL(0x004a4944, u8)   /* heights read as 0 */
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_FacesDrawn GLOBAL(0x004a7f90, s32)
#define g_SortDepth GLOBAL(0x004a7f9c, s32)

#define FixedMul_ ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedDiv_ ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define SinL ORIG(0x0046f127, s32(__cdecl *)(s32))
#define CosL ORIG(0x0046f16e, s32(__cdecl *)(s32))

/* 00454d30: a += b; returns a */
s32 *__thiscall Vec3_AddInPlace(s32 *a, const s32 *b) {
  a[0] += b[0]; a[1] += b[1]; a[2] += b[2];
  return a;
}
/* 00454d50: *r = v * s (fixed); returns r */
s32 *__cdecl Vec3_Scale(s32 *r, const s32 *v, s32 s) {
  s32 x = FixedMul_(v[0], s), y = FixedMul_(v[1], s), z = FixedMul_(v[2], s);
  r[0] = x; r[1] = y; r[2] = z;
  return r;
}
/* 004553a0: *r = |*x|; returns r */
s32 *__cdecl Fixed_Abs(s32 *r, const s32 *x) {
  s32 v = *x;
  if (v < 0) v = -v;
  *r = v;
  return r;
}

/* screen x / y of a view position, clamped to +-32000 */
static s32 clamp32k(s32 v) { return v > 0x7d00 ? 0x7d00 : v < -0x7d00 ? -0x7d00 : v; }
static void to_screen(u8 *v, s32 x, s32 y, s32 z) {
  I32(v, 0) = clamp32k(VIEW_CX + (Int_MulDiv(x, VIEW_SX, y) >> 8));
  I32(v, 4) = clamp32k(VIEW_CY - (Int_MulDiv(z, VIEW_SY, y) >> 8));
}
/* raise a vertex by its height along the view's up column, then project
   (the triangle loop's inline copies and 00454db0) */
static void raise_project(u8 *tv, u8 *v) {
  s32 h = g_FlatTerrain ? 0 : (s32)((u32)*(u16 *)PTR(v, 0x1c) << 8);
  s32 up[3] = {VIEW_ORIENT[2], VIEW_ORIENT[5], VIEW_ORIENT[8]}, p[3] = {I32(v, 8), I32(v, 0xc), I32(v, 0x10)}, d[3];
  ORIG(0x00454d50, s32 *(__cdecl *)(s32 *, const s32 *, s32))(d, up, h);
  ORIG(0x00454d30, s32 *(__thiscall *)(s32 *, const s32 *))(p, d);
  I32(v, 8) = p[0]; I32(v, 0xc) = p[1]; I32(v, 0x10) = p[2];
  U8(v, 0x15) = 1;
  U8(v, 0x17) = 0;
  if (!(I32(tv, 4) > p[1])) { U8(v, 0x17) = 2; return; }
  if (I32(tv, 8) > p[1]) { U8(v, 0x17) = 1; return; }
  U8(v, 0x17) = 0;
  to_screen(v, p[0], p[1], p[2]);
}
/* 00454db0 (the same with Fixed_Mul calls in place of Vec3_Scale) */
void __thiscall TerrainView_ProjectVertex(u8 *tv, u8 *v) {
  s32 h = g_FlatTerrain ? 0 : (s32)((u32)*(u16 *)PTR(v, 0x1c) << 8);
  s32 e0 = VIEW_ORIENT[2], e1 = VIEW_ORIENT[5], e2 = VIEW_ORIENT[8];
  s32 p0 = I32(v, 8), p1 = I32(v, 0xc), p2 = I32(v, 0x10);
  s32 m0 = FixedMul_(e0, h), m1 = FixedMul_(e1, h), m2 = FixedMul_(e2, h);
  p0 += m0; p1 += m1; p2 += m2;
  I32(v, 8) = p0;
  U8(v, 0x15) = 1;
  U8(v, 0x17) = 0;
  I32(v, 0xc) = p1; I32(v, 0x10) = p2;
  if (!(I32(tv, 4) > p1)) { U8(v, 0x17) = 2; return; }
  if (I32(tv, 8) > p1) { U8(v, 0x17) = 1; return; }
  U8(v, 0x17) = 0;
  to_screen(v, p0, p1, p2);
}

/* 00453e70: widen row's visible span to take in column x */
void __thiscall TerrainView_AddSpanPoint(u8 *tv, s32 x, s32 row) {
  if (row < 0 || !(I32(tv, 0x14) > row)) return;
  s32 *len = (s32 *)PTR(tv, 0x3c) + row, *start = (s32 *)PTR(tv, 0x38) + row;
  if (!*len) { *start = x; *len = 1; return; }
  if (x < *start) { *len = *start - x + *len; *start = x; return; }
  s32 n = x - *start + 1;
  if (n > *len) *len = n;
}
/* 00453ee0: the spans along a line (8-bit fraction stepping) */
void __thiscall TerrainView_ScanEdge(u8 *tv, s32 x0, s32 y0, s32 x1, s32 y1) {
  s32 dx = x1 - x0, dy = y1 - y0, step = 0;
  s32 sx = dx > 0 ? 1 : dx < 0 ? -1 : 0, sy = dy > 0 ? 1 : dy < 0 ? -1 : 0;
  s32 ady = dy < 0 ? -dy : dy, adx = dx < 0 ? -dx : dx;
  void(__thiscall *add)(u8 *, s32, s32) = ORIG(0x00453e70, void(__thiscall *)(u8 *, s32, s32));
  if (!(ady > adx)) {
    s32 f = y0 << 8, x = x0;
    if (dx) step = ((y1 << 8) - f) / adx;
    add(tv, x, y0);
    do { x += sx; f += step; add(tv, x, f >> 8); } while (x != x1);
  } else {
    s32 f = x0 << 8, y = y0;
    if (dy) step = ((x1 << 8) - f) / ady;
    add(tv, x0, y);
    do { y += sy; f += step; add(tv, f >> 8, y); } while (y != y1);
  }
}
/* 00454000: the rows' visible spans: the view footprint on the grid (a
   fan from the viewer for a high pitch, else the four screen corners
   dropped onto the ground), edge by edge, clamped to the grid */
void __fastcall TerrainView_ComputeSpans(u8 *tv) {
  s32 P[8], pitch;
  ORIG(0x0046d7c0, void(__thiscall *)(s32 *, s32 *))(&VIEW_ORIENT[3], &pitch);
  pitch += 0x5a00;
  if (!(VIEW_FOV + pitch > 0xb400)) {
    s32 g = I32(tv, 0x14) << 9, o4 = VIEW_ORIENT[4];
    P[0] = P[1] = P[2] = P[3] = 0;
    s32 A = FixedMul_(VIEW_ORIENT[3], g), B = FixedMul_(o4, g), fov = VIEW_FOV;
    s32 s1 = SinL(-fov), c1 = CosL(-fov);
    s32 x = FixedMul_(A, c1) + FixedMul_(B, s1), y = FixedMul_(B, c1) - FixedMul_(A, s1);
    P[6] = x >> 8; P[7] = y >> 8;
    s32 s2 = SinL(fov), c2 = CosL(fov);
    x = FixedMul_(A, c2) + FixedMul_(B, s2); y = FixedMul_(B, c2) - FixedMul_(A, s2);
    P[4] = x >> 8; P[5] = y >> 8;
    s32 hg = I32(tv, 0x18);
    for (int k = 0; k < 8; k += 2) { P[k] += hg; P[k + 1] = hg - P[k + 1]; }
  } else {
    s16 a = (s16)(VIEW_H >> 1), b = (s16)(VIEW_W >> 1);
    s32 half = a > b ? a : b, sx = half, *pp = P;
    for (int i = 0; i < 2; i++, sx -= 2 * half) {
      s32 sz = half;
      for (int j = 0; j < 2; j++, sz -= 2 * half, pp += 2) {
        s32 V[4];
        ORIG(0x0046de80, void(__thiscall *)(s32 *, s32, s32, s32))(V, sx, VIEW_NEAR >> 8, sz);
        ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const s32 *))(V, VIEW_ORIENT);
        if (V[2] < 0) {
          s32 t = FixedDiv_(VIEW_POS[2], V[2]) >> 8;
          pp[0] = -(((V[0] >> 8) * t) / I32(tv, 0xc));
          pp[1] = -(((V[1] >> 8) * t) / I32(tv, 0xc));
        } else {
          V[3] = 0; V[2] = 0;
          ORIG(0x0046dc20, s32(__thiscall *)(s32 *))(V);
          pp[0] = (V[0] >> 8) * I32(tv, 0x14);
          pp[1] = (V[1] >> 8) * I32(tv, 0x14);
        }
        s32 hg = I32(tv, 0x18);
        pp[0] += hg;
        pp[1] = hg - pp[1];
      }
    }
  }
  for (s32 i = 0; I32(tv, 0x14) > i; i++) ((s32 *)PTR(tv, 0x3c))[i] = 0;
  void(__thiscall *scan)(u8 *, s32, s32, s32, s32) = ORIG(0x00453ee0, void(__thiscall *)(u8 *, s32, s32, s32, s32));
  scan(tv, P[0], P[1], P[2], P[3]);
  scan(tv, P[2], P[3], P[6], P[7]);
  scan(tv, P[6], P[7], P[4], P[5]);
  scan(tv, P[4], P[5], P[0], P[1]);
  for (s32 i = 0; I32(tv, 0x14) > i; i++) {
    s32 *lenp = (s32 *)PTR(tv, 0x3c) + i, len = *lenp;
    if (!len) continue;
    s32 g = I32(tv, 0x14), *sp = (s32 *)PTR(tv, 0x38) + i, st = *sp;
    if (g - 1 < st) { *lenp = 0; continue; }
    if (st < 0) { len += st; st = 0; if (len < 0) len = 0; }
    if (st + len - 1 >= g) len = g - st;
    *sp = st;
    ((s32 *)PTR(tv, 0x3c))[i] = len;
  }
}

/* 004543d0: set up the grid's vertices (raised and projected inside the
   visible spans, only depth-classified outside), then send the visible,
   front-facing (or near) triangles' faces to the render list */
void __fastcall TerrainView_Draw(u8 *tv) {
  ORIG(0x00454000, void(__fastcall *)(u8 *))(tv);
  s32 pos[3] = {VIEW_POS[0], VIEW_POS[1], VIEW_POS[2]}, M[9];
  ORIG(0x0046e130, void(__thiscall *)(s32 *, const s32 *))(M, VIEW_ORIENT);
  s32 c = I32(tv, 0xc) << 8;
  s32 dx0 = FixedMul_(M[0], c), dx1 = FixedMul_(M[3], c), dx2 = FixedMul_(M[6], c);
  s32 dy0 = FixedMul_(M[1], c), dy1 = FixedMul_(M[4], c), dy2 = FixedMul_(M[7], c);
  s32 up0 = M[2], up1 = M[5], up2 = M[8];
  s32 st[3];
  st[0] = FixedMul_(S16(tv, 0x40) << 8, c);
  st[1] = FixedMul_(S16(tv, 0x42) << 8, c);
  st[0] -= pos[0];
  st[2] = 0;
  st[1] -= pos[1];
  st[2] -= pos[2];
  ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const s32 *))(st, M);
  u8 *v = PTR(tv, 0x28);
  u8 *P32 *hp = (u8 *P32 *)PTR(tv, 0x20);
  for (s32 r = 0; I32(tv, 0x14) > r; r++) {
    s32 cur[3] = {st[0], st[1], st[2]};
    for (s32 i = 0; I32(tv, 0x14) > i; i++, v += 0x20, hp++) {
      U8(v, 0x15) = 0; U8(v, 0x17) = 0;
      u8 *h = *hp;
      PTR(v, 0x1c) = h;
      U8(v, 0x15) = 0; U8(v, 0x16) = 0; U8(v, 0x17) = 0;
      I32(v, 8) = cur[0]; I32(v, 0xc) = cur[1]; I32(v, 0x10) = cur[2];
      s32 len = ((s32 *)PTR(tv, 0x3c))[r], s0;
      if (!len || i < (s0 = ((s32 *)PTR(tv, 0x38))[r]) || !(s0 + len > i)) {
        if (I32(tv, 8) > cur[1]) U8(v, 0x17) = 1;
        else if (!(I32(tv, 4) >= cur[1])) U8(v, 0x17) = 2;
      } else {
        s32 hh = g_FlatTerrain ? 0 : (s32)*(s16 *)h << 8;
        s32 m0 = FixedMul_(up0, hh), m1 = FixedMul_(up1, hh), m2 = FixedMul_(up2, hh);
        s32 x = m0 + cur[0], y = cur[1] + m1, z = cur[2] + m2;
        I32(v, 8) = x; I32(v, 0xc) = y; I32(v, 0x10) = z;
        U8(v, 0x15) = 1;
        if (!(I32(tv, 4) > y)) U8(v, 0x17) = 2;
        else if (I32(tv, 8) > y) U8(v, 0x17) = 1;
        else to_screen(v, x, y, z);
      }
      cur[0] += dx0; cur[1] += dx1; cur[2] += dx2;
    }
    st[0] -= dy0; st[1] -= dy1; st[2] -= dy2;
  }
  I32(tv, 0x44) = 0;
  GLOBAL(0x004a4930, s32) = 0;
  u8 *t = PTR(tv, 0x34);
  for (s32 n = 0; I32(tv, 0x30) > n; n++, t += 0x2c) {
    U8(t, 0x29) = n == GLOBAL(0x004a4948, s32);
    U8(t, 0x28) = 0;
    U8(t, 0x27) = 0;
    u8 *v0 = PTR(t, 8);
    u8 c0 = U8(v0, 0x17), c1 = U8(PTR(t, 0xc), 0x17), c2 = U8(PTR(t, 0x10), 0x17);
    if ((c0 & c1 & c2) || (u8)(c0 | c1 | c2) == 2) continue;
    if (!U8(v0, 0x15)) raise_project(tv, v0);
    if (!U8(PTR(t, 0xc), 0x15)) raise_project(tv, PTR(t, 0xc));
    if (!U8(PTR(t, 0x10), 0x15)) ORIG(0x00454db0, void(__thiscall *)(u8 *, u8 *))(tv, PTR(t, 0x10));
    u8 *a = PTR(t, 8), *b = PTR(t, 0xc), *d = PTR(t, 0x10);
    int vis = 1;
    u8 all = U8(a, 0x17) & U8(b, 0x17) & U8(d, 0x17), any = U8(a, 0x17) | U8(b, 0x17) | U8(d, 0x17);
    g_SortDepth = I32(a, 0xc);
    if (I32(b, 0xc) > g_SortDepth) g_SortDepth = I32(b, 0xc);
    if (I32(d, 0xc) > g_SortDepth) g_SortDepth = I32(d, 0xc);
    if (g_SortDepth < 0) g_SortDepth = 0;
    g_SortDepth += 0x2ee;
    if (any == 1 || !(g_SortDepth > 0xfa000)) U8(t, 0x27) = 1;
    else {
      if ((I32(a, 0) < 0 || VIEW_W < I32(a, 0)) && (I32(b, 0) < 0 || VIEW_W < I32(b, 0)) && (I32(d, 0) < 0 || VIEW_W < I32(d, 0))) vis = 0;
      if ((I32(a, 4) < 0 || VIEW_H < I32(a, 4)) && (I32(b, 4) < 0 || VIEW_H < I32(b, 4)) && (I32(d, 4) < 0 || VIEW_H < I32(d, 4))) vis = 0;
    }
    if (!vis || all || any == 2) continue;
    s32 cr = (I32(a, 4) - I32(b, 4)) * (I32(d, 0) - I32(b, 0)) + (I32(d, 4) - I32(b, 4)) * (I32(b, 0) - I32(a, 0));
    if (cr < 0 && !U8(t, 0x27)) continue;
    u8 *f = ((u8 *(__thiscall *)(u8 *))(*(void *P32 *P32 *)t)[0x18 / 4])(t);
    if (any != 1 || !I32(f, 0xa4)) ORIG(0x0046fe80, void(__thiscall *)(u8 *, u8 *))(g_RenderList, f);
    g_FacesDrawn++;
  }
}

/* ---- view arrays, grid and cells ---- */
#define Fatal(m) ORIG(0x004702b0, void(__cdecl *)(const void *))(m)
#define op_new(n) ORIG(0x00491080, u8 *(__cdecl *)(u32))(n)
#define op_delete(p) ORIG(0x00490810, void(__cdecl *)(void *))(p)
#define Mem_Alloc(n) ORIG(0x00480b0b, u8 *(__cdecl *)(u32))(n)
#define Mem_Free(p) ORIG(0x00480c92, void(__cdecl *)(void *))(p)
#define g_TerrainStamp GLOBAL(0x004a4cd8, s32)
#define g_DebugSurface GLOBAL(0x0049f97c, u8 *P32)
#define DrawLine ORIG(0x00470bd9, s32(__cdecl *)(u8 *, s32, s32, s32, s32, s32, u32))

/* 00425610 */
void __fastcall TerrainView_AllocArrays(u8 *tv) {
  s32 n = I32(tv, 0x1c) * I32(tv, 0x1c);
  I32(tv, 0x24) = n;
  PTR(tv, 0x28) = Mem_Alloc((u32)n << 5);
  s32 m = I32(tv, 0x1c);
  I32(tv, 0x2c) = m - 1;
  I32(tv, 0x2c) = (m - 1) * (m - 1) * 2;
  PTR(tv, 0x38) = op_new((u32)m << 2);
  PTR(tv, 0x3c) = op_new((u32)I32(tv, 0x1c) << 2);
  if (!PTR(tv, 0x38) || !PTR(tv, 0x3c)) Fatal((const void *)0x004a2cfc);
}
/* 00425720: link each cell's two triangles to the grid */
void __thiscall TerrainView_SetGridSize(u8 *tv, s32 g) {
  I32(tv, 0x14) = g;
  s32 n = g - 1;
  u8 *t = PTR(tv, 0x34), *v = PTR(tv, 0x28);
  I32(tv, 0x18) = g >> 1;
  I32(tv, 0x30) = n * n * 2;
  for (s32 r = n; r > 0; r--) {
    for (s32 c = n; c > 0; c--, t += 0x58) {
      u8 *row = v + (I32(tv, 0x14) << 5);
      PTR(t, 8) = v; PTR(t, 0xc) = row + 0x20; PTR(t, 0x10) = row;
      U8(t, 0x25) = 0;
      s32 g2 = I32(tv, 0x14);
      PTR(t, 0x34) = v;
      v += 0x20;
      PTR(t, 0x38) = v; PTR(t, 0x3c) = v + (g2 << 5);
    }
    v += 0x20;
  }
}
/* 00425560: arrays, triangles from the template at 004ab378, full grid */
void __thiscall TerrainView_Init(u8 *tv, s32 max_grid, s32 cell, s32 near_, s32 far_) {
  if (U8(tv, 0)) return;
  I32(tv, 0x1c) = max_grid;
  I32(tv, 0xc) = cell;
  I32(tv, 8) = near_ << 8;
  I32(tv, 4) = (far_ + cell * 2) << 8;
  ORIG(0x00425610, void(__fastcall *)(u8 *))(tv);
  PTR(tv, 0x20) = op_new((u32)I32(tv, 0x24) << 2);
  if (!PTR(tv, 0x20)) Fatal((const void *)0x004a2cd8);
  u8 *t = Mem_Alloc((u32)(I32(tv, 0x2c) * 0x2c));
  PTR(tv, 0x34) = t;
  for (s32 i = 0; I32(tv, 0x2c) > i; i++, t += 0x2c)
    for (int k = 0; k < 0xb; k++) ((u32 *)t)[k] = ((const u32 *)0x004ab378)[k];
  ORIG(0x00425720, void(__thiscall *)(u8 *, s32))(tv, I32(tv, 0x1c));
  U8(tv, 0) = 1;
}
/* 00425680 */
void __fastcall TerrainView_Free(u8 *tv) {
  if (!U8(tv, 0)) return;
  op_delete(PTR(tv, 0x38)); PTR(tv, 0x38) = 0;
  op_delete(PTR(tv, 0x3c)); PTR(tv, 0x3c) = 0;
  op_delete(PTR(tv, 0x20)); PTR(tv, 0x20) = 0;
  Mem_Free(PTR(tv, 0x28)); PTR(tv, 0x28) = 0;
  Mem_Free(PTR(tv, 0x34));
  U8(tv, 0) = 0;
  PTR(tv, 0x34) = 0;
}
/* 00425700 */
void __thiscall TerrainView_RequestGridSize(u8 *tv, s32 g) {
  if (I32(tv, 0x14) != g && g > 1 && !(I32(tv, 0x1c) < g)) ORIG(0x00425720, void(__thiscall *)(u8 *, s32))(tv, g);
}
/* 00427010 */
void __thiscall TerrainView_InitFromBlock(u8 *tv, u8 *terrain, u8 *blk) {
  PTR(tv, 0x48) = terrain;
  PTR(tv, 0x4c) = blk;
  I32(tv, 0x50) = I32(blk, 0x10);
  I32(tv, 0x54) = I32(blk, 0xc0);
  ORIG(0x00425560, void(__thiscall *)(u8 *, s32, s32, s32, s32))(tv, I32(terrain, 0x1c8), I32(blk, 0xd0), I32(blk, 0xd8), I32(blk, 0xd4));
}
/* 00427060 */
void __thiscall TerrainView_SetBlock(u8 *tv, u8 *blk) {
  PTR(tv, 0x4c) = blk;
  I32(tv, 0x50) = I32(blk, 0x10);
  I32(tv, 0x54) = I32(blk, 0xc0);
  I32(tv, 0xc) = I32(blk, 0xd0);
  I32(tv, 4) = I32(blk, 0xd4) << 8;
  ORIG(0x00425700, void(__thiscall *)(u8 *, s32))(tv, I32(blk, 0xcc));
  I32(tv, 0x68) = 30000;
}
/* 004245c0: is the point inside the view's world rectangle (al; the upper
   bytes of eax keep the point pointer or y) */
u32 __thiscall TerrainView_ContainsXY(u8 *tv, s32 *p) {
  s32 x = p[0];
  if (I32(tv, 0x70) > x) return (u32)p & ~0xffu;
  s32 y = p[1];
  if (I32(tv, 0x74) < y || I32(tv, 0x78) < x || I32(tv, 0x7c) > y) return (u32)y & ~0xffu;
  return ((u32)y & ~0xffu) | 1;
}
/* 00424130: a block's elevation at a world x / y */
u32 __thiscall TerrainBlock_SampleHeight(u8 *blk, const s32 *xy) {
  s32 x = xy[0], y = xy[1];
  s32 d = (I32(blk, 0xbc) / I32(blk, 0xc0)) << 8;
  s32 fx = FixedDiv_(x, d), fy = FixedDiv_(y, d) >> 8;
  s32 half = I32(blk, 0xc4) >> 1, st = I32(blk, 0xc0);
  s32 row = (half - fy) / st;
  s32 col = ((fx >> 8) + half) / st;
  return *(u16 *)(PTR(blk, 0xc8) + (row * I32(blk, 0x10) + col) * 2);
}
/* 00423fc0: the view's elevation pointers from the block's cells, starting
   at sample xy; the mean of the cells' mean heights goes to view +0x10 */
s32 __thiscall TerrainBlock_FillHeightPtrs(u8 *blk, u8 *tv, const s32 *xy) {
  s32 st = I32(blk, 0xc0), x = xy[0], y = xy[1];
  s32 xo = x % st, yo = y % st;
  u8 *P32 *cp = (u8 *P32 *)PTR(blk, 0xc) + ((y / st) * I32(blk, 0x10) + x / st);
  u8 *P32 *hp = (u8 *P32 *)PTR(tv, 0x20);
  s32 cnt = 1;
  u8 *rowp = PTR(*cp, 8) + (yo * st + xo) * 6;
  s32 sum = I32(*cp, 0x18);
  for (s32 j = 0; I32(tv, 0x14) > j; j++) {
    if (!(I32(blk, 0xc0) > yo)) {
      yo = 0;
      cp += I32(blk, 0x10);
      cnt++;
      sum += I32(*cp, 0x18);
      rowp = PTR(*cp, 8) + xo * 6;
    }
    s32 cx = xo; u8 *P32 *cq = cp; u8 *p = rowp;
    for (s32 i = 0; I32(tv, 0x14) > i; i++) {
      if (cx >= I32(blk, 0xc0)) {
        cq++;
        cx = 0;
        sum += I32(*cq, 0x18);
        cnt++;
        p = PTR(*cq, 8) + yo * I32(blk, 0xc0) * 6;
      }
      cx++;
      *hp++ = p;
      p += 6;
    }
    yo++;
    rowp += I32(blk, 0xc0) * 6;
  }
  s32 avg = sum / cnt;
  I32(tv, 0x10) = avg;
  return avg;
}
/* 004242d0: follow the viewer: origin and world rectangle; on a move, load
   the cells the view needs (stamped either way) and refill the elevation
   pointers */
void __fastcall TerrainView_UpdateCells(u8 *tv) {
  s32 g1 = I32(tv, 0x14) - 1, c8 = I32(tv, 0xc) << 8, py = VIEW_POS[1];
  s32 ox = FixedDiv_(VIEW_POS[0], c8) >> 8;
  s32 oy = FixedDiv_(py, c8) >> 8;
  ox -= I32(tv, 0x18);
  oy += I32(tv, 0x18);
  S16(tv, 0x40) = (s16)ox; S16(tv, 0x42) = (s16)oy;
  I32(tv, 0x78) = ox << 8;
  I32(tv, 0x7c) = oy << 8;
  I32(tv, 0x70) = I32(tv, 0x78); I32(tv, 0x74) = I32(tv, 0x7c);
  s32 mx = I32(tv, 0x78) + (g1 << 8), my = I32(tv, 0x7c) - (g1 << 8);
  I32(tv, 0x78) = mx; I32(tv, 0x7c) = my;
  I32(tv, 0x70) *= I32(tv, 0xc);
  I32(tv, 0x74) *= I32(tv, 0xc);
  I32(tv, 0x78) = I32(tv, 0xc) * mx;
  I32(tv, 0x7c) = my * I32(tv, 0xc);
  u8 *blk = PTR(tv, 0x4c);
  s32 stamp = g_TerrainStamp, half = I32(blk, 0xc4) >> 1;
  s32 xy[2] = {ox + half, half - oy};
  if (I32(tv, 0x68) == xy[0] && I32(tv, 0x6c) == xy[1]) {
    u8 *P32 *row = (u8 *P32 *)PTR(blk, 0xc) + (I32(tv, 0x50) * I32(tv, 0x5c) + I32(tv, 0x58));
    for (s32 y = I32(tv, 0x5c); I32(tv, 0x64) >= y; y++, row += I32(tv, 0x50)) {
      u8 *P32 *p = row;
      for (s32 x = I32(tv, 0x58); I32(tv, 0x60) >= x; x++, p++) if (*p) I32(*p, 4) = stamp;
    }
    return;
  }
  s32 st = I32(tv, 0x54);
  s32 x0 = xy[0] / st, y0 = xy[1] / st, x1 = (xy[0] + g1) / st, y1 = (xy[1] + g1) / st;
  u8 *P32 *row = (u8 *P32 *)PTR(blk, 0xc) + (I32(tv, 0x50) * y0 + x0);
  for (s32 y = y0; y <= y1; y++, row += I32(tv, 0x50)) {
    u8 *P32 *p = row;
    for (s32 x = x0; x <= x1; x++, p++) {
      if (*p) { I32(*p, 4) = stamp; continue; }
      u8 *c = op_new(0x1c);
      if (c) {
        s32 idx = x + I32(tv, 0x50) * y;
        I32(c, 0) = 0x0049bdf8;
        ORIG(0x00426ba0, void(__thiscall *)(u8 *, u8 *, s32, s32))(c, PTR(tv, 0x4c) + 0x18, idx, stamp);
        *p = c;
      } else *p = 0;
      ORIG(0x0041f0f0, void(__thiscall *)(void *, u8 *P32 *))((void *)0x004ab108, p);
    }
  }
  I32(tv, 0x58) = x0; I32(tv, 0x5c) = y0; I32(tv, 0x60) = x1; I32(tv, 0x64) = y1;
  ORIG(0x00423fc0, s32(__thiscall *)(u8 *, u8 *, const s32 *))(PTR(tv, 0x4c), tv, xy);
  I32(tv, 0x68) = xy[0]; I32(tv, 0x6c) = xy[1];
}
/* 004241c0: the loaded cells and the view square on the debug surface */
void __fastcall TerrainView_DrawDebugMap(u8 *tv) {
  u8 *P32 *row = (u8 *P32 *)PTR(PTR(tv, 0x4c), 0xc) + (I32(tv, 0x50) * I32(tv, 0x5c) + I32(tv, 0x58));
  for (s32 y = I32(tv, 0x5c); I32(tv, 0x64) >= y; y++, row += I32(tv, 0x50)) {
    u8 *P32 *p = row;
    for (s32 x = I32(tv, 0x58); I32(tv, 0x60) >= x; x++, p++)
      if (*p) ORIG(0x00426c70, void(__thiscall *)(u8 *, u8 *, s32, s32))(*p, PTR(tv, 0x4c), (x - I32(tv, 0x58)) * I32(tv, 0x54) + 0x32, (y - I32(tv, 0x5c)) * I32(tv, 0x54) + 5);
  }
  s32 bs = I32(tv, 0x54);
  s32 x0 = I32(tv, 0x68) - I32(tv, 0x58) * bs + 0x32, y0 = I32(tv, 0x6c) - I32(tv, 0x5c) * bs + 5;
  s32 x1 = I32(tv, 0x14) + x0 - 1, y1 = I32(tv, 0x14) + y0 - 1;
  DrawLine(g_DebugSurface, x0, y0, x1, y0, 0, 0xf);
  DrawLine(g_DebugSurface, x1, y0, x1, y1, 0, 0xf);
  DrawLine(g_DebugSurface, x1, y1, x0, y1, 0, 0xf);
  DrawLine(g_DebugSurface, x0, y0, x0, y1, 0, 0xf);
}
/* 00426ba0: a cell's elevation samples (6 bytes: s16 height, u8 light,
   u8 colour range) from pak entry idx, their colours, extremes and mean */
void __thiscall TerrainCell_Load(u8 *c, u8 *pak, s32 idx, s32 stamp) {
  ORIG(0x004846c0, s32(__thiscall *)(void *, s32))(pak, idx);
  u32 n = (u32)I32(pak, 0x9c);
  PTR(c, 8) = Mem_Alloc(n);
  ORIG(0x004844f0, s32(__thiscall *)(void *, s32, void *))(pak, idx, PTR(c, 8));
  I32(c, 0x14) = 0;
  I32(c, 0x10) = 0x7fff;
  s32 sum = 0;
  u8 *col = Mem_Alloc(n);
  PTR(c, 0xc) = col;
  u8 *h = PTR(c, 8);
  s32 cnt = (s32)(n / 6);
  for (s32 k = cnt; k > 0; k--, h += 6) {
    s32 v = *(s16 *)h;
    if (I32(c, 0x14) < v) I32(c, 0x14) = v;
    if (I32(c, 0x10) > v) I32(c, 0x10) = v;
    sum += v;
    *col++ = (u8)ORIG(0x00488df0, s32(__thiscall *)(void *, s32, s32, s32, s32))((void *)0x004b3648, h[3], (u16)h[2], 0, 0);
  }
  I32(c, 0x18) = sum / cnt;
  I32(c, 4) = stamp;
}
/* 00423f90: free a cell's samples and colours */
void __fastcall TerrainCell_Free(u8 *c) {
  Mem_Free(PTR(c, 0xc)); PTR(c, 0xc) = 0;
  Mem_Free(PTR(c, 8)); PTR(c, 8) = 0;
}

/* ---- cell debug map, block load, viewer, terrain ---- */
#define g_Camera GLOBAL(0x004b35b0, s32)
#define g_HazeFar GLOBAL(0x004b36b0, s32)
#define VCALL(o, i, flags) ((u32(__thiscall *)(u8 *, u32))(*(void *P32 *P32 *)(o))[i])(o, flags)

/* 00426c70: a cell's colours blitted to the debug surface at x / y
   (clipped to 50 / 5 and the surface; the clipped source offset steps rows
   by step - 1, as in the original), outlined when 004a4934 is set */
void __thiscall TerrainCell_DrawDebugMap(u8 *c, u8 *blk, s32 x, s32 y) {
  s32 sm1 = I32(blk, 0xc0) - 1;
  s32 xr = x + sm1, yb = y + sm1;
  s32 cl = 0x32 - x; if (!(cl > 0)) cl = 0;
  s32 ct = 5 - y; if (!(ct > 0)) ct = 0;
  if (xr < 0x32 || yb < 5) return;
  s32 W = I32(g_DebugSurface, 0xc);
  if (x > W) return;
  s32 H = I32(g_DebugSurface, 0x10);
  if (y > H) return;
  if (!(x > 0x32)) x = 0x32;
  if (!(y > 5)) y = 5;
  if (!(xr < W)) xr = W;
  if (!(yb < H)) yb = H;
  s32 h = yb - y + 1, w = xr - x + 1;
  u8 *src = ct * sm1 + PTR(c, 0xc) + cl;
  s32 stride = sm1 + 1;
  for (s32 r = 0; r < h; r++, src += stride) {
    u8 *S2 = GLOBAL(0x0049f980, u8 *P32);
    u8 *dst = PTR(S2, 0) + (I32(S2, 4) + 1) * (r + y) + x;
    for (s32 k = 0; k < w; k++) dst[k] = src[k];
  }
  if (!GLOBAL(0x004a4934, u8)) return;
  DrawLine(g_DebugSurface, x, y, xr, y, 0, 0xf);
  DrawLine(g_DebugSurface, xr, y, xr, yb, 0, 0xf);
  DrawLine(g_DebugSurface, x, yb, xr, yb, 0, 0xf);
  DrawLine(g_DebugSurface, x, y, x, yb, 0, 0xf);
}
static void str_cat(char *d, const char *a) { while (*d) d++; while ((*d++ = *a++) != 0) {} }
/* 00426e10: one 0x2e-byte block record (s16 view grid, s16 cell size, near,
   far, s16 cells per side, s16 step, +0x10, cell pak name +0x14, height
   file name +0x21; both beside the terrain file): the cell pak opened and
   the coarse heights read */
void __thiscall TerrainBlock_Load(u8 *blk, u8 *terrain, u8 *iff) {
  if (U8(blk, 4)) return;
  u8 rec[0x2e];
  char path[0x50], path2[0x50];
  u8 f[0x200];
  ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, u32))(iff, rec, 0x2e);
  ORIG(0x00492430, void(__cdecl *)(const void *, char *, char *, char *, char *))(iff, 0, path, 0, 0);
  str_cat(path, (const char *)rec + 0x14);
  ORIG(0x0041f250, void(__thiscall *)(u8 *, u8 *, s32, const char *))(blk, terrain, *(s16 *)(rec + 0xc), path);
  s32 st = *(s16 *)(rec + 0xe);
  I32(blk, 0xc0) = st;
  I32(blk, 0xbc) = *(s32 *)(rec + 0x10);
  I32(blk, 0xc4) = I32(blk, 0x10) * st;
  PTR(blk, 0xc8) = Mem_Alloc((u32)I32(blk, 0x14) * 2);
  if (!PTR(blk, 0xc8)) Fatal((const void *)0x004a2dbc);
  ORIG(0x00492430, void(__cdecl *)(const void *, char *, char *, char *, char *))(iff, 0, path2, 0, 0);
  str_cat(path2, (const char *)rec + 0x21);
  for (int i = 0; i < 0x200; i++) f[i] = 0;
  ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))(f, path2, 1, 1, 0);
  ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, u32))(f, PTR(blk, 0xc8), (u32)I32(blk, 0x14) * 2);
  ORIG(0x00483b10, void(__fastcall *)(u8 *))(f);
  I32(blk, 0xcc) = *(s16 *)(rec + 0);
  I32(blk, 0xd0) = *(s16 *)(rec + 2);
  I32(blk, 0xd8) = *(s32 *)(rec + 4);
  I32(blk, 0xd4) = *(s32 *)(rec + 8);
  ORIG(0x00484090, void(__fastcall *)(u8 *))(f);
}
/* 00426fe0 */
void __fastcall TerrainBlock_dtor(u8 *blk) {
  I32(blk, 0) = 0x0049c07c;
  Mem_Free(PTR(blk, 0xc8));
  ORIG(0x0041f2d0, void(__fastcall *)(u8 *))(blk);
}
/* 00437430 */
u8 *__fastcall TerrainBlock_ctor(u8 *blk) {
  ORIG(0x0041f210, void(__fastcall *)(u8 *))(blk);
  I32(blk, 0) = 0x0049c07c;
  PTR(blk, 0xc8) = 0;
  return blk;
}
/* 00437450: scalar / vector deleting dtor */
u8 *__thiscall TerrainBlock_DeletingDtor(u8 *blk, u32 flags) {
  if (flags & 2) {
    u8 *base = blk - 4;
    s32 n = I32(base, 0);
    u8 *p = blk + n * 0xdc;
    for (s32 k = n - 1; k >= 0; k--) { p -= 0xdc; ORIG(0x00426fe0, void(__fastcall *)(u8 *))(p); }
    op_delete(base);
    return blk;
  }
  ORIG(0x00426fe0, void(__fastcall *)(u8 *))(blk);
  if (flags & 1) op_delete(blk);
  return blk;
}
/* 00437180 */
void __thiscall TerrainViewer_Init(u8 *vw, u8 *ter) {
  PTR(vw, 4) = 0; I32(vw, 8) = 0; U8(vw, 0xe1) = 0;
  PTR(vw, 4) = ter;
  I32(vw, 0x10) = I32(ter, 0xdc);
  u8 *b = PTR(ter, 0xe0);
  PTR(vw, 0x94) = b;
  ORIG(0x00427010, void(__thiscall *)(u8 *, u8 *, u8 *))(vw + 0x14, ter, b);
  I32(vw, 0xc8) = 0; I32(vw, 0xd8) = 0; I32(vw, 0xdc) = 5; I32(vw, 0xcc) = 5;
  ORIG(0x00449080, void(__thiscall *)(u8 *, u8 *))(vw + 0x98, ter + 0xe4);
}
/* 004371f0 */
void __fastcall TerrainViewer_dtor(u8 *vw) {
  I32(vw, 0) = 0x0049c900;
  ORIG(0x004490c0, void(__fastcall *)(u8 *))(vw + 0x98);
  ORIG(0x004256f0, void(__fastcall *)(u8 *))(vw + 0x14);
}
/* 00437210 */
u8 *__thiscall TerrainViewer_DeletingDtor(u8 *vw, u32 flags) {
  ORIG(0x004371f0, void(__fastcall *)(u8 *))(vw);
  if (flags & 1) op_delete(vw);
  return vw;
}
/* 00437540: a viewer, if the terrain loaded */
u8 *__fastcall TerrainViewer_Create(u8 *ter) {
  if (!U8(ter, 0x20)) return 0;
  u8 *v = op_new(0xe4);
  if (!v) return 0;
  U8(v, 0x14) = 0;
  static const u8 z[] = {0x44, 0x38, 0x28, 0x50, 0x4c, 0x48, 0x3c, 0x58, 0x6c, 0x70, 0x74, 0x78, 0x7c, 0x80, 0x60};
  for (u32 i = 0; i < sizeof z; i++) I32(v, z[i]) = 0;
  U8(v, 0x98) = 0;
  I32(v, 0) = 0x0049c900;
  ORIG(0x00437180, void(__thiscall *)(u8 *, u8 *))(v, ter);
  return v;
}
/* 0045bd10: the first block reaching the haze distance, then cells, grid
   and objects */
void __fastcall TerrainViewer_Prepare(u8 *vw) {
  u8 *ter = PTR(vw, 4);
  if (!ter) return;
  I32(vw, 8) = g_Camera;
  s32 n = I32(vw, 0x10);
  I32(vw, 0xc) = g_TerrainStamp;
  u8 *b = PTR(ter, 0xe0);
  for (s32 i = 0; i < n; i++, b += 0xdc) {
    if (!(I32(b, 0xd4) >= g_HazeFar)) continue;
    if (PTR(vw, 0x94) != b) {
      PTR(vw, 0x94) = b;
      ORIG(0x00427060, void(__thiscall *)(u8 *, u8 *))(vw + 0x14, b);
      I32(vw, 0xdc) = 0; I32(vw, 0xcc) = 0;
    }
    break;
  }
  ORIG(0x004242d0, void(__fastcall *)(u8 *))(vw + 0x14);
  ORIG(0x004245b0, void(__fastcall *)(u8 *))(vw + 0x14);
  ORIG(0x004490d0, void(__fastcall *)(u8 *))(vw + 0x98);
}
/* 0045bda0 */
void __fastcall TerrainViewer_DrawDebugMap(u8 *vw) {
  if (U8(vw, 0xe1)) ORIG(0x004241c0, void(__fastcall *)(u8 *))(vw + 0x14);
}
/* 0045bdc0: next stamp, expire old cells, animate textures, drop viewers
   unused for over 8 stamps; al = 1 (the rest of eax as the original
   leaves it) */
u32 __fastcall Terrain_Update(u8 *t) {
  g_TerrainStamp++;
  ORIG(0x0041f1b0, void(__thiscall *)(void *, s32))((void *)0x004ab108, g_TerrainStamp);
  u32 e = ORIG(0x00487a20, u32(__fastcall *)(void *))((void *)0x004b17f0);
  u8 *P32 *vs = (u8 *P32 *)(t + 0xcc);
  for (s32 i = 0; I32(t, 0xc8) > i; i++) {
    u8 *v = vs[i];
    if (!I32(v, 8)) continue;
    e = (u32)(g_TerrainStamp - I32(v, 0xc));
    if (!((s32)e > 8)) continue;
    if (v) e = VCALL(v, 0, 1);
    s32 k = i + 1;
    for (; I32(t, 0xc8) > k; k++) vs[k - 1] = vs[k];
    e = (u32)k;
    I32(t, 0xc8)--;
  }
  ORIG(0x0045bfd0, void(__fastcall *)(u8 *))(t);
  return (e & ~0xffu) | 1;
}
/* 0045be60: prepare the viewer of this camera, else a free one, else a
   new one (up to 4) */
void __fastcall Terrain_Draw(u8 *t) {
  s32 n = I32(t, 0xc8);
  u8 *P32 *vs = (u8 *P32 *)(t + 0xcc);
  void(__fastcall *prep)(u8 *) = ORIG(0x0045bd10, void(__fastcall *)(u8 *));
  for (s32 i = 0; i < n; i++) if (I32(vs[i], 8) == g_Camera) { prep(vs[i]); return; }
  for (s32 i = 0; i < n; i++) if (I32(vs[i], 8) == 0) { prep(vs[i]); return; }
  if (n < 4) {
    vs[n] = ORIG(0x00437540, u8 *(__fastcall *)(u8 *))(t);
    prep(vs[I32(t, 0xc8)]);
    I32(t, 0xc8)++;
  }
}
/* 0045bf10: height (and normal) at a point: a viewer's detailed grid if
   detail is asked and one covers it, else the coarse block */
s32 *__thiscall Terrain_HeightAt(u8 *t, s32 *out, s32 *xyz, s32 *normal, u32 detail) {
  ORIG(0x0046de80, s32(__thiscall *)(s32 *, s32, s32, s32))(normal, 0, 0, 1);
  u32 h = ORIG(0x00424130, u32(__thiscall *)(u8 *, const s32 *))(PTR(t, 0xe0), xyz);
  u8 *P32 *vs = (u8 *P32 *)(t + 0xcc);
  U8(t, 0x1cc) = 0;
  for (s32 i = 0; I32(t, 0xc8) > i; i++) {
    u8 *v = vs[i];
    if ((u8)ORIG(0x004245c0, u32(__thiscall *)(u8 *, s32 *))(v + 0x14, xyz) && (u8)detail) {
      U8(t, 0x1cc) = 1;
      ORIG(0x00454f60, void(__thiscall *)(u8 *, s32 *, s32, s32, s32, s32 *))(v + 0x14, out, xyz[0], xyz[1], xyz[2], normal);
      return out;
    }
  }
  *out = (s32)(h << 8);
  return out;
}
/* 0045bfe0 */
void __fastcall Terrain_DrawDebugMaps(u8 *t) {
  u8 *P32 *vs = (u8 *P32 *)(t + 0xcc);
  for (s32 i = 0; I32(t, 0xc8) > i; i++) if (I32(vs[i], 8) == g_Camera) ORIG(0x0045bda0, void(__fastcall *)(u8 *))(vs[i]);
}
/* 00437230: TERRAIN\name.IFF: FORM TERA (VERS, INFO, FORM BLOX: LEVL block
   records, the objects map), then the textures */
void __thiscall Terrain_Load(u8 *t, const char *name) {
  char path[0x50];
  U8(t, 0x20) = 0;
  I32(t, 0xc8) = 0;
  ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))((char *)t + 0x1b4, name, 8);
  U8(t, 0x1bc) = 0;
  u8 *iff = t + 0x24;
  ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))(path, (const char *)0x004aa3a0, name, (const char *)0x0049fb18);
  ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))(iff, path, 1, 1, 0);
  s32(__thiscall *findform)(u8 *, u32, u32) = ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32));
  s32(__thiscall *findchunk)(u8 *, u32, u32) = ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32));
  if (!findform(iff, 0x41524554, 0)) return;
  U8(t, 0x20) = 1;
  ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))((char *)t + 4, (const char *)0x004a3968, 8);
  U8(t, 0xc) = 0;
  if (!findchunk(iff, 0x53524556, 0)) Fatal((const void *)0x004a3944);
  else ORIG(0x00483e50, u32(__fastcall *)(u8 *))(iff);
  if (findchunk(iff, 0x4f464e49, 0)) {
    GLOBAL(0x004b0954, u32) = (u32)(u16)ORIG(0x00483e50, u32(__fastcall *)(u8 *))(iff) << 8;
    I32(t, 0x1c4) = ORIG(0x00483e70, s32(__fastcall *)(u8 *))(iff);
  }
  if (findform(iff, 0x584f4c42, 0)) {
    if (findchunk(iff, 0x56454c45, 0)) {
      u32 n = (u32)I32(t, 0xb4) / 0x2e;
      I32(t, 0xdc) = (s32)n;
      u8 *m = op_new(n * 0xdc + 4);
      if (m) {
        I32(m, 0) = (s32)n;
        u8 *b = m + 4;
        for (s32 k = (s32)n - 1; k >= 0; k--, b += 0xdc) ORIG(0x00437430, u8 *(__fastcall *)(u8 *))(b);
        PTR(t, 0xe0) = m + 4;
      } else PTR(t, 0xe0) = 0;
      u8 *b = PTR(t, 0xe0);
      for (s32 i = 0; I32(t, 0xdc) > i; i++, b += 0xdc) ORIG(0x00426e10, void(__thiscall *)(u8 *, u8 *, u8 *))(b, t, iff);
      b = PTR(t, 0xe0);
      I32(t, 0x1c8) = 0;
      for (s32 c = I32(t, 0xdc); c > 0; c--, b += 0xdc) if (I32(t, 0x1c8) < I32(b, 0xcc)) I32(t, 0x1c8) = I32(b, 0xcc);
    }
    ORIG(0x00448ee0, void(__thiscall *)(u8 *, u8 *, u8 *))(t + 0xe4, t, iff);
    ORIG(0x00483950, s32(__fastcall *)(u8 *))(iff);
  }
  ORIG(0x00425340, void(__thiscall *)(void *, u8 *))((void *)0x004b17f0, iff);
}
/* 004374c0 */
void __fastcall Terrain_dtor(u8 *t) {
  I32(t, 0) = 0x0049bd40;
  u8 *P32 *vs = (u8 *P32 *)(t + 0xcc);
  for (s32 i = 0; I32(t, 0xc8) > i; i++) if (vs[i]) VCALL(vs[i], 0, 1);
  ORIG(0x00487970, void(__fastcall *)(void *))((void *)0x004b17f0);
  if (PTR(t, 0xe0)) VCALL(PTR(t, 0xe0), 0, 3);
  PTR(t, 0xe0) = 0;
  ORIG(0x00449010, void(__fastcall *)(u8 *))(t + 0xe4);
  ORIG(0x00484090, void(__fastcall *)(u8 *))(t + 0x24);
  ORIG(0x00486f70, void(__fastcall *)(u8 *))(t);
}
/* 00420790 / 00420750 */
u8 *__thiscall Terrain_DeletingDtor(u8 *t, u32 flags) { ORIG(0x004374c0, void(__fastcall *)(u8 *))(t); if (flags & 1) op_delete(t); return t; }
u8 *__thiscall TerrainMapBlock_DeletingDtor(u8 *m, u32 flags) { ORIG(0x00449010, void(__fastcall *)(u8 *))(m); if (flags & 1) op_delete(m); return m; }
static void terrain_ab(u8 *t, const char *nm, u32 seed);
/* 00420670: the mission's TERA chunk: a new terrain unless it names the
   one at 004a2720 (then 004a2708 stays); registered as an object */
void __cdecl World_ReadTerrain(u8 *iff) {
  if (!ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))(iff, 0x41524554, 0)) { GLOBAL(0x004a2708, u8 *P32) = 0; return; }
  s32 nm[2];
  ORIG(0x00489900, void(__thiscall *)(s32 *, u8 *))(nm, iff);
  if (GLOBAL(0x004a2720, s32) == nm[0] && GLOBAL(0x004a2724, s32) == nm[1]) return;
  u8 *t = op_new(0x1d0);
  if (!t) GLOBAL(0x004a2708, u8 *P32) = 0;
  else {
    ORIG(0x00486f10, void(__fastcall *)(u8 *))(t);
    ORIG(0x004834e0, void(__fastcall *)(u8 *))(t + 0x24);
    ORIG(0x0041f210, void(__fastcall *)(u8 *))(t + 0xe4);
    I32(t, 0xe4) = 0x0049bd38;
    I32(t, 0x1b4) = 0; I32(t, 0x1b8) = 0; U8(t, 0x1bc) = 0;
    I32(t, 0) = 0x0049bd40;
    static int ab = -1;
    if (ab < 0) { char e[8]; ab = GetEnvironmentVariableA("WC3PORT_TERRAIN_AB", e, sizeof e) > 0 && e[0] != '0'; }
    u32 seed = GLOBAL(0x004a834c, u32);
    ORIG(0x00437230, void(__thiscall *)(u8 *, const char *))(t, (const char *)nm);
#ifndef PORT_NO_TESTS
    if (ab) terrain_ab(t, (const char *)nm, seed);   /* (a DLL check against the original) */
#else
    (void)seed;
#endif
    GLOBAL(0x004a2708, u8 *P32) = t;
  }
  ORIG(0x004867b0, void(__thiscall *)(void *, u8 *))((void *)0x004b2540, GLOBAL(0x004a2708, u8 *P32));
}

/* ---- terrain objects (ground objects by map cell) ----
   TerrainMapBlock (Terrain +0xe4): MapBlock + cell size +0xc4, view range
   +0xc8, +0xcc, extent +0xbc, half extent +0xc0. The destroyed-object bits
   per cell live at 004a3fd0. ObjectCell (0x18): vt 0049ce30, +4 stamp,
   +8 count, +0xc bucket, +0x10 u16 index, +0x14 objects. */
#define g_ObjDead GLOBAL(0x004a3fd0, u32 *P32)

/* 00448ee0: the objects map record (s16 cells per side, cell size, view
   range, +0xa, file name) */
void __thiscall TerrainObjects_Load(u8 *m, u8 *terrain, u8 *iff) {
  if (U8(m, 4)) return;
  if (!ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))(iff, GLOBAL(0x004a3fe8, u32), 0)) return;
  u8 rec[0x1c];
  char drive[4], dir[0x100], fname[0x100], ext[0x100], path[0x50];
  ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, u32))(iff, rec, 0x1b);
  ORIG(0x00492430, void(__cdecl *)(const void *, char *, char *, char *, char *))(rec + 0xe, drive, dir, fname, ext);
  ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))(path, (const char *)0x004aa3a0, fname, ext);
  ORIG(0x0041f250, void(__thiscall *)(u8 *, u8 *, s32, const char *))(m, terrain, *(s16 *)rec, path);
  s32 cs = *(s32 *)(rec + 2), g = I32(m, 0x10);
  I32(m, 0xc4) = cs;
  I32(m, 0xc8) = *(s32 *)(rec + 6);
  I32(m, 0xcc) = *(s32 *)(rec + 0xa);
  s32 e = cs * g;
  I32(m, 0xbc) = e;
  I32(m, 0xc0) = e >> 1;
  if (g_ObjDead) return;
  g_ObjDead = (u32 *)Mem_Alloc((u32)(g * g) << 2);
  for (s32 i = 0; I32(m, 0x10) * I32(m, 0x10) > i; i++) g_ObjDead[i] = 0;
}
/* 00449010 */
void __fastcall TerrainMapBlock_dtor(u8 *m) {
  I32(m, 0) = 0x0049bd38;
  Mem_Free(g_ObjDead);
  g_ObjDead = 0;
  ORIG(0x0041f2d0, void(__fastcall *)(u8 *))(m);
}
/* 00449080 */
void __thiscall TerrainObjectsView_Attach(u8 *ov, u8 *m) {
  if (!U8(m, 4)) return;
  PTR(ov, 4) = m;
  I32(ov, 8) = I32(m, 0x10);
  I32(ov, 0xc) = I32(m, 0xc4);
  I32(ov, 0x18) = I32(m, 0xcc);
  s32 r = I32(m, 0xc8);
  I32(ov, 0x10) = r;
  U8(ov, 0) = 1;
  I32(ov, 0x14) = r >> 1;
}
/* 004490d0: load (or stamp) the object cells around the viewer and draw
   them, timed into 004a3fd8 / 004a3fe0 */
void __fastcall TerrainObjects_UpdateCells(u8 *ov) {
  if (!U8(ov, 0)) return;
  s32 hr = I32(ov, 0x14) << 8;
  s32 minx = VIEW_POS[0] - hr, maxy = VIEW_POS[1] + hr;
  I32(ov, 0x1c) = minx; I32(ov, 0x20) = maxy;
  s32 r = I32(ov, 0x10) << 8;
  s32 maxx = minx + r, miny = maxy - r;
  I32(ov, 0x24) = maxx; I32(ov, 0x28) = miny;
  s32 stamp = g_TerrainStamp;
  s32 he = I32(PTR(ov, 4), 0xc0) << 8, cs8 = I32(ov, 0xc) << 8;
  s32 fx0 = FixedDiv_(minx + he, cs8);
  s32 fy0 = FixedDiv_(he - maxy, cs8);
  s32 cs8b = I32(ov, 0xc) << 8;
  s32 fx1 = FixedDiv_(maxx + he, cs8b) >> 8;
  s32 fy1 = FixedDiv_(he - miny, cs8b) >> 8;
  fx0 >>= 8; fy0 >>= 8;
  u64 tm = ORIG(0x0041f520, u64(__cdecl *)(void))();
  GLOBAL(0x004a3fd8, u32) = (u32)tm; GLOBAL(0x004a3fdc, u32) = (u32)(tm >> 32);
  for (s32 y = fy0; fy1 >= y; y++) for (s32 x = fx0; fx1 >= x; x++) {
    s32 xc = x < 0 ? 0 : x >= I32(ov, 8) ? I32(ov, 8) - 1 : x;
    s32 yc = y < 0 ? 0 : y >= I32(ov, 8) ? I32(ov, 8) - 1 : y;
    u8 *P32 *P32 slot = (u8 *P32 *)PTR(PTR(ov, 4), 0xc) + (I32(ov, 8) * yc + xc);
    if (*slot) I32(*slot, 4) = stamp;
    else {
      u8 *c = op_new(0x18);
      if (c) {
        s32 idx = I32(ov, 8) * yc + xc;
        I32(c, 0) = 0x0049ce30;
        ORIG(0x00449350, void(__thiscall *)(u8 *, u8 *, s32, s32))(c, PTR(ov, 4) + 0x18, idx, stamp);
        *slot = c;
      } else *slot = 0;
      ORIG(0x0041f0f0, void(__thiscall *)(void *, u8 *P32 *))((void *)0x004ab108, slot);
    }
    ORIG(0x00449650, void(__fastcall *)(u8 *))(*slot);
  }
  tm = ORIG(0x0041f520, u64(__cdecl *)(void))();
  GLOBAL(0x004a3fe0, u32) = (u32)tm; GLOBAL(0x004a3fe4, u32) = (u32)(tm >> 32);
}
/* 00449350: a cell's ground objects (pak entry idx: u16 count, then 0x46-
   byte records: name, name if destroyed +0xd, position +0x16, orientation
   rows +0x22 / +0x2e / +0x3a) spawned into a bucket TERRnnnn; the third
   argument is not used */
void __thiscall ObjectCell_Load(u8 *c, u8 *pak, s32 idx, s32 unused) {
  (void)unused;
  S16(c, 0x10) = (s16)idx;
  I32(c, 0xc) = 0; I32(c, 0x14) = 0; I32(c, 8) = 0;
  ORIG(0x004846c0, s32(__thiscall *)(void *, s32))(pak, idx);
  if (!(I32(pak, 0x9c) > 0)) { I32(c, 8) = 0; I32(c, 0xc) = 0; return; }
  char nm[0x40];
  ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))(nm, (const char *)0x004a3ff8, idx);
  u8 *b = op_new(0x18);
  if (b) {
    I32(b, 0) = 0; I32(b, 4) = 0; U8(b, 8) = 0;
    ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))((char *)b, nm, 8);
    U8(b, 8) = 0;
    I32(b, 0xc) = 0; I32(b, 0x14) = 0; I32(b, 0x10) = 0;
    PTR(c, 0xc) = b;
  } else PTR(c, 0xc) = 0;
  s32 save = I32(pak, 0x60);
  I32(pak, 0x60) = I32(pak, 0x94);
  s32 n = (u16)ORIG(0x00483e50, u32(__fastcall *)(u8 *))(pak);
  I32(c, 8) = n;
  if (GLOBAL(0x004a8010, u8) && n > 3) I32(c, 8) = 3;
  else if (GLOBAL(0x004a8008, u8) && I32(c, 8) > 5) I32(c, 8) = 5;
  u8 *P32 *arr = (u8 *P32 *)op_new((u32)I32(c, 8) << 2);
  PTR(c, 0x14) = (u8 *)arr;
  u32 bit = 1, dead = g_ObjDead[idx];
  for (s32 i = 0; I32(c, 8) > i; i++, bit <<= 1) {
    u8 rec[0x46];
    ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, u32))(pak, rec, 0x46);
    int d = (dead & bit) != 0;
    u8 *o = ORIG(0x00434ec0, u8 *(__cdecl *)(const void *))(d ? rec + 0xd : rec);
    if (o) {
      if (!d) {
        u8 *q = PTR(o, 0x94);
        if (q) { const char *g = (const char *)0x004a3ff0; char *dst = (char *)q + 0x5c7; while ((*dst++ = *g++) != 0) {} }
        I32(o, 0xd4) = 0x45;
      }
      void(__thiscall *set)(u8 *, s32, s32, s32) = ORIG(0x0046deb0, void(__thiscall *)(u8 *, s32, s32, s32));
      for (int k = 0; k < 4; k++) set(o + 0x28 + 0xc * k, *(s32 *)(rec + 0x16 + 0xc * k), *(s32 *)(rec + 0x1a + 0xc * k), *(s32 *)(rec + 0x1e + 0xc * k));
      I32(o, 0x70) = -1;
      U8(o, 0x1c) &= 0xf7;
      ORIG(0x00486b30, void(__thiscall *)(u8 *, u8 *))(PTR(c, 0xc), o);
    }
    *arr++ = o;
  }
  I32(pak, 0x60) = save;
  ORIG(0x00486870, void(__thiscall *)(void *, u8 *))((void *)0x004b2540, PTR(c, 0xc));
}
/* 00449600 */
void __fastcall TerrainObjects_Clear(u8 *c) {
  ORIG(0x004868f0, void(__thiscall *)(void *, u8 *))((void *)0x004b2540, PTR(c, 0xc));
  u8 *b = PTR(c, 0xc);
  if (b) { ORIG(0x00486b20, void(__fastcall *)(u8 *))(b); op_delete(b); }
  PTR(c, 0xc) = 0;
  op_delete(PTR(c, 0x14));
  PTR(c, 0x14) = 0;
}
/* 00449330 / 00449310 */
void __fastcall TerrainObjects_dtor(u8 *c) {
  I32(c, 0) = 0x0049ce30;
  ORIG(0x00449600, void(__fastcall *)(u8 *))(c);
  I32(c, 0) = 0x0049be08;
}
u8 *__thiscall TerrainObjects_DeletingDtor(u8 *c, u32 flags) { ORIG(0x00449330, void(__fastcall *)(u8 *))(c); if (flags & 1) op_delete(c); return c; }
/* 00449650 */
void __fastcall TerrainObjects_Draw(u8 *c) { if (I32(c, 8)) ORIG(0x00486c70, void(__fastcall *)(u8 *))(PTR(c, 0xc)); }
/* 00449670: mark obj destroyed in its cell's bits (al = found); with no
   objects the original leaves eax as it came, here 0 */
u32 __thiscall ObjectCell_MarkDestroyed(u8 *c, u8 *obj) {
  s32 n = I32(c, 8);
  if (!n) return 0;
  u32 bit = 1;
  u8 *P32 *p = (u8 *P32 *)PTR(c, 0x14);
  if (!(n > 0)) return (u32)p & ~0xffu;
  for (s32 k = 0; k < n; k++, bit += bit, p++)
    if (*p == obj) { u32 *d = g_ObjDead; d[U16(c, 0x10)] |= bit; return ((u32)d & ~0xffu) | 1; }
  return (u32)p & ~0xffu;
}
/* 00449040: find the loaded object cell holding obj and mark it */
void __thiscall ObjectCells_MarkDestroyed(void *unused, u8 *obj) {
  (void)unused;
  u8 *node = 0;
  for (;;) {
    node = node ? PTR(node, 4) : GLOBAL(0x004ab10c, u8 *P32);
    if (!node) return;
    u8 *c = PTR(node, 8);
    if (((s32(__fastcall *)(u8 *))(*(void *P32 *P32 *)c)[2])(c) == 10 && (u8)ORIG(0x00449670, u32(__thiscall *)(u8 *, u8 *))(c, obj)) return;
  }
}

/* 00454f60: height and normal at x / y from the view's grid: the cell's
   triangle (upper right t + 1 when |dy| < |dx|, else t), its plane through
   the cell corner. When the triangle found does not start at the point's
   cell (the last grid column) the original reads stale stack for the
   corner height and edges; the port uses a flat plane at the vertex
   height there. Out of the grid: 0 (normal unchanged). */
void __thiscall TerrainView_HeightAt(u8 *tv, s32 *out, s32 x, s32 y, s32 z, s32 *normal) {
  (void)z;
  s32 cs = I32(tv, 0xc);
  s32 cx = ((x >> 8) / cs) << 8;
  if (x < 0) cx -= 0x100;
  cx *= cs;
  s32 cy = ((y >> 8) / cs) << 8;
  if (y > 0) cy += 0x100;
  cy *= cs;
  s32 cs8 = cs << 8;
  s32 fx = FixedDiv_(cx, cs8) >> 8;
  s32 fy = FixedDiv_(cy, cs8) >> 8;
  s32 idx = ((S16(tv, 0x42) - fy) * (I32(tv, 0x14) - 1) - S16(tv, 0x40) + fx) * 2;
  if (!(I32(tv, 0x2c) > idx)) { *out = 0; return; }
  u8 *t = PTR(tv, 0x34) + idx * 0x2c;
  s32 vi = (s32)(PTR(t, 8) - PTR(tv, 0x28)) >> 5;
  s32 vx = (S16(tv, 0x40) + vi % I32(tv, 0x14)) * I32(tv, 0xc) << 8;
  s32 vy = (S16(tv, 0x42) - vi / I32(tv, 0x14)) * I32(tv, 0xc) << 8;
  s32 h0 = (s32)((u32)*(u16 *)PTR(PTR(t, 8), 0x1c) << 8);
  s32 dx = x - cx; if (dx < 0) dx = -dx;
  s32 dyv = cy - y, dy;
  ORIG(0x004553a0, s32 *(__cdecl *)(s32 *, const s32 *))(&dy, &dyv);
  s32 P0z = h0, V1[3] = {0x100, 0, 0}, V2[3] = {0, 0x100, 0};
  if (cx == vx && cy == vy) {
    s32 c8 = I32(tv, 0xc) << 8, P1[3], P2[3];
    if (dy < dx) {
      u8 *t1 = t + 0x2c;
      P1[0] = vx + c8; P1[1] = vy; P1[2] = (s32)((u32)*(u16 *)PTR(PTR(t1, 0xc), 0x1c) << 8);
      P2[0] = vx + c8; P2[1] = vy - c8; P2[2] = (s32)((u32)*(u16 *)PTR(PTR(t1, 0x10), 0x1c) << 8);
      V1[0] = P1[0] - vx; V1[1] = 0; V1[2] = P1[2] - h0;
      V2[0] = P2[0] - vx; V2[1] = P2[1] - vy; V2[2] = P2[2] - h0;
    } else {
      P1[0] = vx + c8; P1[1] = vy - c8; P1[2] = (s32)((u32)*(u16 *)PTR(PTR(t, 0xc), 0x1c) << 8);
      P2[0] = vx; P2[1] = vy - c8; P2[2] = (s32)((u32)*(u16 *)PTR(PTR(t, 0x10), 0x1c) << 8);
      V1[0] = 0; V1[1] = P2[1] - vy; V1[2] = P2[2] - h0;
      V2[0] = P1[0] - vx; V2[1] = P1[1] - vy; V2[2] = P1[2] - h0;
    }
  }
  ORIG(0x0046dc20, s32 *(__fastcall *)(s32 *))(V1);
  ORIG(0x0046dc20, s32 *(__fastcall *)(s32 *))(V2);
  s32 tmp[3], N[3];
  s32 *c = ORIG(0x0046d5e0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))(tmp, V1, V2);
  N[0] = c[0]; N[1] = c[1]; N[2] = c[2];
  if (N[2] < 0) ORIG(0x0046dce0, s32 *(__fastcall *)(s32 *))(N);
  normal[0] = N[0]; normal[1] = N[1]; normal[2] = N[2];
  s32 a = FixedDiv_(N[0], N[2]);
  s32 b = FixedDiv_(N[1], N[2]);
  s32 m = FixedMul_(dx, a);
  m += FixedMul_(-dy, b);
  *out = -m + P0z;
}
/* 004874c0: an animation's frames from names fmt % i (a path given: the
   fatal message 004a7f44 for each frame), a random first frame */
void __thiscall AnimTex_LoadNames(u8 *a, const char *fmt, u32 count, const char *path) {
  s16 n = (s16)count;
  S16(a, 0x28) = n;
  u8 *m = op_new((u32)(n * 0x24 + 4));
  if (m) {
    I32(m, 0) = n;
    u8 *f = m + 4;
    for (s32 k = n - 1; k >= 0; k--, f += 0x24) ORIG(0x00487390, u8 *(__fastcall *)(u8 *))(f);
    PTR(a, 0x24) = m + 4;
  } else PTR(a, 0x24) = 0;
  if (!PTR(a, 0x24)) ORIG(0x004702b0, void(__cdecl *)(const void *, s32))((const void *)0x004a7f18, 1);
  u8 *f = PTR(a, 0x24);
  for (s32 i = 0; S16(a, 0x28) > i; i++, f += 0x24) {
    char nm[0x50];
    ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))(nm, fmt, i);
    if (path) Fatal((const void *)0x004a7f44);
    else ORIG(0x004870b0, u32(__thiscall *)(u8 *, const char *, const char *))(f, nm, 0);
  }
  U16(a, 0x2a) = (u16)ORIG(0x004873b0, u32(__cdecl *)(u32))((u32)(u16)S16(a, 0x28));
  ORIG(0x004876c0, void(__fastcall *)(u8 *))(a);
}
/* 00425340: FORM TXMS: INFO (u16 statics, u16 animations), MAPS records
   (s16 index, name, flags +0xb: 1 one bitmap; 0x80 | n an animation; else
   n bitmaps name%d from index) */
void __thiscall TerrainTextures_Load(u8 *ts, u8 *iff) {
  if (!ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))(iff, 0x534d5854, 0)) return;
  s32(__thiscall *findchunk)(u8 *, u32, u32) = ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32));
  u32(__fastcall *readu16)(u8 *) = ORIG(0x00483e50, u32(__fastcall *)(u8 *));
  void(__thiscall *pathb)(char *, const char *, const char *, const char *) = ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *));
  u32(__thiscall *bmload)(u8 *, const char *, const char *) = ORIG(0x004870b0, u32(__thiscall *)(u8 *, const char *, const char *));
  if (!findchunk(iff, 0x4f464e49, 0)) Fatal((const void *)0x004a2cb4);
  else { U16(ts, 0) = (u16)readu16(iff); U16(ts, 2) = (u16)readu16(iff); }
  ORIG(0x004877d0, void(__thiscall *)(u8 *, u32, u32))(ts, U16(ts, 0), U16(ts, 2));
  if (findchunk(iff, 0x5350414d, 0)) {
    s32 n = (s32)((u32)I32(iff, 0x90) / 0xc);
    if (PTR(ts, 8) && n > 0) for (; n; n--) {
      u8 rec[0xc];
      char path[0x50], nm[0x10];
      ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, u32))(iff, rec, 0xc);
      s32 ix = *(s16 *)rec;
      u8 fl = rec[0xb];
      if (fl == 1 && *(u16 *)rec != 0xff) {
        if ((s32)U16(ts, 0) > ix) {
          pathb(path, (const char *)0x004aa088, (const char *)rec + 2, (const char *)0x004a2cac);
          bmload(PTR(ts, 8) + ix * 0x24, (const char *)rec + 2, path);
        }
        continue;
      }
      u32 cnt = fl & 0x7f;
      if (fl & 0x80) {
        if ((s32)U16(ts, 2) > ix) {
          pathb(path, (const char *)0x004aa088, (const char *)rec + 2, (const char *)0x004a2cac);
          ORIG(0x004874c0, void(__thiscall *)(u8 *, const char *, u32, const char *))(PTR(ts, 0xc) + ix * 0xe0, (const char *)rec + 2, cnt, path);
        }
        continue;
      }
      for (s32 k = 1; k <= (s32)cnt; k++) {
        ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))(nm, (const char *)0x004a2ca4, rec + 2, k);
        if (!(ix + k - 1 < (s32)U16(ts, 0))) continue;
        pathb(path, (const char *)0x004aa088, nm, (const char *)0x004a2cac);
        bmload(PTR(ts, 8) + (ix + k) * 0x24 - 0x24, nm, path);
      }
    }
  }
  ORIG(0x00483950, s32(__fastcall *)(u8 *))(iff);
}

const Hook terrain_hooks[] = {
  {0x00454d30, (void *)Vec3_AddInPlace, "Vec3_AddInPlace"}, {0x00454d50, (void *)Vec3_Scale, "Vec3_Scale"},
  {0x004553a0, (void *)Fixed_Abs, "Fixed_Abs"}, {0x00454db0, (void *)TerrainView_ProjectVertex, "TerrainView_ProjectVertex"},
  {0x00453e70, (void *)TerrainView_AddSpanPoint, "TerrainView_AddSpanPoint"}, {0x00453ee0, (void *)TerrainView_ScanEdge, "TerrainView_ScanEdge"},
  {0x00454000, (void *)TerrainView_ComputeSpans, "TerrainView_ComputeSpans"}, {0x004543d0, (void *)TerrainView_Draw, "TerrainView_Draw"},
  {0x00425610, (void *)TerrainView_AllocArrays, "TerrainView_AllocArrays"}, {0x00425720, (void *)TerrainView_SetGridSize, "TerrainView_SetGridSize"},
  {0x00425560, (void *)TerrainView_Init, "TerrainView_Init"}, {0x00425680, (void *)TerrainView_Free, "TerrainView_Free"},
  {0x00425700, (void *)TerrainView_RequestGridSize, "TerrainView_RequestGridSize"}, {0x00427010, (void *)TerrainView_InitFromBlock, "TerrainView_InitFromBlock"},
  {0x00427060, (void *)TerrainView_SetBlock, "TerrainView_SetBlock"}, {0x004245c0, (void *)TerrainView_ContainsXY, "TerrainView_ContainsXY"},
  {0x00424130, (void *)TerrainBlock_SampleHeight, "TerrainBlock_SampleHeight"}, {0x00423fc0, (void *)TerrainBlock_FillHeightPtrs, "TerrainBlock_FillHeightPtrs"},
  {0x004242d0, (void *)TerrainView_UpdateCells, "TerrainView_UpdateCells"}, {0x004241c0, (void *)TerrainView_DrawDebugMap, "TerrainView_DrawDebugMap"},
  {0x00426ba0, (void *)TerrainCell_Load, "TerrainCell_Load"}, {0x00423f90, (void *)TerrainCell_Free, "TerrainCell_Free"},
  {0x00426c70, (void *)TerrainCell_DrawDebugMap, "TerrainCell_DrawDebugMap"}, {0x00426e10, (void *)TerrainBlock_Load, "TerrainBlock_Load"},
  {0x00426fe0, (void *)TerrainBlock_dtor, "TerrainBlock_dtor"}, {0x00437430, (void *)TerrainBlock_ctor, "TerrainBlock_ctor"},
  {0x00437450, (void *)TerrainBlock_DeletingDtor, "TerrainBlock_DeletingDtor"}, {0x00437180, (void *)TerrainViewer_Init, "TerrainViewer_Init"},
  {0x004371f0, (void *)TerrainViewer_dtor, "TerrainViewer_dtor"}, {0x00437210, (void *)TerrainViewer_DeletingDtor, "TerrainViewer_DeletingDtor"},
  {0x00437540, (void *)TerrainViewer_Create, "TerrainViewer_Create"}, {0x0045bd10, (void *)TerrainViewer_Prepare, "TerrainViewer_Prepare"},
  {0x0045bdc0, (void *)Terrain_Update, "Terrain_Update"}, {0x0045be60, (void *)Terrain_Draw, "Terrain_Draw"},
  {0x0045bf10, (void *)Terrain_HeightAt, "Terrain_HeightAt"}, {0x0045bfe0, (void *)Terrain_DrawDebugMaps, "Terrain_DrawDebugMaps"},
  {0x00437230, (void *)Terrain_Load, "Terrain_Load"}, {0x004374c0, (void *)Terrain_dtor, "Terrain_dtor"},
  {0x00420790, (void *)Terrain_DeletingDtor, "Terrain_DeletingDtor"}, {0x00420750, (void *)TerrainMapBlock_DeletingDtor, "TerrainMapBlock_DeletingDtor"},
  {0x00448ee0, (void *)TerrainObjects_Load, "TerrainObjects_Load"}, {0x00449010, (void *)TerrainMapBlock_dtor, "TerrainMapBlock_dtor"},
  {0x00449080, (void *)TerrainObjectsView_Attach, "TerrainObjectsView_Attach"}, {0x004490d0, (void *)TerrainObjects_UpdateCells, "TerrainObjects_UpdateCells"},
  {0x00449350, (void *)ObjectCell_Load, "ObjectCell_Load"}, {0x00449600, (void *)TerrainObjects_Clear, "TerrainObjects_Clear"},
  {0x00449330, (void *)TerrainObjects_dtor, "TerrainObjects_dtor"}, {0x00449310, (void *)TerrainObjects_DeletingDtor, "TerrainObjects_DeletingDtor"},
  {0x00449650, (void *)TerrainObjects_Draw, "TerrainObjects_Draw"}, {0x00449670, (void *)ObjectCell_MarkDestroyed, "ObjectCell_MarkDestroyed"},
  {0x00449040, (void *)ObjectCells_MarkDestroyed, "ObjectCells_MarkDestroyed"},
  {0x00454f60, (void *)TerrainView_HeightAt, "TerrainView_HeightAt"}, {0x004874c0, (void *)AnimTex_LoadNames, "AnimTex_LoadNames"},
  {0x00425340, (void *)TerrainTextures_Load, "TerrainTextures_Load"},
  {0x00420670, (void *)World_ReadTerrain, "World_ReadTerrain"}, {0x0045bda0, (void *)TerrainViewer_DrawDebugMap, "TerrainViewer_DrawDebugMap"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests ---- */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }

static int t_thelp(void) {
  int bad = 0;
  for (int it = 0; it < 20000; it++) {
    s32 a[3], b[3], a2[3], s = (s32)rng_next() >> fr(0, 24), r1[3], r2[3];
    for (int i = 0; i < 3; i++) { a[i] = a2[i] = (s32)rng_next(); b[i] = (s32)rng_next() >> fr(0, 24); }
    bad += Vec3_AddInPlace(a, b) != a || ORIG(0x454d30, s32 *(__thiscall *)(s32 *, const s32 *))(a2, b) != a2;
    for (int i = 0; i < 3; i++) bad += a[i] != a2[i];
    bad += Vec3_Scale(r1, b, s) != r1 || ORIG(0x454d50, s32 *(__cdecl *)(s32 *, const s32 *, s32))(r2, b, s) != r2;
    for (int i = 0; i < 3; i++) bad += r1[i] != r2[i];
    s32 x = fr(0, 9) ? (s32)rng_next() : (s32)0x80000000;
    bad += Fixed_Abs(r1, &x) != r1 || ORIG(0x4553a0, s32 *(__cdecl *)(s32 *, const s32 *))(r2, &x) != r2 || r1[0] != r2[0];
  }
  return bad;
}

/* view globals 0x4b3548..0x4b3594 */
static s32 g_svview[19];
static void view_save(void) { for (int i = 0; i < 19; i++) g_svview[i] = (&GLOBAL(0x004b3548, s32))[i]; }
static void view_restore(void) { for (int i = 0; i < 19; i++) (&GLOBAL(0x004b3548, s32))[i] = g_svview[i]; }
/* a rotation (yaw about z, then pitch about x, then roll about y) */
static void rand_view(void) {
  s32 y = fr(0, 0x168ff), p = fr(0, 3) ? fr(-0x5a00, 0x5a00) : fr(0, 0x168ff), r = fr(0, 2) ? 0 : fr(-0x2000, 0x2000);
  s32 cy = CosL(y), sy = SinL(y), cp = CosL(p), sp = SinL(p), cr = CosL(r), sr = SinL(r);
  s32 A[9] = {cy, -sy, 0, sy, cy, 0, 0, 0, 0x100}, B[9] = {0x100, 0, 0, 0, cp, -sp, 0, sp, cp}, C[9] = {cr, 0, sr, 0, 0x100, 0, -sr, 0, cr}, T[9], *M = VIEW_ORIENT;
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { s32 v = 0; for (int k = 0; k < 3; k++) v += FixedMul_(A[i * 3 + k], B[k * 3 + j]); T[i * 3 + j] = v; }
  for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) { s32 v = 0; for (int k = 0; k < 3; k++) v += FixedMul_(T[i * 3 + k], C[k * 3 + j]); M[i * 3 + j] = v; }
  VIEW_W = (s16)fr(64, 640); VIEW_H = (s16)fr(48, 480);
  VIEW_CX = (s16)(VIEW_W / 2 + fr(-4, 4)); VIEW_CY = (s16)(VIEW_H / 2 + fr(-4, 4));
  VIEW_SX = fr(0x4000, 0x20000); VIEW_SY = fr(0x4000, 0x20000);
  VIEW_NEAR = fr(0x1000, 0x40000); VIEW_FOV = fr(0x800, 0x4000);
  VIEW_POS[0] = fr(-0x100000, 0x100000); VIEW_POS[1] = fr(-0x100000, 0x100000); VIEW_POS[2] = fr(0, 3) ? fr(0x100, 0x100000) : fr(-0x1000, 0x1000);
}

#define GMAX 32
typedef struct { u8 tv[0x80]; s32 start[GMAX], len[GMAX]; u8 verts[GMAX * GMAX * 0x20]; u8 tris[2 * GMAX * GMAX * 0x2c]; } TSide;
static TSide g_ts[2], g_tprobe;
static void tcopy(TSide *d, const TSide *a) { const u32 *x = (const u32 *)a; u32 *y = (u32 *)d; for (u32 i = 0; i < sizeof *d / 4; i++) y[i] = x[i]; }
static u16 g_th[GMAX * GMAX];
static u16 *g_thp[GMAX * GMAX];
static s32 g_scanmax, g_scann;
static void __thiscall rec_scan(u8 *tv, s32 x0, s32 y0, s32 x1, s32 y1) {
  (void)tv; s32 c[4] = {x0, y0, x1, y1};
  for (int i = 0; i < 4; i++) { s32 v = c[i] < 0 ? -c[i] : c[i]; if (v > g_scanmax || v < 0) g_scanmax = v < 0 ? 0x7fffffff : v; }
  g_scann++;
}
static void rand_tv(u8 *tv, s32 g) {
  for (int i = 0; i < 0x80; i++) tv[i] = (u8)rng_next();
  I32(tv, 0x14) = g; I32(tv, 0x18) = g / 2 + fr(-1, 1);
  I32(tv, 0xc) = fr(0x10, 0x200);
  I32(tv, 8) = fr(0x4000, 0x20000); I32(tv, 4) = I32(tv, 8) + (fr(0, 3) ? fr(0, 0x2000000) : fr(-0x100, 0x100));
  S16(tv, 0x40) = (s16)fr(-20, 20); S16(tv, 0x42) = (s16)fr(-20, 20);
}
static void side_link(TSide *s) {
  I32(s->tv, 0x38) = (s32)s->start; I32(s->tv, 0x3c) = (s32)s->len;
  I32(s->tv, 0x28) = (s32)s->verts; I32(s->tv, 0x34) = (s32)s->tris; I32(s->tv, 0x20) = (s32)g_thp;
}
/* would the original's span edges stay small? (ScanEdge steps cell by cell) */
static int spans_sane(u8 *tv) {
  static u8 sv[5];
  g_scanmax = 0; g_scann = 0;
  port_redirect(0x453ee0, (void *)rec_scan, sv);
  ORIG(0x454000, void(__fastcall *)(u8 *))(tv);
  port_redirect(0x453ee0, 0, sv);
  return g_scann == 4 && g_scanmax <= 4096;
}

static int t_tspan(void) {
  int bad = 0, skipped = 0;
  for (int it = 0; it < 20000; it++) {   /* AddSpanPoint and ScanEdge */
    s32 g = fr(1, GMAX);
    rand_tv(g_ts[0].tv, g);
    for (int i = 0; i < GMAX; i++) { g_ts[0].start[i] = fr(-40, 40); g_ts[0].len[i] = fr(0, 2) ? 0 : fr(0, 40); }
    tcopy(&g_ts[1], &g_ts[0]);
    side_link(&g_ts[0]); side_link(&g_ts[1]);
    if (it & 1) {
      s32 x = fr(-50, 50), row = fr(-3, GMAX + 2);
      ORIG(0x453e70, void(__thiscall *)(u8 *, s32, s32))(g_ts[0].tv, x, row);
      TerrainView_AddSpanPoint(g_ts[1].tv, x, row);
    } else {
      s32 c[4]; for (int i = 0; i < 4; i++) c[i] = fr(-60, 90);
      if (fr(0, 4) == 0) c[2] = c[0];
      if (fr(0, 4) == 0) c[3] = c[1];
      ORIG(0x453ee0, void(__thiscall *)(u8 *, s32, s32, s32, s32))(g_ts[0].tv, c[0], c[1], c[2], c[3]);
      TerrainView_ScanEdge(g_ts[1].tv, c[0], c[1], c[2], c[3]);
    }
    for (int i = 0; i < GMAX; i++) bad += g_ts[0].start[i] != g_ts[1].start[i] || g_ts[0].len[i] != g_ts[1].len[i];
  }
  view_save();
  u32 branch[2] = {0, 0};
  for (int it = 0; it < 6000; it++) {   /* ComputeSpans */
    rand_view();
    s32 g = fr(2, GMAX);
    rand_tv(g_ts[0].tv, g);
    for (int i = 0; i < GMAX; i++) { g_ts[0].start[i] = (s32)rng_next(); g_ts[0].len[i] = (s32)rng_next(); }
    tcopy(&g_ts[1], &g_ts[0]);
    side_link(&g_ts[0]); side_link(&g_ts[1]);
    tcopy(&g_tprobe, &g_ts[0]);
    side_link(&g_tprobe);
    if (!spans_sane(g_tprobe.tv)) { skipped++; continue; }
    s32 pitch; ORIG(0x0046d7c0, void(__thiscall *)(s32 *, s32 *))(&VIEW_ORIENT[3], &pitch);
    branch[VIEW_FOV + pitch + 0x5a00 > 0xb400]++;
    ORIG(0x454000, void(__fastcall *)(u8 *))(g_ts[0].tv);
    TerrainView_ComputeSpans(g_ts[1].tv);
    int b = 0;
    for (int i = 0; i < GMAX; i++) b += g_ts[0].start[i] != g_ts[1].start[i] || g_ts[0].len[i] != g_ts[1].len[i];
    if (b && bad < 4) log_fmt("  spans step %d: %d rows differ\n", it, b);
    bad += b;
  }
  view_restore();
  log_fmt("  spans: fan %u, corners %u, skipped %d\n", branch[0], branch[1], skipped);
  return bad;
}

static int t_tproj(void) {
  int bad = 0;
  view_save();
  u8 sv_flat = g_FlatTerrain;
  static u8 tv[0x80], v[2][0x20];
  for (int it = 0; it < 30000; it++) {
    rand_view();
    rand_tv(tv, 8);
    u16 h = (u16)rng_next();
    for (int i = 0; i < 0x20; i++) v[0][i] = (u8)rng_next();
    I32(v[0], 8) = fr(-0x400000, 0x400000); I32(v[0], 0xc) = fr(0, 3) ? fr(I32(tv, 8) - 0x2000, 0x2000000) : fr(-0x10000, 0x10000); I32(v[0], 0x10) = fr(-0x400000, 0x400000);
    PTR(v[0], 0x1c) = (u8 *)&h;
    for (int i = 0; i < 0x20; i++) v[1][i] = v[0][i];
    g_FlatTerrain = (u8)(fr(0, 3) == 0);
    ORIG(0x454db0, void(__thiscall *)(u8 *, u8 *))(tv, v[0]);
    TerrainView_ProjectVertex(tv, v[1]);
    for (int i = 0; i < 0x20; i++) if (v[0][i] != v[1][i]) { if (bad < 4) log_fmt("  proj step %d byte %x\n", it, i); bad++; break; }
  }
  g_FlatTerrain = sv_flat;
  view_restore();
  return bad;
}

/* Draw on a synthetic grid; tri vt 0x18 and RenderList_Add are recorders */
static u32 g_tlog[4096], g_tlogn;
static u8 g_tface[2 * GMAX * GMAX][0xa8];
static void *g_tvt[16];
static void tlog(u32 v) { if (g_tlogn < 4096) g_tlog[g_tlogn] = v; g_tlogn++; }
static u8 *__fastcall tri_face(u8 *t) { s32 i = I32(t, 0x14); tlog(0x10000 | (u32)i); return g_tface[i]; }
static void __thiscall rec_rladd(u8 *rl, u8 *f) { tlog((u32)rl); tlog((u32)f); }
static u32 g_tlog0[4096], g_tlog0n;
static void __thiscall rec_init(u8 *tv, s32 a, s32 b, s32 c, s32 d) { (void)tv; tlog((u32)a); tlog((u32)b); tlog((u32)c); tlog((u32)d); }
static void __thiscall rec_req(u8 *tv, s32 g) { (void)tv; tlog((u32)g); }
static int t_tdraw(void) {
  int bad = 0, skipped = 0;
  static u32 log0[4096], n0;
  static u8 sv_rl[5];
  view_save();
  u8 sv_flat = g_FlatTerrain; s32 sv_hl = GLOBAL(0x004a4948, s32), sv_sd = g_SortDepth, sv_fd = g_FacesDrawn, sv_30 = GLOBAL(0x004a4930, s32);
  u8 *sv_list = g_RenderList;
  for (int i = 0; i < 16; i++) g_tvt[i] = (void *)tri_face;
  port_redirect(0x46fe80, (void *)rec_rladd, sv_rl);
  u32 drawn = 0;
  for (int it = 0; it < 3000; it++) {
    rand_view();
    s32 g = fr(2, GMAX);
    rand_tv(g_ts[0].tv, g);
    for (int i = 0; i < g * g; i++) { g_th[i] = (u16)(fr(0, 3) ? fr(0, 0x800) : rng_next()); g_thp[i] = &g_th[i]; }
    for (u32 i = 0; i < sizeof g_ts[0].verts; i++) g_ts[0].verts[i] = (u8)rng_next();
    for (u32 i = 0; i < sizeof g_ts[0].tris; i++) g_ts[0].tris[i] = (u8)rng_next();
    s32 nt = 0;
    for (s32 r = 0; r < g - 1; r++) for (s32 c = 0; c < g - 1; c++) for (int k = 0; k < 2; k++) {
      u8 *t = g_ts[0].tris + nt * 0x2c;
      s32 a = r * g + c, b = a + 1, d = a + g, e = d + 1;
      s32 vi[3] = {a, k ? e : b, k ? d : e};
      if (fr(0, 7) == 0) { s32 tmp = vi[1]; vi[1] = vi[2]; vi[2] = tmp; }
      *(void *P32 *P32 *)t = g_tvt;
      I32(t, 0x14) = nt;
      for (int j = 0; j < 3; j++) I32(t, 8 + 4 * j) = vi[j];   /* indices: linked per side below */
      nt++;
    }
    I32(g_ts[0].tv, 0x30) = nt;
    for (int i = 0; i < nt; i++) I32(g_tface[i], 0xa4) = fr(0, 1);
    tcopy(&g_ts[1], &g_ts[0]);
    for (int s = 0; s < 2; s++) {
      side_link(&g_ts[s]);
      for (int i = 0; i < nt; i++) for (int j = 0; j < 3; j++) { u8 *t = g_ts[s].tris + i * 0x2c; I32(t, 8 + 4 * j) = (s32)(g_ts[s].verts + I32(t, 8 + 4 * j) * 0x20); }
    }
    tcopy(&g_tprobe, &g_ts[0]);
    side_link(&g_tprobe);
    if (!spans_sane(g_tprobe.tv)) { skipped++; continue; }
    u8 flat = (u8)(fr(0, 5) == 0); s32 hl = fr(-1, nt);
    for (int s = 0; s < 2; s++) {
      g_FlatTerrain = flat; GLOBAL(0x004a4948, s32) = hl; g_SortDepth = 7; g_FacesDrawn = 50; GLOBAL(0x004a4930, s32) = 9;
      g_RenderList = (u8 *)0x1234;
      g_tlogn = 0;
      if (s == 0) ORIG(0x4543d0, void(__fastcall *)(u8 *))(g_ts[0].tv); else TerrainView_Draw(g_ts[1].tv);
      if (s == 0) { n0 = g_tlogn; for (u32 i = 0; i < 4096; i++) log0[i] = g_tlog[i]; drawn += (u32)(g_FacesDrawn - 50); }
      static s32 ex[2][3];
      ex[s][0] = g_SortDepth; ex[s][1] = g_FacesDrawn; ex[s][2] = GLOBAL(0x004a4930, s32);
      if (s == 1) for (int i = 0; i < 3; i++) if (ex[0][i] != ex[1][i]) { if (bad < 4) log_fmt("  draw step %d: global %d\n", it, i); bad++; }
    }
    const char *what = 0; s32 at = 0;
    if (n0 != g_tlogn) what = "call count";
    for (u32 i = 0; i < n0 && i < 4096 && !what; i++) if (log0[i] != g_tlog[i]) { what = "call log"; at = (s32)i; }
    for (int i = 0; i < 0x80 && !what; i++) if ((i < 0x20 || i >= 0x2c) && (i & ~3) != 0x34 && (i & ~3) != 0x38 && (i & ~3) != 0x3c && g_ts[0].tv[i] != g_ts[1].tv[i]) { what = "view"; at = i; }
    for (int i = 0; i < GMAX && !what; i++) if (g_ts[0].start[i] != g_ts[1].start[i] || g_ts[0].len[i] != g_ts[1].len[i]) { what = "spans"; at = i; }
    for (u32 i = 0; i < sizeof g_ts[0].verts && !what; i++) if (g_ts[0].verts[i] != g_ts[1].verts[i]) { what = "verts"; at = (s32)i; }
    for (s32 i = 0; i < nt * 0x2c && !what; i++) if ((i % 0x2c) >= 0x14 && g_ts[0].tris[i] != g_ts[1].tris[i]) { what = "tris"; at = i; }
    if (what) { if (bad < 4) log_fmt("  draw step %d: %s at %x\n", it, what, at); bad++; }
  }
  port_redirect(0x46fe80, 0, sv_rl);
  g_RenderList = sv_list;
  g_FlatTerrain = sv_flat; GLOBAL(0x004a4948, s32) = sv_hl; g_SortDepth = sv_sd; g_FacesDrawn = sv_fd; GLOBAL(0x004a4930, s32) = sv_30;
  view_restore();
  log_fmt("  draw: %u faces drawn, %d skipped\n", drawn, skipped);
  return bad;
}

/* view lifetime, grid links, rectangle test, block sampling */
static int t_tview(void) {
  int bad = 0;
  static u8 tv[2][0x80];
  for (int it = 0; it < 300; it++) {
    s32 mg = fr(2, 40), cell = fr(1, 0x400), nr = fr(0, 0x1000), fa = fr(0, 0x10000);
    for (int i = 0; i < 0x80; i++) tv[0][i] = tv[1][i] = (u8)rng_next();
    tv[0][0] = tv[1][0] = (u8)(fr(0, 5) == 0);
    if (tv[0][0]) continue;
    ORIG(0x425560, void(__thiscall *)(u8 *, s32, s32, s32, s32))(tv[0], mg, cell, nr, fa);
    TerrainView_Init(tv[1], mg, cell, nr, fa);
    /* fields equal, except the five allocations; links equal relative to them */
    static const u8 ptrs[] = {0x20, 0x28, 0x34, 0x38, 0x3c};
    for (int i = 0; i < 0x80; i += 4) { int pf = 0; for (int k = 0; k < 5; k++) pf |= i == ptrs[k]; if (!pf && I32(tv[0], i) != I32(tv[1], i)) { if (bad < 4) log_fmt("  view init step %d at %x\n", it, i); bad++; } }
    for (s32 n = 0; n < I32(tv[0], 0x2c); n++) {
      u8 *a = PTR(tv[0], 0x34) + n * 0x2c, *b = PTR(tv[1], 0x34) + n * 0x2c;
      for (int k = 0; k < 0x2c; k++) if (k < 8 || k >= 0x14) bad += a[k] != b[k];
      for (int j = 0; j < 3; j++) bad += I32(a, 8 + 4 * j) - I32(tv[0], 0x28) != I32(b, 8 + 4 * j) - I32(tv[1], 0x28);
    }
    for (int r = 0; r < 6; r++) {   /* RequestGridSize / SetGridSize */
      s32 g = fr(-1, mg + 2);
      for (int s = 0; s < 2; s++) { if (s) TerrainView_RequestGridSize(tv[1], g); else ORIG(0x425700, void(__thiscall *)(u8 *, s32))(tv[0], g); }
      bad += I32(tv[0], 0x14) != I32(tv[1], 0x14) || I32(tv[0], 0x18) != I32(tv[1], 0x18) || I32(tv[0], 0x30) != I32(tv[1], 0x30);
      for (s32 n = 0; n < I32(tv[0], 0x2c); n++) for (int j = 0; j < 3; j++)
        bad += I32(PTR(tv[0], 0x34) + n * 0x2c, 8 + 4 * j) - I32(tv[0], 0x28) != I32(PTR(tv[1], 0x34) + n * 0x2c, 8 + 4 * j) - I32(tv[1], 0x28);
    }
    for (int s = 0; s < 2; s++) { if (s) TerrainView_Free(tv[1]); else ORIG(0x425680, void(__fastcall *)(u8 *))(tv[0]); }
    for (int i = 0; i < 0x80; i++) bad += tv[0][i] != tv[1][i];
  }
  static u8 blk[0xdc], ter[0x1d0];
  static u8 sv[5];
  for (int it = 0; it < 3000; it++) {   /* InitFromBlock / SetBlock (Init and RequestGridSize as recorders) */
    for (int i = 0; i < 0xdc; i++) blk[i] = (u8)rng_next();
    I32(ter, 0x1c8) = (s32)rng_next();
    for (int i = 0; i < 0x80; i++) tv[0][i] = tv[1][i] = (u8)rng_next();
    for (int s = 0; s < 2; s++) {
      g_tlogn = 0;
      if (it & 1) {
        port_redirect(0x425560, (void *)rec_init, sv);
        if (s) TerrainView_InitFromBlock(tv[1], ter, blk); else ORIG(0x427010, void(__thiscall *)(u8 *, u8 *, u8 *))(tv[0], ter, blk);
      } else {
        port_redirect(0x425700, (void *)rec_req, sv);
        if (s) TerrainView_SetBlock(tv[1], blk); else ORIG(0x427060, void(__thiscall *)(u8 *, u8 *))(tv[0], blk);
      }
      port_redirect(it & 1 ? 0x425560 : 0x425700, 0, sv);
      if (!s) { g_tlog0n = g_tlogn; for (int i = 0; i < 16; i++) g_tlog0[i] = g_tlog[i]; }
    }
    for (int i = 0; i < 0x80; i++) bad += tv[0][i] != tv[1][i];
    bad += g_tlog0n != g_tlogn;
    for (u32 i = 0; i < g_tlogn && i < 16; i++) bad += g_tlog0[i] != g_tlog[i];
  }
  for (int it = 0; it < 30000; it++) {   /* ContainsXY, SampleHeight */
    for (int i = 0x70; i < 0x80; i += 4) I32(tv[0], i) = fr(-1000, 1000);
    s32 p[2] = {fr(-1100, 1100), fr(-1100, 1100)};
    bad += TerrainView_ContainsXY(tv[0], p) != ORIG(0x4245c0, u32(__thiscall *)(u8 *, s32 *))(tv[0], p);
    s32 st = fr(1, 16), grid = fr(1, 32);
    I32(blk, 0xc0) = st; I32(blk, 0x10) = grid; I32(blk, 0xc4) = grid * st; I32(blk, 0xbc) = st * fr(1, 0x400);
    PTR(blk, 0xc8) = (u8 *)g_th;
    for (int i = 0; i < GMAX * GMAX; i++) g_th[i] = (u16)rng_next();
    /* a point inside the block (the original reads unchecked) */
    s32 ext = I32(blk, 0xc4), cellw = I32(blk, 0xbc) / st;
    s32 q[2] = {(fr(0, ext - 1) - ext / 2) * cellw + fr(0, cellw - 1), (ext / 2 - fr(0, ext - 1)) * cellw - fr(0, cellw - 1)};
    s32 row = (ext / 2 - (FixedDiv_(q[1], cellw << 8) >> 8)) / st, col = ((FixedDiv_(q[0], cellw << 8) >> 8) + ext / 2) / st;
    if (row < 0 || col < 0 || row >= grid || col >= grid || row * grid + col >= GMAX * GMAX) continue;
    bad += TerrainBlock_SampleHeight(blk, q) != ORIG(0x424130, u32(__thiscall *)(u8 *, const s32 *))(blk, q);
  }
  return bad;
}

/* a synthetic block of bg x bg cells of st x st samples */
#define BGMAX 8
#define STMAX 8
static u8 g_tcell[BGMAX * BGMAX][0x1c], g_tsamp[BGMAX * BGMAX][STMAX * STMAX * 6], g_tblk[0xdc];
static u8 *g_tcells[2][BGMAX * BGMAX];
static u8 *g_thpa[2][GMAX * GMAX];
static void __thiscall rec_cload(u8 *c, u8 *pak, s32 idx, s32 stamp) {
  tlog(0x30000); tlog((u32)(pak - g_tblk)); tlog((u32)idx); tlog((u32)stamp);
  PTR(c, 8) = g_tsamp[idx]; I32(c, 0x18) = I32(g_tcell[idx], 0x18); I32(c, 4) = stamp;
}
static int g_tside;
static void __thiscall rec_bladd(void *l, u8 **slot) { tlog(0x40000); tlog((u32)l); tlog((u32)(slot - g_tcells[g_tside])); }
static s32 __cdecl rec_line(u8 *srf, s32 a, s32 b, s32 c, s32 d, s32 m, u32 col) { tlog(0x50000); tlog((u32)srf); tlog((u32)a); tlog((u32)b); tlog((u32)c); tlog((u32)d); tlog((u32)m); tlog(col); return 0; }
static void __thiscall rec_cdbg(u8 *c, u8 *blk, s32 x, s32 y) { tlog(0x60000); tlog((u32)c); tlog((u32)blk); tlog((u32)x); tlog((u32)y); }
static s32 __thiscall rec_psel(u8 *pak, s32 idx) { tlog(0x70000); tlog((u32)pak); tlog((u32)idx); return 1; }
static s32 __thiscall rec_pread(u8 *pak, s32 idx, u8 *buf) {
  tlog(0x80000); tlog((u32)pak); tlog((u32)idx);
  for (u32 i = 0; i < (u32)I32(pak, 0x9c); i++) buf[i] = (u8)(i * 29 + idx * 7 + (i % 6 == 1 ? (i * 13) >> 2 : 0));
  return 1;
}
static int g_tfails;
static int t_tcells(void) {
  int bad = 0;
  static u8 tv[2][0x80], sv[4][5];
  u32 paths[3] = {0, 0, 0};
  view_save();
  s32 sv_stamp = g_TerrainStamp;
  for (int it = 0; it < 6000; it++) {
    s32 bg = fr(1, BGMAX), st = fr(1, STMAX), ext = bg * st;
    for (int c = 0; c < bg * bg; c++) {
      for (int i = 0; i < 0x1c; i++) g_tcell[c][i] = (u8)rng_next();
      PTR(g_tcell[c], 8) = g_tsamp[c];
      I32(g_tcell[c], 0x18) = fr(-0x8000, 0x8000);
    }
    for (int i = 0; i < 0xdc; i++) g_tblk[i] = (u8)rng_next();
    I32(g_tblk, 0x10) = bg; I32(g_tblk, 0xc0) = st; I32(g_tblk, 0xc4) = ext;
    s32 g = fr(1, ext < GMAX ? ext : GMAX);
    for (int i = 0; i < 0x80; i++) tv[0][i] = (u8)rng_next();
    I32(tv[0], 0x14) = g; I32(tv[0], 0x18) = g >> 1; I32(tv[0], 0xc) = fr(1, 0x200);
    PTR(tv[0], 0x4c) = g_tblk; I32(tv[0], 0x50) = bg; I32(tv[0], 0x54) = st;
    for (int i = 0; i < 0x80; i++) tv[1][i] = tv[0][i];
    PTR(tv[0], 0x20) = (u8 *)g_thpa[0]; PTR(tv[1], 0x20) = (u8 *)g_thpa[1];
    int kind = it % 3;
    if (kind == 0) {   /* FillHeightPtrs */
      s32 xy[2] = {fr(0, ext - g), fr(0, ext - g)};
      PTR(g_tblk, 0xc) = (u8 *)g_tcells[0];
      for (int c = 0; c < bg * bg; c++) g_tcells[0][c] = g_tcell[c];
      s32 r0 = ORIG(0x423fc0, s32(__thiscall *)(u8 *, u8 *, const s32 *))(g_tblk, tv[0], xy);
      s32 r1 = TerrainBlock_FillHeightPtrs(g_tblk, tv[1], xy);
      int fb = r0 != r1 || I32(tv[0], 0x10) != I32(tv[1], 0x10);
      for (int i = 0; i < g * g; i++) fb += g_thpa[0][i] != g_thpa[1][i];
      if (fb && g_tfails++ < 3) log_fmt("  fill step %d: %d (r %d/%d) bg %d st %d g %d xy %d %d\n", it, fb, r0, r1, bg, st, g, xy[0], xy[1]);
      bad += fb;
      paths[0]++;
      continue;
    }
    /* UpdateCells: a viewer position whose view lies inside the block */
    s32 cs8 = I32(tv[0], 0xc) << 8, half = ext >> 1;
    s32 lx = fr(0, ext - g), ly = fr(0, ext - g);
    s32 ox = lx - half, oy = half - ly;
    VIEW_POS[0] = (ox + I32(tv[0], 0x18)) * cs8 + fr(0, cs8 - 1);
    VIEW_POS[1] = (oy - I32(tv[0], 0x18)) * cs8 + fr(0, cs8 - 1);
    if ((FixedDiv_(VIEW_POS[0], cs8) >> 8) - I32(tv[0], 0x18) != ox || (FixedDiv_(VIEW_POS[1], cs8) >> 8) + I32(tv[0], 0x18) != oy) continue;
    int same = fr(0, 2) == 0;
    s32 cx0 = fr(0, bg - 1), cy0 = fr(0, bg - 1);
    for (int s = 0; s < 2; s++) {
      if (same) { I32(tv[s], 0x68) = lx; I32(tv[s], 0x6c) = ly; }
      I32(tv[s], 0x58) = cx0; I32(tv[s], 0x60) = fr(0, 1) ? cx0 + 0 : bg - 1; I32(tv[s], 0x5c) = cy0; I32(tv[s], 0x64) = bg - 1;
      if (s) { I32(tv[1], 0x60) = I32(tv[0], 0x60); }
    }
    for (int c = 0; c < bg * bg; c++) g_tcells[0][c] = fr(0, 3) ? g_tcell[c] : 0;
    for (int c = 0; c < bg * bg; c++) g_tcells[1][c] = g_tcells[0][c];
    for (int c = 0; c < bg * bg; c++) I32(g_tcell[c], 4) = 0;
    g_TerrainStamp = (s32)rng_next();
    port_redirect(0x426ba0, (void *)rec_cload, sv[0]);
    port_redirect(0x41f0f0, (void *)rec_bladd, sv[1]);
    static s32 stamps[2][BGMAX * BGMAX];
    for (int s = 0; s < 2; s++) {
      PTR(g_tblk, 0xc) = (u8 *)g_tcells[s];
      g_tside = s;
      g_tlogn = 0;
      if (s) TerrainView_UpdateCells(tv[1]); else ORIG(0x4242d0, void(__fastcall *)(u8 *))(tv[0]);
      for (int c = 0; c < bg * bg; c++) { stamps[s][c] = I32(g_tcell[c], 4); I32(g_tcell[c], 4) = 0; }
      if (!s) { g_tlog0n = g_tlogn; for (u32 i = 0; i < 4096; i++) g_tlog0[i] = g_tlog[i]; }
    }
    port_redirect(0x426ba0, 0, sv[0]);
    port_redirect(0x41f0f0, 0, sv[1]);
    paths[1 + !same]++;
    int b = 0;
    for (int i = 0; i < 0x80; i++) if ((i & ~3) != 0x20) b += tv[0][i] != tv[1][i];
    for (int i = 0; i < g * g && !same; i++) b += g_thpa[0][i] != g_thpa[1][i];
    for (int c = 0; c < bg * bg; c++) {
      b += stamps[0][c] != stamps[1][c];
      u8 *a = g_tcells[0][c], *d = g_tcells[1][c];
      if ((a == g_tcell[c]) != (d == g_tcell[c]) || !a != !d) { b++; continue; }
      if (a && a != g_tcell[c]) { for (int k = 0; k < 0x1c; k++) if (k < 0xc || k >= 0x18) b += a[k] != d[k]; op_delete(a); op_delete(d); }
    }
    if (g_tlog0n != g_tlogn) b++;
    for (u32 i = 0; i < g_tlogn && i < 4096; i++) if (g_tlog0[i] != g_tlog[i]) b++;
    if (b && g_tfails++ < 6) { int bt = 0, bh = 0, bs = 0, bl = 0; for (int i = 0; i < 0x80; i++) if ((i & ~3) != 0x20 && tv[0][i] != tv[1][i]) { bt++; if (bt == 1) log_fmt("   tv %x: %x %x\n", i, I32(tv[0], i & ~3), I32(tv[1], i & ~3)); }
      for (int i = 0; i < g * g && !same; i++) bh += g_thpa[0][i] != g_thpa[1][i];
      for (int c = 0; c < bg * bg; c++) bs += stamps[0][c] != stamps[1][c];
      bl = g_tlog0n != g_tlogn; for (u32 i = 0; i < g_tlogn && i < 4096; i++) bl += g_tlog0[i] != g_tlog[i];
      log_fmt("  cells step %d (same %d): tv %d hp %d stamps %d log %d (%u/%u)\n", it, same, bt, bh, bs, bl); log_fmt("   n %u %u\n", g_tlog0n, g_tlogn); }
    bad += b;
  }
  log_fmt("  cells after update: %d\n", bad);
  /* DrawDebugMap */
  for (int it = 0; it < 2000; it++) {
    s32 bg = fr(1, BGMAX);
    for (int c = 0; c < bg * bg; c++) g_tcells[0][c] = fr(0, 2) ? g_tcell[c] : 0;
    for (int i = 0; i < 0x80; i++) tv[0][i] = (u8)rng_next();
    PTR(tv[0], 0x4c) = g_tblk; PTR(g_tblk, 0xc) = (u8 *)g_tcells[0]; I32(tv[0], 0x50) = bg;
    I32(tv[0], 0x58) = fr(0, bg - 1); I32(tv[0], 0x5c) = fr(0, bg - 1); I32(tv[0], 0x60) = fr(0, bg) - 1; I32(tv[0], 0x64) = fr(0, bg) - 1;
    I32(tv[0], 0x54) = fr(1, 16); I32(tv[0], 0x14) = fr(1, 40); I32(tv[0], 0x68) = fr(-100, 100); I32(tv[0], 0x6c) = fr(-100, 100);
    port_redirect(0x470bd9, (void *)rec_line, sv[0]);
    port_redirect(0x426c70, (void *)rec_cdbg, sv[1]);
    for (int s = 0; s < 2; s++) {
      g_tlogn = 0;
      if (s) TerrainView_DrawDebugMap(tv[0]); else ORIG(0x4241c0, void(__fastcall *)(u8 *))(tv[0]);
      if (!s) { g_tlog0n = g_tlogn; for (u32 i = 0; i < 4096; i++) g_tlog0[i] = g_tlog[i]; }
    }
    port_redirect(0x470bd9, 0, sv[0]);
    port_redirect(0x426c70, 0, sv[1]);
    bad += g_tlog0n != g_tlogn;
    for (u32 i = 0; i < g_tlogn && i < 4096; i++) bad += g_tlog0[i] != g_tlog[i];
  }
  log_fmt("  cells after debug map: %d\n", bad);
  /* TerrainCell_Load / Free (pak reads faked) */
  static u8 pak[0xa0], cl[2][0x1c];
  for (int it = 0; it < 500; it++) {
    I32(pak, 0x9c) = 6 * fr(1, 600) + (fr(0, 3) ? 0 : fr(0, 5));
    s32 idx = fr(0, 1000), stamp = (s32)rng_next();
    port_redirect(0x4846c0, (void *)rec_psel, sv[0]);
    port_redirect(0x4844f0, (void *)rec_pread, sv[1]);
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < 0x1c; i++) cl[s][i] = (u8)(i * 3);
      g_tlogn = 0;
      if (s) TerrainCell_Load(cl[1], pak, idx, stamp); else ORIG(0x426ba0, void(__thiscall *)(u8 *, u8 *, s32, s32))(cl[0], pak, idx, stamp);
      if (!s) { g_tlog0n = g_tlogn; for (u32 i = 0; i < 16; i++) g_tlog0[i] = g_tlog[i]; }
    }
    port_redirect(0x4846c0, 0, sv[0]);
    port_redirect(0x4844f0, 0, sv[1]);
    bad += g_tlog0n != g_tlogn;
    for (u32 i = 0; i < g_tlogn && i < 16; i++) bad += g_tlog0[i] != g_tlog[i];
    int lb = 0;
    for (int i = 0; i < 0x1c; i++) if (i < 8 || i >= 0x10) { if (cl[0][i] != cl[1][i] && !lb++) log_fmt("   load cell %x: %x %x\n", i, I32(cl[0], i & ~3), I32(cl[1], i & ~3)); }
    u32 n = (u32)I32(pak, 0x9c);
    for (u32 i = 0; i < n; i++) if (PTR(cl[0], 8)[i] != PTR(cl[1], 8)[i] || (i < n / 6 && PTR(cl[0], 0xc)[i] != PTR(cl[1], 0xc)[i])) { if (!lb++) log_fmt("   load byte %u of %u: %u %u / %u %u\n", i, n, PTR(cl[0], 8)[i], PTR(cl[1], 8)[i], PTR(cl[0], 0xc)[i], PTR(cl[1], 0xc)[i]); }
    if (lb && g_tfails++ < 12) log_fmt("  load step %d: %d\n", it, lb);
    bad += lb;
    ORIG(0x423f90, void(__fastcall *)(u8 *))(cl[0]);
    TerrainCell_Free(cl[1]);
    for (int i = 0; i < 0x1c; i++) bad += cl[0][i] != cl[1][i];
  }
  g_TerrainStamp = sv_stamp;
  view_restore();
  log_fmt("  cells: fill %u, unchanged %u, moved %u\n", paths[0], paths[1], paths[2]);
  return bad;
}

/* HeightAt on a grid from TerrainView_Init; points whose cell triangle
   starts at the cell (the original's defined path) */
static int t_theight(void) {
  int bad = 0, n = 0;
  static u8 tv[0x80];
  static u8 *sv_hp[GMAX * GMAX];
  for (int it = 0; it < 200; it++) {
    for (int i = 0; i < 0x80; i++) tv[i] = 0;
    s32 g = fr(2, GMAX), cs = fr(0x100, 0x400);   /* slopes under ~4: steeper ones round the normal's z to 0 (a division fault in both) */
    ORIG(0x425560, void(__thiscall *)(u8 *, s32, s32, s32, s32))(tv, g, cs, 0x10, 0x1000);
    for (int i = 0; i < g * g; i++) { g_th[i] = (u16)fr(0, cs * 3); PTR(PTR(tv, 0x28) + i * 0x20, 0x1c) = (u8 *)&g_th[i]; }
    S16(tv, 0x40) = (s16)fr(-60, 60); S16(tv, 0x42) = (s16)fr(-60, 60);
    for (int q = 0; q < 200; q++) {
      s32 c8 = cs << 8, ox = S16(tv, 0x40), oy = S16(tv, 0x42);
      s32 x = fr(ox * c8 - c8, (ox + g) * c8), y = fr((oy - g) * c8, oy * c8 + c8);
      s32 cx = ((x >> 8) / cs) << 8; if (x < 0) cx -= 0x100; cx *= cs;
      s32 cy = ((y >> 8) / cs) << 8; if (y > 0) cy += 0x100; cy *= cs;
      s32 fx = FixedDiv_(cx, c8) >> 8, fy = FixedDiv_(cy, c8) >> 8;
      s32 ccx = fx - ox, ccy = oy - fy;
      if (ccx < 0 || ccy < 0 || ccx > g - 2 || ccy > g - 2 || cx != fx * c8 || cy != fy * c8) continue;
      s32 o[2], nm[2][3];
      for (int k = 0; k < 3; k++) nm[0][k] = nm[1][k] = 0x55;
      ORIG(0x454f60, void(__thiscall *)(u8 *, s32 *, s32, s32, s32, s32 *))(tv, &o[0], x, y, 7, nm[0]);
      TerrainView_HeightAt(tv, &o[1], x, y, 7, nm[1]);
      int b = o[0] != o[1]; for (int k = 0; k < 3; k++) b += nm[0][k] != nm[1][k];
      if (b && bad < 4) log_fmt("  height step %d.%d: %d %d\n", it, q, o[0], o[1]);
      bad += b; n++;
    }
    (void)sv_hp;
    ORIG(0x425680, void(__fastcall *)(u8 *))(tv);
  }
  log_fmt("  height: %d points\n", n);
  return bad;
}

/* the per-frame Terrain functions with their callees recorded */
static void __thiscall rec_v1(u8 *o, u32 a) { tlog(0x91000); tlog((u32)o); tlog(a); }
static u32 __fastcall rec_adv(void *ts) { tlog(0x92000); tlog((u32)ts); return 0x12345600u + g_tlogn; }
static void __fastcall rec_f1(u8 *o) { tlog(0x93000); tlog((u32)o); }
static u8 *g_tnewv;
static u8 *__fastcall rec_create(u8 *t) { tlog(0x94000); tlog((u32)t); return g_tnewv; }
static void __thiscall rec_hat(u8 *tv, s32 *out, s32 x, s32 y, s32 z, s32 *nrm) { tlog(0x95000); tlog((u32)tv); tlog((u32)out); tlog((u32)x); tlog((u32)y); tlog((u32)z); tlog((u32)nrm); *out = 0x777; }
static u32 __thiscall rec_vdtor(u8 *v, u32 f) { tlog(0x96000); tlog((u32)v); tlog(f); return 0xabcdef00u + f; }
static void *g_tvvt[4] = {(void *)rec_vdtor, 0, 0, 0};
static int t_tframe(void) {
  int bad = 0;
  static u8 t[2][0x1d0], vw[2][6][0xe4], blk[4][0xdc], sv[10][5];
  static const u32 redir[] = {0x41f1b0, 0x487a20, 0x4242d0, 0x4245b0, 0x4490d0, 0x427060, 0x437540, 0x454f60, 0x4241c0};   /* not 0045bfd0: a bare ret that keeps eax */
  void *fns[] = {(void *)rec_v1, (void *)rec_adv, (void *)rec_f1, (void *)rec_f1, (void *)rec_f1, (void *)rec_v1, (void *)rec_create, (void *)rec_hat, (void *)rec_f1};
  s32 sv_stamp = g_TerrainStamp, sv_cam = g_Camera, sv_haze = g_HazeFar;
  for (int i = 0; i < 9; i++) port_redirect(redir[i], fns[i], sv[i]);
  for (int it = 0; it < 4000; it++) {
    int kind = it % 4;
    for (int i = 0; i < 0x1d0; i++) t[0][i] = (u8)rng_next();
    s32 nv = fr(0, 4);
    I32(t[0], 0xc8) = nv;
    PTR(t[0], 0xe0) = blk[0];
    for (int b = 0; b < 4; b++) { for (int i = 0; i < 0xdc; i++) blk[b][i] = (u8)rng_next(); I32(blk[b], 0xd4) = fr(0, 100); I32(blk[b], 0x10) = fr(1, 8); I32(blk[b], 0xc0) = fr(1, 8); }
    I32(blk[0], 0xc4) = I32(blk[0], 0x10) * I32(blk[0], 0xc0); I32(blk[0], 0xbc) = I32(blk[0], 0xc0) * fr(1, 64);
    PTR(blk[0], 0xc8) = (u8 *)g_th;
    for (int i = 0; i < GMAX * GMAX; i++) g_th[i] = (u16)rng_next();
    g_Camera = fr(0, 3); g_HazeFar = fr(0, 110); s32 stamp = fr(0, 40);
    for (int k = 0; k < 6; k++) {
      for (int i = 0; i < 0xe4; i++) vw[0][k][i] = (u8)rng_next();
      *(void *P32 *P32 *)vw[0][k] = g_tvvt;
      I32(vw[0][k], 8) = fr(0, 3); I32(vw[0][k], 0xc) = fr(0, 40); I32(vw[0][k], 0x10) = fr(0, 4);
      PTR(vw[0][k], 4) = fr(0, 7) ? t[0] : 0; PTR(vw[0][k], 0x94) = fr(0, 1) ? blk[fr(0, 3)] : 0;
      for (int i = 0x70; i < 0x80; i += 4) I32(vw[0][k] + 0x14, i) = fr(-1000, 1000);
    }
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < 0x1d0; i++) t[s][i] = t[0][i];
      for (int k = 0; k < 6; k++) for (int i = 0; i < 0xe4; i++) vw[s][k][i] = vw[0][k][i];
      for (int k = 0; k < 6; k++) if (PTR(vw[s][k], 4) == t[0]) PTR(vw[s][k], 4) = t[s];
      for (int k = 0; k < 4; k++) PTR(t[s], 0xcc + 4 * k) = vw[s][k];
    }
    s32 xyz[3] = {fr(-0x8000, 0x8000), fr(-0x8000, 0x8000), 5}, out[2], nrm[2][3];
    { s32 ext = I32(blk[0], 0xc4), cw = I32(blk[0], 0xbc) / I32(blk[0], 0xc0);
      xyz[0] = (fr(0, ext - 1) - ext / 2) * cw + fr(0, cw - 1); xyz[1] = (ext / 2 - fr(0, ext - 1)) * cw - fr(0, cw - 1);
      s32 row = (ext / 2 - (FixedDiv_(xyz[1], cw << 8) >> 8)) / I32(blk[0], 0xc0), col = ((FixedDiv_(xyz[0], cw << 8) >> 8) + ext / 2) / I32(blk[0], 0xc0);
      if (kind == 2 && (row < 0 || col < 0 || row >= I32(blk[0], 0x10) || col >= I32(blk[0], 0x10))) continue; }
    u32 det = (u32)fr(0, 1) | (rng_next() & 0xff00);
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      g_TerrainStamp = stamp; g_tlogn = 0; g_tnewv = vw[s][5];
      u8 *T = t[s];
      switch (kind) {
      case 0: ret[s] = s ? Terrain_Update(T) : ORIG(0x45bdc0, u32(__fastcall *)(u8 *))(T); break;
      case 1: if (s) Terrain_Draw(T); else ORIG(0x45be60, void(__fastcall *)(u8 *))(T); break;
      case 2: ret[s] = (u32)(s ? Terrain_HeightAt(T, &out[s], xyz, nrm[s], det) : ORIG(0x45bf10, s32 *(__thiscall *)(u8 *, s32 *, s32 *, s32 *, u32))(T, &out[s], xyz, nrm[s], det)) - (u32)&out[s]; break;
      case 3: if (s) { Terrain_DrawDebugMaps(T); for (int k = 0; k < 6; k++) TerrainViewer_Prepare(vw[1][k]); }
              else { ORIG(0x45bfe0, void(__fastcall *)(u8 *))(T); for (int k = 0; k < 6; k++) ORIG(0x45bd10, void(__fastcall *)(u8 *))(vw[0][k]); } break;
      }
      if (!s) { g_tlog0n = g_tlogn; for (u32 i = 0; i < 4096; i++) g_tlog0[i] = g_tlog[i]; }
      ret[s] ^= (u32)g_TerrainStamp << 1;
    }
    int b = ret[0] != ret[1];
    for (int i = 0; i < 0x1d0; i++) if ((i < 0xcc || i >= 0xdc)) b += t[0][i] != t[1][i];
    for (int k = 0; k < 4; k++) { u8 *a = PTR(t[0], 0xcc + 4 * k), *c = PTR(t[1], 0xcc + 4 * k);
      s32 ia = -1, ic = -1; for (int j = 0; j < 6; j++) { if (a == vw[0][j]) ia = j; if (c == vw[1][j]) ic = j; }
      b += ia != ic || (ia < 0 && a != c); }
    for (int k = 0; k < 6; k++) for (int i = 4; i < 0xe4; i++) if ((i & ~3) != 4) b += vw[0][k][i] != vw[1][k][i];
    if (kind == 2) { b += out[0] != out[1]; for (int k = 0; k < 3; k++) b += nrm[0][k] != nrm[1][k]; }
    b += g_tlog0n != g_tlogn;
    for (u32 i = 0; i < g_tlogn && i < 4096; i++) {
      u32 x0 = g_tlog0[i], x1 = g_tlog[i];
      for (int s2 = 0; s2 < 2; s2++) { u32 *x = s2 ? &x1 : &x0; u8 *base = s2 ? (u8 *)vw[1] : (u8 *)vw[0], *tb = t[s2];
        if (*x >= (u32)base && *x < (u32)base + sizeof vw[0]) *x -= (u32)base; else if (*x >= (u32)tb && *x < (u32)tb + 0x1d0) *x = *x - (u32)tb + 0x10000000u;
        else if (*x >= (u32)&out[s2] && *x < (u32)&out[s2] + 4) *x = 0x20000000u; else if (*x >= (u32)nrm[s2] && *x < (u32)nrm[s2] + 12) *x = 0x30000000u; }
      b += x0 != x1;
    }
    if (b && bad < 4) log_fmt("  frame step %d kind %d: %d ret %x %x nv %d\n", it, kind, b, ret[0], ret[1], nv);
    bad += b;
  }
  for (int i = 8; i >= 0; i--) port_redirect(redir[i], 0, sv[i]);
  g_TerrainStamp = sv_stamp; g_Camera = sv_cam; g_HazeFar = sv_haze;
  return bad;
}

/* ---- late: load each shipped terrain through the whole original and
   through the port, compare what was read, then free it the same way ---- */
#define TS ((u8 *)0x004b17f0)
static u32 hash_bytes(const u8 *p, u32 n) { u32 h = 2166136261u; for (u32 i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u; return h; }
static u32 g_tl[2][4096], g_tln[2];
static void tl_put(int s, u32 v) { if (g_tln[s] < 4096) g_tl[s][g_tln[s]] = v; g_tln[s]++; }
static void bitmap_put(int s, u8 *b) {
  tl_put(s, I32(b, 8)); tl_put(s, I32(b, 0xc)); tl_put(s, U16(b, 0x12) | (u32)U16(b, 0x14) << 16);
  s32 n = *(s16 *)(b + 0x12) * *(s16 *)(b + 0x14);
  tl_put(s, PTR(b, 4) && n > 0 ? hash_bytes(PTR(b, 4), (u32)n) : 0);
}
static void terrain_capture(int s, u8 *t) {
  g_tln[s] = 0;
  tl_put(s, U8(t, 0x20)); tl_put(s, (u32)I32(t, 0xc8)); tl_put(s, (u32)I32(t, 0xdc)); tl_put(s, (u32)I32(t, 0x1c4)); tl_put(s, (u32)I32(t, 0x1c8));
  tl_put(s, hash_bytes(t + 4, 9)); tl_put(s, hash_bytes(t + 0x1b4, 9)); tl_put(s, GLOBAL(0x004b0954, u32));
  u8 *m = t + 0xe4;
  tl_put(s, U8(m, 4)); for (int o = 0x10; o <= 0x14; o += 4) tl_put(s, (u32)I32(m, o)); for (int o = 0xbc; o <= 0xcc; o += 4) tl_put(s, (u32)I32(m, o));
  if (g_ObjDead) tl_put(s, hash_bytes((u8 *)g_ObjDead, (u32)(I32(m, 0x10) * I32(m, 0x10)) * 4));
  u8 *b = PTR(t, 0xe0);
  for (s32 i = 0; b && i < I32(t, 0xdc); i++, b += 0xdc) {
    tl_put(s, U8(b, 4)); tl_put(s, (u32)I32(b, 0x10)); tl_put(s, (u32)I32(b, 0x14));
    for (int o = 0xbc; o <= 0xd8; o += 4) if (o != 0xc8) tl_put(s, (u32)I32(b, o));
    tl_put(s, PTR(b, 0xc8) ? hash_bytes(PTR(b, 0xc8), (u32)I32(b, 0x14) * 2) : 0);
  }
  tl_put(s, U16(TS, 0)); tl_put(s, U16(TS, 2));
  for (u32 i = 0; PTR(TS, 8) && i < U16(TS, 0); i++) bitmap_put(s, PTR(TS, 8) + i * 0x24);
  for (u32 i = 0; PTR(TS, 0xc) && i < U16(TS, 2); i++) {
    u8 *a = PTR(TS, 0xc) + i * 0xe0;
    tl_put(s, U16(a, 0x28) | (u32)U16(a, 0x2a) << 16);
    for (s32 k = 0; PTR(a, 0x24) && k < *(s16 *)(a + 0x28); k++) bitmap_put(s, PTR(a, 0x24) + k * 0x24);
  }
}

/* WC3PORT_TERRAIN_AB=1: World_ReadTerrain loads each terrain a second time
   through the whole original (same CRT seed), compares what was read, logs
   the result and keeps the copy (a leak, debug only: freeing it closes
   files the game's terrain shares; the texture set and destroyed-object
   bits kept from the port's load) */
static void terrain_ab(u8 *t, const char *nm, u32 seed) {
  u32 seed_after = GLOBAL(0x004a834c, u32), info = GLOBAL(0x004b0954, u32);
  terrain_capture(1, t);
  u8 sv_ts[0x10];
  for (int i = 0; i < 0x10; i++) { sv_ts[i] = TS[i]; TS[i] = 0; }
  u32 *sv_dead = g_ObjDead;
  g_ObjDead = 0;
  GLOBAL(0x004a834c, u32) = seed;
  u8 *t2 = op_new(0x1d0);
  ORIG(0x00486f10, void(__fastcall *)(u8 *))(t2);
  ORIG(0x004834e0, void(__fastcall *)(u8 *))(t2 + 0x24);
  ORIG(0x0041f210, void(__fastcall *)(u8 *))(t2 + 0xe4);
  I32(t2, 0xe4) = 0x0049bd38; I32(t2, 0x1b4) = 0; I32(t2, 0x1b8) = 0; U8(t2, 0x1bc) = 0; I32(t2, 0) = 0x0049bd40;
  port_hooks_swap();
  ORIG(0x00437230, void(__thiscall *)(u8 *, const char *))(t2, nm);
  terrain_capture(0, t2);
  port_hooks_swap();
  /* the copy is kept, not destroyed: its dtor closes the terrain PAK files
     the game's own terrain still reads (later "Seek failed" / open errors) */
  for (int i = 0; i < 0x10; i++) TS[i] = sv_ts[i];
  g_ObjDead = sv_dead;
  GLOBAL(0x004a834c, u32) = seed_after; GLOBAL(0x004b0954, u32) = info;
  int b = g_tln[0] != g_tln[1];
  for (u32 i = 0; i < g_tln[0] && i < 4096; i++) if (g_tl[0][i] != g_tl[1][i]) { if (!b) log_fmt("  terrain A/B item %u: %x %x\n", i, g_tl[0][i], g_tl[1][i]); b++; }
  log_fmt("terrain A/B %s: %s (%u items, %d blocks, %u statics, %u animations)\n", nm, b ? "DIFFERENT" : "same", g_tln[1], (s32)g_tl[1][2], U16(TS, 0), U16(TS, 2));
}

const Test terrain_tests[] = {{"terrain helpers", t_thelp}, {"terrain spans", t_tspan}, {"terrain projection", t_tproj}, {"terrain draw", t_tdraw}, {"terrain view", t_tview}, {"terrain cells", t_tcells}, {"terrain height", t_theight}, {"terrain frame", t_tframe}, {0}};
#else
const Test terrain_tests[] = {{0}};
#endif
