/* The frame driver: camera rendering, the view setup, object-list drawing.
   Ported from the assembly. A camera: +0 vtable (+0x18 background), +0x7c
   its surface (0: not rendering). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))
s32 *__thiscall Matrix3_Copy(s32 *dst, const s32 *src);
#define Surface_Clear ORIG(0x004735a8, void(__cdecl *)(void *, u32))   /* through the address: traceable */

#define g_View ((u8 *)0x004b3548)
#define g_ObjectList ((u8 *)0x004b2540)
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_DrawTarget GLOBAL(0x0049f980, u8 *P32)       /* +0 surface, +4 last column */
typedef void(__cdecl *PresentFn)(u8 *, s32, s32, s32, s32);
#define g_Present NAT(GLOBAL(0x0049f9bc, PresentFn P32))
#define g_BackColour GLOBAL(0x004a26f8, u8)
#define g_OverlayOn GLOBAL(0x0049f990, u8)
#define g_Overlay GLOBAL(0x004a3298, u8 *P32)
#define g_OverlayFlag GLOBAL(0x0049f98c, u8)
#define g_ScreenWidth GLOBAL(0x004a32ac, s32)
#define g_HudMessages ((u8 *)0x004ab128)
#define T(a) GLOBAL(a, u64)                        /* frame timing stamps */
#define Timer_Read ORIG(0x0041f520, u64(__cdecl *)(void))
#define Overlay_Draw ORIG(0x00431390, void(__cdecl *)(u8 *, u32))
#define Overlay_Begin ORIG(0x00404a70, u8 *(__cdecl *)(void))
#define Overlay_End ORIG(0x00404b20, void(__cdecl *)(void))
#define RasterArena_Reset ORIG(0x00470110, void(__cdecl *)(void))
#define RenderList_Clear ORIG(0x00470050, void(__fastcall *)(u8 *))
#define RenderList_Sort ORIG(0x0046ff80, void(__fastcall *)(u8 *))
#define RenderList_Draw ORIG(0x0046fed0, void(__fastcall *)(u8 *))
#define HudMessage_Draw ORIG(0x00459500, void(__fastcall *)(u8 *))
#define Debug_Draw420fe0 ORIG(0x00420fe0, void(__cdecl *)(void))
#define Debug_DrawFrameStats ORIG(0x00420ae0, void(__cdecl *)(void))
#define View_Setup ORIG(0x00486e80, void(__thiscall *)(u8 *, u8 *))
#define ObjList_DrawAll ORIG(0x00486af0, void(__fastcall *)(u8 *))

/* 00486e80: the view takes the camera's viewport (+4..+0x14), position
   (+0x18), orientation (+0x24) and projection (+0x48..+0x68); +0x68 = cam */
void __thiscall View_SetupFromCamera(u8 *v, u8 *cam) {
  for (int i = 0; i < 5; i++) I32(v, 4 * i) = I32(cam, 4 + 4 * i);
  for (int i = 0; i < 3; i++) I32(v, 0x14 + 4 * i) = I32(cam, 0x18 + 4 * i);
  Matrix3_Copy((s32 *)(v + 0x20), (const s32 *)(cam + 0x24));
  for (int i = 0; i < 9; i++) I32(v, 0x44 + 4 * i) = I32(cam, 0x48 + 4 * i);
  I32(v, 0x68) = (s32)cam;
}
/* 00486c70: every object of the bucket (+0x10 first, +0x10 next) draws */
void __fastcall ObjectBucket_DrawAll(u8 *b) {
  for (u8 *o = PTR(b, 0x10); o; o = PTR(o, 0x10)) VT(o, 4, void(__fastcall *)(u8 *))(o);
}
/* 00486af0 */
void __fastcall ObjectList_DrawAll(u8 *l) { ObjectBucket_DrawAll(PTR(l, 0)); }
/* 0048c910: through the appearance instance (+0x20) */
void __fastcall SpaceObject_Draw(u8 *o) { u8 *a = PTR(o, 0x20); if (a) VT(a, 4, void(__fastcall *)(u8 *))(a); }
/* 0048cfc0 */
void __fastcall CameraBase_ClearBackground(u8 *cam) { u8 *s = PTR(cam, 0x7c); if (s) Surface_Clear(s, 0x11); }
/* 0042eaf0 */
void __fastcall Camera_DrawBackground(u8 *cam) { (void)cam; Surface_Clear(g_Screen, g_BackColour); }
/* 0048cfe0: render into the camera's own surface and present it */
void __fastcall CameraBase_Render(u8 *cam) {
  if (!PTR(cam, 0x7c)) return;
  View_Setup(g_View, cam);
  VT(cam, 0x18, void(__fastcall *)(u8 *))(cam);
  RasterArena_Reset();
  RenderList_Clear(g_RenderList);
  ObjList_DrawAll(g_ObjectList);
  RenderList_Sort(g_RenderList);
  RenderList_Draw(g_RenderList);
  u8 *s = PTR(cam, 0x7c);
  g_Present(s, I32(s, 4), I32(s, 8), I32(s, 0xc), I32(s, 0x10));
}
/* 0042eb10: the main view, timed stage by stage. With the overlay on (a
   movie in the cockpit?) the overlay is drawn and the draw target becomes
   what Overlay_Begin gives (or stays the screen, 640 wide); else the
   camera's background. Then the scene, HUD messages and debug text, and
   the present (or Overlay_End when the target was switched). */
