/* The flight camera manager (the object at 0x4b1830, on camera.c's
   CameraManager): the camera list's find / add helpers, the view
   keys (F1-F10, O options, N nav map, the joystick hat), the cameras read
   from a mission's CAMR form, and the victim / missile / cockpit
   switches. Ported from the assembly.

   Manager: +4 the list head (nodes: +4 next, +8 camera), +0xc the view id
   (u16), +0x10 the camera to return to, +0x14 the current camera.
   Camera: +0x70 name8, +0x79 active, +0x7a start active; vt +0xc
   Activate, +0x10 Deactivate, +0x14 Update (0 when finished). */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define crt_strcmpi ORIG(0x0049a850, s32(__cdecl *)(const char *, const char *))
#define Name8_Normalize ORIG(0x00489930, void(__fastcall *)(char *))
#define List_Append ORIG(0x004704a0, void(__thiscall *)(u8 *, u8 *))
#define List_RemoveAndDelete ORIG(0x004704d0, void(__thiscall *)(u8 *, u8 *, u32))
#define CameraManager_Find_ ORIG(0x0048cc10, u8 *(__thiscall *)(u8 *, const char *))
#define CameraManager_Add_ ORIG(0x0048cbb0, void(__thiscall *)(u8 *, u8 *))
#define CameraManager_FindByType ORIG(0x0048cd20, u8 *(__thiscall *)(u8 *, u32, const s32 *))
#define CameraManager_Switch ORIG(0x0048cdb0, void(__thiscall *)(u8 *, u8 *))
#define Sound_StopAll ORIG(0x00439140, void(__thiscall *)(u8 *, u32))
#define Palette_FadeToBase ORIG(0x00489320, void(__thiscall *)(u8 *, s32 *))
#define Palette_FadeToBLWH ORIG(0x00489350, void(__thiscall *)(u8 *, s32 *))
#define Palette_ApplyToScreen ORIG(0x00488c60, void(__fastcall *)(u8 *))
#define FlightOptions_ctor ORIG(0x00437c10, void(__thiscall *)(u8 *, s32))
#define FlightOptions_Run ORIG(0x00437ca0, void(__fastcall *)(u8 *))
#define FlightOptions_dtor ORIG(0x004388c0, void(__fastcall *)(u8 *))
#define HudMessage_Show ORIG(0x00459450, void(__thiscall *)(u8 *, u32, s32))
#define VictimCamera_SetVictim ORIG(0x00460310, void(__thiscall *)(u8 *, u8 *, u8 *, u32))
#define WeaponCamera_FollowMissile ORIG(0x0045fdd0, void(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u32, const s32 *, const u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, u32))
#define IffFile_ReadChunkHeader ORIG(0x004837a0, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define View_Init ORIG(0x00486e00, void(__fastcall *)(u8 *))
#define Camera_Reset ORIG(0x0048d120, s32(__fastcall *)(u8 *))

#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_KeyCode GLOBAL(0x004a9b80, s32)
#define g_HatAngle GLOBAL(0x004a7e34, s32)
#define g_ViewChanged GLOBAL(0x004a4c3c, u8)
#define g_MissileCam GLOBAL(0x004a4c44, u8)
#define g_VictimCam GLOBAL(0x004a4c40, u8)
#define g_LastCockpit GLOBAL(0x004a4c4c, u16)
#define g_HeadTurn GLOBAL(0x004a4c50, s32)
#define g_HeadTimer GLOBAL(0x004b1828, s32)
#define g_HatUp GLOBAL(0x004a4c54, u8)
#define g_HatDown GLOBAL(0x004a4c58, u8)
#define g_HatLeft GLOBAL(0x004a4c5c, u8)
#define g_HatRight GLOBAL(0x004a4c60, u8)
#define g_ShowCockpit GLOBAL(0x004a2c94, u8)
#define g_CockpitView GLOBAL(0x004a2d24, u16)
#define g_ForceHud GLOBAL(0x004ab8d4, s32)
#define g_Palette ((u8 *)0x004b3648)
#define g_Sound ((u8 *)0x004a9580)
#define g_Hud ((u8 *)0x004ab128)
#define KEY(sc) GLOBAL(0x004b2180 + (sc), u8)
#define TAG(a, b, c, d) ((u32)(d) << 24 | (u32)(c) << 16 | (u32)(b) << 8 | (u32)(a))
#define NEXT(n) PTR(n, 4)
#define CAM(n) PTR(n, 8)

/* 0048cc10: the camera of that name (both names normalised) */
u8 *__thiscall CameraManager_Find(u8 *m, const char *name) {
  char want[12];
  for (u8 *n = PTR(m, 4); n; n = NEXT(n)) {
    u8 *c = CAM(n);
    Name8_Normalize((char *)c + 0x70);
    crt_strncpy(want, name, 8);
    want[8] = 0;
    Name8_Normalize(want);
    if (I32(want, 0) == I32(c, 0x70) && I32(want, 4) == I32(c, 0x74)) return c;
  }
  return 0;
}
/* 0048cbb0 */
void __thiscall CameraManager_Add(u8 *m, u8 *c) {
  u8 *n = op_new(0xc);
  if (n) { U32(n, 0) = 0x0049bd2c; I32(n, 4) = 0; U32(n, 0) = 0x0049d9d4; PTR(n, 8) = c; }
  List_Append(m, n);
}
static void show(u32 msg) { HudMessage_Show(g_Hud, msg, 3 << 8); }
/* 0045a470: the view keys, then retire finished cameras (back to the one
   to return to, or the cockpit). 0 when nothing could be shown */
