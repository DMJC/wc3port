/* Cameras: the viewport, the field of view and the projection tables, and
   the camera manager (a list of cameras, one current). Ported from the
   assembly.
   Camera (vtable 0x49bf98: SetViewport, DeletingDtor, ClearActive, Activate,
   Deactivate, Update, ClearBackground, Render, GetViewId):
   +4 zoom, +8 s16 width, +0xa height, +0xc centre x, +0xe y, +0x10 / +0x14
   projection x / y, +0x48, +0x4c fov, +0x50 cos(fov), +0x54 / +0x58 the
   edge slopes y / x, +0x5c / +0x60 half height / width over the zoom,
   +0x70 8-byte name, +0x79 active, +0x7a enabled, +0x7c the viewport rect,
   +0x80..+0x90 zeroed by Reset. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define FixedMul_ ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedDiv_ ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define ApproxLen ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define LengthXY ORIG(0x0046ded0, s32 *(__thiscall *)(const s32 *, s32 *))
#define AngleCos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define AngleTan ORIG(0x0046f9a0, s32 *(__cdecl *)(s32 *, const s32 *))
#define List_RemoveAndDelete ORIG(0x004704d0, void(__thiscall *)(u8 *, u8 *, u32))
#define SList_DeleteAll ORIG(0x00470570, void(__fastcall *)(u8 *))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Fatal ORIG(0x004702b0, void(__cdecl *)(const char *))
#define g_Aspect GLOBAL(0x004b3980, s32)          /* 8.8: y scale against x */
#define g_DefaultFov GLOBAL(0x004a7f08, s32)
#define g_ProjX ((s32 *)0x004b2d48)               /* projection / depth, 0x200 each */
#define g_ProjY ((s32 *)0x004b2548)

typedef u32(__thiscall *VFn0)(u8 *);
typedef u32(__thiscall *VFn1)(u8 *, u32);

/* 0048d050: from a rect (s32 left +4, top +8, right +0xc, bottom +0x10;
   16-bit arithmetic); returns the rect */
const u8 *__thiscall Camera_SetViewport(u8 *c, const u8 *r) {
  s16 w = (s16)((s16)I32(r, 0xc) - (s16)I32(r, 4) + 1), h = (s16)((s16)I32(r, 0x10) - (s16)I32(r, 8) + 1);
  I16(c, 8) = w; I16(c, 0xa) = h;
  I16(c, 0xc) = (s16)((s16)(w >> 1) + (s16)I32(r, 4));
  I16(c, 0xe) = (s16)((s16)(h >> 1) + (s16)I32(r, 8));
  return r;
}
/* 0048d090: vt[0] (SetViewport) with the camera's rect */
u32 __fastcall Camera_ApplyViewport(u8 *c) { return ((VFn1)VT(c)[0])(c, I32(c, 0x7c)); }
/* 0048d1f0: returns +0x14 */
s32 __fastcall Camera_ComputeProjection(u8 *c) {
  s32 *fov = &I32(c, 0x4c), t, hv[2], diag;
  I32(c, 0x50) = *AngleCos(&t, fov);
  hv[0] = (s32)(s16)(I16(c, 8) >> 1) << 8;
  hv[1] = (s32)(s16)(I16(c, 0xa) >> 1) << 8;
  LengthXY(hv, &diag);
  s32 tn = *AngleTan(&t, fov);
  s32 k = FixedMul_(tn, I32(c, 4));
  k = FixedDiv_(ApproxLen(hv[0], hv[1], 0), k);
  I32(c, 0x5c) = FixedDiv_(hv[1], I32(c, 4));
  I32(c, 0x60) = FixedDiv_(hv[0], I32(c, 4));
  I32(c, 0x54) = hv[1];
  I32(c, 0x54) = FixedDiv_(I32(c, 0x54), g_Aspect);
  I32(c, 0x54) = FixedDiv_(I32(c, 0x54), diag);
  I32(c, 0x54) = FixedMul_(I32(c, 0x54), *fov);
  I32(c, 0x58) = hv[0];
  I32(c, 0x58) = FixedDiv_(I32(c, 0x58), diag);
  I32(c, 0x58) = FixedMul_(I32(c, 0x58), *fov);
  I32(c, 0x10) = FixedMul_(I32(c, 4), k);
  I32(c, 0x14) = FixedMul_(I32(c, 0x10), g_Aspect);
  return I32(c, 0x14);
}
/* 0048d0a0: fov <= 0 means 0x100; the per-depth tables are the projection
   over 1..0x1ff (entry 0 the projection itself); returns the last y entry */
