/* Collision: the extent classes (box / sphere / link, double dispatch),
   the swept-sphere and extent pair tests, the broad-phase grid and the
   frame's collision list. Ported from the assembly.

   Extent (vtable 0x49b550): +4 next, +8 name[8] + NUL, +0x14 radius,
   +0x18 centre. Box (0x3c, vt 0x49b568): +0x24/+0x28 x max/min, +0x2c/
   +0x30 y, +0x34/+0x38 z. Sphere (0x24, vt 0x49b598). Link (0x30, vt
   0x49b580): +0x24 a direction (the owner's velocity: an infinite line).
   Slots: [0] Collide(other) [1] VsSphere [2] VsBox [3] VsLink [4] SetPoint
   [5] DrawDebug. Collide flips g_ExtFlip and calls other->Vs<own class>;
   the flag says which object's frame (M1 0x4a9bb0 for A, M2 0x4a9be8 for
   B) the test runs in. g_ExtOff (0x4a9c10) is B's position minus A's.
   ExtentList (an ObjectType's +0x28): +0 first, +8/+0xc cursor, +0x10
   bounding radius, +0x14 count, +0x18 flag.

   CollisionPair (0x24): +0 A, +4 B, +8/+0xc names of the extents that
   hit ("NONE"), +0x10 0x100, +0x14/+0x18 results, +0x1c/+0x20 the extent
   lists. CollisionList (*0x4a2704): +0 15 pairs, +4 count, +8 grid.
   CollisionGrid (0x2448): +0 16 large objects (bounding radius 0x80 or
   more), +0x40 count, +0x44 256 hashed cells of 0x20 (+0 key, +4 overflow
   cell, +8 three objects), +0x2044 256 active objects (flag 0x20), +0x2444
   count. A cell is 0x10000 units; keys hash on bits 16..25 of x, y, z.

   ExtentBox_DrawDebug (0040da40) is not ported: debug drawing that reads
   uninitialised stack bytes for its clipped corners. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *))
#define File_ReadByte ORIG(0x00483e30, u8(__fastcall *)(void *))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(void *))
#define Name8_Read ORIG(0x00489900, void(__thiscall *)(char *, void *))
#define FixedMul ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedDiv ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define ApproxLen ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const s32 *))
#define MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const s32 *))
#define Matrix3_Copy ORIG(0x0046e130, s32 *(__thiscall *)(s32 *, const s32 *))
#define Matrix3_ctor ORIG(0x0046e0c0, s32 *(__fastcall *)(s32 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Vec3_AngleBetween ORIG(0x0046dda0, s32 *(__thiscall *)(const s32 *, s32 *, const s32 *))
#define AngleSin ORIG(0x0046f970, s32 *(__cdecl *)(s32 *, const s32 *))
#define Terrain_HeightAt ORIG(0x0045bf10, s32 *(__thiscall *)(u8 *, s32 *, s32 *, s32 *, u32))
#define ObjectCells_MarkDestroyed ORIG(0x00449040, void(__thiscall *)(u8 *, u8 *))
#define ObjectList_RemoveAndDelete ORIG(0x00486970, u8(__thiscall *)(u8 *, u8 *))
#define CameraManager_StartVictimCam ORIG(0x0045b4d0, void(__thiscall *)(u8 *, u8 *, u8 *))

#define g_ExtFlip GLOBAL(0x004a099c, u8)
#define g_ExtM1 ((s32 *)0x004a9bb0)
#define g_ExtM2 ((s32 *)0x004a9be8)
#define g_ExtOff ((s32 *)0x004a9c10)
#define g_SegP0 ((s32 *)0x004a9bd8)
#define g_SegP1 ((s32 *)0x004a9ba0)
#define g_RadA GLOBAL(0x004a3f98, s32)
#define g_RadB GLOBAL(0x004a3f9c, s32)
#define g_ExtCntA GLOBAL(0x004a3fa0, s32)
#define g_ExtCntB GLOBAL(0x004a3fa4, s32)
#define g_PosA ((s32 *)0x004b1780)
#define g_PosB ((s32 *)0x004b1760)
#define g_VelA ((s32 *)0x004b17a0)
#define g_VelB ((s32 *)0x004b1790)
#define g_HitTime GLOBAL(0x004b176c, s32)
#define g_ZeroVec ((s32 *)0x004b1938)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_Terrain GLOBAL(0x004a2708, u8 *P32)
#define g_CollList GLOBAL(0x004a2704, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_PlayerOwnedCollide GLOBAL(0x004a2ca0, u8)
#define g_HitResult GLOBAL(0x004a57fc, u8)
#define g_ObjectList ((u8 *)0x004b2540)
#define g_CameraManager ((u8 *)0x004b1830)
#define VT_EXTENT 0x0049b550
#define VT_BOX 0x0049b568
#define VT_LINK 0x0049b580
#define VT_SPHERE 0x0049b598
#define S_NONE ((u8 *)0x004a2720)
#define S_BIGSPHER ((const char *)0x004a09c0)

static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
static u8 ext_call(u8 *e, int slot, u8 *arg) { return ((u8(__thiscall *)(u8 *, u8 *))VT(e)[slot])(e, arg); }
static void flip(void) { g_ExtFlip = g_ExtFlip == 0; }
static u8 *obj_type(u8 *o) { return ((u8 *(__fastcall *)(u8 *))VT(o)[3])(o); }
static s32 obj_kind(u8 *o) { return ((s32(__fastcall *)(u8 *))VT(o)[7])(o); }
static s32 *obj_vel(u8 *o, s32 *out) { return ((s32 *(__thiscall *)(u8 *, s32 *))VT(o)[8])(o, out); }

/* ---- extents */

/* 0040d230 / 0040d250: static constructors of the two frame matrices */
void __cdecl ExtentM1_StaticCtor(void) { Matrix3_ctor(g_ExtM1); }
void __cdecl ExtentM2_StaticCtor(void) { Matrix3_ctor(g_ExtM2); }

/* 0040d2c0: a long, sign-extended from 24 bits */
s32 *__cdecl File_ReadInt24(s32 *out, void *iff) {
  *out = File_ReadLong(iff) << 8;
  *out >>= 8;
  return out;
}

static void ext_base(u8 *e, u32 vt) {
  I32(e, 8) = 0; I32(e, 0xc) = 0; U8(e, 0x10) = 0;
  I32(e, 0) = VT_EXTENT; I32(e, 4) = 0;
  I32(e, 0) = (s32)vt;
}

/* 0040d5e0 */
void __thiscall ExtentBox_Init(u8 *e, s32 *x0, s32 *x1, s32 *y0, s32 *y1, s32 *z0, s32 *z1, const char *name) {
  if (*x1 > *x0) { I32(e, 0x24) = *x1; I32(e, 0x28) = *x0; } else { I32(e, 0x24) = *x0; I32(e, 0x28) = *x1; }
  if (*y1 > *y0) { I32(e, 0x2c) = *y1; I32(e, 0x30) = *y0; } else { I32(e, 0x2c) = *y0; I32(e, 0x30) = *y1; }
  if (*z1 > *z0) { I32(e, 0x34) = *z1; I32(e, 0x38) = *z0; } else { I32(e, 0x34) = *z0; I32(e, 0x38) = *z1; }
  s32 xa = I32(e, 0x24), xi = I32(e, 0x28), ya = I32(e, 0x2c), yi = I32(e, 0x30), za = I32(e, 0x34), zi = I32(e, 0x38);
  s32 h[3], c[3], r;
  h[0] = FixedDiv(xa - xi, 0x200); h[1] = FixedDiv(ya - yi, 0x200); h[2] = FixedDiv(za - zi, 0x200);
  c[0] = FixedDiv(xa + xi, 0x200); c[1] = FixedDiv(yi + ya, 0x200); c[2] = FixedDiv(zi + za, 0x200);
  cp3((s32 *)(e + 0x18), c);
  I32(e, 0x14) = *Vec3_Length(h, &r);
  crt_strncpy((char *)e + 8, name, 8);
  U8(e, 0x10) = 0;
}

/* 0040d770 */
void __thiscall ExtentSphere_Init(u8 *e, const s32 *radius, const s32 *centre, const char *name) {
  I32(e, 0x14) = *radius;
  cp3((s32 *)(e + 0x18), centre);
  crt_strncpy((char *)e + 8, name, 8);
  U8(e, 0x10) = 0;
}

/* 0040dc90 */
void __thiscall ExtentLink_Init(u8 *e, const char *name) {
  crt_strncpy((char *)e + 8, name, 8);
  U8(e, 0x10) = 0;
  I32(e, 0x14) = 0; I32(e, 0x18) = 0; I32(e, 0x1c) = 0; I32(e, 0x20) = 0;
}

/* 0040d5c0 (slot 4) */
void __thiscall ExtentLink_SetPoint(u8 *e, const s32 *v) { cp3((s32 *)(e + 0x24), v); }

/* 0040d2e0: 'B' name x0 x1 y0 y1 z0 z1, 'L' name, 'S' name x y z radius
   (24-bit longs) */
u8 *__cdecl Extent_Read(void *iff) {
  char nm[9], tmp[0xc];
  s32 a[6];
  for (int i = 0; i < 9; i++) nm[i] = 0;
  s32 kind = (s8)File_ReadByte(iff);
  u8 *e;
  if (kind == 'B') {
    Name8_Read(tmp, iff);
    crt_strncpy(nm, tmp, 8);
    nm[8] = 0;
    for (int i = 0; i < 6; i++) File_ReadInt24(&a[i], iff);
    e = op_new(0x3c);
    if (e) {
      I32(e, 8) = 0; I32(e, 0xc) = 0; U8(e, 0x10) = 0;
      I32(e, 0) = VT_EXTENT; I32(e, 4) = 0;
      I32(e, 0) = VT_BOX;
      ExtentBox_Init(e, &a[0], &a[1], &a[2], &a[3], &a[4], &a[5], nm);
    }
    if (!e) { FatalError((const char *)0x004a09b0); return 0; }
    return e;
  }
  if (kind == 'L') {
    Name8_Read(tmp, iff);
    crt_strncpy(nm, tmp, 8);
    nm[8] = 0;
    e = op_new(0x30);
    if (e) { ext_base(e, VT_LINK); ExtentLink_Init(e, nm); }
    if (!e) { FatalError((const char *)0x004a09a8); return 0; }
    return e;
  }
  if (kind == 'S') {
    Name8_Read(tmp, iff);
    crt_strncpy(nm, tmp, 8);
    nm[8] = 0;
    for (int i = 0; i < 4; i++) File_ReadInt24(&a[i], iff);
    e = op_new(0x24);
    if (e) { ext_base(e, VT_SPHERE); ExtentSphere_Init(e, &a[3], &a[0], nm); }
    if (!e) { FatalError((const char *)0x004a09b8); return 0; }
    return e;
  }
  FatalError((const char *)0x004a09a0);
  return 0;
}

