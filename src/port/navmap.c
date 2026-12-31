/* The in-flight nav map: a modal loop showing the mission area in 3D
   (a grid around the player, the nav items, an optional terrain object),
   the route order and objective texts and the selected object's damage
   picture, with keys to step the route, pick objects and switch the
   camera. Ported from the assembly.

   NavMap: +0 / +4 fonts, +8 mission, +0xc layout (+0x10 the same, +0x14
   its text records), +0x18 nav camera, +0x44 nav items, +0x4c route,
   +0x50 objective spot, +0x54 objective part, +0x58 objective message,
   +0x5c player ship, +0x60 its position, +0x6c / +0x6d / +0x6e show
   stars / grid / dust, +0x6f following the ship, +0x70 grid centre,
   +0x7c camera mode. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define Input_PollDevices ORIG(0x004083f0, void(__cdecl *)(void))
#define Music_UpdateFlightTune ORIG(0x00439520, void(__fastcall *)(u8 *))
#define NavMapCamera_HandleInput ORIG(0x00430460, void(__fastcall *)(u8 *))
#define View_SetupFromCamera ORIG(0x00486e80, void(__thiscall *)(u8 *, u8 *))
#define RasterArena_Reset ORIG(0x00470110, void(__cdecl *)(void))
#define RenderList_Clear ORIG(0x00470050, void(__fastcall *)(u8 *))
#define RenderList_Sort ORIG(0x0046ff80, void(__fastcall *)(u8 *))
#define RenderList_Draw ORIG(0x0046fed0, void(__fastcall *)(u8 *))
#define RenderList_Add ORIG(0x0046fe80, void(__thiscall *)(u8 *, u8 *))
#define RenderList_PushGroup ORIG(0x00470090, void(__thiscall *)(u8 *, s32, s32))
#define Surface_Clear ORIG(0x004735a8, void(__cdecl *)(u8 *, s32))
#define Surface_DrawLine ORIG(0x00470bd9, void(__cdecl *)(u8 *, s32, s32, s32, s32, s32, s32))
#define Shape_Draw ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define Font_DrawString ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u8 *, const char *, s32))
#define sprintf_ ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define atexit_ ORIG(0x00490a00, s32(__cdecl *)(void(__cdecl *)(void)))
#define MessageList_Get ORIG(0x0044c480, const char *(__thiscall *)(u8 *, s32))
#define PartList_FindById ORIG(0x0044f120, u8 *(__thiscall *)(u8 *, s32))
#define CameraManager_Find ORIG(0x0048cc10, u8 *(__thiscall *)(u8 *, const char *))
#define Mission_GetPlayerShip ORIG(0x00450e20, u8 *(__cdecl *)(void))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(u8 *))
#define Matrix3_SetIdentity ORIG(0x0046e0d0, void(__fastcall *)(u8 *))
#define Vec3_MulMatrix ORIG(0x0046f683, void(__cdecl *)(s32 *, const void *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define FixedMul ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedMul_To ORIG(0x00427dd0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define NavItems_Build ORIG(0x0044b500, void(__thiscall *)(u8 *, u8 *))
#define NavItems_DrawAll ORIG(0x0044b530, void(__fastcall *)(u8 *))
#define NavItems_Free ORIG(0x0044b730, void(__fastcall *)(u8 *))
#define NavItems_NextTarget ORIG(0x0044b560, u8 *(__thiscall *)(u8 *, u8 *))
#define NavMap_ScaleVec ORIG(0x0044a070, s32 *(__cdecl *)(s32 *, const s32 *))
#define NavRoute_LoadCurrent ORIG(0x00468e20, void(__fastcall *)(u8 *))
#define NavRoute_IsSelectable ORIG(0x00468ea0, u8(__thiscall *)(u8 *, s32))
#define NavRoute_Next ORIG(0x00468f50, u8(__thiscall *)(u8 *, u32))
#define NavRoute_Prev ORIG(0x00468fd0, u8(__thiscall *)(u8 *, u32))

typedef void(__cdecl *PresentFn)(u8 *, s32, s32, s32, s32);
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_Present NAT(GLOBAL(0x0049f9bc, PresentFn P32))
#define g_CockpitShapes GLOBAL(0x004a2208, u8 *P32 *P32)
#define g_NavDust GLOBAL(0x004a270c, u8 *P32)
#define g_NavStars GLOBAL(0x004a2710, u8 *P32)
#define g_NavMapFlag GLOBAL(0x004a26e0, u8)
#define g_NavTarget GLOBAL(0x004a3f5c, u8 *P32)
#define g_NavTerrain GLOBAL(0x004a3f60, u8 *P32)
#define g_TgtAnimFrame GLOBAL(0x004a3f64, s32)
#define g_TgtAnimFor GLOBAL(0x004a3f68, u8 *P32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_Sound ((u8 *)0x004a9580)
#define g_Fonts GLOBAL(0x004a95d0, u8 *P32 *P32)
#define g_Language GLOBAL(0x004a9720, s32)
#define g_Key GLOBAL(0x004a9b80, s32)
#define g_FrameTicks GLOBAL(0x004ab280, s32)
#define g_GridHalf GLOBAL(0x004b0bb0, s32)
#define g_NavInit GLOBAL(0x004b0bb4, u8)
#define g_NavScale GLOBAL(0x004b0bb8, s32)
#define g_NavInit2 GLOBAL(0x004b0bbc, u8)
#define g_GridLines ((u8 *)0x004b0bc0)   /* 70 line items of 0x20 */
#define g_TgtAnimTimer GLOBAL(0x004b1480, s32)
#define g_CameraManager ((u8 *)0x004b1830)
#define g_ViewCx GLOBAL(0x004b3550, s16)
#define g_ViewCy GLOBAL(0x004b3552, s16)
#define g_ViewFx GLOBAL(0x004b3554, s32)
#define g_ViewFy GLOBAL(0x004b3558, s32)
#define g_ViewPos ((s32 *)0x004b355c)
#define g_ViewMatrix ((const void *)0x004b3568)
#define g_ViewTanX (GLOBAL(0x004b35a0, s32) + GLOBAL(0x004b3598, s32))
#define g_ViewTanY (GLOBAL(0x004b35a4, s32) + GLOBAL(0x004b359c, s32))
#define g_ViewNear GLOBAL(0x004b35b4, s32)
#define COL ((s32)0x004aa950)
#define CLAMP(v) ((v) > 0x7d00 ? 0x7d00 : (v) < -0x7d00 ? -0x7d00 : (v))

