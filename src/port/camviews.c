/* The game's camera classes on top of camera.c's base: the record-driven
   Camera (horizon line, name, Reload), the object / target camera, and the
   cockpit camera with its two cockpit views and the frame render. Ported
   from the assembly.

   Record (0x26 at +0x94 for a Camera, 0x1c for object cameras): +0 name8,
   +0xa target / position, +0x12 a48, +0x16 fov (s16), +0x18 zoom; a
   Camera's also has the angles at +0x16..+0x1a and Init's arguments at
   +0x1c..+0x22. Object camera: +0xbc target name8, +0xc8 target ref,
   +0xcc its record. Cockpit camera: +0xe8 record, +0x104 view angle
   (s16 degrees), +0x108 / +0x10c the two cockpits. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define Vec3_NormalizeFast ORIG(0x0046dc20, s32 *(__fastcall *)(s32 *))
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const s32 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const s32 *))
#define Vec3_SetInt ORIG(0x0046de80, s32(__thiscall *)(s32 *, s32, s32, s32))
#define Matrix3_RotatePRY ORIG(0x0046e750, void(__thiscall *)(u8 *, const s32 *, const s32 *, const s32 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_ApplyYaw ORIG(0x0046e510, void(__thiscall *)(u8 *, const s32 *))
#define View_Init ORIG(0x00486e00, void(__fastcall *)(u8 *))
#define View_Setup ORIG(0x00486e80, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define ObjectList_FindByName ORIG(0x004869d0, u8 *(__thiscall *)(u8 *, const char *))
#define Camera_Init ORIG(0x0048d160, s32(__thiscall *)(u8 *, u8 *, s32, s32, s32))
#define Camera_SetFov ORIG(0x0048d0a0, s32(__thiscall *)(u8 *, s32))
#define Camera_Reset ORIG(0x0048d120, s32(__fastcall *)(u8 *))
#define Camera_dtor ORIG(0x0048d1b0, void(__fastcall *)(u8 *))
#define Camera_UpdateHorizon_ ORIG(0x0042e860, void(__fastcall *)(u8 *))
#define Camera_ApplyRecord_ ORIG(0x0042ecf0, void(__thiscall *)(u8 *, const u8 *))
#define ObjectCamera_Init_ ORIG(0x0045c020, void(__thiscall *)(u8 *, u8 *, const char *, s32, s32, s32))
#define TargetCamera_InitFromRecord_ ORIG(0x0045c0e0, void(__thiscall *)(u8 *, const u8 *))
#define TargetCamera_Update_ ORIG(0x0045c120, u8(__fastcall *)(u8 *))
#define CockpitCamera_dtor_ ORIG(0x004257a0, void(__fastcall *)(u8 *))
#define CockpitCamera_Init_ ORIG(0x004258f0, void(__thiscall *)(u8 *, const u8 *, s32))
#define Cockpit_ctor ORIG(0x00419a10, u8 *(__thiscall *)(u8 *, s32, s32))
#define Cockpit_dtor ORIG(0x00419a40, void(__fastcall *)(u8 *))
#define Cockpit_Draw ORIG(0x0041b160, void(__fastcall *)(u8 *))
#define Timer_Read ORIG(0x0041f520, u64(__cdecl *)(void))
#define Overlay_Draw ORIG(0x00431390, void(__cdecl *)(u8 *, u32))
#define Overlay_Begin ORIG(0x00404a70, u8 *(__cdecl *)(void))
#define Overlay_End ORIG(0x00404b20, void(__cdecl *)(void))
#define RasterArena_Reset ORIG(0x00470110, void(__cdecl *)(void))
#define RenderList_Clear ORIG(0x00470050, void(__fastcall *)(u8 *))
#define RenderList_Sort ORIG(0x0046ff80, void(__fastcall *)(u8 *))
#define RenderList_Draw ORIG(0x0046fed0, void(__fastcall *)(u8 *))
#define ObjList_DrawAll ORIG(0x00486af0, void(__fastcall *)(u8 *))
#define HudMessage_Draw ORIG(0x00459500, void(__fastcall *)(u8 *))
#define Debug_Draw420fe0 ORIG(0x00420fe0, void(__cdecl *)(void))
#define Debug_DrawFrameStats ORIG(0x00420ae0, void(__cdecl *)(void))
#define g_View ((u8 *)0x004b3548)
#define g_Objects ((u8 *)0x004b2540)
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_DrawTarget GLOBAL(0x0049f980, u8 *P32)       /* +0 surface, +4 last column, +8 last row */
typedef void(__cdecl *PresentFn)(u8 *, s32, s32, s32, s32);
#define g_Present NAT(GLOBAL(0x0049f9bc, PresentFn P32))
typedef void(__cdecl *VoidFn)(void);
#define g_VideoHook NAT(GLOBAL(0x0049f9b8, VoidFn P32))
#define g_BackColour GLOBAL(0x004a26f8, u8)
#define g_OverlayOn GLOBAL(0x0049f990, u8)
#define g_Overlay GLOBAL(0x004a3298, u8 *P32)
#define g_HalfSurface GLOBAL(0x004a329c, u8 *P32)
#define g_HalfShift GLOBAL(0x0049f6f8, u8)         /* half-resolution rendering: the shift */
#define g_OverlayFlag GLOBAL(0x0049f98c, u8)
#define g_ScreenWidth GLOBAL(0x004a32ac, s32)
#define g_HudMessages ((u8 *)0x004ab128)
#define T(a) GLOBAL(a, u64)
#define g_HorizonDist GLOBAL(0x004ab120, s32)
#define g_HorizonLen GLOBAL(0x004ab22c, s32)

/* ---- Camera */
/* 0042e860: the horizon line: two points half a length either side of
   the level forward direction, projected; off-screen fallbacks when
   looking steeply up or down. The second point comes out as the centre
   (q + (w - q)), as in the original */
void __fastcall Camera_UpdateHorizon(u8 *c) {
  s32 v[3] = {I32(c, 0x30), I32(c, 0x34), 0};
  Vec3_NormalizeFast(v);
  s32 D = g_HorizonLen;
  s32 p[3] = {v[1], -v[0], v[2]};
  s32 a[3], b[3];
  a[0] = FM(v[0], D); a[1] = FM(v[1], D); a[2] = FM(v[2], D);
  s32 h = D >> 1;
  b[0] = FM(p[0], h); b[1] = FM(p[1], h); b[2] = FM(p[2], h);
  a[0] -= b[0]; a[1] -= b[1]; a[2] -= b[2];
  b[0] += a[0]; b[1] += a[1]; b[2] += a[2];
  a[2] = g_HorizonDist - I32(c, 0x20);
  b[2] = g_HorizonDist;
  Vec3_MulMatrix(a, (const s32 *)(c + 0x24));
  b[2] -= I32(c, 0x20);
  Vec3_MulMatrix(b, (const s32 *)(c + 0x24));
  s32 x1, y1, x2, y2, up = I32(c, 0x38);
  if (up <= 0xe6 && up >= -0xe6) {
    x1 = (Int_MulDiv(a[0], I32(c, 0x10), a[1]) >> 8) + I16(c, 0xc);
    y1 = I16(c, 0xe) - (Int_MulDiv(a[2], I32(c, 0x14), a[1]) >> 8);
    x2 = (Int_MulDiv(b[0], I32(c, 0x10), b[1]) >> 8) + I16(c, 0xc);
    y2 = I16(c, 0xe) - (Int_MulDiv(b[2], I32(c, 0x14), b[1]) >> 8);
  } else if (up > 0) { x1 = -100; y1 = 300; x2 = 400; y2 = 300; }
  else { x1 = -100; y1 = -100; x2 = 400; y2 = -100; }
#define CL(x) ((x) > 0x1fff ? 0x1fff : (x) < -0x1fff ? -0x1fff : (x))
  I16(c, 0x64) = (s16)CL(x1); I16(c, 0x66) = (s16)CL(y1); I16(c, 0x68) = (s16)CL(x2); I16(c, 0x6a) = (s16)CL(y2);
}
u8 __fastcall Camera_Update(u8 *c) { Camera_UpdateHorizon_(c); return 1; }                       /* 0042e830 */
u16 __fastcall Camera_GetViewId(u8 *c) { (void)c; return 0xffff; }                               /* 0042e840 */
void __thiscall Camera_InitFromRecord(u8 *c, const u8 *rec) {                                     /* 0042ecc0 */
  for (int i = 0; i < 0x26; i++) U8(c, 0x94 + i) = rec[i];
  Camera_ApplyRecord_(c, c + 0x94);
}
/* 0042ecf0: angles, position, name */
void __thiscall Camera_ApplyRecord(u8 *c, const u8 *rec) {
  s32 p = (s32)*(const s16 *)(rec + 0x16) << 8, y = (s32)*(const s16 *)(rec + 0x1a) << 8, r = (s32)*(const s16 *)(rec + 0x18) << 8;
  Matrix3_RotatePRY(c + 0x24, &p, &y, &r);
  Vec3_SetInt((s32 *)(c + 0x18), *(const s32 *)(rec + 0xa), *(const s32 *)(rec + 0xe), *(const s32 *)(rec + 0x12));
  crt_strncpy((char *)c + 0x70, (const char *)rec, 8);
  U8(c, 0x78) = 0;
  Camera_Reset(c);
}
void __fastcall Camera_Deactivate(u8 *c) { U8(c, 0x79) = 0; }                                    /* 0042ed70 */
u8 __fastcall Camera_Activate(u8 *c) {                                                           /* 0042ed80 */
  VT(c, 0x24, void(__thiscall *)(u8 *, s32))(c, GLOBAL(0x004a09d8, s32));
  U8(c, 0x79) = 1;
  return 1;
}
/* 0042eda0: the fov's high half is whatever the caller left in ecx (the
   base only uses the low 16 bits) */
void __thiscall Camera_Reload(u8 *c, s32 unused) {
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  Camera_Init(c, g_Screen, I32(c, 0xb0), I16(c, 0xb4), I32(c, 0xb6));
  Camera_SetFov(c, (s32)I16(c, 0xb4) << 8);
}
static u8 *del(u8 *c, u8 f) { if (f & 1) op_delete(c); return c; }
u8 *__thiscall CameraBase_DeletingDtor(u8 *c, u8 f) { Camera_dtor(c); return del(c, f); }        /* 00425830 */
u8 *__thiscall Camera_DeletingDtor(u8 *c, u8 f) { Camera_dtor(c); return del(c, f); }            /* 00425850 */

/* ---- object / target camera: sits on a named object */
void __thiscall ObjectCamera_Init(u8 *c, u8 *rect, const char *name, s32 a48, s32 fov, s32 zoom) {   /* 0045c020 */
  Camera_Init(c, rect, a48, fov, zoom);
  crt_strncpy((char *)c + 0xbc, name, 8);
  U8(c, 0xc4) = 0;
  ObjRef_Set(c + 0xc8, 0);
}
/* the shared start of the object cameras' constructors */
static void object_camera_base(u8 *c) {
  View_Init(c + 4);
  I32(c, 0x70) = 0; I32(c, 0x74) = 0; U8(c, 0x78) = 0;
  U32(c, 0) = 0x0049bf98;
  Camera_Reset(c);
  U32(c, 0) = 0x0049bfc0;
  I32(c, 0xbc) = 0; I32(c, 0xc0) = 0; U8(c, 0xc4) = 0;
  I32(c, 0xc8) = 0;
}
u8 *__thiscall TargetCamera_ctor(u8 *c, const u8 *rec) {                                         /* 0045c070 */
  object_camera_base(c);
  U32(c, 0) = 0x0049bff0;
  for (int i = 0; i < 7; i++) U32(c, 0xcc + 4 * i) = ((const u32 *)rec)[i];
  TargetCamera_InitFromRecord_(c, c + 0xcc);
  return c;
}
void __thiscall TargetCamera_InitFromRecord(u8 *c, const u8 *rec) {                             /* 0045c0e0 */
  crt_strncpy((char *)c + 0x70, (const char *)rec, 8);
  U8(c, 0x78) = 0;
  Camera_Reset(c);
}
u8 *__fastcall TargetCamera_GetTarget(u8 *c) { return PTR(c, 0xc8); }                           /* 0045c110 */
/* 0045c120: find the target by name once; take its orientation and position */
u8 __fastcall TargetCamera_Update(u8 *c) {
  if (!PTR(c, 0xc8)) ObjRef_Set(c + 0xc8, ObjectList_FindByName(g_Objects, (const char *)c + 0xbc));
  u8 *o = PTR(c, 0xc8);
  if (!o) return 0;
  Matrix3_Copy(c + 0x24, o + 0x34);
  o = PTR(c, 0xc8);
  I32(c, 0x18) = I32(o, 0x28); I32(c, 0x1c) = I32(o, 0x2c); I32(c, 0x20) = I32(o, 0x30);
  return 1;
}
void __thiscall TargetCamera_Reload(u8 *c, s32 unused) {                                        /* 0045c180 */
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  ObjectCamera_Init_(c, g_Screen, (const char *)c + 0xd6, I32(c, 0xde), I16(c, 0xe2), I32(c, 0xe4));
  Camera_SetFov(c, (s32)I16(c, 0xe2) << 8);
}
u8 *__thiscall TargetCamera_DeletingDtor(u8 *c, u8 f) { ObjRef_Clear(c + 0xc8); Camera_dtor(c); return del(c, f); }   /* 00425ff0 */

/* ---- cockpit camera */
void __fastcall CockpitCamera_dtor(u8 *c) {                                                      /* 004257a0 */
  U32(c, 0) = 0x0049bf68;
  for (int k = 0; k < 2; k++) {
    u8 *p = PTR(c, 0x108 + 4 * k);
    if (p) { Cockpit_dtor(p); op_delete(p); }
    PTR(c, 0x108 + 4 * k) = 0;
  }
  ObjRef_Clear(c + 0xc8);
  Camera_dtor(c);
}
u8 *__thiscall CockpitCamera_DeletingDtor(u8 *c, u8 f) { CockpitCamera_dtor_(c); return del(c, f); }   /* 00425810 */
u8 *__thiscall CockpitCamera_ctor(u8 *c, const u8 *rec, s32 view) {                              /* 00425870 */
  object_camera_base(c);
  U32(c, 0) = 0x0049bf68;
  for (int i = 0; i < 7; i++) U32(c, 0xe8 + 4 * i) = ((const u32 *)rec)[i];
  CockpitCamera_Init_(c, c + 0xe8, view);
  return c;
}
/* 004258f0: the two cockpits (front panel 0, instruments 1), the record's
   settings into the globals the cockpit reads, and the view angle (views
   0..3 are 90 degrees apart) */