u8 __fastcall CameraManager_HandleViewKeys(u8 *m) {
  g_ViewChanged = 0;
  if (g_ForceHud) g_LastCockpit = 6;
  if (!GLOBAL(0x004a3524, u8) && g_Player && !GLOBAL(0x004a2d90, u8)) {
    u8 *pl = g_Player, *sw = 0;
    U8(pl, 0xe8) = 0;
    s32 key = g_KeyCode, h = g_HatAngle, dir;
    dir = h == 0 ? 0xf : h == 9000 ? 0xb : h == 18000 ? 7 : h == 27000 ? 3 : 0;
    /* the hat: left / right turn the head in the HUD view, down looks back */
    if (dir == 3) {
      if (!g_HatLeft) { key = 0x3c; if (U16(m, 0xc) == 6) { g_HeadTurn = -90; g_HeadTimer = 0x100; } g_HatLeft = 1; }
    } else if (dir == 7) {
      if (!g_HatDown) { key = 0x3e; g_HeadTurn = 0; g_HatDown = 1; g_HeadTimer = 0; }
    } else if (dir == 0xb) {
      if (!g_HatRight) { key = 0x3d; if (U16(m, 0xc) == 6) { g_HeadTurn = 90; g_HeadTimer = 0x100; } g_HatRight = 1; }
    } else if (dir == 0xf) {
      if (!g_HatUp) {
        u16 v = U16(m, 0xc);
        key = 0x3b;
        if (v == 1 && g_LastCockpit == 6) { g_HeadTurn = 90; g_HeadTimer = 0x100; }
        else if (v == 2 && g_LastCockpit == 6) { g_HeadTurn = -90; g_HeadTimer = 0x100; }
        g_HatUp = 1;
      }
    }
    if (dir != 0xf) g_HatUp = 0;
    if (dir != 7) g_HatDown = 0;
    if (dir != 3) g_HatLeft = 0;
    if (dir != 0xb) g_HatRight = 0;
    if (g_HeadTimer > 0) {
      g_HeadTimer -= g_FrameTime;
      if (g_HeadTimer < 0) g_HeadTimer = 0;
      s32 t = g_HeadTimer * 45;
      g_HeadTurn = g_HeadTurn >= 0 ? (t * 2) >> 8 : -(t * 2) >> 8;
    } else g_HeadTurn = 0;
    s32 amt;
    switch (key) {
      case 0x18: {   /* O: the options screen */
        u16 v = U16(m, 0xc);
        if (v == 7 || v == 8) break;
        amt = 0x100;
        if (GLOBAL(0x004a9b84, u8) & 3) {
          u8 fo[0x100];
          Palette_FadeToBase(g_Palette, &amt);
          Sound_StopAll(g_Sound, 0);
          FlightOptions_ctor(fo, 0);
          FlightOptions_Run(fo);
          Palette_ApplyToScreen(g_Palette);
          FlightOptions_dtor(fo);
        }
        if (U8(g_Player, 0xc5)) Palette_FadeToBLWH(g_Palette, &amt);
        break;
      }
      case 0x31: {   /* N: the nav map, then back to the current camera */
        amt = 0x100;
        Palette_FadeToBase(g_Palette, &amt);
        u16 v = U16(m, 0xc);
        sw = PTR(m, 0x14);
        u8 sc = g_ShowCockpit;
        u8 *nav = CameraManager_Find_(m, (const char *)0x004a4c74);
        if (nav) {
          U16(m, 0xc) = 0xa;
          g_ViewChanged = 1;
          CameraManager_Switch(m, nav);
          Sound_StopAll(g_Sound, 0);
          VT(nav, 0x14, u8(__fastcall *)(u8 *))(nav);
        }
        U16(m, 0xc) = v;
        g_ShowCockpit = sc;
        g_ViewChanged = 1;
        if (U8(g_Player, 0xc5)) Palette_FadeToBLWH(g_Palette, &amt);
        break;
      }
      case 0x3b: {   /* F1: cockpit / HUD toggle */
        u16 want = g_LastCockpit;
        if (g_ForceHud) want = 6;
        else {
          u16 v = U16(m, 0xc);
          if (v == 0) want = 6;
          else if (v == 6) want = 0;
          else { GLOBAL(0x004ab1f8, u8) = 0; GLOBAL(0x004ab140, s32) = 0; }
        }
        if (want == 6) {
          sw = CameraManager_Find_(m, (const char *)0x004a4cac);
          if (sw) { U16(m, 0xc) = 6; g_CockpitView = 6; }
        } else {
          sw = CameraManager_Find_(m, (const char *)0x004a3f80);
          if (sw) { U16(m, 0xc) = 0; g_CockpitView = 0; }
        }
        g_LastCockpit = U16(m, 0xc);
        g_ShowCockpit = 1;
        g_ViewChanged = 1;
        break;
      }
      case 0x3c:   /* F2-F4: left, right, back */
        sw = CameraManager_Find_(m, (const char *)0x004a4ca4);
        if (sw) { U16(m, 0xc) = 1; g_CockpitView = 1; }
        g_ShowCockpit = 1; g_ViewChanged = 1;
        show(1);
        break;
      case 0x3d:
        sw = CameraManager_Find_(m, (const char *)0x004a4c9c);
        if (sw) { U16(m, 0xc) = 2; g_CockpitView = 2; }
        g_ShowCockpit = 1; g_ViewChanged = 1;
        show(2);
        break;
      case 0x3e:
        if (KEY(0x1d) || KEY(0x55)) break;
        sw = CameraManager_Find_(m, (const char *)0x004a4c94);
        if (sw) { U16(m, 0xc) = 3; g_CockpitView = 3; }
        g_ShowCockpit = 1; g_ViewChanged = 1;
        show(3);
        break;
      case 0x3f:   /* F5 chase, F6 rotate */
        sw = CameraManager_Find_(m, (const char *)0x004a4c8c);
        if (sw) U16(m, 0xc) = 4;
        g_ShowCockpit = 1; g_ViewChanged = 1;
        show(4);
        break;
      case 0x40:
        sw = CameraManager_Find_(m, (const char *)0x004a4c84);
        if (sw) U16(m, 0xc) = 5;
        g_ShowCockpit = 0; g_ViewChanged = 1;
        show(7);
        break;
      case 0x42:   /* F8 missile camera, F9 victim camera */
        g_MissileCam = !g_MissileCam;
        show(g_MissileCam ? 5 : 6);
        break;
      case 0x43:
        g_VictimCam = !g_VictimCam;
        show(g_VictimCam ? 8 : 9);
        break;
      case 0x44:   /* F10: track */
        sw = CameraManager_Find_(m, (const char *)0x004a4c7c);
        if (U16(m, 0xc) != 0xb) show(0xc);
        if (sw) U16(m, 0xc) = 0xb;
        g_ShowCockpit = 0; g_ViewChanged = 1;
        break;
    }
    if (sw) {
      u16 v = U16(m, 0xc);
      if (v != 0 && v != 6) Sound_StopAll(g_Sound, 0xdeaf0008);
      CameraManager_Switch(m, sw);
    }
    if (U16(m, 0xc) == 3 && PTR(PTR(pl, 0x9c), 0x88)) { U8(pl, 0xe8) = 1; g_ShowCockpit = 0; }
  }
  for (u8 *n = PTR(m, 4); n; n = NEXT(n)) {
    u8 *c = CAM(n);
    if (!U8(c, 0x79)) continue;
    if (VT(c, 0x14, u8(__fastcall *)(u8 *))(c)) continue;
    VT(c, 0x10, void(__fastcall *)(u8 *))(c);
    if (PTR(m, 0x14) != c) continue;
    u8 *p = PTR(m, 0x10);
    if (p && crt_strcmpi((const char *)p + 0x70, (const char *)0x004a4c6c) && crt_strcmpi((const char *)p + 0x70, (const char *)0x004a4c84) &&
        crt_strcmpi((const char *)p + 0x70, (const char *)0x004a4c74) && crt_strcmpi((const char *)p + 0x70, (const char *)0x004a4c64)) {
      if (!VT(p, 0xc, u8(__fastcall *)(u8 *))(p)) return 0;
      PTR(m, 0x14) = p;
      PTR(m, 0x10) = 0;
      if (!crt_strcmpi((const char *)p + 0x70, (const char *)0x004a3f80) || !crt_strcmpi((const char *)PTR(m, 0x14) + 0x70, (const char *)0x004a4cac))
        g_ShowCockpit = 1;
      if (GLOBAL(0x004a3524, u8)) return 0;
      continue;
    }
    if (g_LastCockpit == 0) {
      CameraManager_Switch(m, CameraManager_Find_(m, (const char *)0x004a3f80));
      PTR(m, 0x10) = 0; g_ShowCockpit = 1;
      return 1;
    }
    if (g_LastCockpit == 6) {
      CameraManager_Switch(m, CameraManager_Find_(m, (const char *)0x004a4cac));
      PTR(m, 0x10) = 0; g_ShowCockpit = 1;
      return 1;
    }
    return 0;
  }
  return 1;
}