/* 00444fc0 */
void __thiscall NavMapView_Init(u8 *nm, u32 alt) {
  u8 *m = g_Mission;
  PTR(nm, 8) = m;
  PTR(nm, 0xc) = m + 0xb1;
  if ((u8)alt) PTR(nm, 0xc) = m + 0x1ce;
  PTR(nm, 0x4c) = m + 0x95;
  u8 *l = PTR(nm, 0xc);
  PTR(nm, 0x10) = l;
  PTR(nm, 0x14) = l + 0x21;
  g_NavScale = I32(l, 0x10);
  PTR(nm, 0) = g_Fonts[I32(PTR(nm, 0x10), 0x14)];
  PTR(nm, 4) = g_Fonts[I32(PTR(nm, 0x10), 0x18)];
  U8(nm, 0x6f) = 0;
  I32(nm, 0x7c) = 0;
  U8(nm, 0x6c) = 1; U8(nm, 0x6d) = 1; U8(nm, 0x6e) = 1;
  I32(nm, 0x70) = 0; I32(nm, 0x74) = 0; I32(nm, 0x78) = 0;
}

/* 004462e0: the text record for the current route order */
u8 *__fastcall NavMap_RouteOrderNumber(u8 *nm) {
  static const u8 n[11] = {1, 2, 0, 0, 3, 4, 5, 6, 7, 8, 9};
  u32 k = (u32)(I32(PTR(nm, 0x4c), 0xc) - (s32)0xfeed00a1);
  return PTR(PTR(nm, 0xc), 0x111) + (k <= 10 ? n[k] : 0) * 0x20;
}

/* 00446730 */
void __fastcall NavMap_SetObjective(u8 *nm) {
  u8 *r = PTR(nm, 0x4c);
  s32 op = I32(r, 0xc), arg = I32(r, 0x10);
  PTR(nm, 0x50) = 0; PTR(nm, 0x54) = 0; PTR(nm, 0x58) = 0;
  s32 msg = I32(r, 0x14);
  if (msg != -1) PTR(nm, 0x58) = (u8 *)MessageList_Get(PTR(nm, 8) + 0x2b, msg);
  u32 k = (u32)(op - (s32)0xfeed00a5);
  if (k > 6) return;
  if (k < 3) {
    u8 *m = PTR(nm, 8);
    PTR(nm, 0x50) = I32(m, 0x23) > arg ? PTR(PTR(m, 0x27) + arg * 16, 0) : *(u8 *volatile P32 *)0;
  } else PTR(nm, 0x54) = PartList_FindById(PTR(nm, 8) + 0x3b, arg);
}

/* 00445f80: move p along the line to b until it is inside the view
   (halving, at most 20 steps), then back out to the last inside point */
u8 __thiscall NavMap_ClipToView(u8 *nm, s32 *p, s32 b0, s32 b1, s32 b2) {
  (void)nm;
  u8 done = 0, ok = 1;
  s32 state = -1, n = 0, t;
  s32 lx = FixedMul(p[1], g_ViewTanX), ly = FixedMul(p[1], g_ViewTanY);
  s32 bx = FixedMul(b1, g_ViewTanX), by = FixedMul(b1, g_ViewTanY);
  s32 c[3] = {p[0], p[1], p[2]}, o[3] = {b0, b1, b2}, tmp;
  while (!done) {
    if (++n > 0x14) { ok = 0; break; }
    if ((lx < c[2] && bx < b2) || (lx < -c[2] && bx < -b2) || (ly < c[0] && b0 > by) || (ly < -c[0] && -b0 > by)) { ok = 0; break; }
    if (c[1] > g_ViewNear && lx >= c[2] && lx >= -c[2] && ly >= c[0] && ly >= -c[0]) {
      if (state == -1) { done = 1; continue; }
      if (state == 0) {
        o[0] = p[0]; o[1] = p[1]; o[2] = p[2];
        p[0] = c[0]; p[1] = c[1]; p[2] = c[2];
        state = 1;
      } else if (state == 1) {
        p[0] = c[0]; p[1] = c[1]; p[2] = c[2];
        c[0] = (c[0] + o[0]) / 2; c[1] = (c[1] + o[1]) / 2; c[2] = (c[2] + o[2]) / 2;
        t = g_ViewTanX; lx = *FixedMul_To(&tmp, &c[1], &t);
        t = g_ViewTanY; ly = *FixedMul_To(&tmp, &c[1], &t);
      }
      continue;
    }
    if (state >= 1) { done = 1; continue; }
    state = 0;
    c[0] = (c[0] + b0) / 2; c[1] = (c[1] + b1) / 2; c[2] = (c[2] + b2) / 2;
    lx = FixedMul(c[1], g_ViewTanX);
    t = g_ViewTanY; ly = *FixedMul_To(&tmp, &c[1], &t);
  }
  return ok;
}

/* 00445da0: a line from a (view space) to b (world) as a render-list
   item, clipped to the view */
void __thiscall NavMap_DrawLine3D(u8 *nm, s32 a0, s32 a1, s32 a2, s32 b0, s32 b1, s32 b2, u8 *item, u32 col) {
  s32 a[3] = {a0, a1, a2}, b[3] = {b0 - g_ViewPos[0], b1 - g_ViewPos[1], b2 - g_ViewPos[2]};
  Vec3_MulMatrix(b, g_ViewMatrix);
  if (a[1] <= g_ViewNear && b[1] <= g_ViewNear) return;
  if (!NavMap_ClipToView(nm, a, b[0], b[1], b[2])) return;
  if (!NavMap_ClipToView(nm, b, a[0], a[1], a[2])) return;
  s32 by = b[1], ay = a[1];
  s32 x0 = g_ViewCx + (Int_MulDiv(a[0], g_ViewFx, ay) >> 8); x0 = CLAMP(x0);
  s32 y0 = g_ViewCy - (Int_MulDiv(a[2], g_ViewFy, ay) >> 8); y0 = CLAMP(y0);
  s32 x1 = g_ViewCx + (Int_MulDiv(b[0], g_ViewFx, by) >> 8); x1 = CLAMP(x1);
  s32 y1 = g_ViewCy - (Int_MulDiv(b[2], g_ViewFy, by) >> 8); y1 = CLAMP(y1);
  I32(item, 0xc) = x0; I32(item, 0x10) = y0; I32(item, 0x14) = x1; I32(item, 0x18) = y1;
  U8(item, 0x1c) = (u8)col;
  I32(item, 4) = ay >> 8;
  RenderList_Add(g_RenderList, item);
}