/* 0040d990: plain deletes (no destructor) */
void __fastcall ExtentList_DeleteAll(u8 *l) {
  for (u8 *e = PTR(l, 0); e;) { u8 *n = PTR(e, 4); op_delete(e); e = n; }
  I32(l, 4) = 0; I32(l, 0) = 0; I32(l, 0x14) = 0; U8(l, 0x18) = 0;
}

/* 0040d9c0: SetPoint on every extent, through the list's cursor */
void __thiscall ExtentList_SetPoints(u8 *l, const s32 *v) {
  u8 *cur = 0;
  for (;;) {
    if (!cur) { PTR(l, 0xc) = 0; PTR(l, 8) = 0; }
    u8 *n = PTR(l, 0xc);
    if (!n) n = PTR(l, 0);
    else { PTR(l, 8) = n; n = PTR(n, 4); }
    PTR(l, 0xc) = n;
    if (!n) return;
    cur = n;
    ((void(__thiscall *)(u8 *, const s32 *))VT(n)[4])(n, v);
  }
}

/* 0040dcd0 / 0040de20 / 0040de60 / 0040dea0 / 0040dfc0: dispatch */
u8 __thiscall ExtentLink_Collide(u8 *e, u8 *o) { if (!o) return 0; flip(); return ext_call(o, 3, e); }
u8 __thiscall ExtentLink_VsBox(u8 *e, u8 *o) { if (!o) return 0; flip(); return ext_call(o, 3, e); }
u8 __thiscall ExtentSphere_Collide(u8 *e, u8 *o) { if (!o) return 0; flip(); return ext_call(o, 1, e); }
u8 __thiscall ExtentSphere_VsBox(u8 *e, u8 *o) { if (!o) return 0; flip(); return ext_call(o, 1, e); }
u8 __thiscall ExtentBox_Collide(u8 *e, u8 *o) { if (!o) return 0; flip(); return ext_call(o, 2, e); }
/* 0040de50 / 0040de90 */
u8 __thiscall ExtentLink_VsLink(u8 *e, u8 *o) { (void)e; (void)o; return 0; }
u8 __thiscall ExtentSphere_VsSphere(u8 *e, u8 *o) { (void)e; (void)o; return 1; }

/* 0040dd00: the sphere's distance from the line (g_ExtOff's length times
   the sine of its angle to the link's direction) under its radius */
u8 __thiscall ExtentLink_VsSphere(u8 *e, u8 *s) {
  if (!s) return 0;
  s32 v[3], w[3], t, ang;
  cp3(v, (s32 *)(e + 0x24));
  if (g_ExtFlip) {
    w[0] = -g_ExtOff[0]; w[1] = -g_ExtOff[1]; w[2] = -g_ExtOff[2];
    ang = *Vec3_AngleBetween(v, &t, w);
  } else ang = *Vec3_AngleBetween(v, &t, g_ExtOff);
  s32 r = I32(s, 0x14);
  s32 len = ApproxLen(g_ExtOff[0], g_ExtOff[1], g_ExtOff[2]);
  s32 sn = *AngleSin(&t, &ang);
  return r > FixedMul(len, sn);
}

/* 0040ded0: folds the sphere's centre into g_ExtOff, then the link tests */
u8 __thiscall ExtentSphere_VsLink(u8 *e, u8 *l) {
  if (!l) return 0;
  s32 c[3];
  cp3(c, (s32 *)(e + 0x18));
  if (g_ExtFlip) {
    MulMatrixT(c, g_ExtM2);
    g_ExtOff[0] += c[0]; g_ExtOff[1] += c[1]; g_ExtOff[2] += c[2];
  } else {
    MulMatrixT(c, g_ExtM1);
    s32 t[3] = {c[0] - g_ExtOff[0], c[1] - g_ExtOff[1], c[2] - g_ExtOff[2]};
    cp3(g_ExtOff, t);
  }
  flip();
  return ext_call(l, 1, e);
}

/* 0040dff0: the sphere's centre into the box's frame, then slab tests */
u8 __thiscall ExtentBox_VsSphere(u8 *e, u8 *s) {
  if (!s) return 0;
  s32 v[3];
  cp3(v, (s32 *)(s + 0x18));
  if (g_ExtFlip) {
    MulMatrixT(v, g_ExtM1);
    v[0] -= g_ExtOff[0]; v[1] -= g_ExtOff[1]; v[2] -= g_ExtOff[2];
    MulMatrix(v, g_ExtM2);
  } else {
    MulMatrixT(v, g_ExtM2);
    v[0] += g_ExtOff[0]; v[1] += g_ExtOff[1]; v[2] += g_ExtOff[2];
    MulMatrix(v, g_ExtM1);
  }
  s32 r = I32(s, 0x14);
  if (v[0] - r > I32(e, 0x24) || v[0] + r < I32(e, 0x28)) return 0;
  if (v[1] - r > I32(e, 0x2c) || v[1] + r < I32(e, 0x30)) return 0;
  if (v[2] - r > I32(e, 0x34) || v[2] + r < I32(e, 0x38)) return 0;
  return 1;
}

/* 0040e1f0: 0x20/0x10 x above/below, 0x08/0x04 y, 0x02/0x01 z */
u8 __thiscall ExtentBox_OutCode(u8 *e, const s32 *p) {
  u8 c = 0;
  if (I32(e, 0x24) < p[0]) c = 0x20;
  else if (I32(e, 0x28) > p[0]) c = 0x10;
  if (I32(e, 0x2c) < p[1]) c |= 8;
  else if (I32(e, 0x30) > p[1]) c |= 4;
  if (I32(e, 0x34) < p[2]) c |= 2;
  else if (p[2] < I32(e, 0x38)) c |= 1;
  return c;
}

/* 0040e960: *out = *a - *b */
s32 *__thiscall Int_SubTo(const s32 *a, s32 *out, const s32 *b) { *out = *a - *b; return out; }

/* 0040e480: the segment g_SegP0..g_SegP1, moved into the box's frame,
   clipped (Cohen-Sutherland, P0 end only) until inside or rejected */
u8 __thiscall ExtentBox_ClipSegment(u8 *e) {
  u8 done = 0, hit = 0;
  s32 *P0 = g_SegP0, *P1 = g_SegP1;
  if (g_ExtFlip) {
    for (int i = 0; i < 3; i++) { P0[i] -= g_ExtOff[i]; P1[i] -= g_ExtOff[i]; }
    MulMatrix(P0, g_ExtM2); MulMatrix(P1, g_ExtM2);
  } else {
    for (int i = 0; i < 3; i++) { P0[i] += g_ExtOff[i]; P1[i] += g_ExtOff[i]; }
    MulMatrix(P0, g_ExtM1); MulMatrix(P1, g_ExtM1);
  }
  s32 xa = I32(e, 0x24), xi = I32(e, 0x28), ya = I32(e, 0x2c), yi = I32(e, 0x30), za = I32(e, 0x34), zi = I32(e, 0x38);
  do {
    u8 c0 = ExtentBox_OutCode(e, P0), c1 = ExtentBox_OutCode(e, P1);
    s32 k, b;
    int ax;
    if (!c0 || !c1) { done = hit = 1; continue; }
    if (c0 & c1) { done = 1; hit = 0; continue; }
    if (c0 & 0x20) { ax = 0; b = xa; }
    else if (c0 & 0x10) { ax = 0; b = xi; }
    else if (c0 & 8) { ax = 1; b = ya; }
    else if (c0 & 4) { ax = 1; b = yi; }
    else if (c0 & 2) { ax = 2; b = za; }
    else if (c0 & 1) { ax = 2; b = zi; }
    else continue;
    k = FixedDiv(b - P0[ax], P1[ax] - P0[ax]);
    if (ax == 0) {
      P0[0] = b;
      P0[1] += FixedMul(k, P1[1] - P0[1]);
      P0[2] += FixedMul(k, P1[2] - P0[2]);
    } else if (ax == 1) {
      P0[0] += FixedMul(k, P1[0] - P0[0]);
      P0[1] = b;
      P0[2] += FixedMul(k, P1[2] - P0[2]);
    } else {
      s32 dx = FixedMul(k, P1[0] - P0[0]);
      P0[0] += dx;
      s32 dy = FixedMul(k, P1[1] - P0[1]);
      P0[2] = b;
      P0[1] += dy;
    }
  } while (!done);
  return hit;
}

/* 0040e980: the segment (given in the other frame) into world-relative
   form, then clipped against box o in its own frame */
u8 __thiscall ExtentBox_SegmentVsBox(u8 *unused, u8 *o) {
  (void)unused;
  if (!o) return 0;
  const s32 *m = g_ExtFlip ? g_ExtM2 : g_ExtM1;
  MulMatrixT(g_SegP0, m);
  MulMatrixT(g_SegP1, m);
  flip();
  return ExtentBox_ClipSegment(o);
}

/* 0040e270: the box's 12 edges against box o */
u8 __thiscall ExtentBox_EdgesVsBox(u8 *e, u8 *o) {
  s32 xs[2] = {I32(e, 0x24), I32(e, 0x28)}, ys[2] = {I32(e, 0x2c), I32(e, 0x30)}, zs[2] = {I32(e, 0x34), I32(e, 0x38)};
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
      g_SegP0[0] = xs[i]; g_SegP0[1] = ys[j]; g_SegP0[2] = zs[0];
      g_SegP1[0] = xs[i]; g_SegP1[1] = ys[j]; g_SegP1[2] = zs[1];
      if (ExtentBox_SegmentVsBox(e, o)) return 1;
    }
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
      g_SegP0[0] = xs[i]; g_SegP0[1] = ys[0]; g_SegP0[2] = zs[j];
      g_SegP1[0] = xs[i]; g_SegP1[1] = ys[1]; g_SegP1[2] = zs[j];
      if (ExtentBox_SegmentVsBox(e, o)) return 1;
    }
  for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
      g_SegP0[0] = xs[0]; g_SegP0[1] = ys[i]; g_SegP0[2] = zs[j];
      g_SegP1[0] = xs[1]; g_SegP1[1] = ys[i]; g_SegP1[2] = zs[j];
      if (ExtentBox_SegmentVsBox(e, o)) return 1;
    }
  return 0;
}

