/* The nav map's items: the player and the other ships (class 0x28) as
   marks, and the mission's areas (box 'B', cylinder 'C', sphere 'S'),
   with their positions scaled by the map scale. Ported from the assembly.

   Item: +0 vt, +4 kind, +8 scaled position, +0x14 world position.
   Ship item (0x8c, vt 0x49ce70): +0x24 the object (its position is
   replaced by the scaled one while the map is up), +0x28 mark, +0x4c
   target box, +0x70 player sprite. Box (0x38, 0x49ce80): +0x20 area,
   +0x24 its five extents. Cylinder (0x34, 0x49ce98): +0x20 area, +0x24 /
   +0x2c radius and height, +0x28 / +0x30 scaled. Sphere (0x110,
   0x49ce90): +0x20 area, +0x24 scaled radius, +0x28 radius, +0x2c the
   outline, +0x50 six spokes. The list: +0 items, +4 count. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define ObjectList_Next ORIG(0x00486a40, s32(__thiscall *)(u8 *, u8 *P32 *))
#define Vec3_MulMatrix ORIG(0x0046f683, void(__cdecl *)(s32 *, const void *))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define Int_MulDivTo ORIG(0x004290b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *, const s32 *))
#define FixedMul ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Vec3_LengthXY ORIG(0x0046ded0, s32 *(__thiscall *)(const s32 *, s32 *))
#define NavRoute_SpotVisited ORIG(0x004692d0, u8(__thiscall *)(u8 *, u8 *))
#define RenderList_PushGroup ORIG(0x00470090, void(__thiscall *)(u8 *, s32, s32))
#define RenderList_Add ORIG(0x0046fe80, void(__thiscall *)(u8 *, u8 *))
#define Mission_GetPlayerShip ORIG(0x00450e20, u8 *(__cdecl *)(void))

#define g_NavTarget GLOBAL(0x004a3f5c, u8 *P32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_NavScale GLOBAL(0x004b0bb8, s32)
#define g_NavView GLOBAL(0x004b17bc, u8 *P32)
#define g_ObjectList ((u8 *)0x004b2540)
#define g_ViewW GLOBAL(0x004b354c, s16)
#define g_ViewH GLOBAL(0x004b354e, s16)
#define g_ViewCx GLOBAL(0x004b3550, s16)
#define g_ViewCy GLOBAL(0x004b3552, s16)
#define g_ViewFx GLOBAL(0x004b3554, s32)
#define g_ViewFy GLOBAL(0x004b3558, s32)
#define g_ViewPos ((s32 *)0x004b355c)
#define g_ViewMatrix ((const void *)0x004b3568)
#define g_ViewNear GLOBAL(0x004b35b4, s32)
#define TAN(o) GLOBAL(0x004b3598 + (o), s32)
#define CLAMP(v) ((v) > 0x7d00 ? 0x7d00 : (v) < -0x7d00 ? -0x7d00 : (v))
#define SX(v) (g_ViewCx + ((v) >> 8))
#define SY(v) (g_ViewCy - ((v) >> 8))
static s32 iabs(s32 v) { return v < 0 ? -v : v; }
#define CP3(d, s) ((d)[0] = (s)[0], (d)[1] = (s)[1], (d)[2] = (s)[2])

/* 0044a070 */
s32 *__cdecl NavMap_ScaleVec(s32 *out, const s32 *v) {
  s32 t[3] = {v[0] / g_NavScale, v[1] / g_NavScale, v[2] / g_NavScale};
  CP3(out, t);
  return out;
}

/* 0044a0c0 */
s32 *__cdecl NavMap_ScaleScalar(s32 *out, s32 v) { *out = v / g_NavScale; return out; }

/* 0044b270 */
u8 *__thiscall NavItem_ctor(u8 *it, u32 kind, s32 x, s32 y, s32 z) {
  s32 t[3];
  PTR(it, 0) = (u8 *)0x0049ce78; U8(it, 4) = (u8)kind;
  I32(it, 0x14) = x; I32(it, 0x18) = y; I32(it, 0x1c) = z;
  I32(it, 8) = x; I32(it, 0xc) = y; I32(it, 0x10) = z;
  s32 *s = NavMap_ScaleVec(t, (s32 *)(it + 0x14));
  CP3((s32 *)(it + 8), s);
  return it;
}

/* 0044b2e0 */
void __fastcall NavItem_Rescale(u8 *it) {
  s32 t[3], *s = NavMap_ScaleVec(t, (s32 *)(it + 0x14));
  CP3((s32 *)(it + 8), s);
}

/* 0044b310 */
void __fastcall NavItemSphere_Rescale(u8 *it) {
  s32 t[3], *s = NavMap_ScaleVec(t, (s32 *)(it + 0x14));
  CP3((s32 *)(it + 8), s);
  I32(it, 0x24) = *NavMap_ScaleScalar(t, I32(it, 0x28));
}