void __fastcall Camera_Render(u8 *cam) {
  if (!PTR(cam, 0x7c)) return;
  u8 *screen = PTR(g_DrawTarget, 0);
  T(0x4ab628) = Timer_Read();
  View_Setup(g_View, cam);
  if (g_OverlayOn && g_Overlay) {
    Overlay_Draw(g_Overlay, g_BackColour);
    g_OverlayFlag = 0;
    I32(g_DrawTarget, 0) = (s32)Overlay_Begin();
    if (!PTR(g_DrawTarget, 0)) { I32(g_DrawTarget, 0) = (s32)screen; I32(g_DrawTarget, 4) = 0x27f; }
    else I32(g_DrawTarget, 4) = g_ScreenWidth - 1;
  } else VT(cam, 0x18, void(__fastcall *)(u8 *))(cam);
  T(0x4ab630) = Timer_Read();
  RasterArena_Reset();
  RenderList_Clear(g_RenderList);
  ObjList_DrawAll(g_ObjectList);
  T(0x4ab658) = Timer_Read();
  RenderList_Sort(g_RenderList);
  T(0x4ab640) = Timer_Read();
  RenderList_Draw(g_RenderList);
  T(0x4ab648) = T(0x4ab660);
  T(0x4ab660) = Timer_Read();
  HudMessage_Draw(g_HudMessages);
  Debug_Draw420fe0();
  Debug_DrawFrameStats();
  T(0x4ab638) = Timer_Read();
  if (PTR(g_DrawTarget, 0) != screen) {
    Overlay_End();
    g_OverlayFlag = 1;
    I32(g_DrawTarget, 0) = (s32)screen; I32(g_DrawTarget, 4) = 0x27f;
  } else {
    u8 *s = g_Screen;
    g_Present(s, 0, 0, I32(s, 0xc), I32(s, 0x10));
  }
  T(0x4ab650) = Timer_Read();
}