/* 0040e140: either box's edges through the other */
u8 __thiscall ExtentBox_VsBox(u8 *e, u8 *o) {
  u8 hit = 0;
  if (!o) return 0;
  if (ExtentBox_EdgesVsBox(e, o)) hit = 1;
  if (!hit) {
    flip();
    if (ExtentBox_EdgesVsBox(o, e)) hit = 1;
  }
  return hit;
}

/* 0040e190: the link's direction from the origin, clipped */
u8 __thiscall ExtentBox_VsLink(u8 *e, u8 *l) {
  if (!l) return 0;
  g_SegP0[0] = 0; g_SegP0[1] = 0; g_SegP0[2] = 0;
  cp3(g_SegP1, (s32 *)(l + 0x24));
  return ExtentBox_ClipSegment(e) ? 1 : 0;
}

/* 0040d7b0: this extent of A against every extent of B (B's bounding
   sphere when B has none); on a hit the pair keeps both names */
u8 __thiscall Extent_CollideAgainstList(u8 *e, s32 *ma, s32 *posa, u8 *pair) {
  if (!pair) return 0;
  u8 sph[0x24];
  I32(sph, 8) = 0; I32(sph, 0xc) = 0; U8(sph, 0x10) = 0;
  I32(sph, 0) = VT_SPHERE; I32(sph, 4) = 0;
  u8 *o;
  if (g_ExtCntB) o = PTR(PTR(pair, 0x20), 0);
  else { s32 r = g_RadB << 8; ExtentSphere_Init(sph, &r, g_ZeroVec, S_BIGSPHER); o = sph; }
  s32 c[3];
  cp3(c, (s32 *)(e + 0x18));
  Matrix3_Copy(g_ExtM1, ma);
  MulMatrixT(c, ma);
  if (!o) return 0;
  do {
    g_ExtOff[0] = g_PosB[0] - posa[0]; g_ExtOff[1] = g_PosB[1] - posa[1]; g_ExtOff[2] = g_PosB[2] - posa[2];
    s32 v[3];
    cp3(v, (s32 *)(o + 0x18));
    Matrix3_Copy(g_ExtM2, (s32 *)(PTR(pair, 4) + 0x34));
    if (!(v[1] | v[2] | v[0])) {
      v[0] = g_ExtOff[0] - c[0]; v[1] = g_ExtOff[1] - c[1]; v[2] = g_ExtOff[2] - c[2];
    } else {
      MulMatrixT(v, g_ExtM2);
      v[0] = v[0] + g_ExtOff[0] - c[0]; v[1] = v[1] + g_ExtOff[1] - c[1]; v[2] = v[2] + g_ExtOff[2] - c[2];
    }
    s32 rs = I32(o, 0x14) + I32(e, 0x14);
    if (rs >= ApproxLen(v[0], v[1], v[2])) {
      g_ExtFlip = 0;
      if (ext_call(e, 0, o)) { PTR(pair, 8) = e + 8; PTR(pair, 0xc) = o + 8; return 1; }
    }
    o = PTR(o, 4);
  } while (o);
  return 0;
}

/* ---- pairs */

/* 00447f30 */
void __cdecl CollisionTime_StaticInit(void) { g_HitTime = 0; }

/* 00447c80: positions, bounding radii and velocities into the globals;
   link extents take the velocities */
void __thiscall CollisionPair_Init(u8 *p, u8 *a, u8 *b) {
  s32 t[3];
  I32(p, 0x10) = 0x100;
  PTR(p, 0) = a;
  cp3(g_PosA, (s32 *)(a + 0x28));
  u8 *la = PTR(obj_type(a), 0x28);
  g_RadA = I32(la, 0x10) >> 8;
  cp3(g_VelA, obj_vel(a, t));
  if (la) ExtentList_SetPoints(la, g_VelA);
  PTR(p, 8) = S_NONE;
  I32(p, 0x14) = 0;
  PTR(p, 4) = b;
  if (obj_type(b)) {
    u8 *lb = PTR(obj_type(b), 0x28);
    cp3(g_PosB, (s32 *)(b + 0x28));
    g_RadB = I32(lb, 0x10) >> 8;
    cp3(g_VelB, obj_vel(b, t));
    if (lb) ExtentList_SetPoints(lb, g_VelB);
    PTR(p, 0xc) = S_NONE;
    I32(p, 0x18) = 0;
  }
}

/* 00447d90: bounding spheres first; only pairs with the player, a dead
   object or (flag 0x4a2ca0) a player-owned one go on to the extents */
u32 __thiscall CollisionPair_TestExtents(u8 *p) {
  u8 sph[0x24];
  I32(sph, 8) = 0; I32(sph, 0xc) = 0; U8(sph, 0x10) = 0;
  I32(sph, 4) = 0; I32(sph, 0) = VT_SPHERE;
  s32 d[3] = {g_PosA[0] - g_PosB[0], g_PosA[1] - g_PosB[1], g_PosA[2] - g_PosB[2]}, len;
  Vec3_Length(d, &len);
  if (!(((g_RadB + g_RadA) << 8) > len)) return 0;
  u8 *a = PTR(p, 0), *b = PTR(p, 4);
  if (g_Player != a && g_Player != b && U8(a, 0x1c) != 0xde && U8(b, 0x1c) != 0xde) {
    if (!g_PlayerOwnedCollide) return 1;
    if (PTR(a, 0x74) != g_Player && PTR(b, 0x74) != g_Player) return 1;
  }
  PTR(p, 0x1c) = PTR(obj_type(a), 0x28);
  g_ExtCntA = I32(PTR(p, 0x1c), 0x14);
  u8 *tb = obj_type(b);
  if (tb) { PTR(p, 0x20) = PTR(tb, 0x28); g_ExtCntB = I32(PTR(p, 0x20), 0x14); }
  else { PTR(p, 0x20) = 0; g_ExtCntB = 0; }
  u8 *e;
  if (g_ExtCntA) e = PTR(PTR(p, 0x1c), 0);
  else { s32 r = g_RadA << 8; ExtentSphere_Init(sph, &r, g_ZeroVec, S_BIGSPHER); e = sph; }
  for (; e; e = PTR(e, 4)) {
    s32 m[9];
    Matrix3_Copy(m, (s32 *)(PTR(p, 0) + 0x34));
    if (Extent_CollideAgainstList(e, m, g_PosA, p)) return 1;
  }
  return 0;
}

/* 00447f40: closest approach within the frame; sets the hit time */
u32 __cdecl Collision_SweptSphereTest(u8 *a, u8 *b) {
  s32 d[3] = {I32(b, 0x28) - I32(a, 0x28), I32(b, 0x2c) - I32(a, 0x2c), I32(b, 0x30) - I32(a, 0x30)};
  s32 ra = I32(PTR(PTR(a, 0x24), 0x28), 0x10);
  s32 rs = I32(PTR(PTR(b, 0x24), 0x28), 0x10) + ra;
  s32 len, tmp[3], rv[3], va[3], dot, dist2 = 0, t = 0, w;
  if (*Vec3_Length(d, &len) < rs) { g_HitTime = 0; return 1; }
  cp3(rv, obj_vel(b, tmp));
  cp3(va, obj_vel(a, tmp));
  rv[0] -= va[0]; rv[1] -= va[1]; rv[2] -= va[2];
  int far = 0;
  Vec3_DotTo(&dot, d, rv);
  if (dot <= 0) {
    t = 0;
    dist2 = *Vec3_DotTo(&w, d, d);
  } else {
    s32 vv;
    Vec3_DotTo(&vv, rv, rv);
    if (dot >= FixedMul(vv, g_FrameTime)) far = 1;
    else {
      dist2 = *Vec3_DotTo(&w, d, d);
      dist2 -= Int_MulDiv(dot, dot, vv);
      t = -FixedDiv(dot, vv);
    }
  }
  if (!far && dist2 <= FixedMul(rs, rs)) { g_HitTime = t; return 1; }
  return 0;
}

/* ---- grid */

/* 00448110 */
void __fastcall CollisionGrid_Clear(u8 *g) {
  I32(g, 0x40) = 0; I32(g, 0x2444) = 0;
  for (int i = 0; i < 0x800; i++) I32(g, 0x44 + 4 * i) = 0;
}

/* 00448130 */
u32 __thiscall CollisionGrid_AddLarge(u8 *g, u8 *o) {
  s32 n = I32(g, 0x40);
  if (n >= 16) return 0;
  PTR(g, 4 * n) = o;
  I32(g, 0x40)++;
  return 1;
}

/* 00448270 */
void __thiscall CollisionGrid_AddActive(u8 *g, u8 *o) {
  s32 n = I32(g, 0x2444);
  if (n >= 0x100) return;
  PTR(g, 0x2044 + 4 * n) = o;
  I32(g, 0x2444)++;
}

static u8 *cell_at(u8 *g, u32 h) { return g + 0x44 + h * 0x20; }

/* 00448150: into its hashed cell (17 probes, step 3); a full cell (three
   objects) chains a fresh one. Returns eax as the original leaves it. */