/* 0044b360 */
u8 *__thiscall NavItemCylinder_ctor(u8 *it, u32 kind, u8 *area) {
  s32 p[3] = {I32(area, 0x24), I32(area, 0x28), I32(area, 0x2c)}, *s;
  PTR(it, 0) = (u8 *)0x0049ce78; U8(it, 4) = (u8)kind;
  CP3((s32 *)(it + 0x14), p);
  CP3((s32 *)(it + 8), p);
  s = NavMap_ScaleVec(p, (s32 *)(it + 0x14));
  CP3((s32 *)(it + 8), s);
  PTR(it, 0) = (u8 *)0x0049ce98; PTR(it, 0x20) = area;
  I32(it, 0x24) = I32(area, 0x31) << 8;
  I32(it, 0x2c) = I32(area, 0x35) << 8;
  s = NavMap_ScaleVec(p, (s32 *)(it + 0x14));
  CP3((s32 *)(it + 8), s);
  I32(it, 0x28) = *NavMap_ScaleScalar(p, I32(it, 0x24));
  I32(it, 0x30) = *NavMap_ScaleScalar(p, I32(it, 0x2c));
  return it;
}

/* 0044b450 */
void __fastcall NavItemCylinder_Rescale(u8 *it) {
  s32 t[3], *s = NavMap_ScaleVec(t, (s32 *)(it + 0x14));
  CP3((s32 *)(it + 8), s);
  I32(it, 0x28) = *NavMap_ScaleScalar(t, I32(it, 0x24));
  I32(it, 0x30) = *NavMap_ScaleScalar(t, I32(it, 0x2c));
}

/* 0044b4b0: the ship takes the scaled position */
void __fastcall NavItemPart_Rescale(u8 *it) {
  s32 t[3], *s = NavMap_ScaleVec(t, (s32 *)(it + 0x14));
  CP3((s32 *)(it + 8), s);
  CP3((s32 *)(PTR(it, 0x24) + 0x28), (s32 *)(it + 8));
}

/* the 0x8c ship item, with the object taking the scaled position */
static void ShipItem_Finish(u8 *it, u8 *obj) {
  s32 t[3], *s;
  PTR(it, 0x28) = (u8 *)0x0049ce88; PTR(it, 0x4c) = (u8 *)0x0049ce88; PTR(it, 0x70) = (u8 *)0x0049bc2c;
  PTR(it, 0) = (u8 *)0x0049ce70; PTR(it, 0x24) = obj;
  s = NavMap_ScaleVec(t, (s32 *)(it + 0x14));
  CP3((s32 *)(it + 8), s);
  CP3((s32 *)(PTR(it, 0x24) + 0x28), (s32 *)(it + 8));
}

/* the area record's object when it counts (on, with an active area) */
static u8 *NavArea(s32 i, s32 cnt) {
  u8 *rec = i < cnt ? PTR(g_Mission, 0x47) + i * 0x2d : 0;
  u8 *a = PTR(rec, 6);
  return a && U8(rec, 0) && U8(a, 0x30) ? a : 0;
}

/* 0044ad90 */
s32 __cdecl NavItems_Count(void) {
  s32 n = 0, cnt = I32(g_Mission, 0x43);
  for (s32 i = 0; i < cnt; i++) if (NavArea(i, cnt)) n++;
  u8 *P32 o = 0;
  for (;;) {
    if (o && PTR(o, 0x10)) o = PTR(o, 0x10);
    else if (!ObjectList_Next(g_ObjectList, &o)) break;
    if (!VT(o, 0xc, s32(__fastcall *)(u8 *))(o)) continue;
    if (VT(o, 0x1c, s32(__fastcall *)(u8 *))(o) == 0x28) n++;
  }
  return n;
}