/* 00445d80 / 00445d90: the grid's line items */
u8 *__fastcall NavLine_ctor(u8 *it) { PTR(it, 0) = (u8 *)0x0049ce2c; return it; }

/* 004456b0 */
void __fastcall NavMap_DrawTerrain(u8 *nm) {
  (void)nm;
  if (g_NavTerrain) VT(g_NavTerrain, 4, void(__fastcall *)(u8 *))(g_NavTerrain);
}

/* 004456d0: the axes through the grid centre and the grid rings */
void __fastcall NavMap_DrawGrid(u8 *nm) {
  s32 *c = (s32 *)(nm + 0x70);
  s32 v[3] = {c[0], c[1], c[2]};
  if (!(g_NavInit & 1)) {
    g_NavInit |= 1;
    for (int i = 0; i < 70; i++) NavLine_ctor(g_GridLines + i * 0x20);
    atexit_((void(__cdecl *)(void))0x00445d90);
  }
  v[0] -= g_ViewPos[0]; v[1] -= g_ViewPos[1]; v[2] -= g_ViewPos[2];
  Vec3_MulMatrix(v, g_ViewMatrix);
  RenderList_PushGroup(g_RenderList, v[1] >> 8, 1);
  if (!(g_NavInit & 2)) {
    g_NavInit |= 2;
    g_GridHalf = I32(PTR(nm, 0x18), 0x104) >> 1;
  }
#define LINE(e0, e1, e2, n, col) NavMap_DrawLine3D(nm, v[0], v[1], v[2], e0, e1, e2, g_GridLines + (n) * 0x20, col)
  s32 R = g_GridHalf << 8;
  LINE(c[0] + R, c[1], c[2], 2, 0xf8);
  R = g_GridHalf << 8;
  LINE(c[0] - R, c[1], c[2], 3, 0x37);
  R = g_GridHalf << 8;
  LINE(c[0], c[1] + R, c[2], 0, 0x7d);
  R = g_GridHalf << 8;
  LINE(c[0], c[1] - R, c[2], 1, 0x7a);
  R = g_GridHalf << 8;
  LINE(c[0], c[1], c[2] + R, 4, 0x2b);
  R = g_GridHalf << 8;
  LINE(c[0], c[1], c[2] - R, 5, 0x28);
  s32 n = 6, step = g_GridHalf >> 3, k = step, d = step << 8;
  for (s32 e = d; k <= g_GridHalf; e += d, k += step) {
#define RING(p0, p1, p2, f0, f1, s0, s1) { \
      s32 p[3] = {c[0] + (p0) - g_ViewPos[0], c[1] + (p1) - g_ViewPos[1], c[2] - g_ViewPos[2]}; \
      Vec3_MulMatrix(p, g_ViewMatrix); \
      R = g_GridHalf << 8; \
      NavMap_DrawLine3D(nm, p[0], p[1], p[2], c[0] + (f0), c[1] + (f1), c[2], g_GridLines + n++ * 0x20, 0x35); \
      R = g_GridHalf << 8; \
      NavMap_DrawLine3D(nm, p[0], p[1], p[2], c[0] + (s0), c[1] + (s1), c[2], g_GridLines + n++ * 0x20, 0x35); }
    RING(e, 0, 0, e, R, e, -R);
    RING(-e, 0, 0, -e, R, -e, -R);
    RING(0, e, 0, R, e, -R, e);
    RING(0, -e, 0, R, -e, -R, -e);
  }
#undef RING
#undef LINE
}

/* 00446380: the selected object's picture (shield / armour quadrants
   once its animation has run), name and range */
void __fastcall NavMap_DrawTargetInfo(u8 *nm) {
  u8 *scr = g_Screen;
  s32 clip[4] = {I32(scr, 4), I32(scr, 8), I32(scr, 0xc), I32(scr, 0x10)};
  I32(scr, 4) = 0x1e0;
  I32(g_Screen, 8) = 0x136;
  I32(g_Screen, 0xc) = 0x244;
  I32(g_Screen, 0x10) = 0x1b8;
  Surface_Clear(g_Screen, 0);
  Surface_DrawLine(g_Screen, 0, 0, 0x63, 0, 0, 0x17);
  Surface_DrawLine(g_Screen, 0x63, 0, 0x63, 0x81, 0, 0x17);
  Surface_DrawLine(g_Screen, 0x63, 0x81, 0, 0x81, 0, 0x17);
  Surface_DrawLine(g_Screen, 0, 0x81, 0, 0, 0, 0x17);
  CameraManager_Find(g_CameraManager, (const char *)0x004a3f80);
  if (!(g_NavInit2 & 1)) {
    g_NavInit2 |= 1;
    g_TgtAnimTimer = 0;
    atexit_((void(__cdecl *)(void))0x00446720);
  }
  u8 *t = g_NavTarget;
  if (t != g_TgtAnimFor) { g_TgtAnimFor = t; g_TgtAnimFrame = 0; g_TgtAnimTimer = 0; }
  u8 *sh = g_CockpitShapes[I32(g_NavTarget, 0xd4)];
  if (g_TgtAnimFrame < 5) {
    g_TgtAnimTimer += g_FrameTicks;
    if (g_TgtAnimTimer >= 0x19) { g_TgtAnimFrame++; g_TgtAnimTimer = 0; }
  }
  Shape_Draw(g_Screen, sh, g_TgtAnimFrame, 5, 4);
  if (g_TgtAnimFrame > 4) {
    s32 f = 6, bar = 0x12;
    for (s32 q = 0; q < 0x10; q += 4, bar += 2) {
      s32 v, fr = bar;
      u8 *a = PTR(t, 0xa0);
      if (I32(t, 0xd0) != (s32)0xbeef0003) {
        if (I32(a, q + 0x20)) Shape_Draw(g_Screen, sh, f, 5, 4);
        f += 3;
        u8 *d = PTR(t, 0xa4);
        v = I32(d, q + 0x28);
        if (v << 8 >= I32(PTR(d, 8), q + 0x20) << 6) fr = bar + 1;
      } else {
        if (I32(a, q + 0x14)) Shape_Draw(g_Screen, sh, f, 5, 4);
        f += 3;
        u8 *d = PTR(t, 0xa4);
        v = I32(d, q + 0x10);
        if (v << 8 >= (s32)(((u32)I32(d, 0x20) & ~3u) << 4)) fr = bar + 1;
      }
      if (v >= 5) Shape_Draw(g_Screen, sh, fr, 5, 4);
    }
  }
  Font_DrawString(g_Screen, 5, 0x5a, PTR(nm, 4), (const char *)PTR(t, 0x94) + 0x5c7, COL);
  s32 p0 = I32(t, 0x28), p1 = I32(t, 0x2c), p2 = I32(t, 0x30), sc = g_NavScale << 8;
  s32 x = FixedMul(p0, sc), y = FixedMul(p1, sc), z = FixedMul(p2, sc);
  x -= I32(nm, 0x60); y -= I32(nm, 0x64); z -= I32(nm, 0x68);
  char buf[0x20];
  sprintf_(buf, (const char *)0x004a3f78, Vec3_ApproxLength(x, y, z) >> 8);
  Font_DrawString(g_Screen, 5, 0x66, PTR(nm, 4), buf, COL);
  I32(g_Screen, 4) = clip[0]; I32(g_Screen, 8) = clip[1]; I32(g_Screen, 0xc) = clip[2]; I32(g_Screen, 0x10) = clip[3];
}