u32 __thiscall CollisionGrid_AddToCell(u8 *g, u8 *o) {
  u32 kx = (U32(o, 0x28) & 0x3ff0000) >> 16, ky = (U32(o, 0x2c) & 0x3ff0000) >> 16, kz = (U32(o, 0x30) & 0x3ff0000) >> 16;
  u32 key = ((ky | 0xffe00000u) << 10) | (kx << 20) | kz;
  u32 h = ((kz * 3 + ky) ^ (kx * 7)) & 0xff;
  u8 *c;
  for (int n = 0;;) {
    c = cell_at(g, h);
    u32 k = U32(c, 0);
    if (!k) { U32(c, 0) = key; I32(c, 8) = 0; I32(c, 0xc) = 0; I32(c, 0x10) = 0; PTR(c, 8) = o; return 0; }
    if (k == key) break;
    if (++n > 16) return k;
    h = (h + 3) & 0xff;
  }
  u32 r = key;
  if (PTR(c, 4)) { r = 0; while (PTR(c, 4)) c = PTR(c, 4); }
  (void)r;
  if (!PTR(c, 0x10)) {
    int s = PTR(c, 0xc) ? 2 : 1;
    PTR(c, 8 + 4 * s) = o;
    return (u32)(c + 8 + 4 * s);
  }
  for (u32 n = 0;;) {
    h = (h + 3) & 0xff;
    u8 *c2 = cell_at(g, h);
    if (!U32(c2, 0)) {
      PTR(c, 4) = c2;
      U32(c2, 0) = key;
      I32(c2, 8) = 0; I32(c2, 0xc) = 0; I32(c2, 0x10) = 0;
      PTR(c2, 8) = o;
      return 0;
    }
    if (++n > 16) return n;
  }
}

/* 004482a0: active objects (flag 0x20) to their list, typed ones by
   bounding radius to a cell or the large list */
void __thiscall CollisionGrid_Insert(u8 *g, u8 *o) {
  if (!I32(o, 0x18)) return;
  u8 *t = obj_type(o);
  if (U8(o, 0x1c) & 0x20) { CollisionGrid_AddActive(g, o); return; }
  if (!t) return;
  if ((I32(PTR(t, 0x28), 0x10) & (s32)0xffffff00) < 0x8000) CollisionGrid_AddToCell(g, o);
  else CollisionGrid_AddLarge(g, o);
}

/* 00448300 */
u8 *__thiscall CollisionGrid_FindCell(u8 *g, s32 x, s32 y, s32 z) {
  u32 key = (((u32)x | 0xfffff800u) << 20) | ((u32)y << 10) | (u32)z;
  u32 h = (((u32)z * 3 + (u32)y) ^ ((u32)x * 7)) & 0xff;
  for (int n = 0; n <= 16; n++) {
    u8 *c = cell_at(g, h);
    if (U32(c, 0) == key) return c;
    h = (h + 3) & 0xff;
  }
  return 0;
}

void __thiscall CollisionList_AddPair(u8 *l, u8 *a, u8 *b);

/* 00448360: o against everything in cell (x, y, z) and its overflow
   chain, skipping its own side and (with terrain) dead pairs */
void __thiscall CollisionGrid_TestCell(u8 *g, s32 x, s32 y, s32 z, u8 *o) {
  for (u8 *c = CollisionGrid_FindCell(g, x, y, z); c; c = PTR(c, 4))
    for (int i = 0; i < 3; i++) {
      u8 *q = PTR(c, 8 + 4 * i);
      if (!q) break;
      if (q == o) continue;
      if (U8(o, 0x1c) == 0xde && U8(q, 0x1c) == 0xde && g_Terrain) continue;
      if (PTR(q, 0x74) == PTR(o, 0x74)) continue;
      CollisionList_AddPair(g_CollList, o, q);
    }
}

/* 004483e0 */
void __thiscall CollisionCell_PairWithAll(u8 *g, u8 *o) {
  for (s32 i = 0; i < I32(g, 0x40); i++) CollisionList_AddPair(g_CollList, o, PTR(g, 4 * i));
}

static const s8 g_halfnb[14][3] = {{0, 0, 0}, {0, 0, 1}, {1, 0, 0}, {1, 0, 1}, {0, 1, 0}, {0, 1, 1}, {1, 1, 0},
                                    {1, 1, 1}, {-1, 1, 0}, {-1, 1, 1}, {-1, 1, -1}, {0, 1, -1}, {1, 1, -1}, {1, 0, -1}};

/* 00448420: active objects against all 27 neighbouring cells, celled
   objects against half the neighbourhood; each also against the large */
void __fastcall CollisionGrid_TestActive(u8 *g) {
  for (s32 i = 0; i < I32(g, 0x2444); i++) {
    u8 *o = PTR(g, 0x2044 + 4 * i);
    s32 x = (s32)((U32(o, 0x28) & 0x3ff0000) >> 16), y = (s32)((U32(o, 0x2c) & 0x3ff0000) >> 16), z = (s32)((U32(o, 0x30) & 0x3ff0000) >> 16);
    for (int dx = -1; dx <= 1; dx++)
      for (int dy = -1; dy <= 1; dy++)
        for (int dz = -1; dz <= 1; dz++) CollisionGrid_TestCell(g, x + dx, y + dy, z + dz, o);
    CollisionCell_PairWithAll(g, o);
  }
  for (int h = 0; h < 0x100; h++) {
    u8 *c = cell_at(g, (u32)h);
    if (!U32(c, 0)) continue;
    for (int k = 0; k < 3; k++) {
      u8 *o = PTR(c, 8 + 4 * k);
      if (!o) break;
      s32 x = (s32)((U32(o, 0x28) & 0x3ff0000) >> 16), y = (s32)((U32(o, 0x2c) & 0x3ff0000) >> 16), z = (s32)((U32(o, 0x30) & 0x3ff0000) >> 16);
      for (int n = 0; n < 14; n++) CollisionGrid_TestCell(g, x + g_halfnb[n][0], y + g_halfnb[n][1], z + g_halfnb[n][2], o);
      CollisionCell_PairWithAll(g, o);
    }
  }
}

/* ---- the collision list */

/* 00448810: returns eax as the original leaves it (the last pair) */
u8 *__fastcall CollisionList_ctor(u8 *l) {
  u8 *p = op_new(0x21c);
  PTR(l, 0) = p;
  return p ? p + 14 * 0x24 : 0;
}

/* 00448860 */
void __fastcall CollisionList_Clear(u8 *l) {
  I32(l, 4) = 0;
  for (int i = 0; i < 15; i++) {
    u8 *p = PTR(l, 0) + i * 0x24;
    I32(p, 4) = 0; I32(p, 0) = 0; I32(p, 0x18) = 0; I32(p, 0x14) = 0;
  }
}

/* 00448880 / 004488a0 / 004488c0 */
void __fastcall CollisionList_AllocGrid(u8 *l) { PTR(l, 8) = Mem_Alloc(0x2448); }
void __fastcall CollisionList_FreeGrid(u8 *l) { Mem_Free(PTR(l, 8)); PTR(l, 8) = 0; }
void __fastcall CollisionList_Free(u8 *l) { op_delete(PTR(l, 0)); PTR(l, 0) = 0; CollisionList_FreeGrid(l); }

/* 004488e0: the swept test, then the extents at the hit time (into the
   global list, whatever this is) */
void __thiscall CollisionList_AddPair(u8 *l, u8 *a, u8 *b) {
  if (I32(l, 4) >= 15 || a == b) return;
  u8 *ta = obj_type(a), *tb = obj_type(b);
  if (ta && tb && PTR(a, 0x74) == PTR(b, 0x74)) return;
  if (!Collision_SweptSphereTest(a, b)) return;
  u8 *L = g_CollList;
  u8 *p = PTR(L, 0) + I32(L, 4) * 0x24;
  CollisionPair_Init(p, a, b);
  s32 t[3], v[3], dx, dy, dz;
  cp3(v, obj_vel(a, t));
  dx = FixedMul(v[0], g_HitTime); dy = FixedMul(v[1], g_HitTime); dz = FixedMul(v[2], g_HitTime);
  g_PosA[0] = I32(a, 0x28) + dx; g_PosA[1] = I32(a, 0x2c) + dy; g_PosA[2] = I32(a, 0x30) + dz;
  cp3(v, obj_vel(b, t));
  dx = FixedMul(v[0], g_HitTime); dy = FixedMul(v[1], g_HitTime); dz = FixedMul(v[2], g_HitTime);
  g_PosB[0] = I32(b, 0x28) + dx; g_PosB[1] = I32(b, 0x2c) + dy; g_PosB[2] = I32(b, 0x30) + dz;
  if (CollisionPair_TestExtents(p)) I32(g_CollList, 4)++;
}

/* 00448aa0: every object (all buckets) into the grid, then pairs */
void __fastcall CollisionList_BroadPhase(u8 *l) {
  if (!g_Player) return;
  CollisionGrid_Clear(PTR(l, 8));
  for (u8 *bk = PTR(g_ObjectList, 0); bk; bk = PTR(bk, 0xc))
    for (u8 *o = PTR(bk, 0x10); o; o = PTR(o, 0x10)) CollisionGrid_Insert(PTR(l, 8), o);
  CollisionGrid_TestActive(PTR(l, 8));
}

/* 00448af0: objects of the first bucket below the terrain (flags 2, 4
   and 8 set, 1 clear, not dead, active ones only with 0x40) pair with
   the terrain object */
void __fastcall CollisionList_AddTerrainPairs(u8 *l) {
  if (I32(l, 4) >= 15) return;
  u8 *ter = g_Terrain, *bk = PTR(g_ObjectList, 0), *o = 0;
  while (bk) {
    if (!o) o = PTR(bk, 0x10);
    else {
      if (obj_type(o)) {
        u8 f = U8(o, 0x1c);
        if ((f & 2) && (f & 4) && f != 0xde && (f & 8) && (!(f & 0x20) || (f & 0x40)) && !(f & 1)) {
          s32 h, nrm[3];
          Terrain_HeightAt(g_Terrain, &h, (s32 *)(o + 0x28), nrm, 1);
          if (I32(o, 0x30) < h) {
            s32 n = I32(l, 4);
            if (n >= 15) return;
            CollisionPair_Init(PTR(l, 0) + n * 0x24, o, ter);
            I32(l, 4)++;
          }
        }
      }
      o = PTR(o, 0x10);
    }
    if (!o) bk = 0;
  }
}

/* 00448bb0: drops later pairs that involve o */
void __thiscall CollisionList_RemoveObject(u8 *l, s32 i, u8 *o) {
  for (s32 j = i + 1; j < I32(l, 4); j++) {
    u8 *p = PTR(l, 0) + j * 0x24;
    if (PTR(p, 0) == o || PTR(p, 4) == o) { PTR(p, 0) = 0; PTR(p, 4) = 0; }
  }
}