/* 0044ae40 */
void __fastcall NavItems_Create(u8 *its) {
  u8 *it = op_new(0x8c);
  if (it) {
    u8 *ship = PTR(g_NavView, 0x5c);
    s32 p[3] = {I32(ship, 0x28), I32(ship, 0x2c), I32(ship, 0x30)}, *s;
    PTR(it, 0) = (u8 *)0x0049ce78; U8(it, 4) = 0x50;
    CP3((s32 *)(it + 0x14), p);
    CP3((s32 *)(it + 8), p);
    s = NavMap_ScaleVec(p, (s32 *)(it + 0x14));
    CP3((s32 *)(it + 8), s);
    ShipItem_Finish(it, ship);
  }
  PTR(PTR(its, 0), 0) = it;
  s32 k = 1;
  u8 *P32 o = 0;
  for (;;) {
    if (o && PTR(o, 0x10)) o = PTR(o, 0x10);
    else if (!ObjectList_Next(g_ObjectList, &o)) break;
    if (!VT(o, 0xc, s32(__fastcall *)(u8 *))(o)) continue;
    if (VT(o, 0x1c, s32(__fastcall *)(u8 *))(o) != 0x28) continue;
    if (PTR(g_NavView, 0x5c) == o) continue;
    it = op_new(0x8c);
    if (it) {
      NavItem_ctor(it, 0x50, I32(o, 0x28), I32(o, 0x2c), I32(o, 0x30));
      ShipItem_Finish(it, o);
    }
    PTR(PTR(its, 0), 4 * k) = it;
    k++;
  }
  s32 *pc = (s32 *)(g_Mission + 0x43), cnt = *pc;
  for (s32 i = 0; i < cnt; i++) {
    u8 *rec = *pc > i ? PTR(pc, 4) + i * 0x2d : 0;
    u8 *a = PTR(rec, 6);
    if (!a || !U8(rec, 0) || !U8(a, 0x30)) continue;
    switch ((s8)VT(a, 0, u32(__fastcall *)(u8 *))(a)) {
      case 0x42: {
        it = op_new(0x38);
        if (it) {
          s32 p[3] = {I32(a, 0x24), I32(a, 0x28), I32(a, 0x2c)}, t[3], *s;
          PTR(it, 0) = (u8 *)0x0049ce78; U8(it, 4) = 0x42;
          CP3((s32 *)(it + 0x14), p);
          CP3((s32 *)(it + 8), p);
          s = NavMap_ScaleVec(t, (s32 *)(it + 0x14));
          CP3((s32 *)(it + 8), s);
          PTR(it, 0) = (u8 *)0x0049ce80; PTR(it, 0x20) = a;
          for (int j = 0; j < 5; j++) I32(it, 0x24 + 4 * j) = I32(a, 0x31 + 4 * j);
        }
        PTR(PTR(its, 0), 4 * k) = it;
        k++;
        break;
      }
      case 0x43: {
        u8 *m = op_new(0x34);
        it = m ? NavItemCylinder_ctor(m, 0x43, a) : 0;
        PTR(PTR(its, 0), 4 * k) = it;
        k++;
        break;
      }
      case 0x53: {
        it = op_new(0x110);
        if (it) {
          NavItem_ctor(it, 0x53, I32(a, 0x24), I32(a, 0x28), I32(a, 0x2c));
          PTR(it, 0x2c) = (u8 *)0x0049ce88;
          for (int j = 0; j < 6; j++) PTR(it, 0x50 + 0x20 * j) = (u8 *)0x0049ce2c;
          PTR(it, 0) = (u8 *)0x0049ce90; PTR(it, 0x20) = a;
          I32(it, 0x28) = I32(it, 0x24) = I32(a, 0x31) << 8;
          NavItemSphere_Rescale(it);
        }
        PTR(PTR(its, 0), 4 * k) = it;
        k++;
        break;
      }
    }
  }
}

/* 0044b500 */
void __thiscall NavItems_Build(u8 *its, u8 *view) {
  g_NavView = view;
  s32 n = NavItems_Count();
  I32(its, 4) = n;
  PTR(its, 0) = op_new((u32)n << 2);
  NavItems_Create(its);
}

/* 0044b530 */
void __fastcall NavItems_DrawAll(u8 *its) {
  for (s32 i = 0; i < I32(its, 4); i++) {
    u8 *it = PTR(PTR(its, 0), 4 * i);
    VT(it, 4, void(__fastcall *)(u8 *))(it);
  }
}

/* 0044b730: scale 1 puts the ships back */
void __fastcall NavItems_Free(u8 *its) {
  s32 sv = g_NavScale;
  g_NavScale = 1;
  for (s32 i = 0; i < I32(its, 4); i++) {
    u8 *it = PTR(PTR(its, 0), 4 * i);
    VT(it, 0, void(__fastcall *)(u8 *))(it);
    op_delete(PTR(PTR(its, 0), 4 * i));
    PTR(PTR(its, 0), 4 * i) = 0;
  }
  op_delete(PTR(its, 0));
  PTR(its, 0) = 0;
  g_NavScale = sv;
}

/* 0044b560: the next ship after cur (class 0x3c..0x60, in front, on
   screen, not the player), or none */
u8 *__thiscall NavItems_NextTarget(u8 *its, u8 *cur) {
  s32 i = 0;
  if (cur) {
    s32 n = I32(its, 4);
    u8 *P32 *l = (u8 *P32 *)PTR(its, 0);
    for (s32 k = 0; k < n; k++)
      if (U8(l[k], 4) == 0x50 && PTR(l[k], 0x24) == cur) { i = k + 1; break; }
  }
  for (; i < I32(its, 4); i++) {
    u8 *it = PTR(PTR(its, 0), 4 * i);
    if (U8(it, 4) != 0x50) continue;
    u8 *o = PTR(it, 0x24);
    if (I32(o, 0xd4) < 0x3c || I32(o, 0xd4) > 0x60) continue;
    s32 v[3] = {I32(o, 0x28) - g_ViewPos[0], I32(o, 0x2c) - g_ViewPos[1], I32(o, 0x30) - g_ViewPos[2]};
    Vec3_MulMatrix(v, g_ViewMatrix);
    if (v[1] <= g_ViewNear) continue;
    if (Mission_GetPlayerShip() == o) continue;
    s32 x = SX(Int_MulDiv(v[0], g_ViewFx, v[1])); x = CLAMP(x);
    s32 y = SY(Int_MulDiv(v[2], g_ViewFy, v[1])); y = CLAMP(y);
    if (x < 0 || g_ViewW < x || y < 0 || g_ViewH < y) continue;
    return o;
  }
  return 0;
}