/* 0045adf0: the cameras of a CAMR form; each record's byte 8 says whether
   it starts active, which also sets the view. A cockpit brings its left,
   back, right (not active) and HUD views (active only when forced). A
   failed allocation is written through, as in the original */
#define Camera_InitFromRecord ORIG(0x0042ecc0, void(__thiscall *)(u8 *, const u8 *))
#define TargetCamera_ctor ORIG(0x0045c070, u8 *(__thiscall *)(u8 *, const u8 *))
#define AutoCamera_ctor ORIG(0x00467400, u8 *(__thiscall *)(u8 *, u8 *))
#define ChaseCamera_ctor ORIG(0x0045c200, u8 *(__thiscall *)(u8 *, const u8 *))
#define CockpitCamera_ctor ORIG(0x00425870, u8 *(__thiscall *)(u8 *, const u8 *, s32))
#define RotateCamera_ctor ORIG(0x00426060, u8 *(__thiscall *)(u8 *, const u8 *))
#define VictimCamera_ctor ORIG(0x0045ffd0, u8 *(__thiscall *)(u8 *, const u8 *))
#define WeaponCamera_ctor ORIG(0x0045f7f0, u8 *(__thiscall *)(u8 *, const u8 *))
#define TrackCamera_ctor ORIG(0x004306b0, u8 *(__thiscall *)(u8 *, const u8 *))
#define NavMapCamera_CreateViews ORIG(0x004303a0, u32(__fastcall *)(u8 *))
static u8 *cockpit_view(u8 *rec, const char *name, s32 view) {
  u32 n = 0;
  while (name[n]) n++;
  for (u32 i = 0; i <= n; i++) rec[i] = (u8)name[i];
  u8 *p = op_new(0x110);
  return p ? CockpitCamera_ctor(p, rec, view) : 0;
}
static void start(u8 *m, u8 *c, u8 on, s32 view) {
  U8(c, 0x7a) = on;
  U8(c, 0x79) = 0;
  if (U8(c, 0x7a) && view >= 0) U16(m, 0xc) = (u16)view;
}
void __thiscall CameraManager_LoadCameras(u8 *m, u8 *iff) {
  u8 rec[0x40];
  g_VictimCam = 0;
  g_MissileCam = 0;
  if (!IffFile_FindForm(iff, TAG('C', 'A', 'M', 'R'), 0)) return;
  for (;;) {
    u8 *f = PTR(iff, 0x88);
    if (f ? !(I32(f, 0x10) > I32(iff, 0x60)) : !(I32(iff, 0x64) > I32(iff, 0x60))) break;
    u32 tag = U32(iff, 0x8c);
    u8 *c = 0, *p;
    if (tag == TAG('C', 'A', 'M', 'R')) {
      IffFile_Read(iff, rec, 0x26);
      p = op_new(0xbc);
      if (p) {
        View_Init(p + 4);
        I32(p, 0x70) = 0; I32(p, 0x74) = 0; U8(p, 0x78) = 0;
        U32(p, 0) = 0x0049bf98;
        Camera_Reset(p);
        U32(p, 0) = 0x0049bfc0;
        Camera_InitFromRecord(p, rec);
      }
      c = p;
      start(m, c, rec[8], 0xffff);
    } else if (tag == TAG('T', 'A', 'R', 'G')) {
      IffFile_Read(iff, rec, 0x1c);
      p = op_new(0xe8);
      if (p) c = TargetCamera_ctor(p, rec);
      start(m, c, rec[8], 9);
    } else if (tag == TAG('A', 'U', 'T', 'O')) {
      p = op_new(0x154);
      if (p) c = AutoCamera_ctor(p, iff);
      start(m, c, U8(c, 0x148), 0xc);
    } else if (tag == TAG('N', 'A', 'V', 0)) {
      IffFile_Read(iff, rec, 0x1c);
      p = op_new(0x10c);
      if (p) { TargetCamera_ctor(p, rec); U32(p, 0) = 0x0049d1b8; NavMapCamera_CreateViews(p); }
      c = p;
      start(m, c, rec[8], 0xa);
    } else if (tag == TAG('C', 'H', 'A', 'S')) {
      IffFile_Read(iff, rec, 0x28);
      p = op_new(0x140);
      if (p) c = ChaseCamera_ctor(p, rec);
      start(m, c, rec[8], 4);
    } else if (tag == TAG('C', 'O', 'C', 'K')) {
      IffFile_Read(iff, rec, 0x1c);
      p = op_new(0x110);
      c = p ? CockpitCamera_ctor(p, rec, 0) : 0;
      U8(c, 0x7a) = rec[8];
      U8(c, 0x79) = 0;
      if (U8(c, 0x7a)) {
        U16(m, 0xc) = 0;
        if (g_ForceHud) { U16(m, 0xc) = 6; U8(c, 0x7a) = 0; }
        g_CockpitView = U16(m, 0xc);
      }
      CameraManager_Add_(m, c);
      c = cockpit_view(rec, (const char *)0x004a4ccc, 1);
      U8(c, 0x7a) = 0; U8(c, 0x79) = 0;
      CameraManager_Add_(m, c);
      c = cockpit_view(rec, (const char *)0x004a4cc4, 3);
      U8(c, 0x7a) = 0; U8(c, 0x79) = 0;
      CameraManager_Add_(m, c);
      c = cockpit_view(rec, (const char *)0x004a4cbc, 2);
      U8(c, 0x7a) = 0; U8(c, 0x79) = 0;
      CameraManager_Add_(m, c);
      c = cockpit_view(rec, (const char *)0x004a4cb4, 4);
      U8(c, 0x7a) = g_ForceHud ? 1 : 0;
      U8(c, 0x79) = 0;
    } else if (tag == TAG('R', 'O', 'T', 'A')) {
      IffFile_Read(iff, rec, 0x1c);
      p = op_new(0x120);
      if (p) c = RotateCamera_ctor(p, rec);
      start(m, c, rec[8], 5);
    } else if (tag == TAG('V', 'C', 'T', 'C')) {
      IffFile_Read(iff, rec, 0x2c);
      p = op_new(0x154);
      if (p) c = VictimCamera_ctor(p, rec);
      start(m, c, rec[8], 7);
    } else if (tag == TAG('W', 'E', 'A', 'P')) {
      IffFile_Read(iff, rec, 0x38);
      p = op_new(0x1c0);
      if (p) c = WeaponCamera_ctor(p, rec);
      start(m, c, rec[8], 8);
    } else if (tag == TAG('T', 'R', 'A', 'K')) {
      IffFile_Read(iff, rec, 0x1c);
      p = op_new(0x13c);
      if (p) c = TrackCamera_ctor(p, rec);
      start(m, c, rec[8], 0xb);
    }
    if (c) CameraManager_Add_(m, c);
    I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8;
    IffFile_ReadChunkHeader(iff);
  }
  IffFile_ExitForm(iff);
}