s32 __thiscall Camera_SetFov(u8 *c, s32 fov) {
  ORIG(0x0048d090, u32(__fastcall *)(u8 *))(c);
  g_Aspect = 0x100;
  if (fov <= 0) fov = 0x100;
  I32(c, 0x4c) = fov;
  ORIG(0x0048d1f0, s32(__fastcall *)(u8 *))(c);
  g_ProjX[0] = I32(c, 0x10);
  g_ProjY[0] = I32(c, 0x14);
  s32 r = 0;
  for (s32 k = 1; k < 0x200; k++) { g_ProjX[k] = I32(c, 0x10) / k; g_ProjY[k] = r = I32(c, 0x14) / k; }
  return r;
}
/* 0048d120: returns the fov */
s32 __fastcall Camera_Reset(u8 *c) {
  I32(c, 0x4c) = g_DefaultFov << 8;
  I32(c, 0x7c) = 0; I32(c, 0x88) = 0; I32(c, 0x80) = 0; I32(c, 0x8c) = 0; I32(c, 0x84) = 0; I32(c, 0x90) = 0;
  U8(c, 0x7a) = 0; U8(c, 0x79) = 0;
  return I32(c, 0x4c);
}
/* 0048d160: returns +0x48 */
s32 __thiscall Camera_Init(u8 *c, s32 rect, s32 a48, s32 fov, s32 zoom) {
  ORIG(0x0048d120, s32(__fastcall *)(u8 *))(c);
  I32(c, 4) = zoom;
  I32(c, 0x7c) = rect;
  I32(c, 0x4c) = (s32)(s16)fov << 8;
  I32(c, 0x48) = a48 << 8;
  return I32(c, 0x48);
}
/* 0048d1a0 */
void __fastcall Camera_ClearActive(u8 *c) { U8(c, 0x79) = 0; }
/* 0048d1c0: with a rect, apply the fov and become active */
u8 __fastcall CameraBase_Activate(u8 *c) {
  if (I32(c, 0x7c)) { ORIG(0x0048d0a0, s32(__thiscall *)(u8 *, s32))(c, I32(c, 0x4c)); U8(c, 0x79) = 1; }
  return U8(c, 0x79);
}
/* 0048d1e0: vt[2] when active */
u32 __fastcall CameraBase_Deactivate(u8 *c) { return U8(c, 0x79) ? ((VFn0)VT(c)[2])(c) : 0; }
/* 0048d1b0 */
u32 __fastcall Camera_dtor(u8 *c) { VT(c) = (void *P32 *)0x0049bf98; return ORIG(0x0048d1e0, u32(__fastcall *)(u8 *))(c); }
/* 0048cf80 */
void __cdecl View_SetDefaultAspect(void) { g_Aspect = 0xd5; }
/* 0048cfa0 / 0048cfb0 */
u8 __fastcall CameraBase_Update(u8 *c) { (void)c; return 1; }
u16 __fastcall CameraBase_GetViewId(u8 *c) { (void)c; return 0; }

/* ---- the manager: list head +4 (node: +4 next, +8 camera), +0xc view id,
   +0x10 the previous camera, +0x14 the current one */
#define NODE_NEXT(n) PTR(n, 4)
#define NODE_CAM(n) PTR(n, 8)
/* 0048ce80: Render (vt[7]) every active camera */
void __fastcall CameraManager_RenderActive(u8 *m) {
  for (u8 *n = PTR(m, 4); n; n = NODE_NEXT(n)) {
    u8 *c = NODE_CAM(n);
    if (U8(c, 0x79)) ((VFn0)VT(c)[7])(c);
  }
}
/* 0048ccd0: Activate every enabled camera; the first that takes is current */
u8 *__fastcall CameraManager_ActivateAll(u8 *m) {
  I32(m, 0x14) = 0;
  for (u8 *n = PTR(m, 4); n; n = NODE_NEXT(n)) {
    u8 *c = NODE_CAM(n);
    if (!U8(c, 0x7a)) continue;
    if (!(u8)((VFn0)VT(c)[3])(c)) continue;
    if (!PTR(m, 0x14)) PTR(m, 0x14) = c;
  }
  return PTR(m, 0x14);
}
/* 0048cd20: the first camera of a view id (and name, when given), made
   active (0 if that fails) */