/* 0044ab80 */
void __fastcall NavItemPart_Draw(u8 *it) {
  s32 v[3] = {I32(it, 8) - g_ViewPos[0], I32(it, 0xc) - g_ViewPos[1], I32(it, 0x10) - g_ViewPos[2]};
  Vec3_MulMatrix(v, g_ViewMatrix);
  s32 d = v[1] >> 8;
  if (d << 8 <= g_ViewNear) return;
  s32 x = SX(Int_MulDiv(v[0], g_ViewFx, v[1])); x = CLAMP(x);
  s32 y = SY(Int_MulDiv(v[2], g_ViewFy, v[1])); y = CLAMP(y);
  if (x < 0 || g_ViewW < x || y < 0 || g_ViewH < y) return;
  RenderList_PushGroup(g_RenderList, d, 1);
  if (Mission_GetPlayerShip() == PTR(it, 0x24)) {
    I32(it, 0x80) = -1;
    I32(it, 0x7c) = I32(g_Mission, 0x1c6);
    u8 *p = it + 0x70;
    I32(p, 0xc) = I32(g_Mission, 0x2e3); I32(p, 0x14) = x; I32(p, 0x18) = y; I32(p, 4) = d; I32(p, 0x10) = 0;
    RenderList_Add(g_RenderList, p);
    return;
  }
  u8 *o = PTR(it, 0x24);
  s32 col = I32(o, 0x70) > -1 ? 0x17 : 8;
  if (o == g_NavTarget) {
    col = 0x1f;
    I32(it, 0x58) = x; I32(it, 0x5c) = y; I32(it, 0x60) = 0x1f; I32(it, 0x64) = 6; I32(it, 0x68) = 6; U8(it, 0x6c) = 0; I32(it, 0x50) = d;
    RenderList_Add(g_RenderList, it + 0x4c);
  }
  I32(it, 0x34) = x; I32(it, 0x38) = y; I32(it, 0x3c) = col; I32(it, 0x2c) = d; I32(it, 0x40) = 2; I32(it, 0x44) = 2; U8(it, 0x48) = 1;
  RenderList_Add(g_RenderList, it + 0x28);
}

/* 0044aac0 (not split out by Ghidra): a view point to the screen, 24.8 */
static s32 *NavItem_Project(s32 *out, s32 x, s32 y, s32 z) {
  s32 sx = SX(Int_MulDiv(x, g_ViewFx, y)); sx = CLAMP(sx) << 8;
  s32 sy = SY(Int_MulDiv(z, g_ViewFy, y)); sy = CLAMP(sy) << 8;
  out[0] = sx; out[1] = sy;
  return out;
}

/* a spoke from the centre to a projected end, as a line item */
static void Spoke(u8 *l, s32 sx, s32 sy, s32 ex, s32 ey, s32 d, s32 col) {
  I32(l, 0xc) = sx; I32(l, 0x10) = sy; I32(l, 0x14) = ex >> 8; I32(l, 0x18) = ey >> 8; U8(l, 0x1c) = (u8)col; I32(l, 4) = d;
  RenderList_Add(g_RenderList, l);
}

/* 0044a0f0: an ellipse for the outline and spokes to the six axis
   points, when the whole sphere is in front and in view */