/* 0045b4d0: a death worth watching (the player's, the player's kill, or
   any kill with the victim camera on) switches to the victim camera. The
   victim's owner is read before it is checked */
void __thiscall CameraManager_StartVictimCam(u8 *m, u8 *v, u8 *k) {
  u8 *kv = k ? PTR(k, 0x74) : 0, *vo = PTR(v, 0x74), *pl = g_Player;
  if (!(g_VictimCam && kv && v) && pl != v && pl != vo) return;
  u16 view = U16(m, 0xc);
  if (view == 7 || view == 8) return;
  if (!((kv == pl && pl != k && pl != vo) || pl == v || pl == vo)) return;
  u8 *c = CameraManager_FindByType(m, 7, 0);
  if (!c) return;
  CameraManager_Switch(m, c);
  VictimCamera_SetVictim(c, v, k, view);
  g_ViewChanged = 1;
}
/* 0045b590: the cockpit (0) or HUD (6) view */
void __thiscall CameraManager_SelectCockpit(u8 *m, s32 view) {
  if ((s16)U16(m, 0xc) == view) return;
  u8 *c = view == 0 ? CameraManager_Find_(m, (const char *)0x004a3f80) : view == 6 ? CameraManager_Find_(m, (const char *)0x004a4cac) : 0;
  if (!c) return;
  CameraManager_Switch(m, c);
  U16(m, 0xc) = (u16)view;
  g_LastCockpit = (u16)view;
  g_CockpitView = U16(m, 0xc);
  g_ViewChanged = 1;
  g_ShowCockpit = 1;
}
/* 0045b600: with the missile camera on, the player's launch is followed
   from where the current camera stands */