void __thiscall CockpitCamera_Init(u8 *c, const u8 *rec, s32 view) {
  for (int k = 0; k < 2; k++) {
    u8 *p = op_new(0xbc);
    PTR(c, 0x108 + 4 * k) = p ? Cockpit_ctor(p, k, view) : 0;
  }
  crt_strncpy((char *)c + 0x70, (const char *)rec, 8);
  U8(c, 0x78) = 0;
  GLOBAL(0x004aabc8, u32) = *(const u32 *)(rec + 0x12);
  GLOBAL(0x004aabcc, u16) = *(const u16 *)(rec + 0x16);
  GLOBAL(0x004aabce, u32) = *(const u32 *)(rec + 0x18);
  I16(c, 0x104) = view < 4 ? (s16)(view * 90) : 0;
  Camera_Reset(c);
}
/* 004259c0: from the pilot's eye when the ship has a cockpit model and the
   front panel is in mode 2; else the plain view turned by the view angle */
u8 __fastcall CockpitCamera_Update(u8 *c) {
  u8 r = TargetCamera_Update_(c);
  u8 *o = PTR(c, 0xc8);
  if (!o) return r;
  u8 *ctl = PTR(o, 0x9c);
  if (PTR(ctl, 0x88) && I32(PTR(c, 0x108), 0x20) == 2) {
    const u8 *eye = PTR(PTR(ctl, 8), 0x3c) + 0x1b;
    s32 v[3] = {*(const s32 *)eye, *(const s32 *)(eye + 4), *(const s32 *)(eye + 8)};
    Vec3_MulMatrixT(v, (const s32 *)(c + 0x24));
    I32(c, 0x18) += v[0]; I32(c, 0x1c) += v[1]; I32(c, 0x20) += v[2];
    Matrix3_Copy(c + 0x24, PTR(PTR(ctl, 0x88), 0) + 0x34);
    s32 f0 = FM(I32(c, 0x3c), 0x600), f1 = FM(I32(c, 0x40), 0x600), f2 = FM(I32(c, 0x44), 0x600);
    I32(c, 0x18) += f0; I32(c, 0x1c) += f1; I32(c, 0x20) += f2;
    return r;
  }
  s32 yaw = I16(c, 0x104) + GLOBAL(0x004a4c50, s32);
  if (yaw) { yaw <<= 8; Matrix3_ApplyYaw(c + 0x24, &yaw); }
  return r;
}
void __thiscall CockpitCamera_Reload(u8 *c, s32 unused) {                                       /* 00425ae0 */
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  ObjectCamera_Init_(c, g_Screen, (const char *)c + 0xf2, I32(c, 0xfa), I16(c, 0xfe), I32(c, 0x100));
  Camera_SetFov(c, (s32)I16(c, 0xfe) << 8);
  g_VideoHook();
  VT(c, 0x14, void(__fastcall *)(u8 *))(c);
}
/* 00425b40: size from the rect; the centre by the instrument cockpit's
   mode (0, 2, 4; others leave it). The result is what the original leaves
   in eax */
u32 __thiscall CockpitCamera_SetViewport(u8 *c, const u8 *rect) {
  I16(c, 8) = (s16)(*(const s16 *)(rect + 0xc) - *(const s16 *)(rect + 4) + 1);
  I16(c, 0xa) = (s16)(*(const s16 *)(rect + 0x10) - *(const s16 *)(rect + 8) + 1);
  u32 m = U32(PTR(c, 0x10c), 0x20);
  u32 bx, by;
  if (m == 0) { bx = 0x004a2d28; by = 0x004a2d2c; }
  else if (m == 2) { bx = 0x004a2d48; by = 0x004a2d4c; }
  else if (m == 4) { bx = 0x004a2d38; by = 0x004a2d3c; }
  else return m;
  u32 gx = GLOBAL(bx, u32), d = 0x140 - gx;
  I16(c, 0xc) = (s16)(gx + d);
  u32 gy = GLOBAL(by, u32);
  u16 e = (u16)(gy + d);
  I16(c, 0xe) = (s16)e;
  return m == 2 ? (d & 0xffff0000u) | e : (gy & 0xffff0000u) | e;
}
/* 00425bf0: the frame through the cockpit. Half-resolution mode renders
   into a locked off-screen surface (viewport and view globals shifted
   down), then blits it up; with the overlay on it draws into what
   Overlay_Begin gives. Then the cockpit, HUD messages, debug text and the
   present (or Overlay_End) */
void __fastcall CockpitCamera_Render(u8 *c) {
  if (!PTR(c, 0x7c)) return;
  u8 *screen = PTR(g_DrawTarget, 0);
  T(0x4ab628) = Timer_Read();
  u8 sh = g_HalfShift;
  if (sh && g_Overlay) {
    I32(g_Screen, 0xc) = (0x280 >> sh) - 1;
    I32(g_DrawTarget, 4) = 0x13f;
    I32(g_Screen, 0x10) = (0x1e0 >> g_HalfShift) - 1;
    I32(g_DrawTarget, 8) = 0xef;
    GLOBAL(0x004a2d1c, u8) = 1;
  }
  View_Setup(g_View, c);
  if (g_HalfShift && g_Overlay) {
    u8 k = g_HalfShift;
    GLOBAL(0x004b3554, s32) >>= k; GLOBAL(0x004b3550, s16) >>= k; GLOBAL(0x004b3552, s16) >>= k; GLOBAL(0x004b3558, s32) >>= k;
    {
      u32 desc[0x1b];
      Overlay_Draw(g_HalfSurface, g_BackColour);
      for (int i = 0; i < 0x1b; i++) desc[i] = 0;
      desc[0] = 0x6c;
      u8 *s = g_HalfSurface;
      VT(s, 0x64, s32(__stdcall *)(u8 *, void *, void *, u32, void *))(s, 0, desc, 1, 0);   /* Lock */
      I32(g_DrawTarget, 0) = (s32)desc[9];
    }
  } else if (g_OverlayOn && g_Overlay) {
    Overlay_Draw(g_Overlay, g_BackColour);
    g_OverlayFlag = 0;
    I32(g_DrawTarget, 0) = (s32)Overlay_Begin();
    if (!PTR(g_DrawTarget, 0)) { I32(g_DrawTarget, 0) = (s32)screen; I32(g_DrawTarget, 4) = 0x27f; }
    else I32(g_DrawTarget, 4) = g_ScreenWidth - 1;
    g_OverlayFlag = 1;
  } else VT(c, 0x18, void(__fastcall *)(u8 *))(c);
  T(0x4ab630) = Timer_Read();
  RasterArena_Reset();
  RenderList_Clear(g_RenderList);
  ObjList_DrawAll(g_Objects);
  T(0x4ab658) = Timer_Read();
  RenderList_Sort(g_RenderList);
  T(0x4ab640) = Timer_Read();
  RenderList_Draw(g_RenderList);
  T(0x4ab648) = T(0x4ab660);
  T(0x4ab660) = Timer_Read();
  if (g_HalfShift && g_Overlay) {
    u32 fx[0x19];
    for (int i = 0; i < 0x19; i++) fx[i] = 0;
    fx[0] = 0x64;
    fx[2] = 0xcc0020;   /* dwROP: SRCCOPY */
    u8 *s = g_HalfSurface;
    VT(s, 0x80, s32(__stdcall *)(u8 *, void *))(s, 0);   /* Unlock */
    u8 *d = g_Overlay;
    s32 e = VT(d, 0x14, s32(__stdcall *)(u8 *, void *, u8 *, void *, u32, void *))(d, 0, g_HalfSurface, 0, 0x1020000, fx);   /* Blt */
    if (e) FatalErrorF((const char *)0x004a2d58, e);
    g_OverlayFlag = 0;
    I32(g_DrawTarget, 0) = (s32)Overlay_Begin();
    if (!PTR(g_DrawTarget, 0)) { I32(g_DrawTarget, 0) = (s32)screen; I32(g_DrawTarget, 4) = 0x27f; }
    else I32(g_DrawTarget, 4) = g_ScreenWidth - 1;
    g_OverlayFlag = 1;
    I32(g_Screen, 0xc) = 0x27f;
    I32(g_Screen, 0x10) = 0x1df;
    I32(g_DrawTarget, 8) = I32(g_Screen, 0x10);
    u8 k = g_HalfShift;
    GLOBAL(0x004b3554, s32) <<= k; GLOBAL(0x004b3550, s16) <<= k; GLOBAL(0x004b3552, s16) <<= k; GLOBAL(0x004b3558, s32) <<= k;
  }
  GLOBAL(0x004a2d1c, u8) = 0;
  Cockpit_Draw(PTR(c, 0x10c));
  HudMessage_Draw(g_HudMessages);
  T(0x4ab638) = Timer_Read();
  Debug_Draw420fe0();
  Debug_DrawFrameStats();
  T(0x4ab650) = Timer_Read();
  if (PTR(g_DrawTarget, 0) != screen) {
    g_OverlayFlag = 0;
    Overlay_End();
    g_OverlayFlag = 1;
    I32(g_DrawTarget, 0) = (s32)screen; I32(g_DrawTarget, 4) = 0x27f;
  } else {
    u8 *s = g_Screen;
    g_Present(s, I32(s, 4), I32(s, 8), I32(s, 0xc), I32(s, 0x10));
  }
  T(0x4ab650) = Timer_Read() - T(0x4ab650);
}
u16 __fastcall CockpitCamera_GetViewId(u8 *c) { (void)c; return GLOBAL(0x004a2d24, u16); }      /* 00425fe0 */

/* ---- rotate camera: orbits its target at a distance (+0xec, between
   +0xf4 and +0xf0) with pitch +0xf8 and yaw +0xfc (8.8 degrees); +0xe8
   angles set, +0xe9 just placed, +0x100 record, +0x11c second ref */
#define Matrix3_SetIdentity ORIG(0x0046e0d0, s32 *(__fastcall *)(u8 *))
#define Matrix3_ApplyPitch ORIG(0x0046e1b0, s32 *(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, s32 *(__fastcall *)(u8 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_Pitch ORIG(0x0046d7c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_Heading ORIG(0x0046d8a0, s32 *(__thiscall *)(const s32 *, s32 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define RotateCamera_Init_ ORIG(0x004260e0, void(__thiscall *)(u8 *, const u8 *))
#define RotateCamera_SetTarget_ ORIG(0x00426130, void(__thiscall *)(u8 *, u8 *, s32, s32))
#define RotateCamera_Frame_ ORIG(0x004262a0, void(__thiscall *)(u8 *, u8 *, const s32 *))
#define Name8_Copy_ ORIG(0x00426850, char *(__thiscall *)(char *, const char *))
#define KEY(sc) GLOBAL(0x004b2180 + (sc), u8)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_Terrain GLOBAL(0x004a2708, u8 *P32)
#define g_FreeCam GLOBAL(0x0049f6ec, u8)
u8 *__thiscall RotateCamera_ctor(u8 *c, const u8 *rec) {                                         /* 00426060 */
  object_camera_base(c);
  U32(c, 0) = 0x0049bff0;
  I32(c, 0x11c) = 0;
  U32(c, 0) = 0x0049c020;
  for (int i = 0; i < 7; i++) U32(c, 0x100 + 4 * i) = ((const u32 *)rec)[i];
  RotateCamera_Init_(c, c + 0x100);
  return c;
}
void __thiscall RotateCamera_Init(u8 *c, const u8 *rec) {                                        /* 004260e0 */
  crt_strncpy((char *)c + 0x70, (const char *)rec, 8);
  U8(c, 0x78) = 0;
  U8(c, 0xe9) = 1;
  crt_strncpy((char *)c + 0xbc, (const char *)0x004a2d6c, 8);
  U8(c, 0xc4) = 0;
  Camera_Reset(c);
}
static s32 orbit_radius(u8 *o) { return I32(PTR(PTR(o, 0x24), 0x28), 0x10) & ~0xff; }   /* the type's model radius */
/* place the camera on the orbit: identity turned by yaw then pitch, backed
   off along the forward row by the distance */
static void place(u8 *c) {
  u8 *m = c + 0x24;
  Matrix3_SetIdentity(m);
  Matrix3_ApplyYaw(m, (const s32 *)(c + 0xfc));
  Matrix3_ApplyPitch(m, (const s32 *)(c + 0xf8));
  Matrix3_Orthonormalize(m);
  s32 v[3] = {-I32(c, 0x30), -I32(c, 0x34), -I32(c, 0x38)}, d = I32(c, 0xec);
  v[0] = FM(v[0], d); v[1] = FM(v[1], d); v[2] = FM(v[2], d);
  u8 *o = PTR(c, 0xc8);
  I32(c, 0x18) = v[0] + I32(o, 0x28); I32(c, 0x1c) = v[1] + I32(o, 0x2c); I32(c, 0x20) = v[2] + I32(o, 0x30);
}
/* 00426130: orbit an object from the given angles (degrees); the range
   from its radius (small ones x1.5), distance twice that, far limit four */
void __thiscall RotateCamera_SetTarget(u8 *c, u8 *o, s32 pitch, s32 yaw) {
  ObjRef_Set(c + 0xc8, o);
  I32(c, 0xf4) = 0x3200;
  s32 r = orbit_radius(o);
  I32(c, 0xf4) = r;
  if (r < 0x138800) { r = FM(r, 0x180); I32(c, 0xf4) = r; r += r; }
  I32(c, 0xec) = r;
  I32(c, 0xf0) = r + r;
  I32(c, 0xf8) = pitch << 8;
  I32(c, 0xfc) = yaw << 8;
  place(c);
  U8(c, 0xe9) = 1;
}
/* 004262a0: orbit an object as seen from a point: its distance (clamped
   to the range) and direction */
void __thiscall RotateCamera_Frame(u8 *c, u8 *o, const s32 *from) {
  ObjRef_Set(c + 0xc8, o);
  ObjRef_Set(c + 0x11c, o);
  I32(c, 0xf4) = 0x3200;
  s32 r = orbit_radius(o);
  I32(c, 0xf4) = r;
  if (r >= 0x138800) { I32(c, 0xec) = r; I32(c, 0xf0) = r + r; }
  else { r = FM(r, 0x180); I32(c, 0xf4) = r; I32(c, 0xec) = r * 2; I32(c, 0xf0) = r << 2; }
  s32 d[3] = {I32(o, 0x28) - from[0], I32(o, 0x2c) - from[1], I32(o, 0x30) - from[2]}, v[3] = {d[0], d[1], d[2]}, t;
  s32 dist = *Vec3_Length(v, &t) & ~0xff;
  I32(c, 0xec) = dist;
  s32 lo = I32(c, 0xf4) > dist ? I32(c, 0xf4) : dist;
  I32(c, 0xec) = (lo > I32(c, 0xf0) ? I32(c, 0xf0) : lo) & ~0xff;
  I32(c, 0xf8) = *Vec3_Pitch(v, &t) & ~0xff;
  I32(c, 0xfc) = *Vec3_Heading(v, &t) & ~0xff;
  U8(c, 0xe9) = 1;
}
/* 00426400: with no target, step through the objects to a live dummy
   (shown, or free camera on). A temporary reference is cleared, as in the
   original */