/* 00445150: the nav map loop, until escape */
void __fastcall NavMap_Draw(u8 *nm) {
  u8 quit = 0;
  char buf[0x50];
  s32 tmp[3], *v;
  do {
    Input_PollDevices();
    Music_UpdateFlightTune(g_Sound);
    switch (g_Key) {
      case 1: case 0x1c: quit = 1; g_Key = 0; break;
      case 0x14: g_NavTarget = NavItems_NextTarget(nm + 0x44, g_NavTarget); break;
      case 0x19: if (NavRoute_Prev(PTR(nm, 0x4c), 1)) NavMap_SetObjective(nm); break;
      case 0x1f: U8(nm, 0x6c) ^= 1; break;
      case 0x22: U8(nm, 0x6d) ^= 1; break;
      case 0x2e:
        if (I32(nm, 0x7c) == 0) {
          I32(nm, 0x7c) = 1;
          PTR(PTR(nm, 0x18), 0x100) = PTR(nm, 0x5c);
          U8(nm, 0x6f) = 1;
          v = NavMap_ScaleVec(tmp, (s32 *)(nm + 0x60));
          I32(nm, 0x70) = v[0]; I32(nm, 0x74) = v[1]; I32(nm, 0x78) = v[2];
        } else if (I32(nm, 0x7c) == 1) {
          I32(nm, 0x7c) = 0;
          PTR(PTR(nm, 0x18), 0x100) = 0;
          U8(nm, 0x6f) = 0;
          I32(nm, 0x70) = 0; I32(nm, 0x74) = 0; I32(nm, 0x78) = 0;
        }
        break;
      case 0x30: U8(nm, 0x6e) ^= 1; break;
      case 0x31: if (NavRoute_Next(PTR(nm, 0x4c), 1)) NavMap_SetObjective(nm); break;
    }
    if (quit) return;
    NavMapCamera_HandleInput(PTR(nm, 0x18));
    View_SetupFromCamera((u8 *)0x004b3548, PTR(nm, 0x18));
    VT(PTR(nm, 0x18), 0x18, void(__fastcall *)(u8 *))(PTR(nm, 0x18));
    RasterArena_Reset();
    RenderList_Clear(g_RenderList);
    if (U8(nm, 0x6c) && g_NavStars) VT(g_NavStars, 4, void(__fastcall *)(u8 *))(g_NavStars);
    if (U8(nm, 0x6e) && g_NavDust) VT(g_NavDust, 4, void(__fastcall *)(u8 *))(g_NavDust);
    if (U8(nm, 0x6d)) { NavMap_DrawTerrain(nm); NavMap_DrawGrid(nm); }
    NavItems_DrawAll(nm + 0x44);
    RenderList_Sort(g_RenderList);
    RenderList_Draw(g_RenderList);
    u8 *scr = g_Screen;
    s32 clip[4] = {I32(scr, 4), I32(scr, 8), I32(scr, 0xc), I32(scr, 0x10)};
    I32(scr, 4) = 0x32;
    I32(g_Screen, 8) = 0x32;
    I32(g_Screen, 0xc) = 0x1f4;
    I32(g_Screen, 0x10) = 0x5a;
    Surface_Clear(g_Screen, 0);
    Surface_DrawLine(g_Screen, 0, 0, 0x1c1, 0, 0, 0x17);
    Surface_DrawLine(g_Screen, 0x1c1, 0, 0x1c1, 0x27, 0, 0x17);
    Surface_DrawLine(g_Screen, 0x1c1, 0x27, 0, 0x27, 0, 0x17);
    Surface_DrawLine(g_Screen, 0, 0x27, 0, 0, 0, 0x17);
    I32(g_Screen, 4) = clip[0]; I32(g_Screen, 8) = clip[1]; I32(g_Screen, 0xc) = clip[2]; I32(g_Screen, 0x10) = clip[3];
    u8 *d = PTR(nm, 0x14);
    Font_DrawString(g_Screen, I32(d, 0), I32(d, 4) + 0xa, PTR(nm, 0), (const char *)d + 8, COL);
    sprintf_(buf, (const char *)PTR(nm, 0x14) + 0x30, PTR(nm, 8) + 9);
    d = PTR(nm, 0x14);
    Font_DrawString(g_Screen, I32(d, 0x28), I32(d, 0x2c) + 0xa, PTR(nm, 0), buf, COL);
    sprintf_(buf, (const char *)PTR(nm, 0x14) + 0xa8, I32(PTR(nm, 0x18), 0x104) * g_NavScale);
    d = PTR(nm, 0x14);
    Font_DrawString(g_Screen, I32(d, 0xa0), I32(d, 0xa4) + 0xa, PTR(nm, 0), buf, COL);
    u8 *ro = NavMap_RouteOrderNumber(nm);
    sprintf_(buf, (const char *)PTR(nm, 0x14) + 0x58, ro);
    d = PTR(nm, 0x14);
    Font_DrawString(g_Screen, I32(d, 0x50), I32(d, 0x54) + 0xa, PTR(nm, 4), buf, COL);
    const char *msg = MessageList_Get(PTR(nm, 8) + 0x2b, I32(PTR(nm, 0x4c), 0x14));
    sprintf_(buf, (const char *)PTR(nm, 0x14) + 0x80, msg);
    d = PTR(nm, 0x14);
    Font_DrawString(g_Screen, I32(d, 0x78), I32(d, 0x7c) + 0xa, PTR(nm, 4), buf, COL);
    sprintf_(buf, (const char *)PTR(nm, 0x14) + 0xd0, I32(nm, 0x60) >> 8, I32(nm, 0x64) >> 8, I32(nm, 0x68) >> 8);
    d = PTR(nm, 0x14);
    Font_DrawString(g_Screen, I32(d, 0xc8), I32(d, 0xcc) + 0xa, PTR(nm, 4), buf, COL);
    if (PTR(nm, 0x50)) {
      if (g_Language == 0) sprintf_(buf, (const char *)0x004a3f6c, PTR(nm, 0x50) + 4);
      Font_DrawString(g_Screen, 0x14a, 0x37, PTR(nm, 4), buf, COL);
    }
    if (g_NavTarget) NavMap_DrawTargetInfo(nm);
    u8 *ov = PTR(PTR(nm, 0xc), 0x119);
    if (ov) Shape_Draw(g_Screen, ov, 0, 0, 0);
    g_Present(g_Screen, 0, 0, I32(g_Screen, 0xc), I32(g_Screen, 0x10));
  } while (!quit);
}