#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define SpaceObj_Draw ORIG(0x0048c910, void(__fastcall *)(u8 *))
#define Trail_Draw ORIG(0x0044b8c0, void(__thiscall *)(u8 *, s32))
#define g_CockpitView GLOBAL(0x004a2d94, u8)
#define g_CockpitView2 GLOBAL(0x004a2d98, u8)
#define g_ShowOwnShip GLOBAL(0x004a2da0, u8)
#define g_DrawingParts GLOBAL(0x004a7f94, u8)      /* 0 while a ship draws its turrets */
static void draw1(u8 *o) { VT(o, 4, void(__fastcall *)(u8 *))(o); }
/* 0042f610 */
void __fastcall Turret_Draw(u8 *t) { SpaceObj_Draw(t); draw1(PTR(t, 0x94)); }
/* 004236a0 */
void __fastcall GroundTurret_Draw(u8 *t) { SpaceObj_Draw(t); draw1(PTR(t, 0x8c)); draw1(PTR(t, 0x90)); }
/* 00449c80: not while the mount (+0x74) is destroyed (+0xe8) */
void __fastcall FighterTurret_Draw(u8 *t) { if (!U8(PTR(t, 0x74), 0xe8)) SpaceObj_Draw(t); }
/* visible: not flagged (+0xc5) or flagged visible (+0xc6) */
static int shown(u8 *o) { return !U8(o, 0xc5) || U8(o, 0xc6); }
/* 0043a760: the appearance, then the trail (+0xb4) at +0xb0 */
void __fastcall Missile_Draw(u8 *m) {
  u8 *a = PTR(m, 0x20);
  if (a && shown(m)) draw1(a);
  if (U8(m, 0xa8) && U8(PTR(m, 0x20), 0xc) && I32(m, 0xb0) >= 0 && shown(m)) Trail_Draw(PTR(m, 0xb4), I32(m, 0xb0));
}
/* a bucket's objects (+0x10 first / next): vt +8 then vt +4 (the vtable
   read once, before both) */
static void draw_parts(u8 *bucket) {
  for (u8 *o = PTR(bucket, 0x10); o; o = PTR(o, 0x10)) {
    void *P32 *vt = *(void *P32 *P32 *)o;
    ((void(__fastcall *)(u8 *))vt[2])(o);
    ((void(__fastcall *)(u8 *))vt[1])(o);
  }
}
/* 0046c240: not the player's ship (0xbeef0001) seen from the cockpit; the
   appearance, the engine trails (+0xb4[+0xb8] at +0xb0), then the parts
   (+0x9c): a capital ship's (0xbeef0003) two lists, else the array +0x88
   ([+8] +0x40 of them) */
void __fastcall Ship_Draw(u8 *sh) {
  if (I32(sh, 0xd0) == (s32)0xbeef0001 && (g_CockpitView || g_CockpitView2) && !g_ShowOwnShip) return;
  u8 *a = PTR(sh, 0x20);
  if (a && shown(sh)) draw1(a);
  if (U8(sh, 0xa8) && PTR(sh, 0xb4) && U8(PTR(sh, 0x20), 0xc) && I32(sh, 0xb0) >= 0 && shown(sh) && !U8(sh, 0x7d))
    for (s32 i = 0; i < I32(sh, 0xb8); i++) Trail_Draw(PTR(PTR(sh, 0xb4), 4 * i), I32(sh, 0xb0));
  g_DrawingParts = 0;
  u8 *w = PTR(sh, 0x9c);
  if (I32(sh, 0xd0) == (s32)0xbeef0003) {
    if (PTR(w, 0x10)) draw_parts(PTR(w, 0x10));
    if (PTR(w, 0x14)) draw_parts(PTR(w, 0x14));
  } else if (PTR(w, 0x88)) {
    for (s32 i = 0; i < I32(PTR(w, 8), 0x40); i++) draw1(PTR(PTR(PTR(sh, 0x9c), 0x88), 4 * i));
  }
  g_DrawingParts = 1;
}

/* 0046e060: a 3x4 matrix from an orientation (transposed) and a position
   (returns m[5], left in eax) */