u8 *__thiscall CameraManager_FindByType(u8 *m, u32 type, const s32 *name) {
  for (u8 *n = PTR(m, 4); n; n = NODE_NEXT(n)) {
    u8 *c = NODE_CAM(n);
    if ((u16)((VFn0)VT(c)[8])(c) != (u16)type) continue;
    if (name && (I32(c, 0x70) != name[0] || I32(c, 0x74) != name[1])) continue;
    if (!U8(c, 0x79)) {
      if (!(u8)((VFn0)VT(c)[3])(c)) return 0;
      if (!PTR(m, 0x14)) PTR(m, 0x14) = c;
    }
    return c;
  }
  return 0;
}
/* 0048cdb0: make c current (the old one deactivated); if c will not
   activate, the old one must (else fatal) */
void __thiscall CameraManager_Switch(u8 *m, u8 *c) {
  u8 *cur = PTR(m, 0x14);
  if (c == cur || !c) return;
  if (cur) ((VFn0)VT(cur)[4])(cur);
  if ((u8)((VFn0)VT(c)[3])(c)) {
    PTR(m, 0x10) = PTR(m, 0x14);
    PTR(m, 0x14) = c;
    I16(m, 0xc) = (s16)((VFn0)VT(c)[8])(c);
    return;
  }
  cur = PTR(m, 0x14);
  if (!(u8)((VFn0)VT(cur)[3])(cur)) Fatal((const char *)0x004a8048);
}
/* 0048cc90: delete every camera (vt[1] with 1) and node */
void __fastcall CameraManager_DeleteAll(u8 *m) {
  for (u8 *n; (n = PTR(m, 4)) != 0;) {
    u8 *c = NODE_CAM(n);
    if (c) ((VFn1)VT(c)[1])(c, 1);
    List_RemoveAndDelete(m, n, 0);
  }
  I32(m, 0x14) = 0;
}
/* 0048ce10 */
u8 *__fastcall CameraManager_ctor(u8 *m) {
  I32(m, 0) = 0x0049bd24; I32(m, 8) = 0; I32(m, 4) = 0;
  I32(m, 0) = 0x0049d9d8; I32(m, 0x14) = 0; I16(m, 0xc) = 1; I32(m, 0x10) = 0;
  return m;
}
/* 0048ce60 */
void __fastcall CameraManager_dtor(u8 *m) {
  I32(m, 0) = 0x0049d9d8;
  ORIG(0x0048cc90, void(__fastcall *)(u8 *))(m);
  I32(m, 0) = 0x0049bd24;
  SList_DeleteAll(m);
}
/* 0048ce40 */
u8 *__thiscall CameraManager_DeletingDtor(u8 *m, u32 flags) {
  ORIG(0x0048ce60, void(__fastcall *)(u8 *))(m);
  if (flags & 1) op_delete(m);
  return m;
}