/* 00445060 */
void __thiscall NavMap_Run(u8 *nm, u8 *cam) {
  PTR(nm, 0x18) = cam;
  g_NavMapFlag = 0;
  u8 *ship = Mission_GetPlayerShip();
  PTR(nm, 0x5c) = ship;
  I32(nm, 0x60) = I32(ship, 0x28); I32(nm, 0x64) = I32(ship, 0x2c); I32(nm, 0x68) = I32(ship, 0x30);
  g_NavTarget = 0;
  NavItems_Build(nm + 0x44, nm);
  NavRoute_LoadCurrent(PTR(nm, 0x4c));
  NavMap_SetObjective(nm);
  u8 *r = PTR(nm, 0x4c);
  if (!NavRoute_IsSelectable(r, I32(r, 8)) && NavRoute_Next(PTR(nm, 0x4c), 1)) NavMap_SetObjective(nm);
  u8 *tn = g_Mission + 0x2eb;
  if (*tn) {
    u8 *o = Object_Spawn(tn);
    g_NavTerrain = o;
    I32(o, 0x30) = 0; I32(o, 0x2c) = 0; I32(o, 0x28) = 0;
    Matrix3_SetIdentity(g_NavTerrain + 0x34);
  }
  NavMap_Draw(nm);
  NavItems_Free(nm + 0x44);
  if (g_NavTerrain) VT(g_NavTerrain, 0, void(__thiscall *)(u8 *, s32))(g_NavTerrain, 1);
  g_NavTerrain = 0;
}