u8 __fastcall RotateCamera_Activate(u8 *c) {
  VT(c, 0x24, void(__thiscall *)(u8 *, s32))(c, GLOBAL(0x004a09d8, s32));
  if (!PTR(c, 0xc8)) {
    for (;;) {
      u8 *cur = PTR(c, 0xc8), *P32 tmp = cur, *n;
      if (cur && PTR(cur, 0x10)) n = PTR(cur, 0x10);
      else n = ObjectList_Next(g_Objects, &tmp);
      ObjRef_Set(c + 0xc8, n);
      u8 *o = PTR(c, 0xc8);
      if (!o) break;
      if (VT(o, 0xc, s32(__fastcall *)(u8 *))(o) && VT(PTR(c, 0xc8), 0x1c, s32(__fastcall *)(u8 *))(PTR(c, 0xc8)) == 0x28 &&
          (g_FreeCam || !U8(PTR(c, 0xc8), 0xc5)))
        break;
    }
    if (!PTR(c, 0xc8)) return U8(c, 0x79);
  }
  u8 *tmp = PTR(c, 0xc8);
  ObjRef_Set(c + 0x11c, tmp);
  ObjRef_Clear((u8 *)&tmp);
  if (!U8(c, 0xe8)) { U8(c, 0xe8) = 1; I32(c, 0xfc) = 0; I32(c, 0xf8) = 0; }
  RotateCamera_SetTarget_(c, PTR(c, 0xc8), 0, 0);
  U8(c, 0xe9) = 1;
  U8(c, 0x79) = 1;
  return U8(c, 0x79);
}
static s32 wrap360(s32 a) { if (a < 0) a += 0x16800; if (a >= 0x16800) a -= 0x16800; return a; }
/* 004264f0: mouse / arrow keys turn, [ ] zoom, '@' (key code 0x40) moves
   to the next live dummy or the two named markers */
u8 __fastcall RotateCamera_Update(u8 *c) {
  if (g_FreeCam) return 1;
  u8 *o = PTR(c, 0xc8);
  if (!o || (U8(o, 0xc5) && o != g_Player)) return 0;
  if (GLOBAL(0x004b2334, u8) & 2) {
    I32(c, 0xfc) -= (GLOBAL(0x004b24d0, s32) & ~1) << 7;
    I32(c, 0xf8) += (GLOBAL(0x004b2330, s32) & ~1) << 7;
  }
  if (KEY(0x48)) I32(c, 0xf8) -= 0x800;
  if (KEY(0x50)) I32(c, 0xf8) += 0x800;
  if (KEY(0x4b)) I32(c, 0xfc) -= 0x800;
  if (KEY(0x4d)) I32(c, 0xfc) += 0x800;
  I32(c, 0xfc) = wrap360(I32(c, 0xfc));
  I32(c, 0xf8) = wrap360(I32(c, 0xf8));
  if (KEY(0x1b)) {
    s32 far = I32(c, 0xf0);
    I32(c, 0xec) += far / 10;
    if (far < I32(c, 0xec)) I32(c, 0xec) = far;
  } else if (KEY(0x1a)) {
    I32(c, 0xec) -= I32(c, 0xf0) / 10;
    if (I32(c, 0xf4) > I32(c, 0xec)) I32(c, 0xec) = I32(c, 0xf4);
  }
  if (U8(c, 0xe9)) U8(c, 0xe9) = 0;
  else if (GLOBAL(0x004a9b80, s32) == 0x40) {
    for (;;) {
      u8 *P32 tmp = o;
      if (o && PTR(o, 0x10)) o = PTR(o, 0x10);
      else o = ObjectList_Next(g_Objects, &tmp);
      if (!o) continue;
      if (!VT(o, 0xc, s32(__fastcall *)(u8 *))(o)) continue;
      if (VT(o, 0x1c, s32(__fastcall *)(u8 *))(o) == 0x28) {
        if (g_Terrain && (U8(o, 0x1c) & 0x7f) != 0x5e) continue;
        if (!U8(o, 0xc5) || g_FreeCam || o == g_Player) break;
      }
      char a[12], b[12];
      Name8_Copy_(a, (const char *)0x004a0988);
      crt_strncpy(b, (const char *)0x004a0990, 8);
      b[8] = 0;
      if (I32(b, 0) == I32(o, 4) && I32(b, 4) == I32(o, 8)) break;
      if (I32(a, 0) == I32(o, 4) && I32(a, 4) == I32(o, 8)) break;
    }
    RotateCamera_Frame_(c, o, (const s32 *)(c + 0x18));
  }
  place(c);
  return 1;
}
char *__thiscall Name8_Copy(char *d, const char *s) { char *r = crt_strncpy(d, s, 8); d[8] = 0; return r; }   /* 00426850 */
void __thiscall RotateCamera_Reload(u8 *c, s32 unused) {                                        /* 00426870 */
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  ObjectCamera_Init_(c, g_Screen, (const char *)c + 0x10a, I32(c, 0x112), I16(c, 0x116), I32(c, 0x118));
  Camera_SetFov(c, (s32)I16(c, 0x116) << 8);
}
u8 *__thiscall RotateCamera_DeletingDtor(u8 *c, u8 f) {                                         /* 00426020 */
  ObjRef_Clear(c + 0x11c); ObjRef_Clear(c + 0xc8); Camera_dtor(c); return del(c, f);
}

/* ---- track camera: behind a ship, looking along its line to its target
   (or its heading), raised a quarter of the distance; record at +0x120 */
#define Vec3_Normalize_ ORIG(0x0046dc80, s32 *(__fastcall *)(s32 *))
#define TrackCamera_SetTarget_ ORIG(0x00430780, void(__thiscall *)(u8 *, u8 *, s32, s32))
#define TrackCamera_Frame_ ORIG(0x004308e0, void(__thiscall *)(u8 *, u8 *, const s32 *))
#define NO_TRACK 0xbeef0003u
u8 *__thiscall TrackCamera_DeletingDtor(u8 *c, u8 f) {                                          /* 00430670 */
  ObjRef_Clear(c + 0x11c); ObjRef_Clear(c + 0xc8); Camera_dtor(c); return del(c, f);
}
u8 *__thiscall TrackCamera_ctor(u8 *c, const u8 *rec) {                                          /* 004306b0 */
  object_camera_base(c);
  U32(c, 0) = 0x0049bff0;
  I32(c, 0x11c) = 0;
  U32(c, 0) = 0x0049c768;
  for (int i = 0; i < 7; i++) U32(c, 0x120 + 4 * i) = ((const u32 *)rec)[i];
  ORIG(0x00430730, void(__thiscall *)(u8 *, const u8 *))(c, c + 0x120);
  return c;
}
void __thiscall TrackCamera_Init(u8 *c, const u8 *rec) { RotateCamera_Init(c, rec); }           /* 00430730 */
/* 00430780: as the rotate camera's, from a fixed range */
void __thiscall TrackCamera_SetTarget(u8 *c, u8 *o, s32 pitch, s32 yaw) {
  ObjRef_Set(c + 0xc8, o);
  s32 r = 0x3200;
  I32(c, 0xf4) = r;
  if (r < 0x19000) { r = FM(r, 0x180); I32(c, 0xf4) = r; r += r; }
  I32(c, 0xec) = r;
  I32(c, 0xf0) = r + r;
  I32(c, 0xf8) = pitch << 8;
  I32(c, 0xfc) = yaw << 8;
  place(c);
  U8(c, 0xe9) = 1;
}
static void track_aim(u8 *c) {
  u8 *o = PTR(c, 0xc8), *t = PTR(PTR(o, 0x9c), 0x68);
  s32 f[3];
  if (t) { f[0] = I32(t, 0x28) - I32(o, 0x28); f[1] = I32(t, 0x2c) - I32(o, 0x2c); f[2] = I32(t, 0x30) - I32(o, 0x30); Vec3_Normalize_(f); }
  else { f[0] = I32(o, 0x40); f[1] = I32(o, 0x44); f[2] = I32(o, 0x48); }
  I32(c, 0x30) = f[0]; I32(c, 0x34) = f[1]; I32(c, 0x38) = f[2];
  Matrix3_Orthonormalize(c + 0x24);
}
static void track_place(u8 *c) {
  u8 *o = PTR(c, 0xc8);
  s32 d = I32(c, 0xec), v[3] = {FM(-I32(c, 0x30), d), FM(-I32(c, 0x34), d), FM(-I32(c, 0x38), d)};
  I32(c, 0x18) = v[0] + I32(o, 0x28); I32(c, 0x1c) = v[1] + I32(o, 0x2c); I32(c, 0x20) = v[2] + I32(o, 0x30);
  s32 q = d >> 2;
  I32(c, 0x18) += FM(I32(c, 0x3c), q); I32(c, 0x1c) += FM(I32(c, 0x40), q); I32(c, 0x20) += FM(I32(c, 0x44), q);
}
void __thiscall TrackCamera_Frame(u8 *c, u8 *o, const s32 *unused) {                           /* 004308e0 */
  ObjRef_Set(c + 0xc8, o);
  ObjRef_Set(c + 0x11c, o);
  track_aim(c);
  track_place(c);
  U8(c, 0xe9) = 1;
}
static int trackable(u8 *o) {
  return VT(o, 0xc, s32(__fastcall *)(u8 *))(o) && VT(o, 0x1c, s32(__fastcall *)(u8 *))(o) == 0x28 &&
         U32(o, 0xd0) != NO_TRACK && !U8(o, 0xc5);
}
static u8 *next_object(u8 *o) {
  u8 *P32 tmp = o;
  if (o && PTR(o, 0x10)) return PTR(o, 0x10);
  return ObjectList_Next(g_Objects, &tmp);
}
u8 __fastcall TrackCamera_Activate(u8 *c) {                                                      /* 00430ac0 */
  VT(c, 0x24, void(__thiscall *)(u8 *, s32))(c, GLOBAL(0x004a09d8, s32));
  if (!PTR(c, 0xc8)) {
    for (;;) {
      ObjRef_Set(c + 0xc8, next_object(PTR(c, 0xc8)));
      if (!PTR(c, 0xc8) || trackable(PTR(c, 0xc8))) break;
    }
    if (!PTR(c, 0xc8)) return U8(c, 0x79);
  }
  u8 *tmp = PTR(c, 0xc8);
  ObjRef_Set(c + 0x11c, tmp);
  ObjRef_Clear((u8 *)&tmp);
  if (!U8(c, 0xe8)) { U8(c, 0xe8) = 1; I32(c, 0xfc) = 0; I32(c, 0xf8) = 0; }
  TrackCamera_SetTarget_(c, PTR(c, 0xc8), 0, 0);
  U8(c, 0xe9) = 1;
  U8(c, 0x79) = 1;
  return 1;
}
/* 00430bc0: [ ] zoom by 5 units; key code 0x44 moves to the next ship */
u8 __fastcall TrackCamera_Update(u8 *c) {
  u8 *o = PTR(c, 0xc8);
  if (!o || U8(o, 0xc5)) return 0;
  track_aim(c);
  if (KEY(0x1b)) {
    I32(c, 0xec) += 0x500;
    if (I32(c, 0xf0) < I32(c, 0xec)) I32(c, 0xec) = I32(c, 0xf0);
  } else if (KEY(0x1a)) {
    I32(c, 0xec) -= 0x500;
    if (I32(c, 0xf4) > I32(c, 0xec)) I32(c, 0xec) = I32(c, 0xf4);
  }
  if (U8(c, 0xe9)) U8(c, 0xe9) = 0;
  else if (GLOBAL(0x004a9b80, s32) == 0x44) {
    u8 *n = o;
    do n = next_object(n); while (!n || !trackable(n));
    TrackCamera_Frame_(c, n, (const s32 *)(c + 0x18));
  }
  track_place(c);
  return 1;
}
void __thiscall TrackCamera_Reload(u8 *c, s32 unused) {                                         /* 00430e70 */
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  ObjectCamera_Init_(c, g_Screen, (const char *)c + 0x12a, I32(c, 0x132), I16(c, 0x136), I32(c, 0x138));
  Camera_SetFov(c, (s32)I16(c, 0x136) << 8);
}

/* ---- nav-map camera: orbits the map view's centre (+0x70 of the view at
   +0xec) at range +0x104 (units); +0xe8 / +0xec the two map views */
#define NavMapView_Init ORIG(0x00444fc0, u32(__thiscall *)(u8 *, s32))
#define NavMapView_dtor ORIG(0x00445050, void(__fastcall *)(u8 *))
#define NavMap_Run ORIG(0x00445060, s32(__thiscall *)(u8 *, u8 *))
#define g_NavScale GLOBAL(0x004b0bb8, s32)
u32 __fastcall NavMapCamera_CreateViews(u8 *c) {                                                 /* 004303a0 */
  u8 *v = op_new(0x80);
  u32 r = 0;
  if (v) { r = NavMapView_Init(v, 0); PTR(c, 0xe8) = v; } else PTR(c, 0xe8) = 0;
  v = op_new(0x80);
  if (v) { r = NavMapView_Init(v, 1); PTR(c, 0xec) = v; } else { PTR(c, 0xec) = 0; r = 0; }
  return r;
}
/* 00430410: start the map: 5000 units out, looking straight down */
u32 __fastcall NavMapCamera_Update(u8 *c) {
  I32(c, 0x104) = 0x1388; I32(c, 0x108) = 0x1388;
  I32(c, 0xf8) = 0x10e00; I32(c, 0xfc) = 0;
  u32 r = (u32)NavMap_Run(PTR(c, 0xec), c);
  return (r & ~0xffu) | 1;
}
/* 00430460: turn as the rotate camera; [ ] zoom by 500 units within the
   map's scale limit. Pitch wraps only above 360 (not at it). Returns the
   new x, as the original leaves it */