void __thiscall CameraManager_OnMissileLaunch(u8 *m, u8 *l, u8 *mis, u8 *t) {
  if (!g_MissileCam || l != g_Player) return;
  u16 view = U16(m, 0xc);
  if (view == 8 || view == 7) return;
  u8 *c = CameraManager_FindByType(m, 8, 0);
  if (!c) return;
  u8 *cur = PTR(m, 0x14), mat[0x24];
  s32 pos[3] = {I32(cur, 0x18), I32(cur, 0x1c), I32(cur, 0x20)};
  Matrix3_Copy(mat, cur + 0x24);
  view = U16(m, 0xc);
  CameraManager_Switch(m, c);
  WeaponCamera_FollowMissile(c, l, mis, t, view, pos, mat);
  g_ViewChanged = 1;
}

const Hook camman_hooks[] = {
  {0x0048cc10, (void *)CameraManager_Find, "CameraManager_Find"}, {0x0048cbb0, (void *)CameraManager_Add, "CameraManager_Add"},
  {0x0045a470, (void *)CameraManager_HandleViewKeys, "CameraManager_HandleViewKeys"}, {0x0045adf0, (void *)CameraManager_LoadCameras, "CameraManager_LoadCameras"},
  {0x0045b4d0, (void *)CameraManager_StartVictimCam, "CameraManager_StartVictimCam"}, {0x0045b590, (void *)CameraManager_SelectCockpit, "CameraManager_SelectCockpit"},
  {0x0045b600, (void *)CameraManager_OnMissileLaunch, "CameraManager_OnMissileLaunch"},
  {0}};

#include "trace.h"
#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a manager with six fake cameras in a list, a fake CAMR
   stream; everything outside is traced */
static u8 g_cm_m[0x20], g_cm_node[6][0x10], g_cm_cam[6][0x80], g_cm_obj[3][0x100], g_cm_ctl[0x90], g_cm_iff[0xa0], g_cm_form[0x20],
  g_cm_heap[12][0x180];   /* a cockpit makes ten allocations */
static void *g_cm_vt[8];
static u8 g_cm_act[6], g_cm_upd[6], g_cm_recs[0x40];
static u32 g_cm_heapn, g_cm_fail, g_cm_seen, g_cm_k, g_cm_tags[6];
static u8 *const g_cmmem[] = {g_cm_m, g_cm_node[0], g_cm_node[1], g_cm_node[2], g_cm_node[3], g_cm_node[4], g_cm_node[5],
  g_cm_cam[0], g_cm_cam[1], g_cm_cam[2], g_cm_cam[3], g_cm_cam[4], g_cm_cam[5], g_cm_obj[0], g_cm_obj[1], g_cm_obj[2], g_cm_ctl,
  g_cm_iff, g_cm_form, g_cm_heap[0], g_cm_heap[1], g_cm_heap[2], g_cm_heap[3], g_cm_heap[4], g_cm_heap[5], g_cm_heap[6], g_cm_heap[7],
  g_cm_heap[8], g_cm_heap[9], g_cm_heap[10], g_cm_heap[11]};
static const u32 g_cmlen[] = {0x20, 0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x100, 0x100, 0x100, 0x90,
  0xa0, 0x20, 0x180, 0x180, 0x180, 0x180, 0x180, 0x180, 0x180, 0x180, 0x180, 0x180, 0x180, 0x180};