const Hook navmap_hooks[] = {
  {0x00444fc0, (void *)NavMapView_Init, "NavMapView_Init"}, {0x00445060, (void *)NavMap_Run, "NavMap_Run"},
  {0x00445150, (void *)NavMap_Draw, "NavMap_Draw"}, {0x004456b0, (void *)NavMap_DrawTerrain, "NavMap_DrawTerrain"},
  {0x004456d0, (void *)NavMap_DrawGrid, "NavMap_DrawGrid"}, {0x00445da0, (void *)NavMap_DrawLine3D, "NavMap_DrawLine3D"},
  {0x00445f80, (void *)NavMap_ClipToView, "NavMap_ClipToView"}, {0x004462e0, (void *)NavMap_RouteOrderNumber, "NavMap_RouteOrderNumber"},
  {0x00446380, (void *)NavMap_DrawTargetInfo, "NavMap_DrawTargetInfo"}, {0x00446730, (void *)NavMap_SetObjective, "NavMap_SetObjective"},
  {0x00445d80, (void *)NavLine_ctor, "NavLine_ctor"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a nav map over a random mission, layout, route, camera,
   target and screen; every callee is a stub that folds its arguments
   (the trace log keeps only the first 256 calls) */
static u8 g_nm_ar[0xa00];
enum { NM_NM = 0, NM_MIS = 0x80 /* 0x2ec */, NM_SPOT = 0x380, NM_SCR = 0x400, NM_OBJ = 0x420 /* 2 x 0xe0 */, NM_SHP = 0x600,
  NM_CAM = 0x620 /* 0x110 */, NM_TER = 0x740, NM_STAR = 0x780, NM_SHIP = 0x7a0, NM_A = 0x7e0, NM_D = 0x810, NM_D2 = 0x850,
  NM_STR = 0x880, NM_MSG = 0x8c0, NM_FONT = 0x900, NM_VEC = 0x910, NM_PART = 0x930, NM_ITEM = 0x980 };
static void *g_nm_vt[2], *g_nm_cvt[8];
static u32 g_nm_k, g_nm_n, g_nm_seen, g_nm_poll, g_nm_lim;
static u32 g_nm_sp;
#define NB(o) (g_nm_ar + (o))
static u32 nmh(u32 k) { u32 x = g_nm_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 nms(s32 lo, s32 hi) { return lo + (s32)(nmh(g_nm_n++) % (u32)(hi - lo + 1)); }
static s32 nmr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void nm_fold(u32 v) {
  if (v - (g_nm_sp - 0x10000) < 0x20000) v = 0x57ac0000;   /* a stack address */
  g_nm_seen = g_nm_seen * 31 + v;
}
static void nm_folds(const u8 *s) { for (int i = 0; i < 40 && s[i]; i++) nm_fold(s[i]); }
static s32 nm_ret(void) { return (s32)nmh(0x1000 + g_nm_n++); }
#define ANYC(n) static s32 nm_c##n(u32 ecx, const u32 *a) { (void)ecx; for (int i = 0; i < n; i++) nm_fold(a[i]); return nm_ret(); }
#define ANYT(n) static s32 nm_t##n(u32 ecx, const u32 *a) { nm_fold(ecx); for (int i = 0; i < n; i++) nm_fold(a[i]); return nm_ret(); }
ANYC(0) ANYC(1) ANYC(3) ANYC(5) ANYC(7) ANYT(0) ANYT(1) ANYT(2)
static s32 nm_poll(u32 ecx, const u32 *a) {
  static const s32 keys[] = {0x14, 0x19, 0x1f, 0x22, 0x2e, 0x2e, 0x30, 0x31, 0, 5, 0x14};
  g_Key = g_nm_poll++ >= g_nm_lim ? (nms(0, 1) ? 1 : 0x1c) : keys[nms(0, 10)];
  nm_fold((u32)g_Key);
  return 0;
}
static s32 nm_add(u32 ecx, const u32 *a) { nm_fold(ecx); for (int i = 0; i < 8; i++) nm_fold(((u32 *)a[0])[i]); return 0; }
static s32 nm_clear(u32 ecx, const u32 *a) { u8 *s = (u8 *)a[0]; nm_fold(a[0]); nm_fold(a[1]); for (int i = 1; i < 5; i++) nm_fold(((u32 *)s)[i]); return 0; }
static s32 nm_text(u32 ecx, const u32 *a) { for (int i = 0; i < 6; i++) nm_fold(a[i]); nm_folds((const u8 *)a[4]); for (int i = 1; i < 5; i++) nm_fold(((u32 *)a[0])[i]); return 0; }
/* the arguments a format takes (only those are on the stack) */
static int fmt_args(const char *f) {
  int n = 0;
  for (int i = 0; i < 64 && f[i]; i++) if (f[i] == '%') { if (f[i + 1] == '%') i++; else n++; }
  return n < 4 ? n : 4;
}
static s32 nm_sprintf(u32 ecx, const u32 *a) {
  u32 x = 0x2545;
  int n = fmt_args((const char *)a[1]);
  nm_fold(a[1]);
  for (int i = 2; i < 2 + n; i++) { nm_fold(a[i]); x = x * 33 + a[i]; }
  char *b = (char *)a[0];
  for (int i = 0; i < 8; i++) b[i] = (char)('a' + ((x >> (i * 4)) & 15));
  b[8] = 0;
  return 8;
}
static s32 nm_msg(u32 ecx, const u32 *a) { nm_fold(ecx); nm_fold(a[0]); return (s32)(NB(NM_MSG) + (a[0] & 7)); }
static s32 nm_part(u32 ecx, const u32 *a) { nm_fold(ecx); nm_fold(a[0]); return nms(0, 2) ? (s32)NB(NM_PART) : 0; }
static s32 nm_ship(u32 ecx, const u32 *a) { return (s32)NB(NM_SHIP); }
static s32 nm_spawn(u32 ecx, const u32 *a) { nm_fold(a[0]); return (s32)NB(NM_TER); }
static s32 nm_mul(u32 ecx, const u32 *a) {
  s32 *v = (s32 *)a[0], t0 = v[0], t1 = v[1], t2 = v[2];
  nm_fold(a[1]); nm_fold((u32)t0); nm_fold((u32)t1); nm_fold((u32)t2);
  v[0] = t0 - (t2 >> 2); v[1] = t1 + (t0 >> 3); v[2] = t2 + (t1 >> 3);
  return 0;
}
static s32 nm_muldiv(u32 ecx, const u32 *a) { for (int i = 0; i < 3; i++) nm_fold(a[i]); return (s32)(nmh(0x2000 + ((a[0] ^ a[1] * 3 ^ a[2] * 7) & 0xfff)) % 0x40000) - 0x20000; }
static s32 nm_fm(u32 ecx, const u32 *a) { nm_fold(a[0]); nm_fold(a[1]); return (s32)(((long long)(s32)a[0] * (s32)a[1]) >> 16); }
static s32 nm_fmto(u32 ecx, const u32 *a) {
  s32 x = *(s32 *)a[1], y = *(s32 *)a[2];
  nm_fold(a[0]); nm_fold((u32)x); nm_fold((u32)y);
  *(s32 *)a[0] = (s32)(((long long)x * y) >> 16);
  return (s32)a[0];
}
static s32 nm_next(u32 ecx, const u32 *a) { nm_fold(ecx); nm_fold(a[0]); return nms(0, 3) ? (s32)(NB(NM_OBJ) + 0xe0 * nms(0, 1)) : 0; }
static s32 nm_scale(u32 ecx, const u32 *a) { s32 *o = (s32 *)a[0], *i = (s32 *)a[1]; nm_fold(a[1]); for (int k = 0; k < 3; k++) o[k] = (i[k] >> 3) ^ k; return (s32)a[0]; }
static s32 nm_bit(u32 ecx, const u32 *a) { nm_fold(ecx); nm_fold(a[0]); return nms(0, 1); }
static int t_navmap(void) {
  static TraceDef defs[] = {
    {0x4083f0, 0, 0, 1, 0, 0, nm_poll}, {0x439520, 0, 1, 0, 0, 0, nm_t0}, {0x430460, 0, 1, 0, 0, 0, nm_t0}, {0x486e80, 1, 1, 0, 0, 0, nm_t1},
    {0x470110, 0, 0, 1, 0, 0, nm_c0}, {0x470050, 0, 1, 0, 0, 0, nm_t0}, {0x46ff80, 0, 1, 0, 0, 0, nm_t0}, {0x46fed0, 0, 1, 0, 0, 0, nm_t0},
    {0x46fe80, 1, 1, 0, 0, 0, nm_add}, {0x470090, 2, 1, 0, 0, 0, nm_t2}, {0x4735a8, 2, 0, 1, 0, 0, nm_clear}, {0x470bd9, 7, 0, 1, 0, 0, nm_c7},
    {0x471714, 5, 0, 1, 0, 0, nm_c5}, {0x4753e1, 6, 0, 1, 0, 0, nm_text}, {0x490820, 3, 0, 1, 0, 0, nm_sprintf}, {0x490a00, 1, 0, 1, 0, 0, nm_c1},
    {0x44c480, 1, 1, 0, 0, 0, nm_msg}, {0x44f120, 1, 1, 0, 0, 0, nm_part}, {0x48cc10, 1, 1, 0, 0, 0, nm_t1}, {0x450e20, 0, 0, 1, 0, 0, nm_ship},
    {0x434ec0, 1, 0, 1, 0, 0, nm_spawn}, {0x46e0d0, 0, 1, 0, 0, 0, nm_t0}, {0x46f683, 2, 0, 1, 0, 0, nm_mul}, {0x46f320, 3, 0, 1, 0, 0, nm_c3},
    {0x46eade, 3, 0, 1, 0, 0, nm_muldiv}, {0x46eacf, 2, 0, 1, 0, 0, nm_fm}, {0x427dd0, 3, 0, 1, 0, 0, nm_fmto}, {0x44b500, 1, 1, 0, 0, 0, nm_t1},
    {0x44b530, 0, 1, 0, 0, 0, nm_t0}, {0x44b730, 0, 1, 0, 0, 0, nm_t0}, {0x44b560, 1, 1, 0, 0, 0, nm_next}, {0x44a070, 2, 0, 1, 0, 0, nm_scale},
    {0x468e20, 0, 1, 0, 0, 0, nm_t0}, {0x468ea0, 1, 1, 0, 0, 0, nm_bit}, {0x468f50, 1, 1, 0, 0, 0, nm_bit}, {0x468fd0, 1, 1, 0, 0, 0, nm_bit},
    {0, 0, 1, 0, 0, 0, nm_t0},   /* 36: camera vt +0x18 */
    {0, 0, 1, 0, 0, 0, nm_t0},   /* 37: object vt +4 (stars, dust, terrain) */
    {0, 1, 1, 0, 0, 0, nm_t1},   /* 38: object vt +0 (delete) */
    {0, 5, 0, 1, 0, 0, nm_c5},   /* 39: present */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x49f97c, 4}, {0x49f9bc, 4}, {0x4a2208, 4}, {0x4a26e0, 4}, {0x4a270c, 8}, {0x4a3f5c, 0x10}, {0x4a41ac, 4},
    {0x4a95d0, 4}, {0x4a9720, 4}, {0x4a9b80, 4}, {0x4ab280, 4}, {0x4b0bb0, 0x8d4}, {0x4b3548, 0x70}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0x980 };
  static u8 save[sizeof g_nm_ar], mout[2][sizeof g_nm_ar], gsave[NG], gin[NG], gout[2][NG];
  #define NMG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *g = (u8 *)rg[r][0] + i; body; } }
  NMG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof navmap_hooks / sizeof navmap_hooks[0] - 1 };
  for (int it = 0; it < 12000; it++) {
    const Hook *hk = &navmap_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_nm_ar, sizeof g_nm_ar);
    g_nm_vt[0] = g_trace_thunks[38]; g_nm_vt[1] = g_trace_thunks[37];
    for (int i = 0; i < 8; i++) g_nm_cvt[i] = 0;
    g_nm_cvt[6] = g_trace_thunks[36];
    u8 *nm = NB(NM_NM), *m = NB(NM_MIS), *cam = NB(NM_CAM);
    /* the mission: spots, route, layouts, terrain name */
    s32 nspot = nmr(1, 8);
    I32(m, 0x23) = nspot; PTR(m, 0x27) = NB(NM_SPOT);
    u8 *ro = m + 0x95;
    I32(ro, 8) = nmr(0, 9); I32(ro, 0xc) = (s32)(0xfeed00a0u + (u32)nmr(0, 13)); I32(ro, 0x14) = nmr(0, 3) ? nmr(0, 9) : -1;
    I32(ro, 0x10) = nmr(-1, nspot - 1);
    for (int l = 0; l < 2; l++) {
      u8 *ly = m + (l ? 0x1ce : 0xb1);
      I32(ly, 0x10) = nmr(1, 8); I32(ly, 0x14) = nmr(0, 3); I32(ly, 0x18) = nmr(0, 3);
      PTR(ly, 0x119) = nmr(0, 1) ? (u8 *)(0x00ad0000 + 0x10 * nmr(0, 15)) : 0;
      static const char *const fm[5] = {"Mission %s", "Route %s", "Msg %s", "Scale %d", "%d, %d, %d"};
      static const u16 fo[5] = {0x30, 0x58, 0x80, 0xa8, 0xd0};
      for (int k = 0; k < 5; k++) { char *d = (char *)ly + 0x21 + fo[k]; const char *q = fm[k]; while ((*d++ = *q++) != 0) {} }
      ly[0x21 + 8 + nmr(0, 0x20)] = 0;
    }
    U8(m, 0x2eb) = (u8)(nmr(0, 1) ? 0 : 0x41);
    for (int i = 0; i < 4; i++) PTR(NB(NM_FONT), 4 * i) = (u8 *)(0x00ae0000 + 0x100 * i);
    /* the nav map */
    s32 alt = nmr(0, 1);
    PTR(nm, 0) = (u8 *)0x00ae0000; PTR(nm, 4) = (u8 *)0x00ae0100;
    PTR(nm, 8) = m; PTR(nm, 0xc) = m + (alt ? 0x1ce : 0xb1); PTR(nm, 0x10) = PTR(nm, 0xc); PTR(nm, 0x14) = PTR(nm, 0xc) + 0x21;
    PTR(nm, 0x18) = cam; PTR(nm, 0x4c) = ro;
    PTR(nm, 0x50) = nmr(0, 1) ? NB(NM_PART) : 0; PTR(nm, 0x5c) = NB(NM_SHIP);
    for (int k = 0; k < 3; k++) { I32(nm, 0x60 + 4 * k) = nmr(-0x100000, 0x100000); I32(nm, 0x70 + 4 * k) = nmr(-0x40000, 0x40000); }
    for (int k = 0; k < 4; k++) U8(nm, 0x6c + k) = (u8)nmr(0, 1);
    I32(nm, 0x7c) = nmr(0, 2);
    /* the camera, objects and target */
    PTR(cam, 0) = (u8 *)g_nm_cvt; I32(cam, 0x104) = nmr(0x80, 0x8000);
    PTR(NB(NM_TER), 0) = (u8 *)g_nm_vt; PTR(NB(NM_STAR), 0) = (u8 *)g_nm_vt; PTR(NB(NM_STAR) + 0x10, 0) = (u8 *)g_nm_vt;
    for (int k = 0; k < 3; k++) I32(NB(NM_SHIP), 0x28 + 4 * k) = nmr(-0x100000, 0x100000);
    for (int j = 0; j < 2; j++) {
      u8 *o = NB(NM_OBJ) + 0xe0 * j;
      for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) = nmr(-0x100000, 0x100000);
      PTR(o, 0x94) = NB(NM_STR) - 0x5c7; PTR(o, 0xa0) = NB(NM_A); PTR(o, 0xa4) = NB(NM_D);
      I32(o, 0xd0) = nmr(0, 1) ? (s32)0xbeef0003 : 2; I32(o, 0xd4) = nmr(0, 7);
    }
    for (int k = 0; k < 8; k++) PTR(NB(NM_SHP), 4 * k) = (u8 *)(0x00af0000 + 0x40 * k);
    for (int q = 0; q < 0x30; q += 4) { I32(NB(NM_A), q) = nmr(0, 1); I32(NB(NM_D), q) = nmr(0, 12); I32(NB(NM_D2), q) = nmr(0, 0x40); }
    PTR(NB(NM_D), 8) = NB(NM_D2); I32(NB(NM_D), 0x20) = nmr(0, 0x100);
    NB(NM_STR)[nmr(0, 0x3f)] = 0;
    I32(NB(NM_SCR), 4) = nmr(0, 50); I32(NB(NM_SCR), 8) = nmr(0, 50); I32(NB(NM_SCR), 0xc) = nmr(320, 640); I32(NB(NM_SCR), 0x10) = nmr(200, 480);
    /* globals */
    NMG(*g = (u8)rng_next());
    GLOBAL(0x49f97c, u8 *P32) = NB(NM_SCR); GLOBAL(0x49f9bc, void *P32) = g_trace_thunks[39]; GLOBAL(0x4a2208, u8 *P32) = NB(NM_SHP);
    g_NavDust = nmr(0, 1) ? NB(NM_STAR) + 0x10 : 0; g_NavStars = nmr(0, 1) ? NB(NM_STAR) : 0;
    u8 *tgt = NB(NM_OBJ) + 0xe0 * nmr(0, 1);
    g_NavTarget = x == 0x00446380 || nmr(0, 1) ? tgt : 0; g_NavTerrain = nmr(0, 1) ? NB(NM_TER) : 0;
    g_TgtAnimFrame = nmr(0, 6); g_TgtAnimFor = nmr(0, 2) ? tgt : NB(NM_OBJ) + 0xe0 * nmr(0, 1);
    GLOBAL(0x4a41ac, u8 *P32) = m; GLOBAL(0x4a95d0, u8 *P32) = NB(NM_FONT); g_Language = nmr(0, 3) ? 0 : 1; g_FrameTicks = nmr(0, 0x20);
    g_GridHalf = nmr(0x40, 0x4000); g_NavInit = (u8)nmr(0, 3); g_NavScale = nmr(1, 8); g_NavInit2 = (u8)nmr(0, 1); g_TgtAnimTimer = nmr(0, 0x20);
    g_ViewCx = (s16)nmr(0, 640); g_ViewCy = (s16)nmr(0, 480); g_ViewFx = nmr(0x100, 0x20000); g_ViewFy = nmr(0x100, 0x20000);
    for (int k = 0; k < 3; k++) g_ViewPos[k] = nmr(-0x40000, 0x40000);
    for (int k = 0; k < 4; k++) GLOBAL(0x4b3598 + 4 * k, s32) = nmr(0x2000, 0x10000);
    g_ViewNear = nmr(0x100, 0x1000);
    NMG(gin[o] = *g);
    u32 seed = rng_next(), lim = (u32)nmr(0, 3), a1 = rng_next();
    s32 args[6];
    for (int k = 0; k < 6; k++) args[k] = k % 3 == 1 ? nmr(-0x10000, 0x80000) : nmr(-0x80000, 0x80000);
    for (int k = 0; k < 3; k++) I32(NB(NM_VEC), 4 * k) = k == 1 ? nmr(-0x10000, 0x80000) : nmr(-0x80000, 0x80000);
    for (u32 i = 0; i < sizeof g_nm_ar; i++) save[i] = g_nm_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_nm_ar; i++) g_nm_ar[i] = save[i];
      NMG(*g = gin[o]);
      u32 here; g_nm_sp = (u32)&here;
      g_nm_seen = 0; g_nm_k = seed; g_nm_n = 0; g_nm_poll = 0; g_nm_lim = lim;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x00444fc0: ((void(__thiscall *)(u8 *, u32))fn)(nm, a1); break;
        case 0x00445060: ((void(__thiscall *)(u8 *, u8 *))fn)(nm, cam); break;
        case 0x00445da0: ((void(__thiscall *)(u8 *, s32, s32, s32, s32, s32, s32, u8 *, u32))fn)(nm, args[0], args[1], args[2], args[3], args[4], args[5], NB(NM_ITEM), a1); break;
        case 0x00445f80: ret[s] = ((u8(__thiscall *)(u8 *, s32 *, s32, s32, s32))fn)(nm, (s32 *)NB(NM_VEC), args[3], args[4], args[5]); break;
        case 0x004462e0: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(nm); break;
        default: ((void(__fastcall *)(u8 *))fn)(nm); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_nm_seen;
      NMG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_nm_ar; i++) mout[s][i] = g_nm_ar[i];
    }
    int d = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    NMG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_nm_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  NMG(*g = gsave[o]);
  return bad;
}
const Test navmap_tests[] = {{"nav map", t_navmap}, {0}};
#else
const Test navmap_tests[] = {{0}};
#endif