s32 __fastcall NavMapCamera_HandleInput(u8 *c) {
  if (GLOBAL(0x004b2334, u8) & 2) {
    I32(c, 0xfc) -= (GLOBAL(0x004b24d0, s32) & ~1) << 7;
    I32(c, 0xf8) += (GLOBAL(0x004b2330, s32) & ~1) << 7;
  }
  if (KEY(0x48)) I32(c, 0xf8) -= 0x800;
  if (KEY(0x50)) I32(c, 0xf8) += 0x800;
  if (KEY(0x4b)) I32(c, 0xfc) -= 0x800;
  if (KEY(0x4d)) I32(c, 0xfc) += 0x800;
  I32(c, 0xfc) = wrap360(I32(c, 0xfc));
  if (I32(c, 0xf8) < 0) I32(c, 0xf8) += 0x16800;
  if (I32(c, 0xf8) > 0x16800) I32(c, 0xf8) -= 0x16800;
  if (KEY(0x1b)) {
    I32(c, 0x104) += 0x1f4;
    if (g_NavScale * I32(c, 0x104) > 100000000) I32(c, 0x104) -= 0x1f4;
  } else if (KEY(0x1a)) {
    I32(c, 0x104) -= 0x1f4;
    if (I32(c, 0x104) < 0x1f4) I32(c, 0x104) += 0x1f4;
  }
  u8 *v = PTR(c, 0xec), *m = c + 0x24;
  Matrix3_SetIdentity(m);
  Matrix3_ApplyYaw(m, (const s32 *)(c + 0xfc));
  Matrix3_ApplyPitch(m, (const s32 *)(c + 0xf8));
  Matrix3_Orthonormalize(m);
  s32 d = I32(c, 0x104) << 8;
  I32(c, 0x18) = FM(-I32(c, 0x30), d) + I32(v, 0x70);
  I32(c, 0x1c) = FM(-I32(c, 0x34), d) + I32(v, 0x74);
  I32(c, 0x20) = FM(-I32(c, 0x38), d) + I32(v, 0x78);
  return I32(c, 0x18);
}
u8 *__thiscall NavMapCamera_DeletingDtor(u8 *c, u8 f) {                                         /* 0045b460 */
  U32(c, 0) = 0x0049d1b8;
  u8 *v = PTR(c, 0xe8);
  if (v) { NavMapView_dtor(v); op_delete(v); }
  v = PTR(c, 0xec);
  if (v) { NavMapView_dtor(v); op_delete(v); }
  ObjRef_Clear(c + 0xc8);
  Camera_dtor(c);
  return del(c, f);
}

/* ---- chase camera: trails a named object, lagging behind its heading
   (+0xe8 a relative matrix) at +0x10c (between +0x114 and +0x110) */
#define Matrix3_ctor_ ORIG(0x0046e0c0, s32 *(__fastcall *)(u8 *))
#define Matrix3_Copy_ ORIG(0x0046e130, s32 *(__thiscall *)(u8 *, const u8 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Vec3_SetLength ORIG(0x0046dd40, s32 *(__thiscall *)(s32 *, const s32 *))
#define FixedDiv ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define ChaseCamera_Init_ ORIG(0x0045c3c0, void(__thiscall *)(u8 *, const u8 *))
u8 *__thiscall ChaseCamera_DeletingDtor(u8 *c, u8 f) {                                          /* 0045c1d0 */
  ObjRef_Clear(c + 0xc8); Camera_dtor(c); return del(c, f);
}
u8 *__thiscall ChaseCamera_ctor(u8 *c, const u8 *rec) {                                          /* 0045c200 */
  object_camera_base(c);
  U32(c, 0) = 0x0049bff0;
  Matrix3_ctor_(c + 0xe8);
  U32(c, 0) = 0x0049d220;
  for (int i = 0; i < 10; i++) U32(c, 0x118 + 4 * i) = ((const u32 *)rec)[i];
  ChaseCamera_Init_(c, c + 0x118);
  return c;
}
/* 0045c290: find the object by name; start behind it at the far range */
u8 __fastcall ChaseCamera_Activate(u8 *c) {
  VT(c, 0x24, void(__thiscall *)(u8 *, s32))(c, GLOBAL(0x004a09d8, s32));
  if (!PTR(c, 0xc8)) {
    ObjRef_Set(c + 0xc8, ObjectList_FindByName(g_Objects, (const char *)c + 0xbc));
    if (!PTR(c, 0xc8)) return 0;
  }
  Matrix3_SetIdentity(c + 0xe8);
  Matrix3_Copy_(c + 0x24, PTR(c, 0xc8) + 0x34);
  s32 r = 0x3200;
  I32(c, 0x114) = r; I32(c, 0x10c) = r * 2; I32(c, 0x110) = r * 4;
  s32 v[3] = {-I32(c, 0x30), -I32(c, 0x34), -I32(c, 0x38)}, d = I32(c, 0x110);
  u8 *o = PTR(c, 0xc8);
  I32(c, 0x18) = FM(v[0], d) + I32(o, 0x28);
  I32(c, 0x1c) = FM(v[1], d) + I32(o, 0x2c);
  I32(c, 0x20) = FM(v[2], d) + I32(o, 0x30);
  U8(c, 0x79) = 1;
  return 1;
}
void __thiscall ChaseCamera_InitFromRecord(u8 *c, const u8 *rec) {                              /* 0045c3c0 */
  crt_strncpy((char *)c + 0x70, (const char *)rec, 8);
  U8(c, 0x78) = 0;
  Camera_Reset(c);
}
/* 0045c3f0: the goal point is behind the object along its heading; the
   camera closes an eighth of the gap a frame, or is pulled to the far
   range; then looks at the object. [ ] zoom */
u8 __fastcall ChaseCamera_Update(u8 *c) {
  u8 *o = PTR(c, 0xc8);
  if (!o) return 0;
  s32 p[3] = {I32(o, 0x40), I32(o, 0x44), I32(o, 0x48)};
  Vec3_MulMatrix(p, (const s32 *)(c + 0xe8));
  s32 back = -I32(c, 0x10c);
  p[0] = FM(p[0], back); p[1] = FM(p[1], back); p[2] = FM(p[2], back);
  p[0] += I32(o, 0x28); p[1] += I32(o, 0x2c); p[2] += I32(o, 0x30);
  s32 w[3] = {p[0] - I32(c, 0x18), p[1] - I32(c, 0x1c), p[2] - I32(c, 0x20)};
  if (I32(c, 0x110) < Vec3_ApproxLength(w[0], w[1], w[2])) {
    Vec3_SetLength(w, (const s32 *)(c + 0x110));
    I32(c, 0x18) = p[0] - w[0]; I32(c, 0x1c) = p[1] - w[1]; I32(c, 0x20) = p[2] - w[2];
  } else {
    w[0] = FixedDiv(w[0], 0x800); w[1] = FixedDiv(w[1], 0x800); w[2] = FixedDiv(w[2], 0x800);
    I32(c, 0x18) += w[0]; I32(c, 0x1c) += w[1]; I32(c, 0x20) += w[2];
  }
  s32 f[3] = {I32(o, 0x28) - I32(c, 0x18), I32(o, 0x2c) - I32(c, 0x1c), I32(o, 0x30) - I32(c, 0x20)};
  Vec3_Normalize_(f);
  I32(c, 0x30) = f[0]; I32(c, 0x34) = f[1]; I32(c, 0x38) = f[2];
  Matrix3_Orthonormalize(c + 0x24);
  if (KEY(0x1b)) {
    I32(c, 0x10c) += 0x500;
    if (I32(c, 0x110) < I32(c, 0x10c)) I32(c, 0x10c) = I32(c, 0x110);
  } else if (KEY(0x1a)) {
    I32(c, 0x10c) -= 0x500;
    if (I32(c, 0x114) > I32(c, 0x10c)) I32(c, 0x10c) = I32(c, 0x114);
  }
  return 1;
}
s32 *__thiscall Fixed_DivInPlace(s32 *v, const s32 *k) { *v = FixedDiv(*v, *k); return v; }   /* 0045c640 */
s32 *__cdecl Vec3_Sub(s32 *out, const s32 *a, const s32 *b) {                                   /* 0045c660 */
  s32 t0 = a[0] - b[0], t1 = a[1] - b[1], t2 = a[2] - b[2];
  out[0] = t0; out[1] = t1; out[2] = t2;
  return out;
}
void __thiscall ChaseCamera_Reload(u8 *c, s32 unused) {                                         /* 0045c6b0 */
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  ObjectCamera_Init_(c, g_Screen, (const char *)c + 0x12e, I32(c, 0x136), I16(c, 0x13a), I32(c, 0x13c));
  Camera_SetFov(c, (s32)I16(c, 0x13a) << 8);
}

/* ---- weapon camera: rides a launched missile. +0x158 the launcher,
   +0x15c the missile's target, +0x160 phase (0 riding out from the
   launcher, 1 chasing the missile, -1 idle), +0x164 the start offset,
   +0x170 ride time, +0x174 its timer, +0x178 the offset, +0x190 / +0x194
   chase / far range as fractions of the missile's radius, +0x19c / +0x1a8
   the missile's last position and velocity, +0x1b4 linger time, +0x1b8
   its timer, +0x1bc the view to restore */
#define Vec3_MulMatrixT_ ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
#define Matrix3_FromForward ORIG(0x0046e9e0, u32(__thiscall *)(u8 *, s32 *))
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_RestoreView GLOBAL(0x004b183c, u16)
u8 *__thiscall WeaponCamera_DeletingDtor(u8 *c, u8 f) {                                         /* 0045f7a0 */
  ObjRef_Clear(c + 0x15c); ObjRef_Clear(c + 0x158); ObjRef_Clear(c + 0x11c); ObjRef_Clear(c + 0xc8);
  Camera_dtor(c);
  return del(c, f);
}
u8 *__thiscall WeaponCamera_ctor(u8 *c, const u8 *rec) {                                         /* 0045f7f0 */
  object_camera_base(c);
  U32(c, 0) = 0x0049bff0;
  I32(c, 0x11c) = 0;
  U32(c, 0) = 0x0049c020;
  I32(c, 0x158) = 0; I32(c, 0x15c) = 0;
  U32(c, 0) = 0x0049d250;
  for (int i = 0; i < 14; i++) U32(c, 0x120 + 4 * i) = ((const u32 *)rec)[i];
  ORIG(0x0045f880, void(__thiscall *)(u8 *, const u8 *))(c, c + 0x120);
  return c;
}
void __thiscall WeaponCamera_InitFromRecord(u8 *c, const u8 *rec) {                             /* 0045f880 */
  ObjectCamera_Init_(c, g_Screen, (const char *)rec + 0xa, I32(rec, 0x12), I16(rec, 0x16), I32(rec, 0x18));
  crt_strncpy((char *)c + 0x70, (const char *)rec, 8);
  U8(c, 0x78) = 0;
  I32(c, 0x164) = I32(rec, 0x1c); I32(c, 0x168) = I32(rec, 0x20); I32(c, 0x16c) = I32(rec, 0x24);
  I32(c, 0x170) = I32(rec, 0x28);
  I32(c, 0x190) = I32(rec, 0x2c);
  I32(c, 0x194) = I32(rec, 0x30);
  I32(c, 0x160) = -1;
  I32(c, 0x1b4) = I32(rec, 0x34);
}
u8 __fastcall WeaponCamera_Activate(u8 *c) {                                                     /* 0045f910 */
  ORIG(0x0042ed80, u8(__fastcall *)(u8 *))(c);
  I32(c, 0x160) = 0;
  return U8(c, 0x79);
}
static s32 radius_of(u8 *o) { return I32(PTR(VT(o, 0xc, u8 *(__fastcall *)(u8 *))(o), 0x28), 0x10); }
/* 0045f940: ride at the offset from the launcher, facing the missile; when
   the ride time is up, set the chase ranges and switch to chasing */
void __fastcall WeaponCamera_RideOut(u8 *c) {
  u8 *l = PTR(c, 0x158);
  I32(c, 0x18) = I32(l, 0x28); I32(c, 0x1c) = I32(l, 0x2c); I32(c, 0x20) = I32(l, 0x30);
  s32 v[3] = {I32(c, 0x178), I32(c, 0x17c), I32(c, 0x180)};
  Vec3_MulMatrixT_(v, l + 0x34);
  I32(c, 0x18) += v[0]; I32(c, 0x1c) += v[1]; I32(c, 0x20) += v[2];
  u8 *o = PTR(c, 0xc8);
  s32 f[3] = {I32(o, 0x28) - I32(c, 0x18), I32(o, 0x2c) - I32(c, 0x1c), I32(o, 0x30) - I32(c, 0x20)};
  if (I32(c, 0x174) > 0) {
    Matrix3_FromForward(c + 0x24, f);
    I32(c, 0x174) -= g_FrameTime;
    return;
  }
  I32(c, 0xec) = FM(radius_of(o), I32(c, 0x190)) & ~0xff;
  I32(c, 0xf0) = FM(radius_of(PTR(c, 0xc8)), I32(c, 0x194)) & ~0xff;
  I32(c, 0x160) = 1;
}
/* 0045fa80: as the chase camera, closing a quarter of the gap a frame.
   The original also normalises the line to the missile's target and drops it */
void __fastcall WeaponCamera_Chase(u8 *c) {
  u8 *o = PTR(c, 0xc8);
  if (!o || !PTR(o, 0x8c)) return;
  s32 back = -I32(c, 0xec);
  s32 p[3] = {FM(I32(o, 0x40), back), FM(I32(o, 0x44), back), FM(I32(o, 0x48), back)};
  p[0] += I32(o, 0x28); p[1] += I32(o, 0x2c); p[2] += I32(o, 0x30);
  s32 w[3] = {p[0] - I32(c, 0x18), p[1] - I32(c, 0x1c), p[2] - I32(c, 0x20)};
  if (I32(c, 0xf0) < Vec3_ApproxLength(w[0], w[1], w[2])) {
    Vec3_SetLength(w, (const s32 *)(c + 0xf0));
    I32(c, 0x18) = p[0] - w[0]; I32(c, 0x1c) = p[1] - w[1]; I32(c, 0x20) = p[2] - w[2];
  } else {
    w[0] = FixedDiv(w[0], 0x400); w[1] = FixedDiv(w[1], 0x400); w[2] = FixedDiv(w[2], 0x400);
    I32(c, 0x18) += w[0]; I32(c, 0x1c) += w[1]; I32(c, 0x20) += w[2];
  }
  o = PTR(c, 0xc8);
  s32 f[3] = {I32(o, 0x28) - I32(c, 0x18), I32(o, 0x2c) - I32(c, 0x1c), I32(o, 0x30) - I32(c, 0x20)};
  Vec3_Normalize_(f);
  u8 *t = PTR(PTR(c, 0xc8), 0x8c);
  s32 g[3] = {I32(t, 0x28) - I32(c, 0x18), I32(t, 0x2c) - I32(c, 0x1c), I32(t, 0x30) - I32(c, 0x20)};
  Vec3_Normalize_(g);
  I32(c, 0x30) = f[0]; I32(c, 0x34) = f[1]; I32(c, 0x38) = f[2];
  Matrix3_Orthonormalize(c + 0x24);
}
/* 0045fcd0: once the missile is gone, linger, then restore the view and
   finish (0) */