void __fastcall NavItemSphere_Draw(u8 *it) {
  s32 r = I32(it, 0x24);
  s32 C[3] = {I32(it, 8) - g_ViewPos[0], I32(it, 0xc) - g_ViewPos[1], I32(it, 0x10) - g_ViewPos[2]};
  s32 V[6][3];
  for (int k = 0; k < 6; k++) CP3(V[k], C);
  V[0][0] -= r; V[1][0] += r; V[2][1] -= r; V[3][1] += r; V[4][2] -= r; V[5][2] += r;
  Vec3_MulMatrix(C, g_ViewMatrix);
  for (int k = 0; k < 6; k++) Vec3_MulMatrix(V[k], g_ViewMatrix);
  s32 cy = C[1];
  if (iabs(cy) < r) return;
  if (g_ViewNear + r >= C[1]) return;
  if (iabs(C[2]) > FixedMul(r, TAN(0)) + FixedMul(cy, TAN(8))) return;
  if (FixedMul(r, TAN(4)) + FixedMul(cy, TAN(0xc)) < iabs(C[0])) return;
  s32 T[3], S[3], L34, L40, *p;
  CP3(T, C);
  s32 px = SX(Int_MulDiv(T[0], g_ViewFx, T[1])); px = CLAMP(px) << 8;
  s32 py = SY(Int_MulDiv(T[2], g_ViewFy, T[1])); py = CLAMP(py) << 8;
  /* the radius across */
  s32 q = SX(Int_MulDiv(C[0] + r, g_ViewFx, C[1])); q = CLAMP(q) << 8;
  S[0] = 0;
  T[0] = q - px; T[1] = 0;
  s32 rx = *Vec3_LengthXY(T, S);
  /* (towards the viewer: worked out, not used) */
  CP3(T, C); T[1] = C[1] + r;
  CP3(S, T);
  q = SX(*Int_MulDivTo(&L40, &S[0], &g_ViewFx, &S[1])); T[0] = CLAMP(q) << 8;
  q = SY(Int_MulDiv(S[2], g_ViewFy, S[1])); q = CLAMP(q) << 8;
  S[0] = T[0] - px; T[0] = S[0]; T[1] = q - py;
  Vec3_LengthXY(T, S);
  /* the radius up */
  q = SY(Int_MulDiv(C[2] + r, g_ViewFy, C[1])); q = CLAMP(q) << 8;
  T[0] = 0; T[1] = q - py;
  s32 ry = *Vec3_LengthXY(T, S);
  s32 col = 8;
  if (NavRoute_SpotVisited(PTR(g_NavView, 0x4c), PTR(it, 0x20))) col = 0x17;
  if (PTR(g_NavView, 0x50) == PTR(it, 0x20)) col = 0x1f;
  if (iabs(px + rx) <= 0 || g_ViewW << 8 <= iabs(px - rx) || iabs(py + ry) <= 0 || g_ViewH << 8 <= iabs(py - ry)) return;
  s32 d = cy >> 8;
  RenderList_PushGroup(g_RenderList, d, 1);
  s32 sx = px >> 8, sy = py >> 8;
  I32(it, 0x38) = sx; I32(it, 0x3c) = sy; I32(it, 0x40) = col; U8(it, 0x4c) = 0; I32(it, 0x30) = d;
  I32(it, 0x44) = rx >> 8; I32(it, 0x48) = ry >> 8;
  RenderList_Add(g_RenderList, it + 0x2c);
  CP3(T, V[0]);
  q = SX(*Int_MulDivTo(&L34, &T[0], &g_ViewFx, &T[1])); S[0] = CLAMP(q) << 8;
  q = SY(Int_MulDiv(T[2], g_ViewFy, T[1])); S[1] = CLAMP(q) << 8;
  I32(it, 0x5c) = sx; I32(it, 0x60) = sy; I32(it, 0x64) = S[0] >> 8; I32(it, 0x54) = d; I32(it, 0x68) = S[1] >> 8; U8(it, 0x6c) = (u8)col;
  RenderList_Add(g_RenderList, it + 0x50);
  CP3(T, V[1]);
  q = SX(*Int_MulDivTo(&L40, &T[0], &g_ViewFx, &T[1])); S[0] = CLAMP(q) << 8;
  q = SY(*Int_MulDivTo(&L34, &T[2], &g_ViewFy, &T[1])); q = CLAMP(q) << 8;
  I32(it, 0x7c) = sx; I32(it, 0x80) = sy; I32(it, 0x84) = S[0] >> 8; I32(it, 0x88) = q >> 8; U8(it, 0x8c) = (u8)col; I32(it, 0x74) = d;
  RenderList_Add(g_RenderList, it + 0x70);
  for (int k = 2; k < 6; k++) {
    p = NavItem_Project(T, V[k][0], V[k][1], V[k][2]);
    Spoke(it + 0x50 + 0x20 * k, sx, sy, p[0], p[1], d, col);
  }
}