static u8 type_onhit(u8 *t, u8 *a, u8 *b, u8 *name) { return ((u8(__thiscall *)(u8 *, u8 *, u8 *, u8 *))VT(t)[4])(t, a, b, name); }
static u8 type_destroy(u8 *t, u8 *a, u8 *b) { return ((u8(__thiscall *)(u8 *, u8 *, u8 *))VT(t)[3])(t, a, b); }

/* 00448c00: each type's hit handler (results in the pair), then the
   destroys, the victim camera and removal from the object list */
void __fastcall CollisionList_Process(u8 *l) {
  u8 *p = PTR(l, 0);
  for (s32 i = 0; i < I32(l, 4); i++, p += 0x24) {
    if (i >= 15) FatalError((const char *)0x004a3fac);
    u8 *a = PTR(p, 0), *b = PTR(p, 4);
    if (a && !obj_kind(a)) { CollisionList_RemoveObject(l, i, a); a = 0; }
    if (b && !obj_kind(b)) { CollisionList_RemoveObject(l, i, b); b = 0; }
    if (!a || !b) continue;
    u8 *ta = obj_type(a), *na = PTR(p, 8);
    if (g_Terrain == b) {
      u32 r = type_onhit(ta, a, b, na);
      I32(p, 0x14) = (s32)r;
      if (r) CollisionList_RemoveObject(l, i, a);
      continue;
    }
    u8 *tb = obj_type(b), *nb = PTR(p, 0xc);
    g_HitResult = 0;
    I32(p, 0x14) = type_onhit(ta, a, b, na);
    I32(p, 0x18) = type_onhit(tb, b, a, nb);
    if (U8(a, 0x1c) == 0xde && (U8(b, 0x1c) & 0x7f) != 0x5e) I32(p, 0x18) = g_HitResult;
    if (U8(b, 0x1c) == 0xde && (U8(a, 0x1c) & 0x7f) != 0x5e) I32(p, 0x14) = g_HitResult;
    if (I32(p, 0x14)) CollisionList_RemoveObject(l, i, a);
    if (I32(p, 0x18)) CollisionList_RemoveObject(l, i, b);
  }
  p = PTR(l, 0);
  for (s32 i = 0; i < I32(l, 4); i++, p += 0x24) {
    u8 *a = PTR(p, 0), *b = PTR(p, 4);
    if (!a || !b) continue;
    u32 da = 0, db = 0;
    if (g_Terrain == b) {
      if (I32(p, 0x14)) da = type_destroy(obj_type(a), a, 0);
    } else {
      if (I32(p, 0x14)) {
        if (U8(b, 0x1c) == 0xde && (U8(a, 0x1c) & 0x7f) != 0x5e) da = 1;
        else da = type_destroy(obj_type(a), a, b);
        if (obj_kind(a) == 0x28) CameraManager_StartVictimCam(g_CameraManager, a, b);
      }
      if (I32(p, 0x18)) {
        if (U8(a, 0x1c) == 0xde && (U8(b, 0x1c) & 0x7f) != 0x5e) db = 1;
        else db = type_destroy(obj_type(b), b, a);
        if (obj_kind(b) == 0x28) CameraManager_StartVictimCam(g_CameraManager, b, a);
      }
    }
    if (da && obj_kind(a)) {
      ObjectList_RemoveAndDelete(g_ObjectList, a);
      if (g_Terrain) ObjectCells_MarkDestroyed(g_Terrain + 0xe4, a);
    }
    if (db && obj_kind(b)) {
      ObjectList_RemoveAndDelete(g_ObjectList, b);
      if (g_Terrain) ObjectCells_MarkDestroyed(g_Terrain + 0xe4, b);
    }
  }
}

/* 0045bef0 */
void __thiscall Terrain_RemoveObject(u8 *t, u8 *o) { ObjectCells_MarkDestroyed(t + 0xe4, o); }