const Hook camera_hooks[] = {
  {0x0048d050, (void *)Camera_SetViewport, "Camera_SetViewport"}, {0x0048d090, (void *)Camera_ApplyViewport, "FUN_0048d090"},
  {0x0048d1f0, (void *)Camera_ComputeProjection, "Camera_ComputeProjection"}, {0x0048d0a0, (void *)Camera_SetFov, "Camera_SetFov"},
  {0x0048d120, (void *)Camera_Reset, "Camera_Reset"}, {0x0048d160, (void *)Camera_Init, "Camera_Init"},
  {0x0048d1a0, (void *)Camera_ClearActive, "FUN_0048d1a0"}, {0x0048d1c0, (void *)CameraBase_Activate, "CameraBase_Activate"},
  {0x0048d1e0, (void *)CameraBase_Deactivate, "CameraBase_Deactivate"}, {0x0048d1b0, (void *)Camera_dtor, "Camera_dtor"},
  {0x0048cf80, (void *)View_SetDefaultAspect, "View_SetDefaultAspect"}, {0x0048cfa0, (void *)CameraBase_Update, "CameraBase_Update"},
  {0x0048cfb0, (void *)CameraBase_GetViewId, "CameraBase_GetViewId"},
  {0x0048ce80, (void *)CameraManager_RenderActive, "CameraManager_RenderActive"}, {0x0048ccd0, (void *)CameraManager_ActivateAll, "FUN_0048ccd0"},
  {0x0048cd20, (void *)CameraManager_FindByType, "CameraManager_FindByType"}, {0x0048cdb0, (void *)CameraManager_Switch, "CameraManager_Switch"},
  {0x0048cc90, (void *)CameraManager_DeleteAll, "CameraManager_DeleteAll"}, {0x0048ce10, (void *)CameraManager_ctor, "CameraManager_ctor"},
  {0x0048ce60, (void *)CameraManager_dtor, "CameraManager_dtor"}, {0x0048ce40, (void *)CameraManager_DeletingDtor, "CameraManager_DeletingDtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define CSZ 0x98
static u8 g_save[0x1000 + 8];
static void glob_save(int restore) {
  u8 *t = (u8 *)0x004b2548;
  for (int k = 0; k < 0x1000; k++) { if (restore) t[k] = g_save[k]; else g_save[k] = t[k]; }
  if (restore) { g_Aspect = I32(g_save, 0x1000); g_DefaultFov = I32(g_save, 0x1004); }
  else { I32(g_save, 0x1000) = g_Aspect; I32(g_save, 0x1004) = g_DefaultFov; }
}
/* a camera with sane numbers (the projection divides by them) */
static void cam_fill(u8 *c, u8 *rect) {
  for (int k = 0; k < CSZ; k++) c[k] = (u8)rng_next();
  s32 l = fr(-20, 300), t = fr(-20, 200);
  I32(rect, 4) = l; I32(rect, 8) = t; I32(rect, 0xc) = l + fr(1, 640); I32(rect, 0x10) = t + fr(1, 480);
  I16(c, 8) = (s16)fr(2, 800); I16(c, 0xa) = (s16)fr(2, 600);
  I32(c, 4) = fr(0x80, 0x400);
  I32(c, 0x4c) = fr(0, 3) ? fr(0x100, 0x7000) : fr(-0x100, 0);   /* 1..0xff: a zero tangent, divide by 0 */
  I32(c, 0x7c) = fr(0, 3) ? (s32)rect : 0;
  U8(c, 0x79) = (u8)fr(0, 1); U8(c, 0x7a) = (u8)fr(0, 1);
}
static int t_camera(void) {
  int bad = 0;
  static const TraceDef defs[] = {{0, 1, 1, 0}, {0, 0, 1, 0, 0x5a}, {0, 0, 1, 0, 0x7}, {0, 0, 1, 0, 0x1}};
  static u8 c[CSZ], c0[CSZ], co[2][CSZ], rect[0x14];
  static void *vt[9];
  static u32 tabs[2][0x402];
  glob_save(0);
  for (int it = 0; it < 6000; it++) {
    int which = it % 10, realvt = fr(0, 1);
    cam_fill(c0, rect);
    if (realvt) I32(c0, 0x7c) = (s32)rect;   /* the real SetViewport reads it */
    if (which == 2 || which == 3) I32(c0, 0x4c) = fr(0x100, 0x7000);   /* a zero tangent divides by 0 */
    s32 aspect = fr(0, 2) ? 0x100 : fr(0xa0, 0x180), dfov = fr(0, 0x7f), a1 = (s32)rng_next(), a2 = (s32)rng_next(), a3 = (s32)rng_next(), a4 = (s32)rng_next();
    u32 h[2], rv[2];
    vt[0] = g_trace_thunks[0]; vt[2] = g_trace_thunks[1]; vt[3] = g_trace_thunks[2];
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < CSZ; k++) c[k] = c0[k];
      I32(c, 0) = realvt ? 0x0049bf98 : (s32)vt;
      g_Aspect = aspect; g_DefaultFov = dfov;
      u32 *t = (u32 *)0x004b2548;
      for (int k = 0; k < 0x400; k++) t[k] = 0xdeadbeef;
      trace_begin(defs, 4);
      switch (which) {
        case 0: rv[s] = (u32)(s ? Camera_SetViewport(c, rect) : ORIG(0x48d050, const u8 *(__thiscall *)(u8 *, const u8 *))(c, rect)); break;
        case 1: rv[s] = s ? Camera_ApplyViewport(c) : ORIG(0x48d090, u32(__fastcall *)(u8 *))(c); break;
        case 2: case 3: rv[s] = (u32)(s ? Camera_ComputeProjection(c) : ORIG(0x48d1f0, s32(__fastcall *)(u8 *))(c)); break;
        case 4: rv[s] = (u32)(s ? Camera_SetFov(c, I32(c0, 0x4c)) : ORIG(0x48d0a0, s32(__thiscall *)(u8 *, s32))(c, I32(c0, 0x4c))); break;
        case 5: rv[s] = (u32)(s ? Camera_Reset(c) : ORIG(0x48d120, s32(__fastcall *)(u8 *))(c)); break;
        case 6: rv[s] = (u32)(s ? Camera_Init(c, a1, a2, a3, a4) : ORIG(0x48d160, s32(__thiscall *)(u8 *, s32, s32, s32, s32))(c, a1, a2, a3, a4)); break;
        case 7: rv[s] = s ? CameraBase_Activate(c) : ORIG(0x48d1c0, u8(__fastcall *)(u8 *))(c); break;
        case 8: rv[s] = s ? CameraBase_Deactivate(c) : ORIG(0x48d1e0, u32(__fastcall *)(u8 *))(c); break;
        default:
          if (s) { Camera_ClearActive(c); View_SetDefaultAspect(); rv[s] = Camera_dtor(c) ^ CameraBase_Update(c) ^ CameraBase_GetViewId(c); }
          else { ORIG(0x48d1a0, void(__fastcall *)(u8 *))(c); ORIG(0x48cf80, void(__cdecl *)(void))(); rv[s] = ORIG(0x48d1b0, u32(__fastcall *)(u8 *))(c) ^ ORIG(0x48cfa0, u8(__fastcall *)(u8 *))(c) ^ ORIG(0x48cfb0, u16(__fastcall *)(u8 *))(c); }
          break;
      }
      trace_end();
      if (which == 8 && !U8(c0, 0x79)) rv[s] &= 0xff;   /* inactive: al only (the rest is the caller's eax) */
      h[s] = trace_hash();
      for (int k = 0; k < 0x400; k++) tabs[s][k] = t[k];
      tabs[s][0x400] = (u32)g_Aspect; tabs[s][0x401] = (u32)g_DefaultFov;
      for (int k = 0; k < CSZ; k++) co[s][k] = c[k];
    }
    int d = h[0] != h[1] || rv[0] != rv[1];
    for (int k = 0; k < CSZ; k++) d |= co[0][k] != co[1][k];
    for (int k = 0; k < 0x402; k++) d |= tabs[0][k] != tabs[1][k];
    if (d) { if (bad < 5) log_fmt("  camera case %d (%d) vt %d\n", it, which, realvt); bad++; }
  }
  glob_save(1);
  return bad;
}
/* the manager over a list of 0..5 cameras with traced vtables; both sides
   on the same objects (restored in between), so the logs compare */