s32 __thiscall Matrix34_FromOrientPos(s32 *out, const s32 *m, const s32 *pos) {
  for (int r = 0; r < 3; r++) { out[4 * r] = m[r]; out[4 * r + 1] = m[r + 3]; out[4 * r + 2] = m[r + 6]; out[4 * r + 3] = pos[r]; }
  return m[5];
}
#define Mat34_FromOrientPos ORIG(0x0046e060, s32(__thiscall *)(s32 *, const s32 *, const s32 *))
#define ResetFaces ORIG(0x00487c10, void(__fastcall *)(u8 *))
#define SelectLod ORIG(0x00487ac0, u32(__thiscall *)(u8 *, s32))
/* 00487bd0: the instance's to-world matrix (+0x6c) from its object (+8) */
s32 __fastcall PolyApprInst_UpdateToWorld(u8 *pi) { u8 *o = PTR(pi, 8); return Mat34_FromOrientPos((s32 *)(pi + 0x6c), (const s32 *)(o + 0x34), (const s32 *)(o + 0x28)); }
/* 00487bf0 */
void __fastcall PolyApprInst_PrepareFrame(u8 *pi) { ORIG(0x00487bd0, s32(__fastcall *)(u8 *))(pi); ResetFaces(pi); }
/* 004880c0: the nearest LOD (+0x38 = it) gets every face's vt +0x34 (+0x10) */
void __fastcall PolyApprInst_ApplyShadeOverride(u8 *pi) {
  u32 lod = SelectLod(PTR(pi, 4), 0) & 0xff;
  *(u16 *)(pi + 0x38) = (u16)lod;
  u8 *a = PTR(pi, 4), *base = PTR(pi, 0x18);
  s32 n = *(s16 *)(a + 0x4c + 2 * lod);
  const u16 *offs = (const u16 *)PTR(a, 0x2c + 4 * lod);
  if (!offs) return;
  for (s32 i = 0; i < n; i++) { u8 *f = base + offs[i]; VT(f, 0x34, void(__thiscall *)(u8 *, s32))(f, I32(pi, 0x10)); }
}
/* 004884a0: the appearance animates its textures */
u32 __fastcall PolyApprInst_Animate(u8 *pi) { u8 *a = PTR(pi, 4); VT(a, 0xc, void(__fastcall *)(u8 *))(a); return 1; }
/* 0048d380: the base hit test misses (energy, normal, depth zeroed) */
u8 __thiscall ApprInst_HitTest(u8 *pi, u8 *shot, s32 *energy, s32 *normal, s32 *depth) {
  (void)pi; (void)shot; *energy = 0; normal[2] = normal[1] = normal[0] = 0; *depth = 0; return 0;
}