const Hook collide_hooks[] = {
  {0x0040d230, (void *)ExtentM1_StaticCtor, "FUN_0040d230"}, {0x0040d250, (void *)ExtentM2_StaticCtor, "FUN_0040d250"},
  {0x0040d2c0, (void *)File_ReadInt24, "File_ReadInt24"}, {0x0040d2e0, (void *)Extent_Read, "Extent_Read"},
  {0x0040d5c0, (void *)ExtentLink_SetPoint, "FUN_0040d5c0"}, {0x0040d5e0, (void *)ExtentBox_Init, "ExtentBox_Init"},
  {0x0040d770, (void *)ExtentSphere_Init, "ExtentSphere_Init"}, {0x0040d7b0, (void *)Extent_CollideAgainstList, "Extent_CollideAgainstList"},
  {0x0040d990, (void *)ExtentList_DeleteAll, "ExtentList_DeleteAll"}, {0x0040d9c0, (void *)ExtentList_SetPoints, "FUN_0040d9c0"},
  {0x0040dc90, (void *)ExtentLink_Init, "ExtentLink_Init"}, {0x0040dcd0, (void *)ExtentLink_Collide, "ExtentLink_Collide"},
  {0x0040dd00, (void *)ExtentLink_VsSphere, "ExtentLink_VsSphere"}, {0x0040de20, (void *)ExtentLink_VsBox, "ExtentLink_VsBox"},
  {0x0040de50, (void *)ExtentLink_VsLink, "ExtentLink_VsLink"}, {0x0040de60, (void *)ExtentSphere_Collide, "ExtentSphere_Collide"},
  {0x0040de90, (void *)ExtentSphere_VsSphere, "ExtentSphere_VsSphere"}, {0x0040dea0, (void *)ExtentSphere_VsBox, "ExtentSphere_VsBox"},
  {0x0040ded0, (void *)ExtentSphere_VsLink, "ExtentSphere_VsLink"}, {0x0040dfc0, (void *)ExtentBox_Collide, "ExtentBox_Collide"},
  {0x0040dff0, (void *)ExtentBox_VsSphere, "ExtentBox_VsSphere"}, {0x0040e140, (void *)ExtentBox_VsBox, "ExtentBox_VsBox"},
  {0x0040e190, (void *)ExtentBox_VsLink, "ExtentBox_VsLink"}, {0x0040e1f0, (void *)ExtentBox_OutCode, "ExtentBox_OutCode"},
  {0x0040e270, (void *)ExtentBox_EdgesVsBox, "FUN_0040e270"}, {0x0040e480, (void *)ExtentBox_ClipSegment, "FUN_0040e480"},
  {0x0040e960, (void *)Int_SubTo, "FUN_0040e960"}, {0x0040e980, (void *)ExtentBox_SegmentVsBox, "FUN_0040e980"},
  {0x00447c80, (void *)CollisionPair_Init, "CollisionPair_Init"}, {0x00447d90, (void *)CollisionPair_TestExtents, "CollisionPair_TestExtents"},
  {0x00447f30, (void *)CollisionTime_StaticInit, "CollisionTime_StaticInit"}, {0x00447f40, (void *)Collision_SweptSphereTest, "Collision_SweptSphereTest"},
  {0x00448110, (void *)CollisionGrid_Clear, "CollisionGrid_Clear"}, {0x00448130, (void *)CollisionGrid_AddLarge, "CollisionGrid_AddLarge"},
  {0x00448150, (void *)CollisionGrid_AddToCell, "CollisionGrid_AddToCell"}, {0x00448270, (void *)CollisionGrid_AddActive, "CollisionGrid_AddActive"},
  {0x004482a0, (void *)CollisionGrid_Insert, "CollisionGrid_Insert"}, {0x00448300, (void *)CollisionGrid_FindCell, "CollisionGrid_FindCell"},
  {0x00448360, (void *)CollisionGrid_TestCell, "CollisionGrid_TestCell"}, {0x004483e0, (void *)CollisionCell_PairWithAll, "CollisionCell_PairWithAll"},
  {0x00448420, (void *)CollisionGrid_TestActive, "CollisionGrid_TestActive"}, {0x00448810, (void *)CollisionList_ctor, "CollisionList_ctor"},
  {0x00448860, (void *)CollisionList_Clear, "CollisionList_Clear"}, {0x00448880, (void *)CollisionList_AllocGrid, "CollisionList_AllocGrid"},
  {0x004488a0, (void *)CollisionList_FreeGrid, "CollisionList_FreeGrid"}, {0x004488c0, (void *)CollisionList_Free, "CollisionList_Free"},
  {0x004488e0, (void *)CollisionList_AddPair, "CollisionList_AddPair"}, {0x00448aa0, (void *)CollisionList_BroadPhase, "CollisionList_BroadPhase"},
  {0x00448af0, (void *)CollisionList_AddTerrainPairs, "FUN_00448af0"}, {0x00448bb0, (void *)CollisionList_RemoveObject, "CollisionList_RemoveObject"},
  {0x00448c00, (void *)CollisionList_Process, "CollisionList_Process"}, {0x0045bef0, (void *)Terrain_RemoveObject, "FUN_0045bef0"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static int g_csd;
static u32 g_clog[2][1024], g_cln[2], g_cheap[2], g_cfail;
static u8 *g_cbase[2];
static u32 g_csize;
static void clog(u32 v) { if (g_cln[g_csd] < 1024) g_clog[g_csd][g_cln[g_csd]] = v; g_cln[g_csd]++; }
static u32 coff(const void *p) {
  const u8 *b = g_cbase[g_csd];
  return (const u8 *)p >= b && (const u8 *)p < b + g_csize ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
/* the globals both tests seed and compare */
typedef struct { s32 flip, m1[9], m2[9], off[3], p0[3], p1[3], ra, rb, ca, cb, pa[3], pb[3], va[3], vb[3], t, hr; } CG;
static void cg_get(CG *g) {
  g->flip = g_ExtFlip;
  for (int i = 0; i < 9; i++) { g->m1[i] = g_ExtM1[i]; g->m2[i] = g_ExtM2[i]; }
  cp3(g->off, g_ExtOff); cp3(g->p0, g_SegP0); cp3(g->p1, g_SegP1);
  g->ra = g_RadA; g->rb = g_RadB; g->ca = g_ExtCntA; g->cb = g_ExtCntB;
  cp3(g->pa, g_PosA); cp3(g->pb, g_PosB); cp3(g->va, g_VelA); cp3(g->vb, g_VelB);
  g->t = g_HitTime; g->hr = g_HitResult;
}
static void cg_set(const CG *g) {
  g_ExtFlip = (u8)g->flip;
  for (int i = 0; i < 9; i++) { g_ExtM1[i] = g->m1[i]; g_ExtM2[i] = g->m2[i]; }
  cp3(g_ExtOff, g->off); cp3(g_SegP0, g->p0); cp3(g_SegP1, g->p1);
  g_RadA = g->ra; g_RadB = g->rb; g_ExtCntA = g->ca; g_ExtCntB = g->cb;
  cp3(g_PosA, g->pa); cp3(g_PosB, g->pb); cp3(g_VelA, g->va); cp3(g_VelB, g->vb);
  g_HitTime = g->t; g_HitResult = (u8)g->hr;
}
static int cg_diff(const CG *a, const CG *b) {
  const s32 *x = (const s32 *)a, *y = (const s32 *)b;
  for (u32 i = 0; i < sizeof(CG) / 4; i++) if (x[i] != y[i]) return (int)i + 1;
  return 0;
}
static void rmat(s32 *m) { for (int i = 0; i < 9; i++) m[i] = fr(-0x100, 0x100); if (fr(0, 2)) for (int i = 0; i < 9; i++) m[i] = (i % 4 == 0) ? 0x100 : fr(-8, 8); }
static void rvec(s32 *v, s32 r) { for (int i = 0; i < 3; i++) v[i] = fr(-r, r); }
static void cg_rand(CG *g) {
  s32 *w = (s32 *)g;
  for (u32 i = 0; i < sizeof(CG) / 4; i++) w[i] = fr(-0x30000, 0x30000);
  g->flip = fr(0, 2) ? fr(0, 1) : 0x80;
  rmat(g->m1); rmat(g->m2);
  g->ra = fr(0, 0x300); g->rb = fr(0, 0x300); g->ca = fr(0, 1); g->cb = fr(0, 1); g->hr = fr(0, 255);
}
static void c_copy(u32 size) {
  const u8 *a = g_cbase[0]; u8 *b = g_cbase[1];
  for (u32 i = 0; i + 4 <= size; i += 4) {
    u32 v = *(const u32 *)(a + i);
    if (v >= (u32)a && v < (u32)a + size) v = v - (u32)a + (u32)b;
    *(u32 *)(b + i) = v;
  }
}
static int c_diff(u32 size) {
  const u8 *x = g_cbase[0], *y = g_cbase[1];
  for (u32 i = 0; i + 4 <= size; i += 4) {
    u32 a = *(const u32 *)(x + i), b = *(const u32 *)(y + i);
    if (a == b) continue;
    if (a >= (u32)x && a < (u32)x + size && a - (u32)x == b - (u32)y) continue;
    return (int)i + 1;
  }
  return 0;
}
static u8 *__cdecl crec_new(u32 n) {
  clog(0x100); clog(n);
  if (g_cfail) return 0;
  u32 at = (g_cheap[g_csd] + 3) & ~3u;
  g_cheap[g_csd] = at + n;
  return g_cbase[g_csd] + g_csize - 0x3000 + at;   /* the last 0x3000 bytes of a side are its heap */
}
static void __cdecl crec_delete(void *p) { clog(0x110); clog(coff(p)); }
static void __cdecl crec_fatal(const char *m) { clog(0x120); clog((u32)m); }
static void __cdecl crec_free(void *p) { clog(0x130); clog(coff(p)); }
/* a fake IFF stream: the side's iff[] bytes, a cursor per side */
static u32 g_cpos[2];
static u8 *g_ciff[2];
static u8 __fastcall crec_rbyte(void *f) { clog(0x140); clog(coff(f)); return g_ciff[g_csd][g_cpos[g_csd]++ & 0x3f]; }
static s32 __fastcall crec_rlong(void *f) {
  clog(0x150); clog(coff(f));
  u32 v = 0;
  for (int i = 0; i < 4; i++) v |= (u32)g_ciff[g_csd][g_cpos[g_csd]++ & 0x3f] << (8 * i);
  return (s32)v;
}
static void __thiscall crec_name8(char *n, void *f) {
  clog(0x160); clog(coff(f));
  for (int i = 0; i < 8; i++) n[i] = (char)g_ciff[g_csd][g_cpos[g_csd]++ & 0x3f];
  n[8] = 0;
}

/* extents */
typedef struct {
  u8 box[4][0x3c], sph[4][0x24], lnk[4][0x30], list[0x1c], pair[0x24], objb[0x90];
  s32 mat[9], pos[3], vec[3], out[8], nums[6];
  u8 iff[0x40];
  char name[12];
  u8 heap[0x3000];
} ESide;
static ESide g_es[2];
static u8 *es_ext(ESide *s, u32 k) { k %= 12; return k < 4 ? s->box[k] : k < 8 ? s->sph[k - 4] : s->lnk[k - 8]; }
static void e_build(ESide *s) {
  rng_fill(s, sizeof(ESide));
  int perm[12];
  for (int i = 0; i < 12; i++) perm[i] = i;
  for (int i = 11; i > 0; i--) { int j = fr(0, i), t = perm[i]; perm[i] = perm[j]; perm[j] = t; }
  int len = fr(0, 12);
  for (int i = 0; i < 12; i++) {
    u8 *e = es_ext(s, (u32)i);
    I32(e, 0) = i < 4 ? VT_BOX : i < 8 ? VT_SPHERE : VT_LINK;
    PTR(e, 4) = 0;
    I32(e, 0x14) = fr(0, 0x20000);
    if (fr(0, 4)) rvec((s32 *)(e + 0x18), 0x20000); else { I32(e, 0x18) = 0; I32(e, 0x1c) = 0; I32(e, 0x20) = 0; }
    if (i < 4) for (int a = 0; a < 3; a++) {
      s32 p = fr(-0x20000, 0x20000), q = fr(-0x20000, 0x20000);
      if (p < q && fr(0, 9)) { s32 t = p; p = q; q = t; }
      I32(e, 0x24 + 8 * a) = p; I32(e, 0x28 + 8 * a) = q;
    }
    if (i >= 8) rvec((s32 *)(e + 0x24), 0x10000);
  }
  for (int i = 0; i + 1 < len; i++) PTR(es_ext(s, (u32)perm[i]), 4) = es_ext(s, (u32)perm[i + 1]);
  PTR(s->list, 0) = len ? es_ext(s, (u32)perm[0]) : 0;
  PTR(s->list, 8) = fr(0, 1) ? es_ext(s, rng_next()) : 0;
  PTR(s->list, 0xc) = fr(0, 1) ? es_ext(s, rng_next()) : 0;
  I32(s->list, 0x14) = fr(0, 1);
  PTR(s->pair, 4) = s->objb;
  PTR(s->pair, 0x20) = s->list;
  rmat((s32 *)(s->objb + 0x34)); rmat(s->mat);
  rvec(s->pos, 0x30000); rvec(s->vec, 0x30000);
  for (int i = 0; i < 6; i++) s->nums[i] = fr(-0x20000, 0x20000);
  static const u8 kinds[5] = {'B', 'L', 'S', 'X', 0xc2};
  s->iff[0] = kinds[fr(0, 4)];
  for (int i = 0; i < 12; i++) s->name[i] = (char)('A' + fr(0, 25));
}
static void *const g_extport[3][4] = {
  {(void *)ExtentBox_Collide, (void *)ExtentBox_VsSphere, (void *)ExtentBox_VsBox, (void *)ExtentBox_VsLink},
  {(void *)ExtentSphere_Collide, (void *)ExtentSphere_VsSphere, (void *)ExtentSphere_VsBox, (void *)ExtentSphere_VsLink},
  {(void *)ExtentLink_Collide, (void *)ExtentLink_VsSphere, (void *)ExtentLink_VsBox, (void *)ExtentLink_VsLink}};
#define ENOP 19
static u32 e_call(int op, int s, ESide *S, u32 a, u32 b) {
  u8 *E = es_ext(S, a), *O = (b & 15) == 15 ? 0 : es_ext(S, b), *B = S->box[a % 4], *B2 = S->box[b % 4];
#define C1(ad, Ty, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define CV(ad, Ty, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  switch (op) {
    case 0: case 1: case 2: case 3: {   /* slot k of E's class, called directly (early tests run before the
                                           hooks go in, so a vtable call would reach the original on both sides);
                                           Vs<class> always gets that class, as dispatch guarantees */
      u8 *Q = (b & 15) == 15 ? 0 : op == 0 ? O : op == 1 ? S->sph[b % 4] : op == 2 ? S->box[b % 4] : S->lnk[b % 4];
      int cls = a % 12 < 4 ? 0 : a % 12 < 8 ? 1 : 2;
      return 0xff & (s ? ((u8(__thiscall *)(u8 *, u8 *))g_extport[cls][op])(E, Q) : ext_call(E, op, Q)); }
    case 4: if (a % 12 >= 8) CV(0x0040d5c0, void(__thiscall *)(u8 *, const s32 *), ExtentLink_SetPoint, E, S->vec);
      else ((void(__thiscall *)(u8 *, const s32 *))VT(E)[4])(E, S->vec);
      return 0;
    case 5: return 0xff & C1(0x0040e1f0, u8(__thiscall *)(u8 *, const s32 *), ExtentBox_OutCode, B, (b & 1) ? S->vec : (s32 *)(B + 0x18));
    case 6: return 0xff & C1(0x0040e270, u8(__thiscall *)(u8 *, u8 *), ExtentBox_EdgesVsBox, B, B2);
    case 7: return 0xff & C1(0x0040e480, u8(__thiscall *)(u8 *), ExtentBox_ClipSegment, B);
    case 8: return 0xff & C1(0x0040e980, u8(__thiscall *)(u8 *, u8 *), ExtentBox_SegmentVsBox, E, (b & 8) ? 0 : B2);
    case 9: CV(0x0040d5e0, void(__thiscall *)(u8 *, s32 *, s32 *, s32 *, s32 *, s32 *, s32 *, const char *), ExtentBox_Init, B,
               &S->nums[0], &S->nums[1], &S->nums[2], &S->nums[3], &S->nums[4], &S->nums[5], S->name); return 0;
    case 10: CV(0x0040d770, void(__thiscall *)(u8 *, const s32 *, const s32 *, const char *), ExtentSphere_Init, S->sph[a % 4], &S->nums[0], S->vec, S->name); return 0;
    case 11: CV(0x0040dc90, void(__thiscall *)(u8 *, const char *), ExtentLink_Init, S->lnk[a % 4], S->name); return 0;
    case 12: CV(0x0040d9c0, void(__thiscall *)(u8 *, const s32 *), ExtentList_SetPoints, S->list, S->vec); return 0;
    case 13: CV(0x0040d990, void(__fastcall *)(u8 *), ExtentList_DeleteAll, S->list); return 0;
    case 14: return 0xff & C1(0x0040d7b0, u8(__thiscall *)(u8 *, s32 *, s32 *, u8 *), Extent_CollideAgainstList, E, S->mat, S->pos, (b & 0x30) == 0x30 ? 0 : S->pair);
    case 15: return coff((u8 *)C1(0x0040d2e0, u8 *(__cdecl *)(void *), Extent_Read, S->iff));
    case 16: return coff((u8 *)C1(0x0040d2c0, s32 *(__cdecl *)(s32 *, void *), File_ReadInt24, S->out, S->iff));
    case 17: return coff((u8 *)C1(0x0040e960, s32 *(__thiscall *)(const s32 *, s32 *, const s32 *), Int_SubTo, &S->nums[0], S->out, &S->nums[1]));
    case 18: if (b & 1) CV(0x0040d230, void(__cdecl *)(void), ExtentM1_StaticCtor); else CV(0x0040d250, void(__cdecl *)(void), ExtentM2_StaticCtor); return 0;
  }
  return 0;
}
static int t_ext(void) {
  static const u32 at[7] = {0x491080, 0x490810, 0x4702b0, 0x483e30, 0x483e70, 0x489900, 0};
  static void *const fn[6] = {(void *)crec_new, (void *)crec_delete, (void *)crec_fatal, (void *)crec_rbyte, (void *)crec_rlong, (void *)crec_name8};
  u8 sv[6][5];
  CG save, seed, after[2];
  cg_get(&save);
  for (int i = 0; i < 6; i++) port_redirect(at[i], fn[i], sv[i]);
  g_cbase[0] = (u8 *)&g_es[0]; g_cbase[1] = (u8 *)&g_es[1]; g_csize = sizeof(ESide);
  g_ciff[0] = g_es[0].iff; g_ciff[1] = g_es[1].iff;
  int bad = 0;
  for (int it = 0; it < 6000; it++) {
    int op = it % ENOP;
    e_build(&g_es[0]);
    cg_rand(&seed);
    g_cfail = fr(0, 9) == 0;
    u32 a = rng_next(), b = rng_next(), r[2];
    c_copy(sizeof(ESide));
    for (int s = 0; s < 2; s++) {
      g_csd = s; g_cln[s] = 0; g_cheap[s] = 0; g_cpos[s] = 0;
      cg_set(&seed);
      if (!s) port_set_hooks(collide_hooks, 0);
      r[s] = e_call(op, s, &g_es[s], a, b);
      if (!s) port_set_hooks(collide_hooks, 1);
      cg_get(&after[s]);
      /* a hit on B's bounding sphere names the sphere on the stack */
      for (int k = 8; k <= 0xc; k += 4) if (coff(PTR(g_es[s].pair, k)) < 0x80000000u && PTR(g_es[s].pair, k) != S_NONE) PTR(g_es[s].pair, k) = (u8 *)0x5afe;
    }
    int ld = g_cln[0] != g_cln[1];
    for (u32 i = 0; !ld && i < g_cln[0] && i < 1024; i++) ld = g_clog[0][i] != g_clog[1][i];
    int gd = cg_diff(&after[0], &after[1]);
    int d = c_diff(sizeof(ESide)) || ld || gd || r[0] != r[1];
    if (d && bad < 8) {
      log_fmt("  op %d step %d: byte %d log %d globals %d ret %x/%x  e %u o %d flip %d\n", op, it, c_diff(sizeof(ESide)), ld, gd, r[0], r[1], a % 12, (b & 15) == 15 ? -1 : (int)(b % 12), seed.flip);
      if (gd) log_fmt("    p0 %x %x %x / %x %x %x  p1 %x %x %x / %x %x %x\n", after[0].p0[0], after[0].p0[1], after[0].p0[2], after[1].p0[0], after[1].p0[1], after[1].p0[2],
                      after[0].p1[0], after[0].p1[1], after[0].p1[2], after[1].p1[0], after[1].p1[1], after[1].p1[2]);
    }
    bad += d;
  }
  for (int i = 0; i < 6; i++) port_redirect(at[i], 0, sv[i]);
  cg_set(&save);
  return bad;
}

/* the grid, pairs and the list, with recording objects and types */
#define CNO 12
typedef struct {
  u8 obj[CNO][0x90], ter[0x90], type[6][0x30], elist[6][0x1c], ext[12][0x3c], bk[2][0x18], lst[0x10], pairs[15 * 0x24], grid[0x2448];
  u8 heap[0x3000];
} CSide;
static CSide g_cs[2];
static u8 *__fastcall cvt_type(u8 *o) { clog(0x300); clog(coff(o)); return PTR(o, 0x24); }
static s32 __fastcall cvt_kind(u8 *o) { clog(0x310); clog(coff(o)); return I32(o, 0x80); }
static s32 *__thiscall cvt_vel(u8 *o, s32 *out) { clog(0x320); clog(coff(o)); cp3(out, (s32 *)(o + 0x58)); return out; }
static u8 __thiscall ctvt_destroy(u8 *t, u8 *a, u8 *b) { clog(0x330); clog(coff(t)); clog(coff(a)); clog(coff(b)); return U8(a, 0x84); }
static u8 __thiscall ctvt_onhit(u8 *t, u8 *a, u8 *b, u8 *nm) {
  clog(0x340); clog(coff(t)); clog(coff(a)); clog(coff(b)); clog(coff(nm));
  if (U8(a, 0x89) & 1) g_HitResult = U8(a, 0x8a);
  return U8(a, 0x88);
}
static void *g_cvt[9] = {0, 0, 0, (void *)cvt_type, 0, 0, 0, (void *)cvt_kind, (void *)cvt_vel};
static void *g_ctvt[5] = {0, 0, 0, (void *)ctvt_destroy, (void *)ctvt_onhit};
static s32 *__thiscall crec_height(u8 *t, s32 *out, s32 *xyz, s32 *nrm, u32 det) {
  clog(0x350); clog(coff(t)); clog(coff(xyz)); clog(det);
  *out = (xyz[0] ^ xyz[1]) % 0x8000;
  nrm[0] = 1; nrm[1] = 2; nrm[2] = 3;
  return out;
}
static void __thiscall crec_mark(u8 *c, u8 *o) { clog(0x360); clog(coff(c)); clog(coff(o)); }
static u8 __thiscall crec_rmdel(u8 *l, u8 *o) { clog(0x370); clog(coff(l)); clog(coff(o)); return 0; }
static void __thiscall crec_victim(u8 *m, u8 *a, u8 *b) { clog(0x380); clog(coff(m)); clog(coff(a)); clog(coff(b)); }
static void c_build(CSide *s) {
  rng_fill(s, sizeof(CSide));
  s32 base[3];
  for (int i = 0; i < 3; i++) base[i] = fr(0, 1) ? fr(1, 0x3fe) << 16 : 0;
  s32 spread = fr(0, 1) ? 0x18000 : 0x4000;
  for (int i = 0; i < 12; i++) {   /* extents: two per list */
    u8 *e = s->ext[i];
    int k = fr(0, 2);
    I32(e, 0) = k == 0 ? VT_BOX : k == 1 ? VT_SPHERE : VT_LINK;
    PTR(e, 4) = (i & 1) ? 0 : s->ext[i + 1];
    I32(e, 0x14) = fr(0, 0x8000);
    rvec((s32 *)(e + 0x18), 0x4000);
    for (int a = 0; a < 3; a++) { s32 p = fr(0, 0x6000), q = fr(-0x6000, 0); I32(e, 0x24 + 8 * a) = p; I32(e, 0x28 + 8 * a) = q; }
    if (k == 2) rvec((s32 *)(e + 0x24), 0x2000);
  }
  for (int i = 0; i < 6; i++) {
    *(void *P32 *P32 *)s->type[i] = g_ctvt;
    PTR(s->type[i], 0x28) = s->elist[i];
    PTR(s->elist[i], 0) = s->ext[2 * i];
    I32(s->elist[i], 0x10) = fr(0, 3) ? fr(0x100, 0x7fff) : fr(0x8000, 0x20000);
    I32(s->elist[i], 0x14) = fr(0, 1);
  }
  for (int i = 0; i <= CNO; i++) {
    u8 *o = i < CNO ? s->obj[i] : s->ter;
    *(void *P32 *P32 *)o = g_cvt;
    PTR(o, 0x10) = i + 1 < CNO ? s->obj[i + 1] : 0;
    I32(o, 0x18) = fr(0, 4) != 0;
    static const u8 fl[8] = {0, 0x0e, 0x2e, 0x6e, 0xde, 0x5e, 0x0f, 0x20};
    U8(o, 0x1c) = fl[fr(0, 7)];
    PTR(o, 0x24) = s->type[fr(0, 5)];
    for (int a = 0; a < 3; a++) I32(o, 0x28 + 4 * a) = base[a] + fr(-spread, spread);
    rmat((s32 *)(o + 0x34));
    rvec((s32 *)(o + 0x58), 0x800);
    PTR(o, 0x74) = (u8 *)(u32)fr(1, 4);
    I32(o, 0x80) = fr(0, 5) ? (fr(0, 3) ? 0x32 : 0x28) : 0;
  }
  if (!fr(0, 2))   /* a fast close cluster, for hits later in the frame (nonzero hit time) */
    for (int i = 1; i < CNO; i++) {
      for (int a = 0; a < 3; a++) I32(s->obj[i], 0x28 + 4 * a) = I32(s->obj[0], 0x28 + 4 * a) + fr(-0x3000, 0x3000);
      rvec((s32 *)(s->obj[i] + 0x58), 0x10000);
    }
  if (fr(0, 1)) PTR(s->ter, 0x24) = 0;
  PTR(s->bk[0], 0x10) = fr(0, 7) ? s->obj[0] : 0;
  PTR(s->bk[0], 0xc) = fr(0, 1) ? s->bk[1] : 0;
  PTR(s->bk[1], 0x10) = s->obj[fr(6, CNO - 1)];
  PTR(s->bk[1], 0xc) = 0;
  PTR(s->obj[5], 0x10) = fr(0, 1) ? 0 : s->obj[6];   /* the first bucket may end early */
  PTR(s->lst, 0) = s->pairs; I32(s->lst, 4) = fr(0, 15); PTR(s->lst, 8) = s->grid;
  for (int i = 0; i < 15; i++) {
    u8 *p = s->pairs + i * 0x24;
    PTR(p, 0) = fr(0, 5) ? s->obj[fr(0, CNO - 1)] : 0;
    PTR(p, 4) = fr(0, 5) ? (fr(0, 3) ? s->obj[fr(0, CNO - 1)] : s->ter) : 0;
    PTR(p, 8) = fr(0, 1) ? S_NONE : s->ext[fr(0, 11)] + 8;
    PTR(p, 0xc) = fr(0, 1) ? S_NONE : s->ext[fr(0, 11)] + 8;
    I32(p, 0x14) = fr(0, 1); I32(p, 0x18) = fr(0, 1);
  }
  /* a grid filled by the (port) insert calls */
  g_csd = 0;
  CollisionGrid_Clear(s->grid);
  int n = fr(0, 3) ? fr(0, CNO) : 0;
  for (int i = 0; i < n; i++) {
    u8 *o = s->obj[fr(0, CNO - 1)];
    int k = fr(0, 9);
    if (k == 0) CollisionGrid_AddLarge(s->grid, o); else if (k == 1) CollisionGrid_AddActive(s->grid, o); else CollisionGrid_AddToCell(s->grid, o);
  }
}
#define CNOP 24
static u32 c_call(int op, int s, CSide *S, u32 a, u32 b) {
  u8 *G = S->grid, *L = S->lst, *A = S->obj[a % CNO], *B = (b & 7) == 7 ? S->ter : S->obj[b % CNO], *P = S->pairs + (a % 15) * 0x24;
  s32 x = (s32)((U32(A, 0x28) & 0x3ff0000) >> 16) + (s32)((b >> 8) % 3) - 1, y = (s32)((U32(A, 0x2c) & 0x3ff0000) >> 16) + (s32)((b >> 12) % 3) - 1,
      z = (s32)((U32(A, 0x30) & 0x3ff0000) >> 16) + (s32)((b >> 16) % 3) - 1;
  switch (op) {
    case 0: CV(0x00448110, void(__fastcall *)(u8 *), CollisionGrid_Clear, G); return 0;
    case 1: return C1(0x00448130, u32(__thiscall *)(u8 *, u8 *), CollisionGrid_AddLarge, G, A);
    case 2: return coff((u8 *)C1(0x00448150, u32(__thiscall *)(u8 *, u8 *), CollisionGrid_AddToCell, G, A));
    case 3: CV(0x00448270, void(__thiscall *)(u8 *, u8 *), CollisionGrid_AddActive, G, A); return 0;
    case 4: CV(0x004482a0, void(__thiscall *)(u8 *, u8 *), CollisionGrid_Insert, G, A); return 0;
    case 5: return coff((u8 *)C1(0x00448300, u8 *(__thiscall *)(u8 *, s32, s32, s32), CollisionGrid_FindCell, G, x, y, z));
    case 6: CV(0x00448360, void(__thiscall *)(u8 *, s32, s32, s32, u8 *), CollisionGrid_TestCell, G, x, y, z, A); return 0;
    case 7: CV(0x004483e0, void(__thiscall *)(u8 *, u8 *), CollisionCell_PairWithAll, G, A); return 0;
    case 8: CV(0x00448420, void(__fastcall *)(u8 *), CollisionGrid_TestActive, G); return 0;
    case 9: return coff((u8 *)C1(0x00448810, u8 *(__fastcall *)(u8 *), CollisionList_ctor, L));
    case 10: CV(0x00448860, void(__fastcall *)(u8 *), CollisionList_Clear, L); return 0;
    case 11: CV(0x00448880, void(__fastcall *)(u8 *), CollisionList_AllocGrid, L); return 0;
    case 12: CV(0x004488a0, void(__fastcall *)(u8 *), CollisionList_FreeGrid, L); return 0;
    case 13: CV(0x004488c0, void(__fastcall *)(u8 *), CollisionList_Free, L); return 0;
    case 14: CV(0x004488e0, void(__thiscall *)(u8 *, u8 *, u8 *), CollisionList_AddPair, L, A, B == S->ter ? S->obj[0] : B); return 0;
    case 15: CV(0x00448aa0, void(__fastcall *)(u8 *), CollisionList_BroadPhase, L); return 0;
    case 16: CV(0x00448af0, void(__fastcall *)(u8 *), CollisionList_AddTerrainPairs, L); return 0;
    case 17: CV(0x00448bb0, void(__thiscall *)(u8 *, s32, u8 *), CollisionList_RemoveObject, L, (s32)(a % 16) - 1, A); return 0;
    case 18: CV(0x00448c00, void(__fastcall *)(u8 *), CollisionList_Process, L); return 0;
    case 19: CV(0x00447c80, void(__thiscall *)(u8 *, u8 *, u8 *), CollisionPair_Init, P, A, B); return 0;
    case 20: PTR(P, 0) = A; PTR(P, 4) = B;
      return C1(0x00447d90, u32(__thiscall *)(u8 *), CollisionPair_TestExtents, P);
    case 21: return C1(0x00447f40, u32(__cdecl *)(u8 *, u8 *), Collision_SweptSphereTest, A, B == S->ter ? S->obj[1] : B);
    case 22: CV(0x00447f30, void(__cdecl *)(void), CollisionTime_StaticInit); return 0;
    case 23: CV(0x0045bef0, void(__thiscall *)(u8 *, u8 *), Terrain_RemoveObject, S->ter, A); return 0;
  }
  return 0;
}
static int t_coll(void) {
  static const u32 at[10] = {0x491080, 0x490810, 0x4702b0, 0x480b0b, 0x480c92, 0x45bf10, 0x449040, 0x486970, 0x45b4d0, 0};
  static void *const fn[9] = {(void *)crec_new, (void *)crec_delete, (void *)crec_fatal, (void *)crec_new, (void *)crec_free,
                              (void *)crec_height, (void *)crec_mark, (void *)crec_rmdel, (void *)crec_victim};
  u8 sv[9][5];
  CG save, seed, after[2];
  cg_get(&save);
  u8 *ol0 = PTR(g_ObjectList, 0), *ol4 = PTR(g_ObjectList, 4), *pl = g_Player, *ter = g_Terrain, *cl = g_CollList;
  s32 ft = g_FrameTime;
  u8 poc = g_PlayerOwnedCollide;
  for (int i = 0; i < 9; i++) port_redirect(at[i], fn[i], sv[i]);
  g_cbase[0] = (u8 *)&g_cs[0]; g_cbase[1] = (u8 *)&g_cs[1]; g_csize = sizeof(CSide);
  int bad = 0;
  for (int it = 0; it < 4800; it++) {
    int op = it % CNOP;
    c_build(&g_cs[0]);
    cg_rand(&seed);
    seed.t = fr(-0x100, 0x100);
    g_cfail = fr(0, 9) == 0;
    int pi = fr(-2, CNO - 1), ti = op == 16 || fr(0, 3) != 0;   /* the terrain pass needs a terrain (Pair_Init reads B) */
    if (!ti) PTR(g_cs[0].ter, 0x24) = g_cs[0].type[0];   /* only the terrain may lack a type (Process reads B's) */
    s32 ftime = fr(0x10, 0x100);
    u8 own = (u8)fr(0, 1);
    u32 a = rng_next(), b = rng_next(), r[2];
    c_copy(sizeof(CSide));
    for (int s = 0; s < 2; s++) {
      CSide *S = &g_cs[s];
      g_csd = s; g_cln[s] = 0; g_cheap[s] = 0;
      cg_set(&seed);
      g_Player = pi >= 0 ? S->obj[pi] : pi == -1 ? (u8 *)1 : 0;
      for (int i = 0; i < CNO; i++) if (pi >= 0 && i % 3 == 0) PTR(S->obj[i], 0x74) = g_Player;
      g_Terrain = ti ? S->ter : 0;
      g_CollList = S->lst;
      g_FrameTime = ftime;
      g_PlayerOwnedCollide = own;
      PTR(g_ObjectList, 0) = S->bk[0]; PTR(g_ObjectList, 4) = S->bk[1];
      if (!s) port_set_hooks(collide_hooks, 0);
      r[s] = c_call(op, s, S, a, b);
      if (!s) port_set_hooks(collide_hooks, 1);
      cg_get(&after[s]);
      for (int i = 0; i < 15; i++)   /* hits on a bounding sphere name the sphere on the stack */
        for (int k = 8; k <= 0xc; k += 4) {
          u8 *q = PTR(S->pairs + i * 0x24, k);
          if (coff(q) < 0x80000000u && q != S_NONE) PTR(S->pairs + i * 0x24, k) = (u8 *)0x5afe;
        }
    }
    int ld = g_cln[0] != g_cln[1];
    for (u32 i = 0; !ld && i < g_cln[0] && i < 1024; i++) ld = g_clog[0][i] != g_clog[1][i];
    int gd = cg_diff(&after[0], &after[1]);
    int d = c_diff(sizeof(CSide)) || ld || gd || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: byte %d log %d (%u/%u) globals %d ret %x/%x\n", op, it, c_diff(sizeof(CSide)), ld, g_cln[0], g_cln[1], gd, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < 9; i++) port_redirect(at[i], 0, sv[i]);
  cg_set(&save);
  PTR(g_ObjectList, 0) = ol0; PTR(g_ObjectList, 4) = ol4; g_Player = pl; g_Terrain = ter; g_CollList = cl;
  g_FrameTime = ft; g_PlayerOwnedCollide = poc;
  return bad;
}
const Test collide_tests[] = {{"extents", t_ext}, {"collision grid / list", t_coll}, {0}};
#else
const Test collide_tests[] = {{0}};
#endif