enum { NCMM = sizeof g_cmlen / sizeof g_cmlen[0] };
static const u32 g_cmglob[] = {0x4a4c3c, 0x4a4c40, 0x4a4c44, 0x4a4c4c, 0x4a4c50, 0x4a4c54, 0x4a4c58, 0x4a4c5c, 0x4a4c60, 0x4ab8d4,
  0x4a3524, 0x4ab3c0, 0x4a2d90, 0x4a9b80, 0x4a7e34, 0x4b1828, 0x4ab280, 0x4a9b84, 0x4a2c94, 0x4a2d24, 0x4ab1f8, 0x4ab140, 0x4b219c,
  0x4b21d4};
enum { NCMG = sizeof g_cmglob / sizeof g_cmglob[0] };
static s32 cmr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static int cm_idx(u32 c) { for (int i = 0; i < 6; i++) if (c == (u32)g_cm_cam[i]) return i; return 0; }
static s32 cm_act(u32 ecx, const u32 *a) { return g_cm_act[cm_idx(ecx)]; }
static s32 cm_upd(u32 ecx, const u32 *a) { return g_cm_upd[cm_idx(ecx)]; }
static s32 cm_bytype(u32 ecx, const u32 *a) { return (g_cm_fail >> 4 & 1) ? 0 : (s32)g_cm_cam[a[0] % 6]; }
static s32 cm_new(u32 ecx, const u32 *a) {   /* only a list node may fail: a failed camera is written through (the original faults) */
  u32 k = g_cm_heapn++;
  return a[0] == 0xc && (g_cm_fail >> (k & 3) & 1) ? 0 : (s32)g_cm_heap[k % 12];
}
static s32 cm_ret_ecx(u32 ecx, const u32 *a) { return (s32)ecx; }
static s32 cm_ctor(u32 ecx, const u32 *a) {   /* the record's first bytes */
  const u32 *r = (const u32 *)a[0];
  for (int i = 0; i < 4; i++) g_cm_seen = g_cm_seen * 31 + r[i];
  return (s32)ecx;
}
static s32 cm_victim(u32 ecx, const u32 *a) { if (g_trace_n - 1 < TRACE_LOG) g_trace_log[g_trace_n - 1].a[2] &= 0xffff; return 0; }   /* as the view above */
static s32 cm_peek(u32 ecx, const u32 *a) { g_cm_seen = g_cm_seen * 31 + *(const u32 *)a[0]; return 0; }
static s32 cm_follow(u32 ecx, const u32 *a) {   /* the view's high half is stale in the original */
  if (g_trace_n - 1 < TRACE_LOG) g_trace_log[g_trace_n - 1].a[3] &= 0xffff;
  const u32 *p = (const u32 *)a[4], *mt = (const u32 *)a[5];
  for (int i = 0; i < 3; i++) g_cm_seen = g_cm_seen * 31 + p[i];
  for (int i = 0; i < 9; i++) g_cm_seen = g_cm_seen * 31 + mt[i];
  return 0;
}
static s32 cm_remove(u32 ecx, const u32 *a) {   /* unlink the node (the list's own delete is not run) */
  u8 *l = (u8 *)ecx, *n = (u8 *)a[0];
  if (PTR(l, 4) == n) PTR(l, 4) = NEXT(n);
  else for (u8 *p = PTR(l, 4); p; p = NEXT(p)) if (NEXT(p) == n) { NEXT(p) = NEXT(n); break; }
  return 0;
}
static s32 cm_form(u32 ecx, const u32 *a) { return !(g_cm_fail >> 5 & 1); }
static s32 cm_read(u32 ecx, const u32 *a) {
  u8 *d = (u8 *)a[0];
  for (u32 i = 0; i < a[1]; i++) d[i] = g_cm_recs[(i + g_cm_k * 7) & 0x3f];
  return (s32)a[1];
}
static s32 cm_next(u32 ecx, const u32 *a) {   /* the next chunk, or the end of the form */
  u8 *f = (u8 *)ecx;
  g_cm_k++;
  if (g_cm_k < 6) { U32(f, 0x8c) = g_cm_tags[g_cm_k]; I32(f, 0x94) = I32(f, 0x60); I32(f, 0x90) = 0x1c + (s32)g_cm_k; }
  else { I32(f, 0x64) = I32(f, 0x60); if (PTR(f, 0x88)) I32(PTR(f, 0x88), 0x10) = I32(f, 0x60); }
  return 0;
}
static int t_camman(void) {
  static TraceDef defs[] = {
    {0x48cd20, 2, 1, 0, 0, 0, cm_bytype}, {0x48cdb0, 1, 1, 0}, {0x439140, 1, 1, 0}, {0x489320, 1, 1, 0, 0, 0, cm_peek},
    {0x489350, 1, 1, 0, 0, 0, cm_peek}, {0x488c60, 0, 1, 0}, {0x437c10, 1, 1, 0}, {0x437ca0, 0, 1, 0},
    {0x4388c0, 0, 1, 0}, {0x459450, 2, 1, 0}, {0x460310, 3, 1, 0, 0, 0, cm_victim}, {0x45fdd0, 6, 1, 0, 0, 0, cm_follow},
    {0x4704a0, 1, 1, 0}, {0x4704d0, 2, 1, 0, 0, 0, cm_remove}, {0x491080, 1, 0, 1, 0, 0, cm_new}, {0x4835b0, 2, 1, 0, 0, 0, cm_form},
    {0x483c50, 2, 1, 0, 0, 0, cm_read}, {0x4837a0, 0, 1, 0, 0, 0, cm_next}, {0x483950, 0, 1, 0}, {0x42ecc0, 1, 1, 0, 0, 0, cm_ctor},
    {0x45c070, 1, 1, 0, 0, 0, cm_ctor}, {0x467400, 1, 1, 0, 0, 0, cm_ret_ecx}, {0x45c200, 1, 1, 0, 0, 0, cm_ctor}, {0x425870, 2, 1, 0, 0, 0, cm_ctor},
    {0x426060, 1, 1, 0, 0, 0, cm_ctor}, {0x45ffd0, 1, 1, 0, 0, 0, cm_ctor}, {0x45f7f0, 1, 1, 0, 0, 0, cm_ctor}, {0x4306b0, 1, 1, 0, 0, 0, cm_ctor},
    {0x4303a0, 0, 1, 0}, {0x486e00, 0, 1, 0}, {0x48d120, 0, 1, 0},
    {0, 0, 1, 0, 0, 0, cm_act}, {0, 0, 1, 0}, {0, 0, 1, 0, 0, 0, cm_upd}, {0, 1, 1, 0},   /* 31-34: camera vt +0xc, +0x10, +0x14, +4 */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static u8 save[NCMM][0x200], mout[2][NCMM][0x200];
  u32 gsave[NCMG], gin[NCMG], gout[2][NCMG];
  static const char *const names[] = {"COCKPIT", "COCKHUD", "NAVMAP", "VICTIM", "ROTATE", "WEAPON", "TRACK", "CHASE", "cockpit", "COCKLFT", "COCKRGT", "COCKBCK"};
  static const u32 tags[] = {TAG('C', 'A', 'M', 'R'), TAG('T', 'A', 'R', 'G'), TAG('A', 'U', 'T', 'O'), TAG('N', 'A', 'V', 0), TAG('C', 'H', 'A', 'S'),
    TAG('C', 'O', 'C', 'K'), TAG('R', 'O', 'T', 'A'), TAG('V', 'C', 'T', 'C'), TAG('W', 'E', 'A', 'P'), TAG('T', 'R', 'A', 'K'), 0x12345678};
  static const s32 keys[] = {0x18, 0x31, 0x3b, 0x3c, 0x3d, 0x3e, 0x3f, 0x40, 0x41, 0x42, 0x43, 0x44, 0x10};
  static const s32 hats[] = {0, 9000, 18000, 27000, -1, 4500};
  for (u32 k = 0; k < NCMG; k++) gsave[k] = GLOBAL(g_cmglob[k], u32);
  int bad = 0;
  enum { NH = sizeof camman_hooks / sizeof camman_hooks[0] - 1 };
  for (int it = 0; it < 12000; it++) {
    const Hook *hk = &camman_hooks[it % NH];
    u32 x = hk->addr, a = rng_next(), seed = rng_next(), h[2], r[2];
    for (u32 m = 0; m < NCMM; m++) rng_fill(g_cmmem[m], g_cmlen[m]);
    for (int i = 0; i < 8; i++) g_cm_vt[i] = g_trace_thunks[32];
    g_cm_vt[3] = g_trace_thunks[31]; g_cm_vt[5] = g_trace_thunks[33]; g_cm_vt[1] = g_trace_thunks[34];
    /* the list: 1..6 cameras */
    u8 *m = g_cm_m;
    int nc = cmr(0, 6);
    PTR(m, 4) = nc ? g_cm_node[0] : 0;
    for (int i = 0; i < 6; i++) {
      PTR(g_cm_node[i], 4) = i + 1 < nc ? g_cm_node[i + 1] : 0;
      PTR(g_cm_node[i], 8) = g_cm_cam[i];
      u8 *c = g_cm_cam[i];
      PTR(c, 0) = (u8 *)g_cm_vt;
      const char *nm = names[cmr(0, 11)];
      for (int k = 0; k < 8; k++) U8(c, 0x70 + k) = 0;
      for (int k = 0; nm[k]; k++) U8(c, 0x70 + k) = (u8)nm[k];
      U8(c, 0x79) = (u8)(cmr(0, 2) != 0); U8(c, 0x7a) = (u8)cmr(0, 1);
      g_cm_act[i] = (u8)(cmr(0, 3) != 0); g_cm_upd[i] = (u8)(cmr(0, 2) != 0);
    }
    U16(m, 0xc) = (u16)cmr(0, 12);
    PTR(m, 0x10) = cmr(0, 2) ? g_cm_cam[cmr(0, 5)] : 0;
    PTR(m, 0x14) = cmr(0, 3) ? g_cm_cam[cmr(0, 5)] : 0;
    if (x == 0x0045b600) PTR(m, 0x14) = g_cm_cam[cmr(0, 5)];
    for (int i = 0; i < 3; i++) { PTR(g_cm_obj[i], 0x74) = cmr(0, 1) ? g_cm_obj[cmr(0, 2)] : 0; PTR(g_cm_obj[i], 0x9c) = g_cm_ctl; }
    /* the CAMR stream */
    for (int i = 0; i < 6; i++) g_cm_tags[i] = tags[cmr(0, 10)];
    for (int i = 0; i < 0x40; i++) g_cm_recs[i] = (u8)rng_next();
    if (cmr(0, 1)) g_cm_recs[8] = 0;
    U32(g_cm_iff, 0x8c) = g_cm_tags[0]; I32(g_cm_iff, 0x60) = 0; I32(g_cm_iff, 0x90) = 0x1c; I32(g_cm_iff, 0x94) = 0;
    I32(g_cm_iff, 0x64) = 0x10000; PTR(g_cm_iff, 0x88) = cmr(0, 1) ? g_cm_form : 0; I32(g_cm_form, 0x10) = 0x10000;
    for (u32 k = 0; k < NCMG; k++) gin[k] = rng_next() & 0x01010101u & (cmr(0, 1) ? 0xffffffffu : 0);
    gin[3] = (u32)cmr(0, 1) * 6 + (cmr(0, 4) == 0); gin[4] = (u32)cmr(-90, 90);
    gin[9] = (u32)(cmr(0, 4) == 0); gin[10] = (u32)(cmr(0, 6) == 0); gin[11] = cmr(0, 6) ? (u32)g_cm_obj[cmr(0, 2)] : 0; gin[12] = (u32)(cmr(0, 6) == 0);
    gin[13] = (u32)keys[cmr(0, 12)]; gin[14] = (u32)hats[cmr(0, 5)]; gin[15] = cmr(0, 1) ? (u32)cmr(-0x10, 0x120) : 0; gin[16] = (u32)cmr(1, 0x80);
    gin[17] = rng_next() & 7; gin[19] = (u32)cmr(0, 6);
    if (!gin[11] && (x == 0x0045a470 || x == 0x0045b600)) gin[11] = (u32)g_cm_obj[0];
    for (int i = 0; i < 3; i++) U8(g_cm_obj[i], 0xc5) = (u8)cmr(0, 1);
    PTR(g_cm_ctl, 0x88) = cmr(0, 1) ? g_cm_ctl : 0;
    for (u32 mm = 0; mm < NCMM; mm++) for (u32 i = 0; i < g_cmlen[mm]; i++) save[mm][i] = g_cmmem[mm][i];
    for (int s = 0; s < 2; s++) {
      for (u32 mm = 0; mm < NCMM; mm++) for (u32 i = 0; i < g_cmlen[mm]; i++) g_cmmem[mm][i] = save[mm][i];
      for (u32 k = 0; k < NCMG; k++) GLOBAL(g_cmglob[k], u32) = gin[k];
      g_cm_heapn = 0; g_cm_fail = seed & 0x3f & (seed >> 8 & 0x3f) & (seed >> 16 & 0x3f); g_cm_seen = 0; g_cm_k = 0;
      void *fn = s ? hk->fn : (void *)x;
      u8 *o0 = g_cm_obj[a & 1 ? 0 : (a >> 1) % 3], *o1 = (a & 4) ? g_cm_obj[(a >> 3) % 3] : 0, *o2 = g_cm_obj[(a >> 5) % 3];
      trace_begin(defs, ND);
      switch (x) {
        case 0x0048cc10: r[s] = (u32)((u8 *(__thiscall *)(u8 *, const char *))fn)(m, names[a % 12]); break;
        case 0x0048cbb0: ((void(__thiscall *)(u8 *, u8 *))fn)(m, g_cm_cam[a % 6]); r[s] = 0; break;
        case 0x0045a470: r[s] = ((u8(__fastcall *)(u8 *))fn)(m); break;
        case 0x0045adf0: ((void(__thiscall *)(u8 *, u8 *))fn)(m, g_cm_iff); r[s] = 0; break;
        case 0x0045b4d0: ((void(__thiscall *)(u8 *, u8 *, u8 *))fn)(m, o0, o1); r[s] = 0; break;
        case 0x0045b590: ((void(__thiscall *)(u8 *, s32))fn)(m, (s32)(a % 8) - 1); r[s] = 0; break;
        case 0x0045b600: ((void(__thiscall *)(u8 *, u8 *, u8 *, u8 *))fn)(m, (a & 0x100) ? (u8 *)gin[11] : o0, o1, o2); r[s] = 0; break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_cm_seen;
      for (u32 k = 0; k < NCMG; k++) gout[s][k] = GLOBAL(g_cmglob[k], u32);
      for (u32 mm = 0; mm < NCMM; mm++) for (u32 i = 0; i < g_cmlen[mm]; i++) mout[s][mm][i] = g_cmmem[mm][i];
    }
    int d = h[0] != h[1] || r[0] != r[1], gd = 0, md = 0;
    for (u32 k = 0; k < NCMG; k++) if (gout[0][k] != gout[1][k]) gd = (int)k + 1;
    for (u32 mm = 0; mm < NCMM && !md; mm++) for (u32 i = 0; i < g_cmlen[mm]; i++) if (mout[0][mm][i] != mout[1][mm][i]) { md = (int)(mm << 12 | i) + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x globals %d mem %x\n", hk->name, it, h[0], h[1], r[0], r[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  for (u32 k = 0; k < NCMG; k++) GLOBAL(g_cmglob[k], u32) = gsave[k];
  return bad;
}
const Test camman_tests[] = {{"flight cameras", t_camman}, {0}};
#else
const Test camman_tests[] = {{0}};
#endif