const Hook frame_hooks[] = {
  {0x00486e80, (void *)View_SetupFromCamera, "View_SetupFromCamera"},
  {0x00486c70, (void *)ObjectBucket_DrawAll, "ObjectBucket_DrawAll"}, {0x00486af0, (void *)ObjectList_DrawAll, "ObjectList_DrawAll"},
  {0x0048c910, (void *)SpaceObject_Draw, "SpaceObject_Draw"},
  {0x0048cfc0, (void *)CameraBase_ClearBackground, "CameraBase_ClearBackground"}, {0x0042eaf0, (void *)Camera_DrawBackground, "Camera_DrawBackground"},
  {0x0048cfe0, (void *)CameraBase_Render, "CameraBase_Render"}, {0x0042eb10, (void *)Camera_Render, "Camera_Render"},
  {0x0042f610, (void *)Turret_Draw, "Turret_Draw"}, {0x004236a0, (void *)GroundTurret_Draw, "GroundTurret_Draw"},
  {0x00449c80, (void *)FighterTurret_Draw, "FighterTurret_Draw"}, {0x0043a760, (void *)Missile_Draw, "Missile_Draw"},
  {0x0046c240, (void *)Ship_Draw, "Ship_Draw"},
  {0x0046e060, (void *)Matrix34_FromOrientPos, "FUN_0046e060"}, {0x00487bd0, (void *)PolyApprInst_UpdateToWorld, "PolyApprInst_UpdateToWorld"},
  {0x00487bf0, (void *)PolyApprInst_PrepareFrame, "PolyApprInst_PrepareFrame"}, {0x004880c0, (void *)PolyApprInst_ApplyShadeOverride, "PolyApprInst_ApplyShadeOverride"},
  {0x004884a0, (void *)PolyApprInst_Animate, "PolyApprInst_Animate"}, {0x0048d380, (void *)ApprInst_HitTest, "ApprInst_HitTest"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early) */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u32 g_tick;
static s32 t_timer(u32 ecx, const u32 *a) { (void)ecx; (void)a; extern u32 g_trace_edx; g_trace_edx = g_tick * 7; return (s32)(g_tick++ * 0x10001); }
static u8 g_ovl[0x20];
static s32 g_ovl_ret;
static u32 g_seen;   /* the draw target as the HUD sees it */
static s32 t_hud(u32 ecx, const u32 *a) { (void)ecx; (void)a; g_seen = g_seen * 31 + I32(g_DrawTarget, 0) * 7 + I32(g_DrawTarget, 4); return 0; }
static s32 t_ovl_begin(u32 ecx, const u32 *a) { (void)ecx; (void)a; return g_ovl_ret; }
/* the globals the frame functions touch, saved / randomised / compared */
static const u32 g_fglob[] = {0x49f97c, 0x49f980, 0x49f9bc, 0x4a26f8, 0x49f990, 0x4a3298, 0x49f98c, 0x4a32ac, 0x4a5a48,
  0x4ab628, 0x4ab62c, 0x4ab630, 0x4ab634, 0x4ab638, 0x4ab63c, 0x4ab640, 0x4ab644, 0x4ab648, 0x4ab64c, 0x4ab650, 0x4ab654,
  0x4ab658, 0x4ab65c, 0x4ab660, 0x4ab664};
#define NG (sizeof g_fglob / sizeof g_fglob[0])
static int t_frame(void) {
  int bad = 0;
  static TraceDef defs[] = {
    {0x41f520, 0, 0, 1, 0, 0, t_timer}, {0x486e80, 1, 1, 0}, {0x431390, 2, 0, 1}, {0x404a70, 0, 0, 1, 0, 0, t_ovl_begin},
    {0x404b20, 0, 0, 1}, {0x470110, 0, 0, 1}, {0x470050, 0, 1, 0}, {0x486af0, 0, 1, 0}, {0x46ff80, 0, 1, 0},
    {0x46fed0, 0, 1, 0}, {0x459500, 0, 1, 0, 0, 0, t_hud}, {0x420fe0, 0, 0, 1}, {0x420ae0, 0, 0, 1}, {0x4735a8, 2, 0, 1},
    {0, 5, 0, 1},            /* 14: the present pointer */
    {0, 0, 1, 0},            /* 15: camera vt +0x18 */
    {0, 0, 1, 0},            /* 16: object vt +4 */
  };
  static u8 cam[0x80], surf[0x20], target[8], screen[0x20], objs[4][0x30], bucket[0x20], list[4], aobj[0x30];
  static void *camvt[8], *objvt[2];
  u32 save[NG];
  u8 vsave[0x6c];
  for (u32 k = 0; k < NG; k++) save[k] = GLOBAL(g_fglob[k], u32);
  for (int k = 0; k < 0x6c; k++) vsave[k] = g_View[k];
  for (int it = 0; it < 4000; it++) {
    int which = it % 7;
    u32 gin[NG], gout[2][NG], h[2], seed = rng_next();
    u8 vout[2][0x6c], tgt[2][8];
    for (int k = 0; k < 0x80; k++) cam[k] = (u8)rng_next();
    for (int k = 0; k < 0x20; k++) { surf[k] = (u8)rng_next(); screen[k] = (u8)rng_next(); }
    camvt[6] = g_trace_thunks[15]; objvt[1] = g_trace_thunks[16];
    I32(cam, 0) = (s32)camvt;
    I32(cam, 0x7c) = fr(0, 4) ? (s32)surf : 0;
    /* an object list: list -> bucket -> up to 4 objects; objects with an
       appearance (SpaceObject_Draw) */
    I32(list, 0) = (s32)bucket;
    int no = fr(0, 4);
    I32(bucket, 0x10) = no ? (s32)objs[0] : 0;
    for (int i = 0; i < 4; i++) { I32(objs[i], 0) = (s32)objvt; I32(objs[i], 0x10) = i + 1 < no ? (s32)objs[i + 1] : 0; I32(objs[i], 0x20) = fr(0, 2) ? (s32)aobj : 0; }
    I32(aobj, 0) = (s32)objvt;
    for (u32 k = 0; k < NG; k++) gin[k] = rng_next();
    gin[0] = (u32)screen; gin[1] = (u32)target; gin[2] = (u32)g_trace_thunks[14];
    GLOBAL(0x4a3298, u32) = 0; gin[5] = fr(0, 1) ? (u32)g_ovl : 0; gin[4] &= 1;
    u32 tg0 = fr(0, 1) ? (u32)screen : rng_next();
    g_ovl_ret = fr(0, 1) ? 0 : (s32)g_ovl;
    for (int s = 0; s < 2; s++) {
      for (u32 k = 0; k < NG; k++) GLOBAL(g_fglob[k], u32) = gin[k];
      I32(target, 0) = (s32)tg0; I32(target, 4) = 0x1234;
      for (int k = 0; k < 0x6c; k++) g_View[k] = (u8)(k * 3);
      g_tick = seed & 0xff; g_seen = 0;
      defs[7].addr = which < 2 ? 0x486af0 : 0;   /* ObjectList_DrawAll is under test in case 4 */
      trace_begin(defs, sizeof defs / sizeof defs[0]);
      switch (which) {
        case 0: if (s) Camera_Render(cam); else ORIG(0x42eb10, void(__fastcall *)(u8 *))(cam); break;
        case 1: if (s) CameraBase_Render(cam); else ORIG(0x48cfe0, void(__fastcall *)(u8 *))(cam); break;
        case 2: if (s) CameraBase_ClearBackground(cam); else ORIG(0x48cfc0, void(__fastcall *)(u8 *))(cam); break;
        case 3: if (s) Camera_DrawBackground(cam); else ORIG(0x42eaf0, void(__fastcall *)(u8 *))(cam); break;
        case 4: if (s) ObjectList_DrawAll(list); else ORIG(0x486af0, void(__fastcall *)(u8 *))(list); break;
        case 5: if (s) SpaceObject_Draw(objs[0]); else ORIG(0x48c910, void(__fastcall *)(u8 *))(objs[0]); break;
        default: break;
      }
      trace_end();
      if (which == 6) {   /* View_SetupFromCamera, not traced */
        if (s) View_SetupFromCamera(g_View, cam); else ORIG(0x486e80, void(__thiscall *)(u8 *, u8 *))(g_View, cam);
      }
      h[s] = trace_hash() ^ g_seen;
      for (u32 k = 0; k < NG; k++) gout[s][k] = GLOBAL(g_fglob[k], u32);
      for (int k = 0; k < 0x6c; k++) vout[s][k] = g_View[k];
      for (int k = 0; k < 8; k++) tgt[s][k] = target[k];
    }
    int d = h[0] != h[1];
    for (u32 k = 0; k < NG; k++) d |= gout[0][k] != gout[1][k];
    for (int k = 0; k < 0x6c; k++) d |= vout[0][k] != vout[1][k];
    for (int k = 0; k < 8; k++) d |= tgt[0][k] != tgt[1][k];
    if (d) { if (bad < 5) log_fmt("  frame case %d (%d): hash %x/%x\n", it, which, h[0], h[1]); bad++; }
  }
  for (u32 k = 0; k < NG; k++) GLOBAL(g_fglob[k], u32) = save[k];
  for (int k = 0; k < 0x6c; k++) g_View[k] = vsave[k];
  return bad;
}

/* the object draws, traced: SpaceObject_Draw and the trail stubbed, every
   object's vt +4 / +8 logged; random flags */
static int t_objdraw(void) {
  int bad = 0;
  static const TraceDef defs[] = {{0x48c910, 0, 1, 0}, {0x44b8c0, 1, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}};
  static u8 sh[0x100], appr[0x20], w[0x90], wtype[0x50], parts[6][0x20], mount[0xf0], trails[4][4];
  static u8 *arr[4], b1[0x20], b2[0x20];
  static void *vt[3];
  u8 gsave[4] = {g_CockpitView, g_CockpitView2, g_ShowOwnShip, g_DrawingParts};
  vt[1] = g_trace_thunks[2]; vt[2] = g_trace_thunks[3];
  for (int it = 0; it < 6000; it++) {
    int which = it % 5;
    for (int k = 0; k < 0x100; k++) sh[k] = fr(0, 2) ? 0 : (u8)rng_next();
    for (int k = 0; k < 0x20; k++) appr[k] = fr(0, 1) ? 0 : 1;
    I32(appr, 0) = (s32)vt;
    I32(sh, 0x20) = fr(0, 5) ? (s32)appr : 0;
    I32(sh, 0xd0) = fr(0, 2) == 0 ? (s32)0xbeef0001 : fr(0, 1) ? (s32)0xbeef0003 : 0;
    I32(sh, 0xb0) = fr(-1, 3); I32(sh, 0xb8) = fr(-1, 4); I32(sh, 0xb4) = fr(0, 4) ? (s32)arr : 0;
    for (int i = 0; i < 4; i++) arr[i] = trails[i];
    I32(sh, 0x9c) = (s32)w; I32(sh, 0x94) = (s32)parts[4]; I32(sh, 0x8c) = (s32)parts[4]; I32(sh, 0x90) = (s32)parts[5];
    I32(sh, 0x74) = (s32)mount; mount[0xe8] = (u8)fr(0, 1);
    if (!PTR(sh, 0x20)) U8(sh, 0xa8) = 0;   /* the originals read through a null appearance here */
    for (int i = 0; i < 6; i++) { I32(parts[i], 0) = (s32)vt; I32(parts[i], 0x10) = 0; }
    int n1 = fr(0, 3);
    I32(b1, 0x10) = n1 ? (s32)parts[0] : 0;
    for (int i = 0; i + 1 < n1; i++) I32(parts[i], 0x10) = (s32)parts[i + 1];
    I32(b2, 0x10) = fr(0, 1) ? (s32)parts[3] : 0;
    I32(w, 0x10) = fr(0, 3) ? (s32)b1 : 0; I32(w, 0x14) = fr(0, 3) ? (s32)b2 : 0;
    I32(w, 0x88) = fr(0, 3) ? (s32)arr : 0; I32(w, 8) = (s32)wtype; I32(wtype, 0x40) = fr(-1, 4);
    for (int i = 0; i < 4; i++) arr[i] = fr(0, 1) ? parts[i] : parts[i + 1];
    u8 gin[3] = {(u8)fr(0, 1), (u8)fr(0, 1), (u8)fr(0, 1)};
    u32 h[2]; u8 dp[2];
    for (int s = 0; s < 2; s++) {
      g_CockpitView = gin[0]; g_CockpitView2 = gin[1]; g_ShowOwnShip = gin[2]; g_DrawingParts = 0x55;
      trace_begin(defs, 4);
      static const u32 orig[5] = {0x46c240, 0x43a760, 0x42f610, 0x4236a0, 0x449c80};
      static void (__fastcall *const port[5])(u8 *) = {Ship_Draw, Missile_Draw, Turret_Draw, GroundTurret_Draw, FighterTurret_Draw};
      if (s) port[which](sh); else ORIG(orig[which], void(__fastcall *)(u8 *))(sh);
      trace_end();
      h[s] = trace_hash(); dp[s] = g_DrawingParts;
    }
    if (h[0] != h[1] || dp[0] != dp[1]) { if (bad < 5) log_fmt("  objdraw case %d (%d): %x/%x\n", it, which, h[0], h[1]); bad++; }
  }
  g_CockpitView = gsave[0]; g_CockpitView2 = gsave[1]; g_ShowOwnShip = gsave[2]; g_DrawingParts = gsave[3];
  return bad;
}

/* the PolyApprInst per-frame methods: twin instances, traced callees */
static u32 g_lodret;
static s32 t_lod(u32 ecx, const u32 *a) { (void)ecx; (void)a; return (s32)g_lodret; }
static int t_pinst(void) {
  int bad = 0;
  static const TraceDef defs[] = {{0x487c10, 0, 1, 0}, {0x487ac0, 1, 1, 0, 0, 0, t_lod}, {0, 1, 1, 0}, {0, 0, 1, 0}, {0x487bd0, 0, 1, 0}};
  static u8 pi[2][0xa0], obj[0x60], appr[0x60], faces[8][0x10];
  static u16 offs[8];
  static void *fvt[0x10], *avt[4];
  fvt[0x34 / 4] = g_trace_thunks[2]; avt[3] = g_trace_thunks[3];
  for (int it = 0; it < 8000; it++) {
    int which = it % 6;
    for (int k = 0; k < 0x60; k++) { obj[k] = (u8)rng_next(); appr[k] = (u8)rng_next(); }
    for (int k = 0; k < 0xa0; k++) pi[0][k] = pi[1][k] = (u8)rng_next();
    I32(appr, 0) = (s32)avt;
    for (int l = 0; l < 4; l++) { *(s16 *)(appr + 0x4c + 2 * l) = (s16)fr(-1, 8); I32(appr, 0x2c + 4 * l) = fr(0, 4) ? (s32)offs : 0; }
    for (int i = 0; i < 8; i++) { offs[i] = (u16)(fr(0, 7) * 0x10); I32(faces[i], 0) = (s32)fvt; }
    g_lodret = (rng_next() & 0xffff0000) | (u32)fr(0, 3) | (rng_next() & 0xff00);
    for (int s = 0; s < 2; s++) { I32(pi[s], 4) = (s32)appr; I32(pi[s], 8) = (s32)obj; I32(pi[s], 0x18) = (s32)faces; }
    u32 h[2]; s32 r[2] = {0, 0};
    s32 sh[2][3] = {{1, 2, 3}, {1, 2, 3}}, se[2] = {9, 9}, sd[2] = {7, 7};
    for (int s = 0; s < 2; s++) {
      if (which == 4) { r[s] = s ? Matrix34_FromOrientPos((s32 *)(pi[s] + 0x10), (s32 *)obj, (s32 *)(obj + 0x24))
                                 : ORIG(0x46e060, s32(__thiscall *)(s32 *, const s32 *, const s32 *))((s32 *)(pi[s] + 0x10), (s32 *)obj, (s32 *)(obj + 0x24)); h[s] = 0; continue; }
      if (which == 5) { r[s] = s ? ApprInst_HitTest(pi[s], obj, &se[s], sh[s], &sd[s]) : ORIG(0x48d380, u8(__thiscall *)(u8 *, u8 *, s32 *, s32 *, s32 *))(pi[s], obj, &se[s], sh[s], &sd[s]); r[s] &= 0xff; h[s] = 0; continue; }
      /* traced: both sides on pi[0] (the log holds ecx), restored from the
         pristine pi[1] between them; side 0's result kept in pres */
      static u8 pres[0xa0];
      u8 *x = which == 0 ? pi[s] : pi[0];
      if (s && which) for (int k = 0; k < 0xa0; k++) { pres[k] = pi[0][k]; pi[0][k] = pi[1][k]; }
      trace_begin(defs, which == 1 ? 5 : 4);   /* UpdateToWorld stubbed only under PrepareFrame */
      switch (which) {
        case 0: r[s] = s ? PolyApprInst_UpdateToWorld(x) : ORIG(0x487bd0, s32(__fastcall *)(u8 *))(x); break;
        case 1: if (s) PolyApprInst_PrepareFrame(x); else ORIG(0x487bf0, void(__fastcall *)(u8 *))(x); break;
        case 2: if (s) PolyApprInst_ApplyShadeOverride(x); else ORIG(0x4880c0, void(__fastcall *)(u8 *))(x); break;
        default: r[s] = (s32)(s ? PolyApprInst_Animate(x) : ORIG(0x4884a0, u32(__fastcall *)(u8 *))(x)); break;
      }
      trace_end();
      h[s] = trace_hash();
      if (s && which) for (int k = 0; k < 0xa0; k++) { pi[1][k] = pi[0][k]; pi[0][k] = pres[k]; }
    }
    int d = h[0] != h[1] || r[0] != r[1] || se[0] != se[1] || sd[0] != sd[1];
    for (int k = 0; k < 3; k++) d |= sh[0][k] != sh[1][k];
    for (int k = 0; k < 0xa0; k++) d |= pi[0][k] != pi[1][k];
    if (d) { if (bad < 5) log_fmt("  pinst case %d (%d)\n", it, which); bad++; }
  }
  return bad;
}
const Test frame_tests[] = {{"frame driver", t_frame}, {"object draws", t_objdraw}, {"PolyApprInst frame", t_pinst}, {0}};
#else
const Test frame_tests[] = {{0}};
#endif