u8 __fastcall WeaponCamera_Update(u8 *c) {
  u8 *o = PTR(c, 0xc8);
  if (!o) {
    s32 t = I32(c, 0x1b8);
    if (t <= 0) { g_RestoreView = U16(c, 0x1bc); return 0; }
    I32(c, 0x1b8) = t - g_FrameTime;
    u8 *g = PTR(c, 0x15c);
    if (g) VT(g, 0x1c, s32(__fastcall *)(u8 *))(g);   /* class asked, the follow-up does nothing */
    return 1;
  }
  I32(c, 0x19c) = I32(o, 0x28); I32(c, 0x1a0) = I32(o, 0x2c); I32(c, 0x1a4) = I32(o, 0x30);
  I32(c, 0x1a8) = I32(o, 0x58); I32(c, 0x1ac) = I32(o, 0x5c); I32(c, 0x1b0) = I32(o, 0x60);
  u8 *tmp = PTR(o, 0x8c);
  ObjRef_Set(c + 0x15c, tmp);
  ObjRef_Clear((u8 *)&tmp);
  if (I32(c, 0x160) == 0) ORIG(0x0045f940, void(__fastcall *)(u8 *))(c);
  else if (I32(c, 0x160) == 1) ORIG(0x0045fa80, void(__fastcall *)(u8 *))(c);
  return 1;
}
u16 __fastcall WeaponCamera_GetViewId(u8 *c) { return 8; }                                    /* 0045fdc0 */
/* 0045fdd0: start on a missile: from the record's offset, or (views 4 and
   5) from where the given view stood. The launcher comes first */
void __thiscall WeaponCamera_FollowMissile(u8 *c, u8 *l, u8 *m, u8 *t, u16 view, const s32 *pos, const u8 *mat) {
  ObjRef_Set(c + 0xc8, m);
  ObjRef_Set(c + 0x158, l);
  ObjRef_Set(c + 0x15c, t);
  U16(c, 0x1bc) = view;
  if (view != 4 && view != 5) {
    I32(c, 0x178) = I32(c, 0x164); I32(c, 0x17c) = I32(c, 0x168); I32(c, 0x180) = I32(c, 0x16c);
  } else {
    I32(c, 0x18) = pos[0]; I32(c, 0x1c) = pos[1]; I32(c, 0x20) = pos[2];
    Matrix3_Copy_(c + 0x24, mat);
    u8 *L = PTR(c, 0x158);
    I32(c, 0x178) = I32(c, 0x18) - I32(L, 0x28); I32(c, 0x17c) = I32(c, 0x1c) - I32(L, 0x2c); I32(c, 0x180) = I32(c, 0x20) - I32(L, 0x30);
    I32(c, 0x174) = I32(c, 0x170);
    I32(c, 0x160) = 0;
  }
  s32 v[3] = {I32(c, 0x178), I32(c, 0x17c), I32(c, 0x180)};
  Vec3_MulMatrixT_(v, PTR(c, 0x158) + 0x34);
  u8 *L = PTR(c, 0x158);
  I32(c, 0x18) = v[0] + I32(L, 0x28); I32(c, 0x1c) = v[1] + I32(L, 0x2c); I32(c, 0x20) = v[2] + I32(L, 0x30);
  I32(c, 0x174) = I32(c, 0x170);
  I32(c, 0x160) = 0;
  I32(c, 0x1b8) = I32(c, 0x1b4);
}
void __thiscall WeaponCamera_Reload(u8 *c, s32 unused) {                                        /* 0045ff40 */
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  ObjectCamera_Init_(c, g_Screen, (const char *)c + 0x12a, I32(c, 0x132), I16(c, 0x136), I32(c, 0x138));
  Camera_SetFov(c, (s32)I16(c, 0x136) << 8);
}

/* ---- victim camera: watches a ship die. +0x114 the victim, +0x118 its
   position, +0x124 offset and +0x13c time from the record, +0x130 drift
   velocity, +0x140 time left, +0x144 / +0x148 distance and twice it, +0x14c
   its closing rate, +0x150 the view to restore */
#define g_DeathCamFixed GLOBAL(0x004a2da0, u8)
#define FixedMul_To ORIG(0x00427dd0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
u8 *__thiscall VictimCamera_DeletingDtor(u8 *c, u8 f) {                                         /* 0045ff90 */
  ObjRef_Clear(c + 0x114); ObjRef_Clear(c + 0xc8); Camera_dtor(c); return del(c, f);
}
u8 *__thiscall VictimCamera_ctor(u8 *c, const u8 *rec) {                                         /* 0045ffd0 */
  object_camera_base(c);
  U32(c, 0) = 0x0049bff0;
  I32(c, 0x114) = 0;
  U32(c, 0) = 0x0049d280;
  for (int i = 0; i < 11; i++) U32(c, 0xe8 + 4 * i) = ((const u32 *)rec)[i];
  ORIG(0x00460050, void(__thiscall *)(u8 *, const u8 *))(c, c + 0xe8);
  return c;
}
void __thiscall VictimCamera_InitFromRecord(u8 *c, const u8 *rec) {                             /* 00460050 */
  ObjectCamera_Init_(c, g_Screen, (const char *)rec + 0xa, I32(rec, 0x12), I16(rec, 0x16), I32(rec, 0x18));
  crt_strncpy((char *)c + 0x70, (const char *)rec, 8);
  U8(c, 0x78) = 0;
  I32(c, 0x13c) = I32(rec, 0x1c);
  I32(c, 0x124) = I32(rec, 0x20); I32(c, 0x128) = I32(rec, 0x24); I32(c, 0x12c) = I32(rec, 0x28);
}
static u8 victim_done(u8 *c) { g_RestoreView = U16(c, 0x150); return 0; }
/* 004600b0: the player's own death is watched from behind at a shrinking
   distance; a kill by the player from a fixed spot, turning to follow;
   others drift with the victim's last velocity */
u8 __fastcall VictimCamera_Update(u8 *c) {
  I32(c, 0x140) -= g_FrameTime;
  if (I32(c, 0x140) <= 0) return victim_done(c);
  u8 *v = PTR(c, 0x114);
  if (!v) return g_DeathCamFixed ? 1 : victim_done(c);
  I32(c, 0x118) = I32(v, 0x28); I32(c, 0x11c) = I32(v, 0x2c); I32(c, 0x120) = I32(v, 0x30);
  s32 e[3] = {I32(v, 0x28) - I32(c, 0x18), I32(v, 0x2c) - I32(c, 0x1c), I32(v, 0x30) - I32(c, 0x20)};
  s32 dx = FM(I32(c, 0x130), g_FrameTime), dy = FM(I32(c, 0x134), g_FrameTime), dz = FM(I32(c, 0x138), g_FrameTime);
  if (v == g_Player) {
    s32 s = -I32(c, 0x144), t, tx = FM(I32(c, 0x30), s);
    s32 ty = *FixedMul_To(&t, (const s32 *)(c + 0x34), &s);
    s32 tz = *FixedMul_To(&t, (const s32 *)(c + 0x38), &s);
    I32(c, 0x18) = I32(c, 0x118) + tx; I32(c, 0x1c) = I32(c, 0x11c) + ty; I32(c, 0x20) = I32(c, 0x120) + tz;
  } else if (PTR(v, 0x74) == g_Player) {
    Vec3_Normalize_(e);
    I32(c, 0x30) = e[0]; I32(c, 0x34) = e[1]; I32(c, 0x38) = e[2];
    Matrix3_Orthonormalize(c + 0x24);
  } else {
    I32(c, 0x18) += dx; I32(c, 0x1c) += dy; I32(c, 0x20) += dz;
  }
  I32(c, 0x144) -= FM(I32(c, 0x14c), g_FrameTime);
  return 1;
}
u16 __fastcall VictimCamera_GetViewId(u8 *c) { return 7; }                                    /* 004602e0 */
void __fastcall VictimCamera_Deactivate(u8 *c) {                                                 /* 004602f0 */
  ORIG(0x0048d1a0, void(__fastcall *)(u8 *))(c);
  ObjRef_Clear(c + 0x114);
}
/* 00460310: start on a death. The player's own (or a ship the player
   killed): from the victim's frame, close behind it (or above it when the
   fixed death camera is set). Another kill: from the killer's side at
   twice the victim's radius (x4 when small); the killer's speed is
   measured and dropped */
void __thiscall VictimCamera_SetVictim(u8 *c, u8 *v, u8 *k, u16 view) {
  if (v != g_Player && PTR(v, 0x74) != g_Player) {
    if (!k || !v || !PTR(k, 0x74)) return;
    ObjRef_Set(c + 0xc8, PTR(k, 0x74));
    ObjRef_Set(c + 0x114, v);
    u8 *o = PTR(c, 0x114);
    I32(c, 0x118) = I32(o, 0x28); I32(c, 0x11c) = I32(o, 0x2c); I32(c, 0x120) = I32(o, 0x30);
    I32(c, 0x130) = I32(v, 0x58); I32(c, 0x134) = I32(v, 0x5c); I32(c, 0x138) = I32(v, 0x60);
    I32(c, 0x140) = I32(c, 0x13c);
    s32 r = radius_of(o);
    I32(c, 0x144) = r;
    if (r < 0xfa00) { r <<= 2; I32(c, 0x144) = r; }
    I32(c, 0x148) = r * 2;
    I32(c, 0x14c) = FixedDiv(r * 2 - r, I32(c, 0x13c));
    Vec3_ApproxLength(I32(k, 0x58), I32(k, 0x5c), I32(k, 0x60));
    s32 d = I32(c, 0x148);
    s32 f[3] = {FM(I32(c, 0x30), d), FM(I32(c, 0x34), d), FM(I32(c, 0x38), d)};
    o = PTR(c, 0x114);
    I32(c, 0x18) = I32(o, 0x28) - f[0]; I32(c, 0x1c) = I32(o, 0x2c) - f[1]; I32(c, 0x20) = I32(o, 0x30) - f[2];
    I32(c, 0x140) *= 2;
    U16(c, 0x150) = view;
    I32(c, 0x14c) = 0;
    return;
  }
  ObjRef_Set(c + 0xc8, v);
  ObjRef_Set(c + 0x114, v);
  u8 *o = PTR(c, 0x114);
  I32(c, 0x118) = I32(o, 0x28); I32(c, 0x11c) = I32(o, 0x2c); I32(c, 0x120) = I32(o, 0x30);
  I32(c, 0x130) = I32(v, 0x58); I32(c, 0x134) = I32(v, 0x5c); I32(c, 0x138) = I32(v, 0x60);
  Matrix3_Copy_(c + 0x24, o + 0x34);
  I32(c, 0x140) = 0x800;
  s32 r = FM(radius_of(PTR(c, 0x114)), 0x800);
  I32(c, 0x144) = r;
  if (v == g_Player) {
    r *= 3; I32(c, 0x144) = r;
    if (r < 0xfa00) { r <<= 2; I32(c, 0x144) = r; }
  }
  I32(c, 0x148) = r * 2;
  I32(c, 0x14c) = FixedDiv(r * 2 - r, I32(c, 0x13c)) / 3;
  o = PTR(c, 0x114);
  I32(c, 0x18) = I32(o, 0x28); I32(c, 0x1c) = I32(o, 0x2c); I32(c, 0x20) = I32(o, 0x30);
  s32 d = I32(c, 0x148), f[3];
  if (g_DeathCamFixed) { f[0] = FM(I32(c, 0x3c), d); f[1] = FM(I32(c, 0x40), d); f[2] = FM(I32(c, 0x44), d); }
  else { d = -d; f[0] = FM(I32(c, 0x30), d); f[1] = FM(I32(c, 0x34), d); f[2] = FM(I32(c, 0x38), d); }
  I32(c, 0x18) += f[0]; I32(c, 0x1c) += f[1]; I32(c, 0x20) += f[2];
  o = PTR(c, 0x114);
  s32 e[3] = {I32(o, 0x28) - I32(c, 0x18), I32(o, 0x2c) - I32(c, 0x1c), I32(o, 0x30) - I32(c, 0x20)};
  Vec3_Normalize_(e);
  I32(c, 0x30) = e[0]; I32(c, 0x34) = e[1]; I32(c, 0x38) = e[2];
  Matrix3_Orthonormalize(c + 0x24);
  U16(c, 0x150) = view;
  I32(c, 0x140) *= 2;
}
void __thiscall VictimCamera_Reload(u8 *c, s32 unused) {                                        /* 00460720 */
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  ObjectCamera_Init_(c, g_Screen, (const char *)c + 0xf2, I32(c, 0xfa), I16(c, 0xfe), I32(c, 0x100));
  Camera_SetFov(c, (s32)I16(c, 0xfe) << 8);
}

/* ---- VDU camera: a camera drawing into its own buffer (+0xbc, +0xc0
   wide, +0xc4 high) for a cockpit display */
#define Mem_Alloc_ ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free_ ORIG(0x00480c92, void(__cdecl *)(void *))
#define Camera_ApplyViewport ORIG(0x0048d090, u32(__fastcall *)(u8 *))
#define Camera_ComputeProjection ORIG(0x0048d1f0, s32(__fastcall *)(u8 *))
#define Camera_Init4 ORIG(0x0048d160, void(__thiscall *)(u8 *, u8 *, s32, s32, s32))
#define VduCamera_dtor_ ORIG(0x0045a260, void(__fastcall *)(u8 *))
#define VduCamera_FreeBuffer_ ORIG(0x0045a2d0, void(__fastcall *)(u8 *))
#define VduCamera_SetAspect_ ORIG(0x0045a2f0, s32(__thiscall *)(u8 *, s32))
u8 *__fastcall VduCamera_ctor(u8 *c) {                                                           /* 0045a1f0 */
  View_Init(c + 4);
  I32(c, 0x70) = 0; I32(c, 0x74) = 0; U8(c, 0x78) = 0;
  U32(c, 0) = 0x0049bf98;
  Camera_Reset(c);
  U32(c, 0) = 0x0049d188;
  I32(c, 0xbc) = 0; I32(c, 0xc4) = 0; I32(c, 0xc0) = 0;
  return c;
}
u8 *__thiscall VduCamera_DeletingDtor(u8 *c, u8 f) { VduCamera_dtor_(c); return del(c, f); }   /* 0045a240 */
void __fastcall VduCamera_dtor(u8 *c) {                                                          /* 0045a260 */
  U32(c, 0) = 0x0049d188;
  VduCamera_FreeBuffer_(c);
  Camera_dtor(c);
}
void __thiscall VduCamera_AllocBuffer(u8 *c, s32 w, s32 h, u8 want) {                           /* 0045a280 */
  if (want && !PTR(c, 0xbc)) {
    PTR(c, 0xbc) = Mem_Alloc_((u32)(h * w));
    I32(c, 0xc0) = w; I32(c, 0xc4) = h;
  }
}
void __fastcall VduCamera_FreeBuffer(u8 *c) { Mem_Free_(PTR(c, 0xbc)); PTR(c, 0xbc) = 0; }      /* 0045a2d0 */
/* 0045a2f0: square pixels; a field of view of 0 or less means 1.0 */
s32 __thiscall VduCamera_SetAspect(u8 *c, s32 fov) {
  Camera_ApplyViewport(c);
  GLOBAL(0x004b3980, s32) = 0x100;
  if (fov <= 0) fov = 0x100;
  I32(c, 0x4c) = fov;
  return Camera_ComputeProjection(c);
}
void __thiscall VduCamera_Reinit(u8 *c, s32 unused) {                                           /* 0045a330 */
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  Camera_Init4(c, g_Screen, I32(c, 0xb0), I16(c, 0xb4), I32(c, 0xb6));
  VduCamera_SetAspect_(c, (s32)I16(c, 0xb4) << 8);
}
void __fastcall VduCamera_Render(u8 *c) {                                                        /* 0045a380 */
  if (!I32(c, 0x7c)) return;
  View_Setup((u8 *)0x004b3548, c);
  VT(c, 0x18, void(__fastcall *)(u8 *))(c);
  RasterArena_Reset();
  RenderList_Clear(g_RenderList);
  ObjList_DrawAll(g_Objects);
  RenderList_Draw(g_RenderList);
}
u8 *__thiscall CameraManager_DeletingDtor2(u8 *m, u8 f) {                                       /* 0045a400 */
  ORIG(0x0048ce60, void(__fastcall *)(u8 *))(m);
  return del(m, f);
}
void __thiscall CameraManager_ActivateCurrent(u8 *m, s32 unused) {                              /* 0045a460 */
  u8 *c = PTR(m, 0x14);
  if (c) VT(c, 0xc, void(__fastcall *)(u8 *))(c);
}