const Hook navitems_hooks[] = {
  {0x0044a070, (void *)NavMap_ScaleVec, "NavMap_ScaleVec"}, {0x0044a0c0, (void *)NavMap_ScaleScalar, "NavMap_ScaleScalar"},
  {0x0044a0f0, (void *)NavItemSphere_Draw, "NavItemSphere_Draw"}, {0x0044ab80, (void *)NavItemPart_Draw, "NavItemPart_Draw"},
  {0x0044ad90, (void *)NavItems_Count, "NavItems_Count"}, {0x0044ae40, (void *)NavItems_Create, "NavItems_Create"},
  {0x0044b270, (void *)NavItem_ctor, "NavItem_ctor"}, {0x0044b2e0, (void *)NavItem_Rescale, "NavItem_Rescale"},
  {0x0044b310, (void *)NavItemSphere_Rescale, "NavItemSphere_Rescale"}, {0x0044b360, (void *)NavItemCylinder_ctor, "NavItemCylinder_ctor"},
  {0x0044b450, (void *)NavItemCylinder_Rescale, "NavItemCylinder_Rescale"}, {0x0044b4b0, (void *)NavItemPart_Rescale, "NavItemPart_Rescale"},
  {0x0044b500, (void *)NavItems_Build, "NavItems_Build"}, {0x0044b530, (void *)NavItems_DrawAll, "NavItems_DrawAll"},
  {0x0044b560, (void *)NavItems_NextTarget, "NavItems_NextTarget"}, {0x0044b730, (void *)NavItems_Free, "NavItems_Free"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: items over random ships and areas, with stubs that fold
   their arguments; new is a bump allocator that sometimes fails */
static u8 g_ni_ar[0x1500];
enum { NI_ITS = 0, NI_LIST = 0x10, NI_IT = 0x60 /* 0x110 */, NI_POOL = 0x180 /* 5 x 0xe0 */, NI_AREA = 0x600 /* 4 x 0x48 */,
  NI_REC = 0x720 /* 6 x 45 */, NI_MIS = 0x840 /* 0x2f0 */, NI_VIEW = 0xb40, NI_HEAP = 0xba0 /* 0x800 */, NI_TI = 0x13a0 /* 6 x 0x28 */ };
static void *g_ni_ovt[8], *g_ni_avt[2], *g_ni_ivt[2];
static u32 g_ni_k, g_ni_n, g_ni_seen, g_ni_heap, g_ni_nx, g_ni_sp;
#define IB(o) (g_ni_ar + (o))
static u32 nih(u32 k) { u32 x = g_ni_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 nis(s32 lo, s32 hi) { return lo + (s32)(nih(g_ni_n++) % (u32)(hi - lo + 1)); }
static s32 nir(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void ni_fold(u32 v) { if (v - (g_ni_sp - 0x10000) < 0x20000) v = 0x57ac0000; g_ni_seen = g_ni_seen * 31 + v; }
static s32 ni_any(u32 ecx, const u32 *a) { (void)ecx; (void)a; return (s32)nih(0x1000 + g_ni_n++); }
static s32 ni_t1(u32 ecx, const u32 *a) { ni_fold(ecx); ni_fold(a[0]); return 0; }
static s32 ni_t2(u32 ecx, const u32 *a) { ni_fold(ecx); ni_fold(a[0]); ni_fold(a[1]); return 0; }
static s32 ni_this(u32 ecx, const u32 *a) { ni_fold(ecx); return 0; }
static s32 ni_new(u32 ecx, const u32 *a) {
  ni_fold(a[0]);
  if (a[0] != 0x8c && a[0] != 0x38 && a[0] != 0x34 && a[0] != 0x110 ? 0 : !nis(0, 7)) return 0;
  u32 n = (a[0] + 15) & ~15u;
  if (g_ni_heap + n > 0x800) return 0;
  u8 *p = IB(NI_HEAP) + g_ni_heap;
  g_ni_heap += n;
  return (s32)p;
}
static s32 ni_del(u32 ecx, const u32 *a) { ni_fold(a[0]); return 0; }
static s32 ni_next(u32 ecx, const u32 *a) {
  if (g_ni_nx++ >= 5 || !nis(0, 5)) return 0;
  *(u8 *P32 *)a[0] = IB(NI_POOL) + 0xe0 * nis(0, 4);
  return 1;
}
static s32 ni_valid(u32 ecx, const u32 *a) { return I32(ecx, 0xd8); }
static s32 ni_class(u32 ecx, const u32 *a) { return I32(ecx, 0xdc); }
static s32 ni_kind(u32 ecx, const u32 *a) { return I32(ecx, 0x44); }
static s32 ni_mul(u32 ecx, const u32 *a) {
  s32 *v = (s32 *)a[0], t0 = v[0], t1 = v[1], t2 = v[2];
  ni_fold(a[1]); ni_fold((u32)t0); ni_fold((u32)t1); ni_fold((u32)t2);
  v[0] = t0 - (t2 >> 2); v[1] = t1 + (t0 >> 3); v[2] = t2 + (t1 >> 3);
  return 0;
}
static s32 ni_md(s32 a, s32 b, s32 c) { ni_fold((u32)a); ni_fold((u32)b); ni_fold((u32)c); return (s32)(nih(0x2000 + (((u32)a ^ (u32)b * 3 ^ (u32)c * 7) & 0xfff)) % 0x40000) - 0x20000; }
static s32 ni_muldiv(u32 ecx, const u32 *a) { return ni_md((s32)a[0], (s32)a[1], (s32)a[2]); }
static s32 ni_muldivto(u32 ecx, const u32 *a) { ni_fold(a[0]); ni_fold(a[2]); *(s32 *)a[0] = ni_md(*(s32 *)a[1], *(s32 *)a[2], *(s32 *)a[3]); return (s32)a[0]; }
static s32 ni_fm(u32 ecx, const u32 *a) { ni_fold(a[0]); ni_fold(a[1]); return (s32)(((long long)(s32)a[0] * (s32)a[1]) >> 16); }
static s32 ni_len(u32 ecx, const u32 *a) {
  s32 *v = (s32 *)ecx;
  ni_fold(ecx); ni_fold(a[0]); ni_fold((u32)v[0]); ni_fold((u32)v[1]);
  *(s32 *)a[0] = iabs(v[0]) + (iabs(v[1]) >> 1);
  return (s32)a[0];
}
static s32 ni_bit(u32 ecx, const u32 *a) { ni_fold(ecx); ni_fold(a[0]); return nis(0, 1); }
static s32 ni_add(u32 ecx, const u32 *a) { ni_fold(ecx); for (int i = 0; i < 8; i++) ni_fold(((u32 *)a[0])[i]); return 0; }
static s32 ni_player(u32 ecx, const u32 *a) { return nis(0, 2) ? (s32)(IB(NI_POOL) + 0xe0 * nis(0, 4)) : 0; }
static int t_navitems(void) {
  static TraceDef defs[] = {
    {0x491080, 1, 0, 1, 0, 0, ni_new}, {0x490810, 1, 0, 1, 0, 0, ni_del}, {0x486a40, 1, 1, 0, 0, 0, ni_next}, {0x46f683, 2, 0, 1, 0, 0, ni_mul},
    {0x46eade, 3, 0, 1, 0, 0, ni_muldiv}, {0x4290b0, 4, 0, 1, 0, 0, ni_muldivto}, {0x46eacf, 2, 0, 1, 0, 0, ni_fm}, {0x46ded0, 1, 1, 0, 0, 0, ni_len},
    {0x4692d0, 1, 1, 0, 0, 0, ni_bit}, {0x470090, 2, 1, 0, 0, 0, ni_t2}, {0x46fe80, 1, 1, 0, 0, 0, ni_add}, {0x450e20, 0, 0, 1, 0, 0, ni_player},
    {0, 0, 1, 0, 0, 0, ni_valid}, {0, 0, 1, 0, 0, 0, ni_class},   /* 12 / 13: object vt +0xc / +0x1c */
    {0, 0, 1, 0, 0, 0, ni_kind},                                   /* 14: area vt +0 */
    {0, 0, 1, 0, 0, 0, ni_this}, {0, 0, 1, 0, 0, 0, ni_this},      /* 15 / 16: item vt +0 / +4 */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  (void)ni_any; (void)ni_t1;
  static const u32 rg[][2] = {{0x4a3f5c, 4}, {0x4a41ac, 4}, {0x4a5a48, 4}, {0x4b0bb8, 4}, {0x4b17bc, 4}, {0x4b3548, 0x70}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0x84 };
  static u8 save[sizeof g_ni_ar], mout[2][sizeof g_ni_ar], gsave[NG], gin[NG], gout[2][NG];
  #define NIG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *g = (u8 *)rg[r][0] + i; body; } }
  NIG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof navitems_hooks / sizeof navitems_hooks[0] - 1 };
  static const u32 ivts[] = {0x49ce70, 0x49ce78, 0x49ce80, 0x49ce90, 0x49ce98};
  for (int it = 0; it < 16000; it++) {
    const Hook *hk = &navitems_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_ni_ar, sizeof g_ni_ar);
    for (int i = 0; i < 8; i++) g_ni_ovt[i] = 0;
    g_ni_ovt[3] = g_trace_thunks[12]; g_ni_ovt[7] = g_trace_thunks[13];
    g_ni_avt[0] = g_trace_thunks[14]; g_ni_ivt[0] = g_trace_thunks[15]; g_ni_ivt[1] = g_trace_thunks[16];
    u8 *m = IB(NI_MIS), *view = IB(NI_VIEW), *its = IB(NI_ITS), *ti = IB(NI_IT);
    /* ships */
    for (int k = 0; k < 5; k++) {
      u8 *o = IB(NI_POOL) + 0xe0 * k;
      PTR(o, 0) = (u8 *)g_ni_ovt; PTR(o, 0x10) = k < 4 && !nir(0, 2) ? IB(NI_POOL) + 0xe0 * (k + 1) : 0;
      for (int j = 0; j < 3; j++) I32(o, 0x28 + 4 * j) = nir(-0x100000, 0x100000);
      I32(o, 0x70) = nir(-2, 1); I32(o, 0xd4) = nir(0, 2) ? nir(0x3b, 0x61) : nir(0, 0x80);
      I32(o, 0xd8) = nir(0, 3) != 0; I32(o, 0xdc) = nir(0, 2) ? 0x28 : 0x32;
    }
    /* areas and their records */
    s32 na = nir(0, 6);
    I32(m, 0x43) = na; PTR(m, 0x47) = IB(NI_REC);
    for (int k = 0; k < 4; k++) {
      u8 *a = IB(NI_AREA) + 0x48 * k;
      PTR(a, 0) = (u8 *)g_ni_avt; U8(a, 0x30) = (u8)nir(0, 3);
      static const s32 kinds[] = {0x42, 0x43, 0x53, 0x53, 0x41, 0x142};
      I32(a, 0x44) = kinds[nir(0, 5)];
      for (int j = 0; j < 3; j++) I32(a, 0x24 + 4 * j) = nir(-0x100000, 0x100000);
      for (int j = 0; j < 5; j++) I32(a, 0x31 + 4 * j) = nir(0, 0x4000);
    }
    for (int k = 0; k < 6; k++) { u8 *rc = IB(NI_REC) + 45 * k; U8(rc, 0) = (u8)nir(0, 3); PTR(rc, 6) = nir(0, 4) ? IB(NI_AREA) + 0x48 * nir(0, 3) : 0; }
    /* the view and the list */
    PTR(view, 0x4c) = IB(NI_MIS) + 0x95; PTR(view, 0x50) = nir(0, 2) ? 0 : IB(NI_AREA) + 0x48 * nir(0, 3); PTR(view, 0x5c) = IB(NI_POOL) + 0xe0 * nir(0, 4);
    s32 nl = nir(0, 6);
    PTR(its, 0) = IB(NI_LIST); I32(its, 4) = nl;
    for (int k = 0; k < 6; k++) {
      u8 *e = IB(NI_TI) + 0x28 * k;
      PTR(IB(NI_LIST), 4 * k) = e;
      PTR(e, 0) = (u8 *)g_ni_ivt; U8(e, 4) = (u8)(nir(0, 3) ? 0x50 : 0x53); PTR(e, 0x24) = IB(NI_POOL) + 0xe0 * nir(0, 4);
    }
    /* the test item */
    PTR(ti, 0) = (u8 *)ivts[nir(0, 4)]; PTR(ti, 0x20) = IB(NI_AREA) + 0x48 * nir(0, 3); PTR(ti, 0x24) = IB(NI_POOL) + 0xe0 * nir(0, 4);
    if (x == 0x0044a0f0 || x == 0x0044b310 || x == 0x0044b450) for (int j = 0x24; j < 0x34; j += 4) I32(ti, j) = nir(0, 0x40000);
    for (int j = 0; j < 3; j++) I32(ti, 8 + 4 * j) = nir(-0x80000, 0x80000);
    if (x == 0x0044a0f0 && nir(0, 1)) { I32(ti, 8) = g_ViewPos[0]; I32(ti, 0xc) = 0; I32(ti, 0x10) = 0; }
    /* globals */
    NIG(*g = (u8)rng_next());
    g_NavTarget = nir(0, 1) ? IB(NI_POOL) + 0xe0 * nir(0, 4) : 0; g_Mission = m; g_RenderList = (u8 *)0x00ab0000;
    static const s32 scales[] = {1, 2, 3, 5, 8, -3};
    g_NavScale = scales[nir(0, 5)]; g_NavView = view;
    g_ViewW = (s16)nir(100, 640); g_ViewH = (s16)nir(100, 480); g_ViewCx = (s16)nir(0, 640); g_ViewCy = (s16)nir(0, 480);
    g_ViewFx = nir(0x100, 0x20000); g_ViewFy = nir(0x100, 0x20000);
    for (int k = 0; k < 3; k++) g_ViewPos[k] = nir(-0x40000, 0x40000);
    if (x == 0x0044a0f0 && nir(0, 1)) { g_ViewPos[0] = 0; g_ViewPos[1] = -0x100000; g_ViewPos[2] = 0; }
    for (int k = 0; k < 4; k++) TAN(4 * k) = nir(0x2000, 0x10000);
    g_ViewNear = nir(0x100, 0x1000);
    NIG(gin[o] = *g);
    u32 seed = rng_next(), a1 = rng_next();
    s32 args[4] = {nir(-0x100000, 0x100000), nir(-0x100000, 0x100000), nir(-0x100000, 0x100000), nir(-0x100000, 0x100000)};
    u8 *cur = nir(0, 2) ? IB(NI_POOL) + 0xe0 * nir(0, 4) : 0;
    for (u32 i = 0; i < sizeof g_ni_ar; i++) save[i] = g_ni_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_ni_ar; i++) g_ni_ar[i] = save[i];
      NIG(*g = gin[o]);
      u32 here; g_ni_sp = (u32)&here;
      g_ni_seen = 0; g_ni_k = seed; g_ni_n = 0; g_ni_heap = 0; g_ni_nx = 0;
      void *fn = s ? hk->fn : (void *)x;
      s32 out[3] = {0, 0, 0};
      trace_begin(defs, ND);
      switch (x) {
        case 0x0044a070: ret[s] = (u32)((s32 *(__cdecl *)(s32 *, const s32 *))fn)(out, args) - (u32)out; ret[s] ^= (u32)(out[0] ^ out[1] * 3 ^ out[2] * 5); break;
        case 0x0044a0c0: ret[s] = (u32)((s32 *(__cdecl *)(s32 *, s32))fn)(out, args[0]) - (u32)out; ret[s] ^= (u32)out[0]; break;
        case 0x0044ad90: ret[s] = (u32)((s32(__cdecl *)(void))fn)(); break;
        case 0x0044b270: ret[s] = (u32)((u8 *(__thiscall *)(u8 *, u32, s32, s32, s32))fn)(ti, a1, args[0], args[1], args[2]); break;
        case 0x0044b360: ret[s] = (u32)((u8 *(__thiscall *)(u8 *, u32, u8 *))fn)(ti, a1, IB(NI_AREA) + 0x48 * (a1 % 4)); break;
        case 0x0044b500: ((void(__thiscall *)(u8 *, u8 *))fn)(its, view); break;
        case 0x0044b560: ret[s] = (u32)((u8 *(__thiscall *)(u8 *, u8 *))fn)(its, cur); break;
        case 0x0044ae40: I32(its, 4) = 16; ((void(__fastcall *)(u8 *))fn)(its); break;
        case 0x0044b530: case 0x0044b730: ((void(__fastcall *)(u8 *))fn)(its); break;
        default: ((void(__fastcall *)(u8 *))fn)(ti); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_ni_seen;
      NIG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_ni_ar; i++) mout[s][i] = g_ni_ar[i];
    }
    int d = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    NIG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_ni_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  NIG(*g = gsave[o]);
  return bad;
}
const Test navitems_tests[] = {{"nav items", t_navitems}, {0}};
#else
const Test navitems_tests[] = {{0}};
#endif