static s32 t_unlink(u32 ecx, const u32 *a) {
  u8 *m = (u8 *)ecx;
  if (PTR(m, 4) == (u8 *)a[0]) PTR(m, 4) = PTR((u8 *)a[0], 4);
  return 0;
}
static int t_cammgr(void) {
  int bad = 0;
  static const TraceDef defs[] = {{0x4704d0, 2, 1, 0, 0, 0, t_unlink}, {0x470570, 0, 1, 0}, {0x490810, 1, 0, 1}, {0x4702b0, 1, 0, 1},
                                  {0, 1, 1, 0}, {0, 0, 1, 0, 1}, {0, 0, 1, 0, 0}, {0, 0, 1, 0, 3}, {0, 0, 1, 0, 0}, {0, 0, 1, 0}};
  static u8 m[0x18], m0[0x18], mo[2][0x18], cams[5][CSZ], cam0[5][CSZ], camo[2][5][CSZ], nodes[5][0xc];
  static void *vt[2][9];
  static s32 name[2];
  for (int v = 0; v < 2; v++) {   /* Activate answering 1 or 0 */
    vt[v][1] = g_trace_thunks[4]; vt[v][3] = g_trace_thunks[v ? 5 : 6]; vt[v][4] = g_trace_thunks[8];
    vt[v][7] = g_trace_thunks[9]; vt[v][8] = g_trace_thunks[7];
  }
  for (int it = 0; it < 6000; it++) {
    int which = it % 8, n = fr(0, 5), sel = fr(-1, n);
    for (int k = 0; k < 0x18; k++) m0[k] = (u8)rng_next();
    for (int i = 0; i < 5; i++) for (int k = 0; k < CSZ; k++) cam0[i][k] = (u8)rng_next();
    for (int i = 0; i < 5; i++) { U8(cam0[i], 0x79) = (u8)(fr(0, 1) ? 0 : rng_next()); I32(cam0[i], 0) = (s32)vt[fr(0, 1)]; }
    int typ = fr(0, 3), cur = fr(-1, n - 1), byname = fr(0, 1);
    if ((which == 4 || which == 5) && cur < 0 && n) cur = 0;   /* no current camera and a refusal: the original reads through 0 */
    u8 *nc = cam0[sel < 0 || sel == n ? 0 : sel];
    name[0] = I32(nc, 0x70); name[1] = fr(0, 1) ? I32(nc, 0x74) : 7;
    u8 *prev = 0;
    for (int i = n - 1; i >= 0; i--) { PTR(nodes[i], 4) = prev; PTR(nodes[i], 8) = cams[i]; prev = nodes[i]; }
    PTR(m0, 4) = prev;
    PTR(m0, 0x14) = cur < 0 ? 0 : cams[cur];
    u8 *target = sel < 0 ? 0 : sel == n ? PTR(m0, 0x14) : cams[sel];
    u32 h[2], rv[2], fl = (u32)typ;
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 0x18; k++) m[k] = m0[k];
      for (int i = 0; i < 5; i++) for (int k = 0; k < CSZ; k++) cams[i][k] = cam0[i][k];
      for (int i = 0; i < n; i++) PTR(nodes[i], 4) = i + 1 < n ? nodes[i + 1] : 0;
      trace_begin(defs, 10);
      switch (which) {
        case 0: if (s) CameraManager_RenderActive(m); else ORIG(0x48ce80, void(__fastcall *)(u8 *))(m); rv[s] = 0; break;
        case 1: rv[s] = (u32)(s ? CameraManager_ActivateAll(m) : ORIG(0x48ccd0, u8 *(__fastcall *)(u8 *))(m)); break;
        case 2: case 3: { const s32 *nm = byname ? name : 0;
          rv[s] = (u32)(s ? CameraManager_FindByType(m, (u32)typ, nm) : ORIG(0x48cd20, u8 *(__thiscall *)(u8 *, u32, const s32 *))(m, (u32)typ, nm)); break; }
        case 4: case 5: if (s) CameraManager_Switch(m, target); else ORIG(0x48cdb0, void(__thiscall *)(u8 *, u8 *))(m, target); rv[s] = 0; break;
        case 6: if (s) CameraManager_DeleteAll(m); else ORIG(0x48cc90, void(__fastcall *)(u8 *))(m); rv[s] = 0; break;
        default:
          if (it & 8) rv[s] = (u32)(s ? CameraManager_ctor(m) : ORIG(0x48ce10, u8 *(__fastcall *)(u8 *))(m));
          else rv[s] = (u32)(s ? CameraManager_DeletingDtor(m, fl) : ORIG(0x48ce40, u8 *(__thiscall *)(u8 *, u32))(m, fl));
          break;
      }
      trace_end();
      h[s] = trace_hash();
      for (int k = 0; k < 0x18; k++) mo[s][k] = m[k];
      for (int i = 0; i < 5; i++) for (int k = 0; k < CSZ; k++) camo[s][i][k] = cams[i][k];
    }
    int d = h[0] != h[1] || rv[0] != rv[1];
    for (int k = 0; k < 0x18; k++) d |= mo[0][k] != mo[1][k];
    for (int i = 0; i < 5; i++) for (int k = 0; k < CSZ; k++) d |= camo[0][i][k] != camo[1][i][k];
    if (d) { if (bad < 5) log_fmt("  cammgr case %d (%d) n %d\n", it, which, n); bad++; }
  }
  return bad;
}
const Test camera_tests[] = {{"camera", t_camera}, {"camera manager", t_cammgr}, {0}};
#else
const Test camera_tests[] = {{0}};
#endif