const Hook camviews_hooks[] = {
  {0x0042e830, (void *)Camera_Update, "Camera_Update"}, {0x0042e840, (void *)Camera_GetViewId, "Camera_GetViewId"},
  {0x0042e860, (void *)Camera_UpdateHorizon, "FUN_0042e860"}, {0x0042ecc0, (void *)Camera_InitFromRecord, "Camera_InitFromRecord"},
  {0x0042ecf0, (void *)Camera_ApplyRecord, "Camera_ApplyRecord"}, {0x0042ed70, (void *)Camera_Deactivate, "Camera_Deactivate"},
  {0x0042ed80, (void *)Camera_Activate, "Camera_Activate"}, {0x0042eda0, (void *)Camera_Reload, "Camera_Reload"},
  {0x00425830, (void *)CameraBase_DeletingDtor, "CameraBase_DeletingDtor"}, {0x00425850, (void *)Camera_DeletingDtor, "Camera_DeletingDtor"},
  {0x0045c020, (void *)ObjectCamera_Init, "ObjectCamera_Init"}, {0x0045c070, (void *)TargetCamera_ctor, "TargetCamera_ctor"},
  {0x0045c0e0, (void *)TargetCamera_InitFromRecord, "TargetCamera_InitFromRecord"}, {0x0045c110, (void *)TargetCamera_GetTarget, "TargetCamera_GetTarget"},
  {0x0045c120, (void *)TargetCamera_Update, "TargetCamera_Update"}, {0x0045c180, (void *)TargetCamera_Reload, "TargetCamera_Reload"},
  {0x00425ff0, (void *)TargetCamera_DeletingDtor, "TargetCamera_DeletingDtor"},
  {0x004257a0, (void *)CockpitCamera_dtor, "CockpitCamera_dtor"}, {0x00425810, (void *)CockpitCamera_DeletingDtor, "CockpitCamera_DeletingDtor"},
  {0x00425870, (void *)CockpitCamera_ctor, "CockpitCamera_ctor"}, {0x004258f0, (void *)CockpitCamera_Init, "CockpitCamera_Init"},
  {0x004259c0, (void *)CockpitCamera_Update, "CockpitCamera_Update"}, {0x00425ae0, (void *)CockpitCamera_Reload, "CockpitCamera_Reload"},
  {0x00425b40, (void *)CockpitCamera_SetViewport, "CockpitCamera_SetViewport"}, {0x00425bf0, (void *)CockpitCamera_Render, "CockpitCamera_Render"},
  {0x00425fe0, (void *)CockpitCamera_GetViewId, "CockpitCamera_GetViewId"},
  {0x00426060, (void *)RotateCamera_ctor, "RotateCamera_ctor"}, {0x004260e0, (void *)RotateCamera_Init, "RotateCamera_Init"},
  {0x00426130, (void *)RotateCamera_SetTarget, "RotateCamera_SetTarget"}, {0x004262a0, (void *)RotateCamera_Frame, "FUN_004262a0"},
  {0x00426400, (void *)RotateCamera_Activate, "RotateCamera_Activate"}, {0x004264f0, (void *)RotateCamera_Update, "RotateCamera_Update"},
  {0x00426850, (void *)Name8_Copy, "Name8_Copy"}, {0x00426870, (void *)RotateCamera_Reload, "RotateCamera_Reload"},
  {0x00426020, (void *)RotateCamera_DeletingDtor, "RotateCamera_DeletingDtor"},
  {0x00430670, (void *)TrackCamera_DeletingDtor, "TrackCamera_DeletingDtor"}, {0x004306b0, (void *)TrackCamera_ctor, "TrackCamera_ctor"},
  {0x00430730, (void *)TrackCamera_Init, "TrackCamera_Init"}, {0x00430780, (void *)TrackCamera_SetTarget, "TrackCamera_SetTarget"},
  {0x004308e0, (void *)TrackCamera_Frame, "FUN_004308e0"}, {0x00430ac0, (void *)TrackCamera_Activate, "TrackCamera_Activate"},
  {0x00430bc0, (void *)TrackCamera_Update, "TrackCamera_Update"}, {0x00430e70, (void *)TrackCamera_Reload, "TrackCamera_Reload"},
  {0x004303a0, (void *)NavMapCamera_CreateViews, "NavMapCamera_CreateViews"}, {0x00430410, (void *)NavMapCamera_Update, "NavMapCamera_Update"},
  {0x00430460, (void *)NavMapCamera_HandleInput, "NavMapCamera_HandleInput"}, {0x0045b460, (void *)NavMapCamera_DeletingDtor, "NavMapCamera_DeletingDtor"},
  {0x0045c1d0, (void *)ChaseCamera_DeletingDtor, "ChaseCamera_DeletingDtor"}, {0x0045c200, (void *)ChaseCamera_ctor, "ChaseCamera_ctor"},
  {0x0045c290, (void *)ChaseCamera_Activate, "ChaseCamera_Activate"}, {0x0045c3c0, (void *)ChaseCamera_InitFromRecord, "ChaseCamera_InitFromRecord"},
  {0x0045c3f0, (void *)ChaseCamera_Update, "ChaseCamera_Update"}, {0x0045c640, (void *)Fixed_DivInPlace, "Fixed_DivInPlace"},
  {0x0045c660, (void *)Vec3_Sub, "Vec3_Sub"}, {0x0045c6b0, (void *)ChaseCamera_Reload, "ChaseCamera_Reload"},
  {0x0045f7a0, (void *)WeaponCamera_DeletingDtor, "WeaponCamera_DeletingDtor"}, {0x0045f7f0, (void *)WeaponCamera_ctor, "WeaponCamera_ctor"},
  {0x0045f880, (void *)WeaponCamera_InitFromRecord, "WeaponCamera_InitFromRecord"}, {0x0045f910, (void *)WeaponCamera_Activate, "WeaponCamera_Activate"},
  {0x0045f940, (void *)WeaponCamera_RideOut, "FUN_0045f940"}, {0x0045fa80, (void *)WeaponCamera_Chase, "FUN_0045fa80"},
  {0x0045fcd0, (void *)WeaponCamera_Update, "WeaponCamera_Update"}, {0x0045fdc0, (void *)WeaponCamera_GetViewId, "WeaponCamera_GetViewId"},
  {0x0045fdd0, (void *)WeaponCamera_FollowMissile, "WeaponCamera_FollowMissile"}, {0x0045ff40, (void *)WeaponCamera_Reload, "WeaponCamera_Reload"},
  {0x0045ff90, (void *)VictimCamera_DeletingDtor, "VictimCamera_DeletingDtor"}, {0x0045ffd0, (void *)VictimCamera_ctor, "VictimCamera_ctor"},
  {0x00460050, (void *)VictimCamera_InitFromRecord, "VictimCamera_InitFromRecord"}, {0x004600b0, (void *)VictimCamera_Update, "VictimCamera_Update"},
  {0x004602e0, (void *)VictimCamera_GetViewId, "VictimCamera_GetViewId"}, {0x004602f0, (void *)VictimCamera_Deactivate, "VictimCamera_Deactivate"},
  {0x00460310, (void *)VictimCamera_SetVictim, "VictimCamera_SetVictim"}, {0x00460720, (void *)VictimCamera_Reload, "VictimCamera_Reload"},
  {0x0045a1f0, (void *)VduCamera_ctor, "VduCamera_ctor"}, {0x0045a240, (void *)VduCamera_DeletingDtor, "VduCamera_DeletingDtor"},
  {0x0045a260, (void *)VduCamera_dtor, "VduCamera_dtor"}, {0x0045a280, (void *)VduCamera_AllocBuffer, "VduCamera_AllocBuffer"},
  {0x0045a2d0, (void *)VduCamera_FreeBuffer, "VduCamera_FreeBuffer"}, {0x0045a2f0, (void *)VduCamera_SetAspect, "VduCamera_SetAspect"},
  {0x0045a330, (void *)VduCamera_Reinit, "VduCamera_Reinit"}, {0x0045a380, (void *)VduCamera_Render, "VduCamera_Render"},
  {0x0045a400, (void *)CameraManager_DeletingDtor2, "FUN_0045a400"}, {0x0045a460, (void *)CameraManager_ActivateCurrent, "CameraManager_ActivateCurrent"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: both sides on the same objects (restored between runs),
   every callee traced */
#include "trace.h"
static u8 g_cv_cam[0x1c0], g_cv_rec[0x40], g_cv_scr[0x20], g_cv_tgt[0x10], g_cv_obj[0xa0], g_cv_ctl[0x90], g_cv_mdl[0x40],
  g_cv_eye[0x40], g_cv_sh[0x40], g_cv_ck[2][0x30], g_cv_heap[2][0xc0], g_cv_half[8], g_cv_ovl[8], g_cv_found[0xa0],
  g_cv_objs[4][0xe0], g_cv_otype[0x30], g_cv_oappr[0x20], g_cv_octl[0x70];
static void *g_cv_objvt[8];
static u8 g_cv_alive[4], g_cv_cls[4];
static void *g_cv_camvt[12], *g_cv_surfvt[0x24];
static u8 *const g_cvmem[] = {g_cv_cam, g_cv_rec, g_cv_scr, g_cv_tgt, g_cv_obj, g_cv_ctl, g_cv_mdl, g_cv_eye, g_cv_sh, g_cv_ck[0], g_cv_ck[1],
  g_cv_heap[0], g_cv_heap[1], g_cv_found, g_cv_objs[0], g_cv_objs[1], g_cv_objs[2], g_cv_objs[3], g_cv_otype, g_cv_oappr, g_cv_octl};
static const u32 g_cvlen[] = {0x1c0, 0x40, 0x20, 0x10, 0xa0, 0x90, 0x40, 0x40, 0x40, 0x30, 0x30, 0xc0, 0xc0, 0xa0, 0xe0, 0xe0, 0xe0, 0xe0, 0x30, 0x20, 0x70};
enum { NCVM = sizeof g_cvlen / sizeof g_cvlen[0] };
static const u32 g_cvglob[] = {0x49f97c, 0x49f980, 0x49f9bc, 0x49f9b8, 0x4a26f8, 0x49f990, 0x4a3298, 0x4a329c, 0x49f6f8, 0x49f98c,
  0x4a32ac, 0x4a5a48, 0x4ab628, 0x4ab62c, 0x4ab630, 0x4ab634, 0x4ab638, 0x4ab63c, 0x4ab640, 0x4ab644, 0x4ab648, 0x4ab64c, 0x4ab650,
  0x4ab654, 0x4ab658, 0x4ab65c, 0x4ab660, 0x4ab664, 0x4a2d1c, 0x4b3550, 0x4b3554, 0x4b3558, 0x4ab120, 0x4ab22c, 0x4a09d8, 0x4aabc8,
  0x4aabcc, 0x4aabd0, 0x4a4c50, 0x4a2d24, 0x4a2d28, 0x4a2d2c, 0x4a2d38, 0x4a2d3c, 0x4a2d48, 0x4a2d4c,
  0x4b2198, 0x4b21c8, 0x4b21cc, 0x4b21d0, 0x4b2334, 0x4b24d0, 0x4b2330, 0x4a9b80, 0x49f6ec, 0x4ab3c0, 0x4a2708, 0x4b0bb8, 0x4b183c, 0x4ab280, 0x4a2da0};
enum { NCVG = sizeof g_cvglob / sizeof g_cvglob[0] };
static u32 g_cv_tick, g_cv_heapn, g_cv_blt, g_cv_ovlret, g_cv_found_on;
static s32 cv_timer(u32 ecx, const u32 *a) { extern u32 g_trace_edx; g_trace_edx = g_cv_tick * 3; return (s32)(g_cv_tick++ * 0x10003); }
static u32 g_cv_fail;
static s32 cv_new(u32 ecx, const u32 *a) { u32 k = g_cv_heapn++; return g_cv_fail >> k & 1 ? 0 : (s32)g_cv_heap[k & 1]; }
static s32 cv_ret_ecx(u32 ecx, const u32 *a) { return (s32)ecx; }
static s32 cv_refset(u32 ecx, const u32 *a) { *(u32 *)ecx = a[0]; return (s32)ecx; }
static s32 cv_caminit(u32 ecx, const u32 *a) {   /* only the fov's low half is used: the original passes stale high bits */
  if (g_trace_n - 1 < TRACE_LOG) g_trace_log[g_trace_n - 1].a[2] &= 0xffff;
  return 0x48;
}
static s32 cv_find(u32 ecx, const u32 *a) { return g_cv_found_on ? (s32)g_cv_found : 0; }
static s32 cv_muldiv(u32 ecx, const u32 *a) {
  s64 n = (s64)(s32)a[0] * (s32)a[1];
  s32 d = (s32)a[2], q;
  if (!d) return 0x7fffffff;
  s64 ad = d < 0 ? -(s64)d : d, an = n < 0 ? -n : n;
  if (an >= ad << 31) return 0x7fffffff;   /* the quotient would not fit (the original faults) */
  __asm__("idivl %3" : "=a"(q) : "a"((u32)n), "d"((u32)(n >> 32)), "r"(d));
  return q;
}
static s32 cv_lock(u32 ecx, const u32 *a) { ((u32 *)a[2])[9] = 0x5eed0000 + ((u32 *)a[2])[0]; return 0; }
static u32 g_cv_seen;
static s32 cv_blt(u32 ecx, const u32 *a) { const u32 *fx = (const u32 *)a[5]; for (int i = 0; i < 0x19; i++) g_cv_seen = g_cv_seen * 31 + fx[i]; return (s32)g_cv_blt; }
static s32 cv_ovlbegin(u32 ecx, const u32 *a) { return (s32)g_cv_ovlret; }
static s32 cv_seen(u32 ecx, const u32 *a) { g_cv_seen = g_cv_seen * 31 + GLOBAL(0x49f6f8, u8) + I32(g_DrawTarget, 0) * 7 + I32(g_DrawTarget, 4) * 3 + I32(g_DrawTarget, 8); return 0; }
static int cv_idx(u32 o) { for (int i = 0; i < 4; i++) if (o == (u32)g_cv_objs[i]) return i; return 0; }
static s32 cv_alive(u32 ecx, const u32 *a) { return g_cv_alive[cv_idx(ecx)] ? (s32)g_cv_otype : 0; }   /* the type, or none */
static s32 cv_cls(u32 ecx, const u32 *a) { return g_cv_cls[cv_idx(ecx)]; }
static s32 cv_next(u32 ecx, const u32 *a) {   /* the object list in array order (the bucket links are not followed here) */
  u8 *cur = *(u8 *P32 *)a[0];
  if (!cur) return (s32)g_cv_objs[0];
  int i = cv_idx((u32)cur);
  return i < 3 ? (s32)g_cv_objs[i + 1] : 0;
}
static s32 cvr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static int t_camviews(void) {
  static TraceDef defs[] = {
    {0x491080, 1, 0, 1, 0, 0, cv_new}, {0x490810, 1, 0, 1}, {0x486e00, 0, 1, 0}, {0x486e80, 1, 1, 0, 0, 0, cv_seen},
    {0x48cb40, 1, 1, 0, 0, 0, cv_refset}, {0x48cb20, 0, 1, 0}, {0x4869d0, 1, 1, 0, 0, 0, cv_find}, {0x48d160, 4, 1, 0, 0, 0, cv_caminit},
    {0x48d0a0, 1, 1, 0, 0x4c}, {0x48d120, 0, 1, 0, 0x4c}, {0x48d1b0, 0, 1, 0}, {0x419a10, 2, 1, 0, 0, 0, cv_ret_ecx},
    {0x419a40, 0, 1, 0}, {0x41b160, 0, 1, 0, 0, 0, cv_seen}, {0x41f520, 0, 0, 1, 0, 0, cv_timer}, {0x431390, 2, 0, 1},
    {0x404a70, 0, 0, 1, 0, 0, cv_ovlbegin}, {0x404b20, 0, 0, 1, 0, 0, cv_seen}, {0x470110, 0, 0, 1}, {0x470050, 0, 1, 0},
    {0x46ff80, 0, 1, 0}, {0x46fed0, 0, 1, 0, 0, 0, cv_seen}, {0x486af0, 0, 1, 0}, {0x459500, 0, 1, 0}, {0x420fe0, 0, 0, 1},
    {0x420ae0, 0, 0, 1}, {0x4702b0, 2, 0, 1}, {0x46eade, 3, 0, 1, 0, 0, cv_muldiv},
    {0, 0, 1, 0},             /* 28: camera vt +0x10 / +0x14 / +0x18 */
    {0, 1, 1, 0},             /* 29: camera vt +0x24 (one argument) */
    {0, 5, 0, 0, 0, 0, cv_lock}, {0, 2, 0, 0}, /* 30 Lock, 31 Unlock (stdcall, this on the stack) */
  };
  static TraceDef defs2[] = {{0, 6, 0, 0, 0, 0, cv_blt}, {0, 5, 0, 1, 0, 0, cv_seen}, {0, 0, 0, 1},   /* Blt, Present, video hook */
    {0, 0, 1, 0, 0, 0, cv_alive}, {0, 0, 1, 0, 0, 0, cv_cls}, {0x486a40, 1, 1, 0, 0, 0, cv_next},
    {0x444fc0, 1, 1, 0, 0, 0, cv_ret_ecx}, {0x445060, 1, 1, 0, 0x5a5a5a01}, {0x445050, 0, 1, 0},   /* map views */
    {0x480b0b, 1, 0, 1, 0, 0, cv_new}, {0x480c92, 1, 0, 1}, {0x48ce60, 0, 1, 0},   /* Mem_Alloc / Mem_Free, CameraManager_dtor */
    {0x48d1f0, 0, 1, 0, 0x4c},   /* Camera_ComputeProjection (tested with the camera core) */
    {0, 0, 1, 0}};   /* 45: camera vt +0xc, apart from the others */   /* object vt +0xc / +0x1c, ObjectList_Next */
  static u8 save[NCVM][0x1c0];
  u32 gsave[NCVG], gin[NCVG], gout[2][NCVG];
  static u8 mout[2][NCVM][0x1c0];
  static TraceDef all[sizeof defs / sizeof defs[0] + sizeof defs2 / sizeof defs2[0]];
  enum { ND = sizeof all / sizeof all[0] };
  for (u32 i = 0; i < ND; i++) all[i] = i < sizeof defs / sizeof defs[0] ? defs[i] : defs2[i - sizeof defs / sizeof defs[0]];
  for (u32 k = 0; k < NCVG; k++) gsave[k] = GLOBAL(g_cvglob[k], u32);
  int bad = 0;
  enum { NH = sizeof camviews_hooks / sizeof camviews_hooks[0] - 1 };
  for (int it = 0; it < 16000; it++) {
    const Hook *hk = &camviews_hooks[it % NH];
    u32 x = hk->addr;
    for (u32 m = 0; m < NCVM; m++) rng_fill(g_cvmem[m], g_cvlen[m]);
    for (int i = 0; i < 12; i++) g_cv_camvt[i] = g_trace_thunks[28];
    g_cv_camvt[9] = g_trace_thunks[29]; g_cv_camvt[0] = g_trace_thunks[29];   /* vt[0] takes one argument */
    g_cv_camvt[3] = g_trace_thunks[45];
    for (int i = 0; i < 0x24; i++) g_cv_surfvt[i] = g_trace_thunks[31];
    g_cv_surfvt[0x64 / 4] = g_trace_thunks[30]; g_cv_surfvt[0x80 / 4] = g_trace_thunks[31]; g_cv_surfvt[0x14 / 4] = g_trace_thunks[32];
    PTR(g_cv_half, 0) = (u8 *)g_cv_surfvt; PTR(g_cv_ovl, 0) = (u8 *)g_cv_surfvt;
    u8 *c = g_cv_cam;
    PTR(c, 0) = (u8 *)g_cv_camvt;
    /* the camera's matrix and the horizon inputs */
    for (int i = 0; i < 9; i++) I32(c, 0x24 + 4 * i) = cvr(-0x100, 0x100);
    { static const s32 up[6] = {-0xe7, -0xe6, 0xe6, 0xe7, 0, 0x40}; I32(c, 0x38) = cvr(0, 2) ? cvr(-0x200, 0x200) : up[cvr(0, 5)]; }
    I32(c, 0x10) = cvr(0x100, 0x20000); I32(c, 0x14) = cvr(0x100, 0x20000);
    for (int i = 0; i < 3; i++) I32(c, 0x18 + 4 * i) = cvr(-0x10000, 0x10000);
    I32(c, 0x7c) = cvr(0, 5) ? (s32)g_cv_scr : 0;
    PTR(c, 0xc8) = cvr(0, 3) ? g_cv_obj : 0;
    PTR(c, 0x108) = cvr(0, 4) ? g_cv_ck[0] : 0;
    PTR(c, 0x10c) = cvr(0, 4) ? g_cv_ck[1] : 0;
    if (x == 0x004259c0 || x == 0x00425b40 || x == 0x00425bf0) { PTR(c, 0x108) = g_cv_ck[0]; PTR(c, 0x10c) = g_cv_ck[1]; }   /* taken for granted */
    I32(g_cv_ck[0], 0x20) = cvr(0, 3); I32(g_cv_ck[1], 0x20) = cvr(0, 5);
    PTR(g_cv_obj, 0x9c) = g_cv_ctl; PTR(g_cv_found, 0x9c) = g_cv_ctl;
    PTR(g_cv_ctl, 0x88) = cvr(0, 2) ? g_cv_sh : 0;
    PTR(g_cv_sh, 0) = g_cv_found;
    PTR(g_cv_ctl, 8) = g_cv_mdl;
    PTR(g_cv_mdl, 0x3c) = g_cv_eye;
    I16(g_cv_rec, 0x16) = (s16)cvr(-0x400, 0x400); I16(g_cv_rec, 0x18) = (s16)cvr(-0x400, 0x400); I16(g_cv_rec, 0x1a) = (s16)cvr(-0x400, 0x400);
    for (int i = 0; i < 8; i++) g_cv_rec[i] = (u8)('A' + cvr(0, 25));
    for (int i = 0; i < 8; i++) U8(c, 0xbc + i) = (u8)('a' + cvr(0, 25));
    U8(c, 0xc4) = 0;
    for (u32 k = 0; k < NCVG; k++) gin[k] = rng_scrub(rng_next());
    gin[0] = (u32)g_cv_scr; gin[1] = (u32)g_cv_tgt; gin[2] = (u32)g_trace_thunks[33]; gin[3] = (u32)g_trace_thunks[34];
    gin[4] &= 0xff; gin[5] &= 1; gin[6] = cvr(0, 1) ? (u32)g_cv_ovl : 0; gin[7] = (u32)g_cv_half; gin[8] = (u32)(cvr(0, 1) ? cvr(1, 2) : 0);
    gin[9] &= 1; gin[10] = (u32)cvr(0x100, 0x400); gin[32] = (u32)cvr(-0x10000, 0x10000); gin[33] = (u32)cvr(0x100, 0x10000);
    gin[38] = (u32)(cvr(0, 1) ? 0 : cvr(-90, 90));
    for (int k = 40; k < 46; k++) gin[k] = (u32)cvr(0, 0x280);
    for (int k = 46; k < 50; k++) gin[k] = (rng_next() & 0x01010101u) & (cvr(0, 1) ? 0x01010101u : 0);   /* key bytes */
    gin[50] &= 0xff; gin[51] = (u32)cvr(-40, 40); gin[52] = (u32)cvr(-40, 40); gin[53] = cvr(0, 2) ? (cvr(0, 1) ? 0x40 : 0x44) : (u32)cvr(0, 0x60);
    gin[54] = (u32)(cvr(0, 3) == 0); gin[55] = cvr(0, 2) ? (u32)g_cv_objs[cvr(0, 3)] : 0x1234; gin[56] = cvr(0, 1) ? 0x1000 : 0; gin[57] = cvr(0, 1) ? 10000 : (u32)cvr(0, 3) * 0x9000; gin[59] = (u32)cvr(1, 0x80); gin[60] &= 0x01010101u * (u32)cvr(0, 1);
    /* the object list: the last object always acceptable (the original loops for ever otherwise) */
    for (int i = 0; i < 8; i++) g_cv_objvt[i] = 0;
    g_cv_objvt[3] = g_trace_thunks[35]; g_cv_objvt[7] = g_trace_thunks[36];
    PTR(g_cv_otype, 0x28) = g_cv_oappr;
    I32(g_cv_oappr, 0x10) = cvr(0, 2) ? cvr(0x1000, 0x200000) : (cvr(0, 1) ? 0x138800 : 0x1387ff);
    for (int i = 0; i < 4; i++) {
      u8 *o = g_cv_objs[i];
      PTR(o, 0) = (u8 *)g_cv_objvt;
      PTR(o, 0x10) = i < 3 && cvr(0, 2) == 0 ? g_cv_objs[i + 1] : 0;
      PTR(o, 0x24) = g_cv_otype; PTR(o, 0x9c) = g_cv_octl; U32(o, 0xd0) = cvr(0, 3) ? rng_next() : NO_TRACK;
      for (int k = 0; k < 3; k++) I32(o, 0x40 + 4 * k) = cvr(-0x100, 0x100);
      for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) = cvr(-0x100000, 0x100000);
      U8(o, 0x1c) = (u8)(cvr(0, 1) ? 0x5e | (rng_next() & 0x80) : rng_next());
      U8(o, 0xc5) = (u8)cvr(0, 1);
      g_cv_alive[i] = (u8)cvr(0, 2) != 0; g_cv_cls[i] = (u8)(cvr(0, 1) ? 0x28 : 0x1e);
      if (cvr(0, 4) == 0) { const char *nm = (const char *)(cvr(0, 1) ? 0x004a0988 : 0x004a0990); for (int k = 0; k < 8; k++) U8(o, 4 + k) = (u8)nm[k]; if (cvr(0, 1)) U8(o, 4 + cvr(4, 7)) ^= 1; }
    }
    PTR(g_cv_octl, 0x68) = cvr(0, 2) ? g_cv_objs[cvr(0, 3)] : 0; U32(g_cv_objs[3], 0xd0) = 0;
    g_cv_alive[3] = 1; g_cv_cls[3] = 0x28; U8(g_cv_objs[3], 0xc5) = 0; U8(g_cv_objs[3], 0x1c) = 0xde;
    if (x >= 0x004303a0 && x < 0x0045b500) {   /* the map camera's views and range */
      PTR(c, 0xe8) = cvr(0, 2) ? g_cv_objs[1] : 0; PTR(c, 0xec) = cvr(0, 3) ? g_cv_objs[2] : 0;
      if (x == 0x00430460) PTR(c, 0xec) = g_cv_objs[2];
      I32(c, 0x104) = cvr(0, 1) ? cvr(0x1f0, 0x1f8 + 0x1f4) : cvr(0, 0x3000);
      if (cvr(0, 3) == 0) I32(c, 0x104) = cvr(0, 1) ? 0x3e8 : 10000 - 0x1f4;
      I32(c, 0xf8) = cvr(0, 2) ? cvr(-0x100, 0x16900) : (cvr(0, 1) ? 0x16800 : 0x16801); I32(c, 0xfc) = cvr(-0x100, 0x16900);
    }
    if (x >= 0x0045f7a0 && x < 0x0045ff90) {   /* the weapon camera's state */
      PTR(c, 0x158) = g_cv_objs[cvr(0, 3)]; PTR(c, 0x15c) = cvr(0, 2) ? g_cv_objs[cvr(0, 3)] : 0;
      PTR(c, 0xc8) = cvr(0, 3) || x == 0x0045f940 ? g_cv_objs[cvr(0, 3)] : 0;   /* the ride-out is only reached with a missile */
      for (int i = 0; i < 4; i++) { PTR(g_cv_objs[i], 0x8c) = cvr(0, 3) ? g_cv_objs[cvr(0, 3)] : 0; g_cv_alive[i] = 1; }   /* missiles always have a type */
      I32(c, 0x160) = cvr(-1, 2); I32(c, 0x174) = cvr(-0x40, 0x40); I32(c, 0x1b8) = cvr(0, 2) ? cvr(-0x40, 0x40) : 0; I32(c, 0x170) = cvr(0, 0x400);
      I32(c, 0x190) = cvr(0x80, 0x800); I32(c, 0x194) = cvr(0x80, 0x1000);
      for (int i = 0; i < 3; i++) { I32(c, 0x178 + 4 * i) = cvr(-0x4000, 0x4000); I32(c, 0x164 + 4 * i) = cvr(-0x4000, 0x4000); }
      for (int i = 0; i < 9; i++) I32(c, 0x24 + 4 * i) = cvr(-0x100, 0x100);
      I32(c, 0xec) = cvr(0x100, 0x8000); I32(c, 0xf0) = cvr(0x100, 0x20000);
      if (PTR(c, 0xc8) && cvr(0, 1)) for (int i = 0; i < 3; i++) I32(c, 0x18 + 4 * i) = I32(PTR(c, 0xc8), 0x28 + 4 * i) + cvr(-0x6000, 0x6000);
    }
    if (x >= 0x0045a1f0 && x < 0x0045a470) {   /* the VDU buffer, the manager's current camera */
      PTR(c, 0xbc) = cvr(0, 1) ? g_cv_heap[1] : 0;
      PTR(c, 0x14) = cvr(0, 2) ? g_cv_cam : 0;
    }
    if (x >= 0x0045ff90 && x < 0x00460770) {   /* the victim camera's state */
      PTR(c, 0x114) = cvr(0, 3) ? g_cv_objs[cvr(0, 3)] : 0;
      for (int i = 0; i < 4; i++) { PTR(g_cv_objs[i], 0x74) = cvr(0, 2) ? g_cv_objs[cvr(0, 3)] : 0; g_cv_alive[i] = 1; }
      I32(c, 0x140) = cvr(0, 2) ? cvr(-0x40, 0x200) : (s32)gin[59]; I32(c, 0x13c) = cvr(0, 5) ? cvr(1, 0x2000) : -cvr(1, 0x100);
      I32(c, 0x144) = cvr(0, 0x10000); I32(c, 0x14c) = cvr(-0x1000, 0x1000);
      for (int i = 0; i < 9; i++) I32(c, 0x24 + 4 * i) = cvr(-0x100, 0x100);
      I32(g_cv_oappr, 0x10) = cvr(0, 1) ? cvr(0x1000, 0x20000) : (cvr(0, 1) ? 0xfa00 : 0xf9ff);
      if (cvr(0, 2) == 0) gin[55] = (u32)g_cv_objs[cvr(0, 3)];   /* the player is one of them */
    }
    if (x >= 0x0045c1d0 && x < 0x0045c700) {   /* the chase camera's ranges */
      I32(c, 0x114) = cvr(0x100, 0x8000); I32(c, 0x110) = cvr(0x8000, 0x20000); I32(c, 0x10c) = cvr(0x100, 0x20000);
      for (int i = 0; i < 9; i++) I32(c, 0xe8 + 4 * i) = cvr(-0x100, 0x100);
      for (int i = 0; i < 3; i++) I32(c, 0x18 + 4 * i) = cvr(-0x40000, 0x40000);
      PTR(c, 0xc8) = cvr(0, 3) ? g_cv_objs[cvr(0, 3)] : 0;
      if (PTR(c, 0xc8) && cvr(0, 1)) for (int i = 0; i < 3; i++) I32(c, 0x18 + 4 * i) = I32(PTR(c, 0xc8), 0x28 + 4 * i) + cvr(-0x6000, 0x6000);
    }
    if ((x >= 0x00426020 && x < 0x00426900) || (x >= 0x00430670 && x < 0x00430ec0)) {   /* the rotate camera's fields */
      PTR(c, 0xc8) = cvr(0, 2) ? g_cv_objs[cvr(0, 3)] : 0;
      U8(c, 0xe8) = (u8)cvr(0, 1); U8(c, 0xe9) = (u8)cvr(0, 1);
      I32(c, 0xf4) = cvr(0x100, 0x10000); I32(c, 0xf0) = cvr(0x10000, 0x100000); I32(c, 0xec) = cvr(0, 0x100000);
      I32(c, 0xf8) = cvr(-0x100, 0x16900); I32(c, 0xfc) = cvr(-0x100, 0x16900);
      if (cvr(0, 4) == 0) { I32(c, 0xf8) = cvr(0, 1) ? -1 : 0x16800; I32(c, 0xfc) = cvr(0, 1) ? 0 : 0x167ff; }
    }
    u32 scr0 = cvr(0, 1) ? (u32)g_cv_tgt + 0x100 : rng_next();
    for (int i = 0; i < 8; i++) I32(g_cv_scr, 4 * i) = cvr(0, 0x280);
    I32(g_cv_tgt, 0) = (s32)scr0;
    g_cv_blt = cvr(0, 5) ? 0 : 0x88760000u;
    g_cv_ovlret = cvr(0, 1) ? 0 : (u32)g_cv_tgt + 0x200;
    g_cv_found_on = (u32)cvr(0, 1);
    u32 a = rng_next(), seed = rng_next(), h[2], r[2];
    for (u32 m = 0; m < NCVM; m++) for (u32 i = 0; i < g_cvlen[m]; i++) save[m][i] = g_cvmem[m][i];
    for (int s = 0; s < 2; s++) {
      for (u32 m = 0; m < NCVM; m++) for (u32 i = 0; i < g_cvlen[m]; i++) g_cvmem[m][i] = save[m][i];
      for (u32 k = 0; k < NCVG; k++) GLOBAL(g_cvglob[k], u32) = gin[k];
      g_cv_tick = seed & 0xff; g_cv_heapn = 0; g_cv_fail = seed >> 8 & 3; g_cv_seen = 0;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(all, ND);
      switch (x) {
        case 0x0042e830: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x0042e840: case 0x00425fe0: r[s] = ((u16(__fastcall *)(u8 *))fn)(c); break;
        case 0x0042e860: case 0x0042ed70: case 0x004257a0: ((void(__fastcall *)(u8 *))fn)(c); r[s] = 0; break;
        case 0x0042ecc0: case 0x0042ecf0: case 0x0045c0e0: ((void(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); r[s] = 0; break;
        case 0x0042ed80: case 0x0045c120: case 0x004259c0: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x0042eda0: case 0x0045c180: case 0x00425ae0: ((void(__thiscall *)(u8 *, s32))fn)(c, (s32)a); r[s] = 0; break;
        case 0x00425830: case 0x00425850: case 0x00425ff0: case 0x00425810:
          r[s] = (u32)((u8 *(__thiscall *)(u8 *, u8))fn)(c, (u8)a); break;
        case 0x0045c020: ((void(__thiscall *)(u8 *, u8 *, const char *, s32, s32, s32))fn)(c, g_cv_scr, (const char *)g_cv_rec, (s32)a, (s32)seed, 7); r[s] = 0; break;
        case 0x0045c070: r[s] = (u32)((u8 *(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); break;
        case 0x0045c110: r[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(c); break;
        case 0x00425870: r[s] = (u32)((u8 *(__thiscall *)(u8 *, const u8 *, s32))fn)(c, g_cv_rec, a & 8 ? (s32)(a % 6) : -1); break;
        case 0x004258f0: ((void(__thiscall *)(u8 *, const u8 *, s32))fn)(c, g_cv_rec, (s32)(a % 6)); r[s] = 0; break;
        case 0x00425b40: r[s] = ((u32(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_scr); break;
        case 0x00425bf0: ((void(__fastcall *)(u8 *))fn)(c); r[s] = 0; break;
        case 0x00426060: r[s] = (u32)((u8 *(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); break;
        case 0x004260e0: ((void(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); r[s] = 0; break;
        case 0x00426130: ((void(__thiscall *)(u8 *, u8 *, s32, s32))fn)(c, g_cv_objs[a & 3], (s32)(a >> 8 & 0x1ff) - 0x100, (s32)(a >> 20 & 0x1ff)); r[s] = 0; break;
        case 0x004262a0: ((void(__thiscall *)(u8 *, u8 *, const s32 *))fn)(c, g_cv_objs[a & 3], (const s32 *)(g_cv_objs[(a >> 2) & 3] + 0x28)); r[s] = 0; break;
        case 0x00426400: case 0x004264f0: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x00426850: r[s] = (u32)((char *(__thiscall *)(char *, const char *))fn)((char *)g_cv_heap[0], (const char *)g_cv_rec); break;
        case 0x00426870: ((void(__thiscall *)(u8 *, s32))fn)(c, (s32)a); r[s] = 0; break;
        case 0x004306b0: r[s] = (u32)((u8 *(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); break;
        case 0x00430730: ((void(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); r[s] = 0; break;
        case 0x00430780: ((void(__thiscall *)(u8 *, u8 *, s32, s32))fn)(c, g_cv_objs[a & 3], (s32)(a >> 8 & 0x1ff) - 0x100, (s32)(a >> 20 & 0x1ff)); r[s] = 0; break;
        case 0x004308e0: ((void(__thiscall *)(u8 *, u8 *, const s32 *))fn)(c, g_cv_objs[a & 3], (const s32 *)(c + 0x18)); r[s] = 0; break;
        case 0x00430ac0: case 0x00430bc0: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x00430e70: ((void(__thiscall *)(u8 *, s32))fn)(c, (s32)a); r[s] = 0; break;
        case 0x004303a0: case 0x00430410: case 0x00430460: r[s] = ((u32(__fastcall *)(u8 *))fn)(c); break;
        case 0x0045c200: r[s] = (u32)((u8 *(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); break;
        case 0x0045c3c0: ((void(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); r[s] = 0; break;
        case 0x0045c290: case 0x0045c3f0: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x0045c640: r[s] = (u32)((s32 *(__thiscall *)(s32 *, const s32 *))fn)((s32 *)(c + 0x18), (const s32 *)(c + 0x1c)) - (u32)c; break;
        case 0x0045c660: r[s] = (u32)((s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))fn)((s32 *)(c + 0x18 + (a & 4)), (const s32 *)(c + 0x18), (const s32 *)(c + 0x24)) - (u32)c; break;
        case 0x0045c6b0: ((void(__thiscall *)(u8 *, s32))fn)(c, (s32)a); r[s] = 0; break;
        case 0x0045f7f0: r[s] = (u32)((u8 *(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); break;
        case 0x0045f880: ((void(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); r[s] = 0; break;
        case 0x0045f910: case 0x0045fcd0: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x0045f940: case 0x0045fa80: ((void(__fastcall *)(u8 *))fn)(c); r[s] = 0; break;
        case 0x0045fdc0: r[s] = ((u16(__fastcall *)(u8 *))fn)(c); break;
        case 0x0045fdd0: ((void(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u16, const s32 *, const u8 *))fn)(c, g_cv_objs[a & 3], g_cv_objs[(a >> 2) & 3],
                           (a & 0x100) ? g_cv_objs[(a >> 4) & 3] : 0, (u16)((a >> 8) & 7), (const s32 *)(g_cv_objs[3] + 0x28), g_cv_objs[2] + 0x34); r[s] = 0; break;
        case 0x0045ff40: ((void(__thiscall *)(u8 *, s32))fn)(c, (s32)a); r[s] = 0; break;
        case 0x0045a1f0: r[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(c); break;
        case 0x0045a260: case 0x0045a2d0: case 0x0045a380: ((void(__fastcall *)(u8 *))fn)(c); r[s] = 0; break;
        case 0x0045a280: ((void(__thiscall *)(u8 *, s32, s32, u8))fn)(c, (s32)(a & 0x3ff), (s32)(a >> 10 & 0x3ff), (u8)(a >> 20 & 1)); r[s] = 0; break;
        case 0x0045a2f0: r[s] = (u32)((s32(__thiscall *)(u8 *, s32))fn)(c, (a & 6) == 0 ? 0 : (a & 1) ? -(s32)(a >> 24) : (s32)(a >> 12)); break;
        case 0x0045a330: case 0x0045a460: ((void(__thiscall *)(u8 *, s32))fn)(c, (s32)a); r[s] = 0; break;
        case 0x0045a240: case 0x0045a400: r[s] = (u32)((u8 *(__thiscall *)(u8 *, u8))fn)(c, (u8)a); break;
        case 0x0045ffd0: r[s] = (u32)((u8 *(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); break;
        case 0x00460050: ((void(__thiscall *)(u8 *, const u8 *))fn)(c, g_cv_rec); r[s] = 0; break;
        case 0x004600b0: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x004602e0: r[s] = ((u16(__fastcall *)(u8 *))fn)(c); break;
        case 0x004602f0: ((void(__fastcall *)(u8 *))fn)(c); r[s] = 0; break;
        case 0x00460310: ((void(__thiscall *)(u8 *, u8 *, u8 *, u16))fn)(c, g_cv_objs[a & 3], (a & 0x10) ? g_cv_objs[(a >> 2) & 3] : 0, (u16)(a >> 8)); r[s] = 0; break;
        case 0x00460720: ((void(__thiscall *)(u8 *, s32))fn)(c, (s32)a); r[s] = 0; break;
        case 0x0045ff90: case 0x0045f7a0: case 0x0045b460: case 0x0045c1d0: case 0x00426020: case 0x00430670: r[s] = (u32)((u8 *(__thiscall *)(u8 *, u8))fn)(c, (u8)a); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_cv_seen;
      for (u32 k = 0; k < NCVG; k++) gout[s][k] = GLOBAL(g_cvglob[k], u32);
      for (u32 m = 0; m < NCVM; m++) for (u32 i = 0; i < g_cvlen[m]; i++) mout[s][m][i] = g_cvmem[m][i];
    }
    int d = h[0] != h[1] || r[0] != r[1], gd = 0, md = 0;
    for (u32 k = 0; k < NCVG; k++) if (gout[0][k] != gout[1][k]) gd = (int)k + 1;
    for (u32 m = 0; m < NCVM && !md; m++) for (u32 i = 0; i < g_cvlen[m]; i++) if (mout[0][m][i] != mout[1][m][i]) { md = (int)(m << 12 | i) + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x globals %d mem %x\n", hk->name, it, h[0], h[1], r[0], r[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  for (u32 k = 0; k < NCVG; k++) GLOBAL(g_cvglob[k], u32) = gsave[k];
  return bad;
}
const Test camviews_tests[] = {{"camera views", t_camviews}, {0}};
#else
const Test camviews_tests[] = {{0}};
#endif
