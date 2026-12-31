/* The mission's flight loop and its life: the frame (pause and exit
   prompts, the flight hot keys, the scene and part updates), loading,
   resetting and chaining missions. Ported from the assembly.

   Mission (besides the lists, see missionvm.c): +0x19 done, +0x75 the
   standing scene, +0x79 the current scene, +0x7d the last scene started,
   +0x81 the nav part, +0x95 the nav script. */
#include "../port.h"
#include "trace.h"

/* same-file callees go through their original addresses (the port when
   hooked), so a test can stand in for them */
#define X_Flight_Frame ORIG(0x0044ff40, u8(__fastcall *)(u8 *))
#define X_Mission_CountSideNear ORIG(0x00450c70, s32(__thiscall *)(u8 *, s32, s32 *, s32))
#define X_Mission_IsOver ORIG(0x00452d80, u8(__fastcall *)(u8 *))
#define X_Player_HullPercent ORIG(0x00452ee0, s32(__fastcall *)(u8 *))
#define X_Mission_ChainWithMovie ORIG(0x004513b0, void(__fastcall *)(u8 *))
#define X_Mission_Chain ORIG(0x004514c0, void(__fastcall *)(u8 *))
#define X_Mission_ChainJump ORIG(0x00451550, void(__fastcall *)(u8 *))
#define X_Mission_End ORIG(0x00452c50, void(__fastcall *)(u8 *))
#define X_Mission_PlayerAtBase ORIG(0x00452eb0, u8(__fastcall *)(u8 *))
#define X_Mission_Clear ORIG(0x00451260, void(__fastcall *)(u8 *))
#define X_Mission_CountActiveSide1Parts ORIG(0x00450be0, s32(__cdecl *)(void))
#define X_Mission_CountActiveEnemies ORIG(0x00450c20, s32(__cdecl *)(void))
#define X_Mission_Load ORIG(0x00451de0, void(__thiscall *)(u8 *, const char *, s32))
#define X_Mission_Started ORIG(0x00452d10, void(__fastcall *)(u8 *))
#define X_Mission_ResetState ORIG(0x00451740, void(__fastcall *)(u8 *))
#define X_Mission_ShowStartupScreen ORIG(0x00450a00, void(__fastcall *)(u8 *))
#define X_Mission_SelectCockpitName ORIG(0x00452870, void(__fastcall *)(u8 *))
#define X_Mission_PreloadPilotModels ORIG(0x00451610, void(__thiscall *)(u8 *, s32))
#define X_Mission_PlaceStart ORIG(0x004528c0, void(__fastcall *)(u8 *))
#define X_Screen_ClearAndPresent ORIG(0x00451380, void(__cdecl *)(void))
#define X_Mission_GetCurrentNavPart ORIG(0x00452c20, u8 *(__fastcall *)(u8 *))
#define X_Mission_RemoveLostPilots ORIG(0x00452d20, void(__cdecl *)(void))


#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define Flight_RenderAndTime ORIG(0x0041f6c0, void(__cdecl *)(void))
#define Flight_UpdateWorld ORIG(0x0041f550, u8(__cdecl *)(void))
#define Sound_StopAll ORIG(0x00439140, void(__thiscall *)(u8 *, s32))
#define Input_PollDevices ORIG(0x004083f0, void(__cdecl *)(void))
#define Fixed_FromInt_2 ORIG(0x00424fe0, s32 *(__thiscall *)(s32 *, s32))
#define HudMessage_Show ORIG(0x00459450, void(__thiscall *)(u8 *, s32, s32))
#define Subtitle_Show ORIG(0x004593f0, void(__thiscall *)(u8 *, const char *, s32))
#define Joystick_Calibrate ORIG(0x00407f90, void(__thiscall *)(u8 *, s32))
#define Mouse_SetBounds ORIG(0x004709e0, void(__cdecl *)(s32, s32, s32, s32))
#define Screen_SetMode ORIG(0x0040f780, void(__thiscall *)(u8 *, s32, s32))
#define CameraManager_ActivateCurrent ORIG(0x0045a460, void(__thiscall *)(u8 *, s32))
#define Video_BuildGammaTable ORIG(0x0041db50, void(__cdecl *)(s32))
#define Palette_ApplyToScreen ORIG(0x00488c60, void(__fastcall *)(u8 *))
#define NavScript_Update ORIG(0x004690b0, void(__fastcall *)(u8 *))
#define Scene_Tick ORIG(0x0044fb70, void(__fastcall *)(u8 *))
#define Part_GetPosition ORIG(0x0044ea80, s32 *(__thiscall *)(u8 *, s32 *))
#define SceneList_UpdateCurrent ORIG(0x0044fd90, u8 *(__thiscall *)(u8 *, s32 *, u8 *))
#define PartList_Update ORIG(0x0044f180, void(__fastcall *)(u8 *))

#define g_Key GLOBAL(0x004a9b80, s32)
#define g_KeyMods GLOBAL(0x004a9b84, u8)
#define g_Language GLOBAL(0x004a9720, s32)
#define g_Hud ((u8 *)0x004ab128)
#define g_SoundBank ((u8 *)0x004a9580)
#define g_Origin ((s32 *)0x004b1938)
#define g_ExitPrompt B(0x004b17e8)
#define g_Paused B(0x004b17cc)
#define g_Gamma GLOBAL(0x0049f744, s32)

/* a hud message held for three seconds */
static void hud_msg(s32 id) { s32 t; HudMessage_Show(g_Hud, id, *Fixed_FromInt_2(&t, 3)); }
static void hud_text(const char *s) { s32 t; Subtitle_Show(g_Hud, s, *Fixed_FromInt_2(&t, 3)); }
/* one frame drawn with the cockpit and the view flags off, the sound
   stopped: the backdrop for a prompt */
static void prompt_frame(void) {
  u8 a = B(0x0049f990), c = B(0x0049f6f8);
  B(0x0049f6f8) = 0; B(0x0049f990) = 0;
  Flight_RenderAndTime();
  B(0x0049f990) = a; B(0x0049f6f8) = c;
  Sound_StopAll(g_SoundBank, 0);
  B(0x004a26e0) = 0;
}

/* 0044ff40 */
u8 __fastcall Flight_Frame(u8 *m) {
  if (g_ExitPrompt) {   /* "Exit to Windows?": yes in the language's word, or N */
    prompt_frame();
    u8 done = 0;
    do {
      Input_PollDevices();
      switch (g_Key) {
        case 0x15: if (g_Language == 0) { done = 1; B(0x004b17c0) = 1; } break;   /* Y */
        case 0x18: if (g_Language == 2) { done = 1; B(0x004b17c0) = 1; } break;   /* O */
        case 0x24: if (g_Language == 1) { done = 1; B(0x004b17c0) = 1; } break;   /* J */
        case 0x31: done = 1; break;   /* N */
      }
    } while (!done);
    Input_PollDevices();
    g_ExitPrompt = 0; B(0x004ab1f8) = 0; GLOBAL(0x004ab140, s32) = 0;
  }
  if (g_Paused) {   /* any key */
    prompt_frame();
    u8 done = 0;
    do { Input_PollDevices(); if (g_Key) done++; } while (!done);
    Input_PollDevices();
    g_Paused = 0; B(0x004ab1f8) = 0; GLOBAL(0x004ab140, s32) = 0;
  }
  if ((!B(0x004a2d90) || B(0x004a2d94)) && !B(0x004a2da0)) {
    u8 alt = g_KeyMods & 3, ctl = g_KeyMods & 0xc;
    switch (g_Key) {
      case 0x02: case 0x03: if (alt) B(0x0049f6f8) = 1; break;
      case 0x04: if (alt) { B(0x0049f990) = 0; B(0x0049f6f8) = 0; } break;
      case 0x05: if (alt) { B(0x0049f990) = 1; B(0x0049f6f8) = 0; } break;
      case 0x19:   /* P: pause */
        if (alt && !B(0x004a2d90)) { hud_msg(0); g_Paused = 1; }
        break;
      case 0x1f:   /* S */
        if (alt) hud_msg((B(0x004a3a90) ^= 1) ? 0x12 : 0x13);
        break;
      case 0x20:   /* D */
        if (alt && B(0x0049f718)) { u8 v = B(0x004a2718) == 0; B(0x004a2718) = v; B(0x004a271c) = v; }
        break;
      case 0x21:   /* F */
        if (ctl) B(0x004a271c) = B(0x004a271c) == 0;
        break;
      case 0x24:   /* J */
        if (ctl) { B(0x004a2dec) = 0; B(0x004a2df0) = 0; B(0x004a2de8) = 1; hud_msg(0xd); }
        else if (!(g_KeyMods & 0x13) && B(0x004a41d0) && B(0x004a2c94)) GLOBAL(0x004a41c8, s32) = 0xa;
        break;
      case 0x25:   /* K */
        if (ctl) { B(0x004a2dec) = 0; B(0x004a2de8) = 0; B(0x004a2df0) = 1; hud_msg(0xe); }
        break;
      case 0x2d:   /* X: exit */
        if (alt && !B(0x004a2d90)) { hud_text((const char *)0x004a44f8); g_ExitPrompt = 1; }
        break;
      case 0x2e:   /* C: calibrate the joystick */
        if (!alt) break;
        Joystick_Calibrate((u8 *)0x004a957c, -1);
        Mouse_SetBounds(0, 0, 0x280, 0x1e0);
        Screen_SetMode((u8 *)0x004a9578, GLOBAL(0x004a09d8, s32), 1);
        CameraManager_ActivateCurrent((u8 *)0x004b1830, GLOBAL(0x004a09d8, s32));
        Palette_ApplyToScreen((u8 *)0x004b3648);
        break;
      case 0x2f:   /* V: the version, or ctrl: a toggle */
        if (alt) {
          /* (the last %s: the mission's name, at m; the original then reuses
             that pushed word for the message's time) */
          crt_sprintf((char *)0x004a96a8, (const char *)0x004a4510, GLOBAL(0x004a9570, s32), GLOBAL(0x004a96a0, s32), (const char *)0x004a9698, m);
          hud_text((const char *)0x004a96a8);
        } else if (ctl) hud_msg((B(0x004a333c) ^= 1) ? 0x1a : 0x1b);
        break;
      case 0x32:   /* M */
        if (ctl) { B(0x004a2de8) = 0; B(0x004a2df0) = 0; B(0x004a2dec) = 1; hud_msg(0xf); }
        else if (alt) hud_msg((B(0x004a3a94) ^= 1) ? 0x10 : 0x11);
        break;
      case 0x4b: case 0x4d:   /* gamma down / up */
        if (!ctl) break;
        if (g_Key == 0x4b) { g_Gamma -= 5; if (g_Gamma < 0x1e) g_Gamma = 0x1e; }
        else { g_Gamma += 5; if (g_Gamma > 0x8c) g_Gamma = 0x8c; }
        Video_BuildGammaTable(g_Gamma);
        Palette_ApplyToScreen((u8 *)0x004b3648);
        break;
    }
  }
  NavScript_Update(m + 0x95);
  if (PTR(m, 0x75)) Scene_Tick(PTR(m, 0x75));
  s32 t[3], v[3], w[3], *c;
  u8 *np = PTR(m, 0x81);
  if (np) { s32 *r = Part_GetPosition(np, t); v[0] = r[0]; v[1] = r[1]; v[2] = r[2]; c = v; }
  else c = g_Origin;
  w[0] = c[0]; w[1] = c[1]; w[2] = c[2];
  u8 *sc = SceneList_UpdateCurrent(m + 0x43, w, PTR(m, 0x79));
  PTR(m, 0x79) = sc;
  if (sc) Scene_Tick(sc);
  PartList_Update(m + 0x3b);
  if (!B(0x004a41d4)) U8(m, 0x19) = 1;
  return Flight_UpdateWorld();   /* (the frame's result is the world update's) */
}

#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Flight_Begin ORIG(0x00420a90, void(__cdecl *)(void))
#define FlightOptions_ctor ORIG(0x00437c10, u8 *(__thiscall *)(u8 *, s32))
#define FlightOptions_dtor ORIG(0x004388c0, void(__fastcall *)(u8 *))
#define CameraManager_SelectCockpit ORIG(0x0045b590, void(__thiscall *)(u8 *, s32))
#define Flight_JumpThunk ORIG(0x00434010, void(__thiscall *)(u8 *, s32))
#define Music_UpdateFlightTune ORIG(0x00439520, void(__fastcall *)(u8 *))
#define Flight_DoRouteEndOrder ORIG(0x00434510, void(__fastcall *)(u8 *))
#define ReplayPlaque_Init ORIG(0x00430020, void(__fastcall *)(u8 *))
#define Prompt_YesNo ORIG(0x00430040, s32(__fastcall *)(u8 *))
#define ReplayPlaque_Free ORIG(0x00430380, void(__fastcall *)(u8 *))
#define WaveStream_StopAll ORIG(0x004393f0, void(__fastcall *)(u8 *))
#define Flight_ResetMissionFlags ORIG(0x004269b0, void(__cdecl *)(void))
#define g_MissionExit GLOBAL(0x004a41c8, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTicks GLOBAL(0x004ab280, s32)

/* 00450690: fly the mission until it ends one way or another (2 done, 3 /
   4 ejected / died, 7 restart, 8 / 9 / 10 chained on); the exit code, or
   -1 when the frame said stop */
s32 __fastcall Mission_FlightLoop(u8 *m) {
  s32 ok;
  u8 *x;
  ok = 1;   /* (MSVC's ebx: the last frame's result) */
restart:
  ok = 1;
  g_MissionExit = 1;
  Flight_Begin();
  x = op_new(0x5c);
  u8 *fo = x ? FlightOptions_ctor(x, 1) : 0;
  if (fo) { FlightOptions_dtor(fo); op_delete(fo); }
  if (!B(0x004a4c48)) CameraManager_SelectCockpit((u8 *)0x004b1830, 6);
  Screen_SetMode((u8 *)0x004a9578, 0x101, 1);
  CameraManager_ActivateCurrent((u8 *)0x004b1830, 0x101);
  Palette_ApplyToScreen((u8 *)0x004b3648);
  B(0x004a80a0) = 0;
  if (I32(m, 0x71) == 2) {
    x = op_new(1);
    if (x) Flight_JumpThunk(x, 1);
    op_delete(x);
  }
  if (g_MissionExit == 1) {
    do {
      ok = X_Flight_Frame(m);
      if (!ok) break;
      s32 v[3], t, keep;
      u8 *pp = g_Player + 0x28;
      v[0] = I32(pp, 0); v[1] = I32(pp, 4); v[2] = I32(pp, 8);
      I32(m, 0x4f0) -= g_FrameTicks;
      if (X_Mission_CountSideNear(m, -1, v, *Fixed_FromInt_2(&t, 0x13880))) { keep = 0x500; I32(m, 0x4f0) = keep; }
      GLOBAL(0x004a7f90, s32) = 0;
      B(0x004a57e8) = 0;
      if (g_MissionExit == 1) Flight_RenderAndTime();
      Music_UpdateFlightTune(g_SoundBank);
      if (X_Mission_IsOver(m)) g_MissionExit = 2;
      if (B(0x004a2d98)) {
        g_MissionExit = 4;
        if (B(0x004a2da0)) g_MissionExit = 3;
      }
      if (B(0x004a2da4)) {
        Sound_StopAll(g_SoundBank, 0);
        x = op_new(1);
        if (x) Flight_DoRouteEndOrder(x);
        op_delete(x);
        B(0x004a2da4) = 0;
      }
    } while (g_MissionExit == 1);
  }
  if ((g_MissionExit == 4 || g_MissionExit == 3) && !GLOBAL(0x004ab8d4, s32)) {
    u8 pl[0x30];
    ReplayPlaque_Init(pl);
    s32 r = Prompt_YesNo(pl);
    if (r == 0) g_MissionExit = 7;
    else if (r == 2) { g_MissionExit = 2; ok = 0; }
    ReplayPlaque_Free(pl);
  }
  if (GLOBAL(0x004ab8d4, s32)) g_MissionExit = 2;
  WaveStream_StopAll(g_SoundBank);
  s32 hp = X_Player_HullPercent(m);
  if (hp < 0x19) GLOBAL(0x004ab884, s32) = 3;
  else if (hp < 0x32) GLOBAL(0x004ab884, s32) = 2;
  else { GLOBAL(0x004ab884, s32) = 1; if (hp >= 0x4b) GLOBAL(0x004ab884, s32) = 0; }
  if (g_MissionExit == 7) { GLOBAL(0x004ab880, s32) = 0; GLOBAL(0x004ab87c, s32) = 0; GLOBAL(0x004ab930, s32) = 0; }
  if (g_MissionExit == 8) {
    X_Mission_ChainWithMovie(m);
    if ((u32)m != 0xffffff9cu) goto restart;   /* (the original tests an embedded pointer: always on) */
    g_MissionExit = 2;
  }
  if (g_MissionExit == 9) {
    if ((u32)m != 0xffffff9cu) { X_Mission_Chain(m); goto restart; }
    g_MissionExit = 2;
  }
  if (g_MissionExit == 0xa) {
    if ((u32)m != 0xffffff9cu) { X_Mission_ChainJump(m); goto restart; }
    g_MissionExit = 2;
  }
  GLOBAL(0x004a3340, s32) = 0; GLOBAL(0x004a3344, s32) = 0;
  Flight_ResetMissionFlags();
  X_Mission_End(m);
  return ok ? g_MissionExit : -1;
}

#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define IffFile_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define Iff_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_Read ORIG(0x00483c50, void(__thiscall *)(u8 *, void *, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__thiscall *)(u8 *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Surface_Clear ORIG(0x004735a8, void(__cdecl *)(u8 *, s32))
#define Shape_Blit ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define Input_PollFrame ORIG(0x0040f740, void(__fastcall *)(u8 *))
#define Flight_ResetTimers ORIG(0x0041fac0, void(__cdecl *)(void))
#define PosRef_Resolve ORIG(0x0044c4d0, s32 *(__thiscall *)(u8 *, s32 *))
#define PartList_FindByObject ORIG(0x0044f150, u8 *(__thiscall *)(u8 *, u8 *))
#define Part_IsTeam ORIG(0x0044eaf0, u8(__fastcall *)(u8 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
typedef void(__cdecl *PresentFn)(u8 *, s32, s32, s32, s32);
typedef void(__cdecl *FlipFn)(void);
#define g_Present NAT(GLOBAL(0x0049f9bc, PresentFn P32))
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)

/* 00450a00: the briefing still for the mission's series (its palette
   ramps first), shown until the flight starts */
void __fastcall Mission_ShowStartupScreen(u8 *m) {
  u8 f[0xa4];
  char path[0x48];
  s32 keep = -1;
  I32(m, 0x4ec) = GLOBAL(0x004ab898, s32);
  if (GLOBAL(0x004ab898, s32) < 0) I32(m, 0x4ec) = 0;
  if (GLOBAL(0x004ab8d4, s32)) { keep = I32(m, 0x4ec); I32(m, 0x4ec) = 0xe; }
  u8 *img = 0;
  Path_Build(path, (const char *)0x004a9e20, (const char *)0x004a4540, (const char *)0x004a3020);
  IffFile_ctor(f);
  File_Open(f, path, 1, 1, 0);
  if (Iff_FindForm(f, GLOBAL(0x004a4538, u32), 0) && Iff_FindForm(f, U32(m, 0x372 + 4 * I32(m, 0x4ec)), 0)) {
    if (Iff_FindChunk(f, GLOBAL(0x004a4530, u32), 0)) {
      GLOBAL(0x004a273c, s32) = File_ReadLong(f);
      GLOBAL(0x004a2740, s32) = File_ReadLong(f);
      GLOBAL(0x004a2744, s32) = File_ReadLong(f);
      GLOBAL(0x004a2748, s32) = File_ReadLong(f);
    }
    if (Iff_FindChunk(f, GLOBAL(0x004a4528, u32), 0)) {
      img = Mem_Alloc(U32(f, 0x90));
      Iff_Read(f, img, U32(f, 0x90));
    }
  }
  File_Close(f);
  Surface_Clear(g_Screen, 0);
  g_Present(g_Screen, 0, 0, I32(g_Screen, 0xc), I32(g_Screen, 0x10));
  Input_PollFrame((u8 *)0x004a9578);
  Flight_ResetTimers();
  Shape_Blit(g_Screen, img, 0, 0, 0);
  g_Present(g_Screen, 0, 0, 0x27f, 0x1df);
  Mem_Free(img);
  if (GLOBAL(0x004ab8d4, s32)) I32(m, 0x4ec) = keep;
  IffFile_dtor(f);
}

/* 00450be0 / 00450c20: the active friendly parts, the active enemy ships */
s32 __cdecl Mission_CountActiveSide1Parts(void) {
  u8 *m = g_Mission, *p = PTR(m, 0x3f);
  s32 n = 0;
  for (s32 k = I32(m, 0x3b); k > 0; k--, p += 0x7e)
    if (U32(p, 0x50) & 1 && !(U32(p, 0x50) & 6) && I32(p, 0x3c) == 1) n++;
  return n;
}
s32 __cdecl Mission_CountActiveEnemies(void) {
  u8 *m = g_Mission, *p = PTR(m, 0x3f);
  s32 n = 0;
  for (s32 k = I32(m, 0x3b); k > 0; k--, p += 0x7e) {
    u32 fl = U32(p, 0x50);
    u8 *o = PTR(p, 0x76);
    if (fl & 1 && o && (U8(o, 0x1c) & 0x7f) == 0x5e && !(fl & 6) && I32(p, 0x3c) == -1) n++;
  }
  return n;
}

/* 00450c70: the side's live ships in range of a point (0: anywhere; the
   dead-but-active always counted) */
s32 __thiscall Mission_CountSideNear(u8 *m, s32 side, s32 *v, s32 range) {
  (void)m;
  u8 *p = PTR(g_Mission, 0x3f);
  s32 n = 0;
  for (s32 k = I32(g_Mission, 0x3b); k > 0; k--, p += 0x7e) {
    if (!p) continue;
    u32 fl = U32(p, 0x50) & 1;
    if (!fl || I32(p, 0x3c) != side) continue;
    u8 *o = PTR(p, 0x76);
    if (!o || (U8(o, 0x1c) & 0x7f) != 0x5e || U8(o, 0x7d) || U8(o, 0x1c) == 0xde) continue;
    if (U32(p, 0x50) & 2) { n++; continue; }
    if (U32(p, 0x50) & 6) continue;
    if (!range) { n++; continue; }
    s32 t[3], d[3], *r = Part_GetPosition(p, t);
    d[0] = r[0]; d[1] = r[1]; d[2] = r[2];
    d[0] -= v[0]; d[1] -= v[1]; d[2] -= v[2];
    if (Vec3_ApproxLength(d[0], d[1], d[2]) < range) n++;
  }
  return n;
}

/* 00450d60: where an object's part leaves for: the team's home, else the
   current scene's area centre */
s32 *__thiscall Mission_GetDepartPoint(u8 *m, s32 *out, u8 *o) {
  s32 v[3] = {0, 0, 0}, t[3];
  u8 *p = PartList_FindByObject(g_Mission + 0x3b, o);
  if (p) {
    U32(p, 0x50) |= 4;
    if (Part_IsTeam(p)) { s32 *r = PosRef_Resolve(m + 0x85, t); v[0] = r[0]; v[1] = r[1]; v[2] = r[2]; }
    else if (PTR(m, 0x79)) {
      u8 *a = PTR(PTR(m, 0x79), 6);
      s32 *c = a ? (s32 *)(a + 0x24) : g_Origin;
      v[0] = c[0]; v[1] = c[1]; v[2] = c[2];
    }
  }
  out[0] = v[0]; out[1] = v[1]; out[2] = v[2];
  return out;
}

/* 00450e20 */
u8 *__cdecl Mission_GetPlayerShip(void) { return PTR(PTR(g_Mission, 0x81), 0x76); }

/* 00450e30: the home base (the part flagged 0x40): its object, else its
   area's centre */
s32 *__stdcall Mission_GetHomeBasePos(THIS_(void *this_unused) s32 *out) {
  u8 *m = g_Mission, *p = PTR(m, 0x3f);
  for (s32 i = 0; i < I32(m, 0x3b); i++, p += 0x7e) {
    if (!p || !(U32(p, 0x50) & 0x40)) continue;
    u8 *o = PTR(p, 0x76);
    s32 *c = o ? (s32 *)(o + 0x28) : (s32 *)(PTR(p, 0x20) + 0x24);
    out[0] = c[0]; out[1] = c[1]; out[2] = c[2];
    return out;
  }
  out[0] = g_Origin[0]; out[1] = g_Origin[1]; out[2] = g_Origin[2];
  return out;
}

/* 00450ec0: recount the sides for a new scene */
void __cdecl Mission_SceneChanged(void) {
  s32 n = X_Mission_CountActiveSide1Parts();
  GLOBAL(0x004a41b8, s32) = 0;
  GLOBAL(0x004a41b4, s32) = n;
  n = X_Mission_CountActiveEnemies();
  GLOBAL(0x004a41c0, s32) = 0;
  B(0x004a2da8) = 0;
  GLOBAL(0x004a41bc, s32) = n;
}

#define SceneList_FindAt ORIG(0x0044fd00, u8 *(__thiscall *)(u8 *, s32 *))

/* 00450ef0: may the autopilot engage? (the player's own nav point too
   near, enemies about, a base call refused; with a hud message saying
   why when asked) */
u8 __thiscall Autopilot_CanEngage(u8 *m, u8 landing, u8 say) {
  s32 t, nav[3], pl[3];
  s32 *pp = (s32 *)(g_Player + 0x28);
  pl[0] = pp[0]; pl[1] = pp[1]; pl[2] = pp[2];
  if (B(0x004a2d90) || B(0x004a2d98)) return 0;
  if (!g_Player) return 0;
  if (!U8(m, 0x1a) && !B(0x004a41a4)) { if (say) hud_msg(0x18); return 0; }
  u8 *gm = g_Mission;
  u32 op = U32(gm, 0xa1);
  if (op == 0xfeed00a1u) return 1;
  if (op == 0xfeed00a2u) return B(0x004a41a0) != 0;
  s32 ix = I32(gm, 0xa5);
  u8 *e = I32(gm, 0x23) > ix ? PTR(gm, 0x27) + (ix << 4) : 0;
  nav[0] = nav[1] = nav[2] = 0;   /* (left as it was on the stack by the original) */
  if (e) {
    nav[0] = I32(e, 4); nav[1] = I32(e, 8); nav[2] = I32(e, 0xc);
    u8 *a = PTR(e, 0);
    if (a) { nav[0] += I32(a, 0x24); nav[1] += I32(a, 0x28); nav[2] += I32(a, 0x2c); }
  }
  u8 *sc = SceneList_FindAt(g_Mission + 0x43, nav);
  if (X_Mission_CountSideNear(m, -1, pl, *Fixed_FromInt_2(&t, 0x13880)) || I32(m, 0x4f0) > 0) {
    if (say) hud_msg(0x15);
    return 0;
  }
  if (landing) return X_Mission_PlayerAtBase(m) ? 1 : 0;
  if (PTR(g_Mission, 0x79) == sc &&
      (s32)(Vec3_ApproxLength(nav[0] - pl[0], nav[1] - pl[1], nav[2] - pl[2]) & 0xffffff00) < 0x1f400) {
    if (say) hud_msg(0x16);
    return 0;
  }
  return 1;
}

#define TypeRegistry_Clear ORIG(0x004560c0, void(__fastcall *)(u8 *))
#define FlagList_Free ORIG(0x0044c5d0, void(__fastcall *)(u8 *))
#define World_UnloadThunk ORIG(0x00420a80, void(__fastcall *)(u8 *))
#define World_Unload ORIG(0x00420920, void(__cdecl *)(void))
#define ProgList_Free ORIG(0x0044db30, void(__fastcall *)(u8 *))
#define SceneList_Free ORIG(0x0044fcc0, void(__fastcall *)(u8 *))
#define PartList_Free ORIG(0x0044f070, void(__fastcall *)(u8 *))
#define CastList_Clear ORIG(0x0044dc80, void(__fastcall *)(u8 *))
#define MessageList_Free ORIG(0x0044c450, void(__fastcall *)(u8 *))
#define SpotList_Free ORIG(0x0044f870, void(__fastcall *)(u8 *))
#define AreaList_Free ORIG(0x0044f6f0, void(__fastcall *)(u8 *))
#define Comms_ClearAll ORIG(0x00433390, void(__cdecl *)(void))

static void free_tables(u8 *m) {
  static const u16 off[6] = {0x2e7, 0x2e3, 0x2df, 0x1ca, 0x1c6, 0x1c2};
  for (s32 i = 0; i < 6; i++) { Mem_Free(PTR(m, off[i])); PTR(m, off[i]) = 0; }
}

/* 00451140 */
void __fastcall Mission_Destroy(u8 *m) {
  X_Mission_Clear(m);
  TypeRegistry_Clear((u8 *)0x004ab360);
  g_Mission = 0;
  free_tables(m);
  U32(m, 0xa1) = 0xfeed0000u;
  op_delete(PTR(m, 0x95));
  PTR(m, 0x95) = 0;
  FlagList_Free(m + 0x5c);
  World_UnloadThunk(m + 0x5b);
  ProgList_Free(m + 0x4f);
  SceneList_Free(m + 0x43);
  PartList_Free(m + 0x3b);
  CastList_Clear(m + 0x33);
  MessageList_Free(m + 0x2b);
  SpotList_Free(m + 0x23);
  AreaList_Free(m + 0x1b);
}

/* 00451260 */
void __fastcall Mission_Clear(u8 *m) {
  AreaList_Free(m + 0x1b);
  SpotList_Free(m + 0x23);
  MessageList_Free(m + 0x2b);
  CastList_Clear(m + 0x33);
  PartList_Free(m + 0x3b);
  SceneList_Free(m + 0x43);
  ProgList_Free(m + 0x4f);
  FlagList_Free(m + 0x5c);
  U32(m, 0xa1) = 0xfeed0000u;
  op_delete(PTR(m, 0x95));
  PTR(m, 0x95) = 0;
  static const u16 off[6] = {0x1ca, 0x1c6, 0x1c2, 0x2e7, 0x2e3, 0x2df};
  for (s32 i = 0; i < 6; i++) { Mem_Free(PTR(m, off[i])); PTR(m, off[i]) = 0; }
  U8(m, 0x2eb) = 0;
  Comms_ClearAll();
  PTR(m, 0x79) = 0; PTR(m, 0x75) = 0; PTR(m, 0x81) = 0;
}

/* 00451360 */
void __thiscall Mission_SetChainMovie(u8 *m, s32 movie) { I32(m, 0x6d) = movie; g_MissionExit = 8; }

/* 00451380 */
void __cdecl Screen_ClearAndPresent(void) {
  Surface_Clear(g_Screen, 0);
  g_Present(g_Screen, 0, 0, I32(g_Screen, 0xc), I32(g_Screen, 0x10));
}

#define Music_StopAndWait ORIG(0x004397a0, void(__fastcall *)(u8 *))
#define SoundBank_Close ORIG(0x004393e0, void(__fastcall *)(u8 *))
#define MemBlock_FreeAll ORIG(0x00485e90, void(__cdecl *)(void))
#define FileCache_Trim ORIG(0x00485610, void(__cdecl *)(void))
#define Audio_OpenGameflowBank ORIG(0x00424b90, void(__cdecl *)(void))
#define Audio_OpenFlightBank ORIG(0x00424bf0, void(__cdecl *)(void))
#define Movie_Play ORIG(0x0041c240, s32(__cdecl *)(const char *, u32, s32, u8, u8, u32, u32))


/* the common middle of the chains: free the caches, drop the mission */
static void chain_unload(u8 *m) {
  MemBlock_FreeAll();
  B(0x004a7e8c) = 1; GLOBAL(0x004a7e84, s32) = 0; FileCache_Trim();
  B(0x004a7e8c) = 1; GLOBAL(0x004a7e84, s32) = 0x20000; FileCache_Trim();
}
static void chain_load(u8 *m, s32 how) {
  if (U8(m, 0x64)) {
    X_Mission_Load(m, (const char *)m + 0x64, how);
    B(0x004a41d4) = 1;
    X_Mission_Started(m);
  }
}

/* 004513b0: on to the next mission through a movie */
void __fastcall Mission_ChainWithMovie(u8 *m) {
  char path[0x50];
  Sound_StopAll(g_SoundBank, 0);
  Music_StopAndWait(g_SoundBank);
  SoundBank_Close(g_SoundBank);
  chain_unload(m);
  Path_Build(path, (const char *)0x004aa0d0, (const char *)PTR(m, 0x6d), (const char *)0x004a4548);
  GLOBAL(0x004a3340, s32) = 0; GLOBAL(0x004a3344, s32) = 0;
  Flight_ResetMissionFlags();
  World_Unload();
  X_Mission_Clear(m);
  Audio_OpenGameflowBank();
  s32 lang = -1;
  u8 sub = B(0x0049f6fc) == 0;
  B(0x004a41d8) = 1;
  GLOBAL(0x004aaa50, s32) = 0;
  if (GLOBAL(0x004a0fdc, s32)) lang = g_Language;
  Movie_Play(path, sub, lang, B(0x004a3a48), 0, 0, 0);
  Audio_OpenFlightBank();
  B(0x004a41d8) = 0;
  chain_load(m, 1);
}

/* 004514c0 */
void __fastcall Mission_Chain(u8 *m) {
  SoundBank_Close(g_SoundBank);
  chain_unload(m);
  GLOBAL(0x004a3340, s32) = 0; GLOBAL(0x004a3344, s32) = 0;
  Flight_ResetMissionFlags();
  World_Unload();
  X_Mission_Clear(m);
  Audio_OpenFlightBank();
  chain_load(m, 1);
}

/* 00451550: on through a jump */
void __fastcall Mission_ChainJump(u8 *m) {
  u8 *x = op_new(1);
  if (x) Flight_JumpThunk(x, 0);
  op_delete(x);
  SoundBank_Close(g_SoundBank);
  chain_unload(m);
  GLOBAL(0x004a3340, s32) = 0; GLOBAL(0x004a3344, s32) = 0;
  Flight_ResetMissionFlags();
  World_Unload();
  X_Mission_Clear(m);
  Audio_OpenFlightBank();
  chain_load(m, 2);
}

#define Cache_Preload ORIG(0x00456100, void(__thiscall *)(u8 *, const char *))

/* 00451610: the pilot and ship models, loaded ahead (the argument unused) */
void __thiscall Mission_PreloadPilotModels(u8 *m, s32 unused) {
  (void)m; (void)unused;
  static const u32 names[20] = {0x4a45f0, 0x4a45e4, 0x4a45dc, 0x4a45d4, 0x4a45cc, 0x4a45c4, 0x4a45bc, 0x4a45b4, 0x4a45ac, 0x4a45a4,
                                0x4a4598, 0x4a4590, 0x4a4588, 0x4a4580, 0x4a4578, 0x4a4570, 0x4a4568, 0x4a4560, 0x4a4558, 0x4a4550};
  for (s32 i = 0; i < 20; i++) Cache_Preload((u8 *)0x004ab360, (const char *)names[i]);
}

/* 00451740: a fresh mission: the flags, the bank names and the briefing
   still forms by series */
void __fastcall Mission_ResetState(u8 *m) {
  static const u32 nm1[14] = {0x4a470c, 0x4a4704, 0x4a46fc, 0x4a46f4, 0x4a46ec, 0x4a46e4, 0x4a46dc,
                              0x4a46d4, 0x4a46cc, 0x4a46c4, 0x4a46bc, 0x4a46b4, 0x4a46ac, 0x4a46ac};
  static const u32 nm2[30] = {0x4a46a4, 0x4a469c, 0x4a4690, 0x4a46a4, 0x4a4688, 0x4a46a4, 0x4a4680, 0x4a4674, 0x4a466c, 0x4a4664,
                              0x4a46a4, 0x4a465c, 0x4a4650, 0x4a46a4, 0x4a4648, 0x4a46a4, 0x4a4680, 0x4a463c, 0x4a4634, 0x4a462c,
                              0x4a46a4, 0x4a46a4, 0x4a4620, 0x4a46a4, 0x4a4618, 0x4a46a4, 0x4a46a4, 0x4a460c, 0x4a4604, 0x4a45fc};
  U8(m, 0x2eb) = 0;
  B(0x004b17c0) = 0; B(0x004b17e8) = 0; B(0x004b17cc) = 0;
  B(0x004a4198) = 0; B(0x004a419c) = 0; B(0x004a41a0) = 0; B(0x004a41a4) = 0;
  g_Mission = m;
  PTR(m, 0x81) = 0; PTR(m, 0x7d) = 0; PTR(m, 0x79) = 0; PTR(m, 0x75) = 0;
  U8(m, 0x1a) = 1;
  I32(m, 0x4f0) = 0; I32(m, 0x71) = 0;
  B(0x004a41d0) = 0; B(0x004a41a8) = 0;
  for (s32 i = 0; i < 5; i++) I32(m, 0x4dc + 4 * i) = -1;
  GLOBAL(0x004a41c4, s32) = 0x32;
  U8(m, 0x19) = 0;
  B(0x004a41d4) = 1;
  B(0x004a2d90) = 0; B(0x004a2da0) = 0; B(0x004a2da4) = 0; B(0x004a3524) = 0; B(0x004a3aa8) = 0;
  B(0x004a5800) = 0; B(0x004a57f0) = 0; B(0x004a57f4) = 0; B(0x004a57f8) = 0;
  I32(m, 0x6d) = 0;
  for (s32 i = 0; i < 0x40; i++) U32(m, 0x4f4 + 4 * i) = 0;
  for (s32 i = 0; i < 14; i++) { crt_strncpy((char *)m + 0x2f4 + 9 * i, (const char *)nm1[i], 8); U8(m, 0x2fc + 9 * i) = 0; }
  static const s32 bk[7] = {0x3d, 0x3e, 0x3f, 0x42, 0x40, 0x40, 0x40};
  for (s32 i = 0; i < 7; i++) I32(m, 0x4c0 + 4 * i) = bk[i];
  /* TSSA TSSM TSSH TSSB TSSE TSSE TSSE  TSVA TSVM TSVH TSVB TSVE TSVE TSVE  TSSS TSVS */
  static const u32 tg[16] = {0x54535341, 0x5453534d, 0x54535348, 0x54535342, 0x54535345, 0x54535345, 0x54535345,
                             0x54535641, 0x5453564d, 0x54535648, 0x54535642, 0x54535645, 0x54535645, 0x54535645,
                             0x54535353, 0x54535653};
  for (s32 i = 0; i < 16; i++) U32(m, 0x372 + 4 * i) = tg[i];
  for (s32 i = 0; i < 30; i++) { crt_strncpy((char *)m + 0x3b2 + 9 * i, (const char *)nm2[i], 8); U8(m, 0x3ba + 9 * i) = 0; }
}

#define Error ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define Iff_ExitForm ORIG(0x00483950, void(__fastcall *)(u8 *))
#define File_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define File_ReadShort ORIG(0x00483e50, u32(__fastcall *)(u8 *))   /* u16 in ax */
#define Name8_Normalize ORIG(0x00489930, void(__fastcall *)(u8 *))
#define Name8_Read ORIG(0x00489900, void(__thiscall *)(u8 *, u8 *))
#define World_PreloadPalette ORIG(0x0041f9f0, void(__cdecl *)(u8 *))
#define World_PreloadInline ORIG(0x0041faa0, void(__cdecl *)(u8 *))
#define World_Open ORIG(0x0041f930, void(__cdecl *)(u8 *, s32))
#define World_Load ORIG(0x0041fad0, void(__cdecl *)(u8 *, s32))
#define NavMap_Load ORIG(0x0044c150, void(__thiscall *)(u8 *, u8 *))
#define CastList_Load ORIG(0x0044dc00, void(__thiscall *)(u8 *, u8 *))
#define AreaList_Load ORIG(0x0044f530, void(__thiscall *)(u8 *, u8 *))
#define SpotList_Load ORIG(0x0044f780, void(__thiscall *)(u8 *, u8 *, u8 *))
#define MessageList_Load ORIG(0x0044c3d0, void(__thiscall *)(u8 *, u8 *))
#define FlagList_Load ORIG(0x0044c540, void(__thiscall *)(u8 *, u8 *))
#define ProgList_Load ORIG(0x0044dac0, void(__thiscall *)(u8 *, u8 *, u8 *))
#define PartList_Load ORIG(0x0044ef50, void(__thiscall *)(u8 *, u8 *))
#define SceneList_Load ORIG(0x0044fbe0, void(__thiscall *)(u8 *, u8 *, u8 *))
#define AreaList_Get ORIG(0x0044f750, u8 *(__thiscall *)(u8 *, s32))
#define crt_toupper ORIG(0x00490cc0, s32(__cdecl *)(s32))
#define SceneList_Get ORIG(0x0044fd50, u8 *(__thiscall *)(u8 *, s32))
#define Scene_Start ORIG(0x0044fb50, void(__fastcall *)(u8 *))
#define PartList_FindPlayer ORIG(0x0044f0e0, u8 *(__fastcall *)(u8 *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define NavRoute_Build ORIG(0x00468d50, void(__thiscall *)(u8 *, u8 *))
#define SoundBank_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, u32, s32, s32, s32))
#define FighterWeapons_ApplyLoadout ORIG(0x0040cee0, void(__fastcall *)(u8 *))
#define g_Flip NAT(GLOBAL(0x0049f9b8, FlipFn P32))
#define MSGBUF ((char *)0x004aa2a8)

/* skip past the chunk just read; read a chunk again from its start */
#define SKIP(f) (U32(f, 0x60) = ((U32(f, 0x90) + 1) & ~1u) + U32(f, 0x94) + 8)
#define REWIND(f) (U32(f, 0x60) = U32(f, 0x94) + 8)
static void fail(const char *fmt) { crt_sprintf(MSGBUF, fmt); Error(MSGBUF); }

/* 00451de0: load a mission (how: 0 from the game flow, with its
   startup screen; 1 chained; 2 after a jump) */
void __thiscall Mission_Load(u8 *m, const char *name, s32 how) {
  u8 f[0xb4], n8[12], nm[12], *ref;
  char path[0x48];
  s32 t[3], v[3], w[3], *c;
  X_Mission_ResetState(m);
  I32(m, 0x71) = how;
  crt_strncpy((char *)m, name, 8);
  U8(m, 8) = 0;
  Name8_Normalize(m);
  if (U32(m, 0) == GLOBAL(0x004a4190, u32) && U32(m, 4) == GLOBAL(0x004a4194, u32)) {
    Path_Build(path, (const char *)0x004a0df8, name, (const char *)0x004a3020);
    const char *s = (const char *)0x004a2d6c;
    char *d = (char *)0x004ab3a8;
    while ((*d++ = *s++) != 0) {}
  } else Path_Build(path, (const char *)0x004a9eb0, name, (const char *)0x004a3020);
  IffFile_ctor(f);
  U32(f, 0xa4) = 0; U8(f, 0xb0) = 0;
  if (!File_Open(f, path, 1, 1, 0)) { crt_sprintf(MSGBUF, (const char *)0x004a476c, name); Error(MSGBUF); goto loaded; }
  if (!Iff_FindForm(f, 0x4e53494d, 0)) { crt_sprintf(MSGBUF, (const char *)0x004a4788, name); Error(MSGBUF); goto loaded; }   /* MISN */
  s32 ver = 0;
  if (Iff_FindChunk(f, 0x53524556, 0)) ver = (u16)File_ReadShort(f);   /* VERS */
  if (ver < 0x500) Error((const char *)0x004a4914, ver, 0x500);
  if (Iff_FindForm(f, 0x444c5257, 0)) {   /* WRLD: the palette ahead of the still */
    if (Iff_FindChunk(f, 0x454c4946, 0)) {   /* FILE */
      U32(n8, 0) = 0; U32(n8, 4) = 0; U8(n8, 8) = 0;
      Name8_Read(n8, f);
      World_PreloadPalette(n8);
      SKIP(f);
    } else World_PreloadInline(f);
    Iff_ExitForm(f);
  } else fail((const char *)0x004a48f8);
  if (!how) X_Mission_ShowStartupScreen(m);
  if (Iff_FindForm(f, 0x56414e, 0)) {   /* NAV */
    if (Iff_FindChunk(f, 0x41524554, 0)) { Iff_Read(f, m + 0x2eb, 8); U8(m, 0x2f3) = 0; }   /* TERA */
    if (!Iff_FindForm(f, 0x414756, 0)) Error((const char *)0x004a48cc);   /* VGA */
    NavMap_Load(m + 0xb1, f);
    Iff_ExitForm(f);
    if (!Iff_FindForm(f, 0x41475653, 0)) Error((const char *)0x004a48a0);   /* SVGA */
    NavMap_Load(m + 0x1ce, f);
    Iff_ExitForm(f);
    Iff_ExitForm(f);
  } else Error((const char *)0x004a4878);
  if (Iff_FindChunk(f, 0x454d414e, 0)) {   /* NAME */
    if (U32(f, 0x90) >= 0x10) { crt_sprintf(MSGBUF, (const char *)0x004a4850, 0x10); Error(MSGBUF); }
    Iff_Read(f, m + 9, U32(f, 0x90));
    U8(m, 9 + U32(f, 0x90)) = 0;
  } else { U8(m, 9) = 'U'; U8(m, 0xa) = 'N'; U8(m, 0xb) = 'K'; U8(m, 0xc) = 0; }
  if (Iff_FindChunk(f, 0x454e5554, 0)) B(0x004a41b0) = File_ReadByte(f);   /* TUNE */
  Music_UpdateFlightTune(g_SoundBank);
  if (Iff_FindChunk(f, 0x4b434f43, 0)) { REWIND(f); Iff_Read(f, (u8 *)0x004b17d8, U32(f, 0x90)); }   /* COCK */
  else Error((const char *)0x004a4824);
  X_Mission_SelectCockpitName(m);
  if (Iff_FindForm(f, 0x444c5257, 0)) {   /* WRLD */
    if (Iff_FindChunk(f, 0x454c4946, 0)) {
      U32(n8, 0) = 0; U32(n8, 4) = 0; U8(n8, 8) = 0;
      Name8_Read(n8, f);
      World_Open(n8, how ? 0 : 1);
      SKIP(f);
    } else World_Load(f, 1);
    Iff_ExitForm(f);
  } else fail((const char *)0x004a48f8);
  if (Iff_FindChunk(f, 0x54534143, 0)) { CastList_Load(m + 0x33, f); SKIP(f); }   /* CAST */
  if (Iff_FindChunk(f, 0x41455241, 0)) { AreaList_Load(m + 0x1b, f); SKIP(f); }   /* AREA */
  if (Iff_FindChunk(f, 0x544f5053, 0)) { SpotList_Load(m + 0x23, m, f); SKIP(f); }   /* SPOT */
  if (Iff_FindChunk(f, 0x5347534d, 0)) {   /* MSGS, or the language's MSGF / MSGG */
    if (g_Language == 2) { if (!Iff_FindChunk(f, 0x4647534d, 0)) Iff_FindChunk(f, 0x5347534d, 0); }
    else if (g_Language == 1) { if (!Iff_FindChunk(f, 0x4747534d, 0)) Iff_FindChunk(f, 0x5347534d, 0); }
    MessageList_Load(m + 0x2b, f);
    SKIP(f);
  }
  if (Iff_FindChunk(f, 0x47414c46, 0)) { FlagList_Load(m + 0x5c, f); SKIP(f); }   /* FLAG */
  if (Iff_FindChunk(f, 0x474f5250, 0)) {   /* PROG */
    if (U8(f, 0x90) & 3) fail((const char *)0x004a47ec);
    ProgList_Load(m + 0x4f, m, f);
    SKIP(f);
  }
  if (Iff_FindChunk(f, 0x54524150, 0)) { PartList_Load(m + 0x3b, f); SKIP(f); }   /* PART */
  I32(m, 0x5f4) = 0;
  if (Iff_FindChunk(f, 0x4d414554, 0)) {   /* TEAM */
    s32 n = (s32)(U32(f, 0x90) >> 2);
    I32(m, 0x5f4) = n;
    if (n > 0x40) fail((const char *)0x004a47c8);
    REWIND(f);
    Iff_Read(f, m + 0x4f4, U32(f, 0x90));
  } else fail((const char *)0x004a47ac);
  if (Iff_FindForm(f, 0x59414c50, 0)) { SceneList_Load(m + 0x43, m, f); Iff_ExitForm(f); }   /* PLAY */
  if (Iff_FindForm(f, 0x44414f4c, 0)) { X_Mission_PreloadPilotModels(m, (s32)f); Iff_ExitForm(f); }   /* LOAD */
  if (Iff_FindChunk(f, 0x454d4f48, 0)) {   /* HOME */
    PTR(m, 0x85) = AreaList_Get(m + 0x1b, (u16)File_ReadShort(f));
    I32(m, 0x89) = File_ReadLong(f);
    I32(m, 0x8d) = File_ReadLong(f);
    I32(m, 0x91) = File_ReadLong(f);
    SKIP(f);
  } else { I32(m, 0x85) = 0; I32(m, 0x91) = 0; I32(m, 0x8d) = 0; I32(m, 0x89) = 0; }
  Iff_ExitForm(f);
loaded:
  if (crt_toupper(((const signed char *)name)[4]) == 'P') B(0x004a41a8) = 1;
  X_Mission_PlaceStart(m);
  PTR(m, 0x75) = SceneList_Get(m + 0x43, 0);
  if (!PTR(m, 0x75)) { crt_sprintf(MSGBUF, (const char *)0x004a4738, name); Error(MSGBUF); }
  Scene_Start(PTR(m, 0x75));
  u8 *p = PartList_FindPlayer(m + 0x3b);
  PTR(m, 0x81) = p;
  if (!p || !PTR(p, 0x76)) fail((const char *)0x004a4720);
  U32(PTR(m, 0x81), 0x50) |= 0x10;
  U32(PTR(m, 0x81), 0x50) |= 0x20;
  ref = PTR(PTR(m, 0x81), 0x76);
  ObjRef_Set((u8 *)0x004ab3c0, ref);
  ObjRef_Clear((u8 *)&ref);
  if (PTR(m, 0x81)) { s32 *r = Part_GetPosition(PTR(m, 0x81), t); v[0] = r[0]; v[1] = r[1]; v[2] = r[2]; c = v; }
  else c = g_Origin;
  w[0] = c[0]; w[1] = c[1]; w[2] = c[2];
  SceneList_UpdateCurrent(m + 0x43, w, 0);
  if (PTR(m, 0x79) && !PTR(m, 0x85)) {
    s32 *r = Part_GetPosition(PTR(m, 0x81), t);
    I32(m, 0x89) = r[0]; I32(m, 0x8d) = r[1]; I32(m, 0x91) = r[2];
  }
  NavRoute_Build(m + 0x95, m);
  crt_strncpy((char *)nm, (const char *)0x004a4714, 8);
  U8(nm, 8) = 0;
  if (!GLOBAL(0x004ab8d4, s32) && !how && (U32(m, 0) != U32(nm, 0) || U32(m, 4) != U32(nm, 4)) && !B(0x004a41a8))
    SoundBank_Play(g_SoundBank, 0xdeaf0032u, 0x8000, GLOBAL(0x004a3a84, s32), 0);
  FighterWeapons_ApplyLoadout(PTR(PTR(PTR(m, 0x81), 0x76), 0x9c));
  u8 *q = X_Mission_GetCurrentNavPart(m);
  if (q && PTR(q, 0x76)) FighterWeapons_ApplyLoadout(PTR(PTR(q, 0x76), 0x9c));
  if (how) {
    Screen_SetMode((u8 *)0x004a9578, 0xf101, 0);
    Input_PollFrame((u8 *)0x004a9578);
    X_Screen_ClearAndPresent();
    g_Flip();
  }
  IffFile_dtor(f);
}

/* 00452870: the cockpit for the series */
void __fastcall Mission_SelectCockpitName(u8 *m) {
  s32 s = GLOBAL(0x004ab898, s32);
  I32(m, 0x4ec) = s;
  if (s > -1) {
    const char *a = (const char *)m + 0x333 + 9 * s;
    char *d = (char *)0x004b17d8;
    while ((*d++ = *a++) != 0) {}
  }
}

#define Pilot_GetLevel ORIG(0x004078e0, s32(__cdecl *)(s32))
#define PartList_Get ORIG(0x0044f0c0, u8 *(__thiscall *)(u8 *, s32))

static u8 *cast_of(u8 *m, u8 *part) {
  s32 i = I32(part, 0x1b);
  return I32(m, 0x33) > i ? PTR(m, 0x37) + 13 * i : 0;
}
/* a wingman's ship by the pilot's rank (the first series' banks: the
   later ones +10, the 'P' missions +20), or none */
static void wing_ship(u8 *m, u8 *part, s32 pilot) {
  if (pilot <= 0) { U8(part, 0x65) = 1; return; }
  u8 *c = cast_of(m, part);
  s32 lv = Pilot_GetLevel(pilot);
  s32 k = pilot;
  if (B(0x004a41a8)) k += 0x14;
  else if (lv >= 5) k += 0xa;
  if (lv == -1) {
    if (B(0x004a41a8)) { U8(part, 0x65) = 1; return; }
    crt_strncpy((char *)c, (const char *)0x004a4928, 8);
  } else crt_strncpy((char *)c, (const char *)m + 0x3b2 + 9 * k, 8);
}

/* 004528c0: the player's ship and the wingmen's, by series and pilots */
void __fastcall Mission_PlaceStart(u8 *m) {
  s32 n = I32(m, 0x5f4);
  for (s32 i = 0; i < n; i++) {
    u8 *part = PartList_Get(m + 0x3b, I32(m, 0x4f4 + 4 * i));
    s32 s = GLOBAL(0x004ab898, s32);
    I32(m, 0x4ec) = s;
    I32(m, 0x4e8) = GLOBAL(0x004ab8a0, s32);
    I32(m, 0x4dc) = GLOBAL(0x004ab89c, s32);
    I32(m, 0x4e0) = GLOBAL(0x004ab928, s32);
    I32(m, 0x4e4) = GLOBAL(0x004ab92c, s32);
    if (s > -1 && I32(m, 0x4e8) == -1) I32(m, 0x4e8) = s;
    if (i == 0 && s > -1) {
      crt_strncpy((char *)part, (const char *)m + 0x2f4 + 9 * s, 8);
      U8(part, 8) = 0;
      if (I32(m, 0x4ec) < 5) {
        char *e = (char *)part;
        while (*e) e++;
        e[0] = 'P'; e[1] = 0;
      }
      u8 *c = cast_of(m, part);
      I32(c, 9) = I32(m, 0x4c0 + 4 * I32(m, 0x4ec));
    }
    if (i == 1) {
      s32 e = I32(m, 0x4e8);
      if (e > -1) {
        crt_strncpy((char *)part, (const char *)m + 0x2f4 + 9 * e, 8);
        U8(part, 8) = 0;
        u8 *c = cast_of(m, part);
        I32(c, 9) = I32(m, 0x4c0 + 4 * I32(m, 0x4e8));
      }
      wing_ship(m, part, I32(m, 0x4dc));
    }
    if (i == 2) wing_ship(m, part, I32(m, 0x4e0));
    if (i == 3) wing_ship(m, part, I32(m, 0x4e4));
  }
}

/* 00452b80: is the part one of the team's? */
u8 __thiscall Mission_IsTeamPart(u8 *m, u8 *part) {
  s32 ix = (s32)(part - PTR(m, 0x3f)) / 0x7e;
  for (s32 i = 0; i < I32(m, 0x5f4); i++)
    if (I32(m, 0x4f4 + 4 * i) == ix) return 1;
  return 0;
}

/* 00452bc0: the live, placed ships of the player's flight (flag 0x20) */
s32 __thiscall Mission_CollectFlightShips(u8 *m, u8 *P32 *out) {
  s32 n = 0;
  for (s32 i = 0; I32(m, 0x3b) > i; i++) {
    u8 *p = PartList_Get(m + 0x3b, i), *o = PTR(p, 0x76);
    if (!o) continue;
    u32 fl = U32(p, 0x50);
    if (fl & 2 || !(fl & 0x20) || fl & 4 || U8(o, 0x7d)) continue;
    *out++ = o;
    n++;
  }
  return n;
}

/* 00452c20: the part of the team slot now chosen */
u8 *__fastcall Mission_GetCurrentNavPart(u8 *m) {
  s32 n = I32(m, 0x5f4), ix = GLOBAL(0x004a41cc, s32);
  if (!n || ix >= n) return 0;
  return PartList_Get(m + 0x3b, I32(m, 0x4f4 + 4 * ix));
}

#define Scene_End ORIG(0x0044fb90, void(__fastcall *)(u8 *))
#define Mem_TotalSize ORIG(0x00486010, u32(__cdecl *)(void))
#define Pilot_Remove ORIG(0x00407850, void(__cdecl *)(s32))

/* 00452d20: the wingmen lost on the mission off the roster */
void __cdecl Mission_RemoveLostPilots(void) {
  if (B(0x004a57f0)) Pilot_Remove(I32(g_Mission, 0x4dc));
  if (B(0x004a57f4)) Pilot_Remove(I32(g_Mission, 0x4e0));
  if (B(0x004a57f8)) Pilot_Remove(I32(g_Mission, 0x4e4));
}

/* 00452c50 */
void __fastcall Mission_End(u8 *m) {
  if (PTR(m, 0x79)) Scene_End(PTR(m, 0x79));
  if (PTR(m, 0x75)) Scene_End(PTR(m, 0x75));
  if (U32(m, 0) == GLOBAL(0x004a4190, u32) && U32(m, 4) == GLOBAL(0x004a4194, u32)) g_MissionExit = 6;
  B(0x004a41d4) = 1;
  X_Mission_RemoveLostPilots();
  SoundBank_Close(g_SoundBank);
  MemBlock_FreeAll();
  B(0x004a7e8c) = 1; GLOBAL(0x004a7e84, s32) = 0; FileCache_Trim();
  u32 sz = Mem_TotalSize();
  B(0x004a7e8c) = 1;
  GLOBAL(0x004a7e84, s32) = sz < 0x5b8d80u ? 0x20000 : 0x2dc6c0;
  FileCache_Trim();
  X_Mission_Clear(m);
  World_Unload();
  GLOBAL(0x004b17c8, s32) = 0; GLOBAL(0x004b17c4, s32) = 0;
}

/* 00452d10 */
void __fastcall Mission_Started(u8 *m) { (void)m; }

#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define RunProgram ORIG(0x0044dbb0, void(__stdcall *)(u8 *, u8 *))

/* 00452d80: home: the base hailed, stopped near it */
u8 __fastcall Mission_IsOver(u8 *m) {
  u8 *pl = g_Player;
  s32 sp;
  if (!pl || B(0x004a2d90) || B(0x004a2d98)) return 0;
  u8 cleared = B(0x004a2d9c);
  Vec3_Length((s32 *)(pl + 0x58), &sp);
  u8 ok = X_Mission_PlayerAtBase(m);
  u8 *bp = PartList_FindByObject(m + 0x3b, GLOBAL(0x004ab3b8, u8 *P32));
  if (B(0x004a3524)) return 0;
  if (!cleared) return 0;
  if (ok && sp < 0x6400 && U32(bp, 0x50) & 0x40 && B(0x004a41a0)) return 1;
  if (sp < 0x6400 && U8(m, 0x19) && U32(bp, 0x50) & 0x40 && B(0x004a41a0)) return 1;
  return 0;
}

/* 00452e50 / 00452e80 / 00452eb0: the standing scene's end program, then
   whether its flag is still clear */
static void run_end(u8 *m) {
  u8 *sc = PTR(m, 0x75);
  if (sc) RunProgram(PTR(sc, 0x12), 0);
}
u8 __fastcall Mission_RunSceneEnd(u8 *m) { run_end(m); return GLOBAL(0x004ab888, s32) == 0; }
u8 __fastcall Mission_RunSceneEndProgram(u8 *m) { run_end(m); return GLOBAL(0x004ab870, s32) == 0; }
u8 __fastcall Mission_PlayerAtBase(u8 *m) { run_end(m); return GLOBAL(0x004ab888, s32) == 0; }

/* 00452ee0 */
s32 __fastcall Player_HullPercent(u8 *m) {
  (void)m;
  u8 *h = PTR(g_Player, 0xa4);
  s32 r = (I32(h, 0x40) << 8) / I32(h, 0x3c);
  return (r * 100) >> 8;
}

#define Dispatcher_ctor ORIG(0x004818f0, void(__fastcall *)(u8 *))
/* 00452f10 */
u8 *__fastcall Dispatcher_ctor_Thunk(u8 *d) { Dispatcher_ctor(d); return d; }

/* 00452f20 / 00452f50 */
void __cdecl BaseGumpStack_ClearNoDelete(void) {
  s32 top = GLOBAL(0x004a7b4c, s32);
  if (top < 0) return;
  for (s32 i = top; i >= 0; i--) ((u32 *)0x004b2000)[i] = 0;
  GLOBAL(0x004a7b4c, s32) = -1;
}
void __cdecl BaseGumpStack_PopNoDelete(void) {
  s32 top = GLOBAL(0x004a7b4c, s32);
  if (top < 0) return;
  ((u32 *)0x004b2000)[top] = 0;
  GLOBAL(0x004a7b4c, s32) = top - 1;
}

const Hook mflow_hooks[] = {
  {0x0044ff40, (void *)Flight_Frame, "Flight_Frame"},
  {0x00450690, (void *)Mission_FlightLoop, "Mission_FlightLoop"},
  {0x00450a00, (void *)Mission_ShowStartupScreen, "Mission_ShowStartupScreen"},
  {0x00450be0, (void *)Mission_CountActiveSide1Parts, "Mission_CountActiveSide1Parts"},
  {0x00450c20, (void *)Mission_CountActiveEnemies, "Mission_CountActiveEnemies"},
  {0x00450c70, (void *)Mission_CountSideNear, "Mission_CountSideNear"},
  {0x00450d60, (void *)Mission_GetDepartPoint, "Mission_GetDepartPoint"},
  {0x00450e20, (void *)Mission_GetPlayerShip, "Mission_GetPlayerShip"},
  {0x00450e30, (void *)Mission_GetHomeBasePos, "Mission_GetHomeBasePos"},
  {0x00450ec0, (void *)Mission_SceneChanged, "Mission_SceneChanged"},
  {0x00450ef0, (void *)Autopilot_CanEngage, "Autopilot_CanEngage"},
  {0x00451140, (void *)Mission_Destroy, "Mission_Destroy"},
  {0x00451260, (void *)Mission_Clear, "Mission_Clear"},
  {0x00451360, (void *)Mission_SetChainMovie, "Mission_SetChainMovie"},
  {0x00451380, (void *)Screen_ClearAndPresent, "Screen_ClearAndPresent"},
  {0x004513b0, (void *)Mission_ChainWithMovie, "Mission_ChainWithMovie"},
  {0x004514c0, (void *)Mission_Chain, "Mission_Chain"},
  {0x00451550, (void *)Mission_ChainJump, "Mission_ChainJump"},
  {0x00451610, (void *)Mission_PreloadPilotModels, "Mission_PreloadPilotModels"},
  {0x00451740, (void *)Mission_ResetState, "Mission_ResetState"},
  {0x00451de0, (void *)Mission_Load, "Mission_Load"},
  {0x00452870, (void *)Mission_SelectCockpitName, "Mission_SelectCockpitName"},
  {0x004528c0, (void *)Mission_PlaceStart, "Mission_PlaceStart"},
  {0x00452b80, (void *)Mission_IsTeamPart, "Mission_IsTeamPart"},
  {0x00452bc0, (void *)Mission_CollectFlightShips, "Mission_CollectFlightShips"},
  {0x00452c20, (void *)Mission_GetCurrentNavPart, "Mission_GetCurrentNavPart"},
  {0x00452c50, (void *)Mission_End, "Mission_End"},
  {0x00452d10, (void *)Mission_Started, "Mission_Started"},
  {0x00452d20, (void *)Mission_RemoveLostPilots, "Mission_RemoveLostPilots"},
  {0x00452d80, (void *)Mission_IsOver, "Mission_IsOver"},
  {0x00452e50, (void *)Mission_RunSceneEnd, "Mission_RunSceneEnd"},
  {0x00452e80, (void *)Mission_RunSceneEndProgram, "Mission_RunSceneEndProgram"},
  {0x00452eb0, (void *)Mission_PlayerAtBase, "Mission_PlayerAtBase"},
  {0x00452ee0, (void *)Player_HullPercent, "Player_HullPercent"},
  {0x00452f10, (void *)Dispatcher_ctor_Thunk, "Dispatcher_ctor_Thunk"},
  {0x00452f20, (void *)BaseGumpStack_ClearNoDelete, "BaseGumpStack_ClearNoDelete"},
  {0x00452f50, (void *)BaseGumpStack_PopNoDelete, "BaseGumpStack_PopNoDelete"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a mission in an arena; every callee a stub that logs its
   arguments (the trace) and folds what they point at. Two groups, each
   under the thunk limit: the frame and its helpers, and the loading and
   unloading. The function under test is never redirected; the same-file
   callees are, through their addresses. */
static u8 g_mf_ar[0x3000];
enum { MF_MIS = 0, MF_PARTS = 0x600 /* 6 x 0x7e */, MF_OBJ = 0x900 /* 4 x 0xb0 */, MF_HULL = 0xbc0, MF_CAST = 0xc10 /* 8 x 13 */,
  MF_SCENE = 0xc80 /* 4 x 0x30 */, MF_NAV = 0xd40 /* 4 x 16 */, MF_AREA = 0xd80, MF_SCR = 0xdc0, MF_NAME = 0xde0, MF_STR = 0xe00,
  MF_OUT = 0xe20, MF_HEAP = 0xe60 };
#define FB(o) (g_mf_ar + (o))
static u32 g_mf_k, g_mf_n, g_mf_seen, g_mf_heap, g_mf_sp, g_mf_x, g_mf_ff;
static u32 mfh(u32 k) { u32 x = g_mf_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 mfs(s32 lo, s32 hi) { return lo + (s32)(mfh(g_mf_n++) % (u32)(hi - lo + 1)); }
static s32 mfr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void mf_fold(u32 v) { if (v - (g_mf_sp - 0x10000) < 0x20000) v = 0x57ac0000; g_mf_seen = g_mf_seen * 31 + v; }
static void mf_folds(const char *s) { if (!s) { mf_fold(1); return; } for (int i = 0; i < 24 && s[i]; i++) mf_fold((u8)s[i]); mf_fold(0); }
static int mf_pct(const char *f) { int n = 0; for (; *f; f++) if (*f == '%') { if (f[1] == '%') f++; else n++; } return n; }
static s32 mf_r(u32 ecx, const u32 *a) { return (s32)mfh(0x1000 + g_mf_n++); }
static s32 mf_b(u32 ecx, const u32 *a) { return mfs(0, 1); }
static s32 mf_alloc2(u32 ecx, const u32 *a) {
  u32 n = (a[0] + 3) & ~3u;
  if (n > 0x200) n = 0x200;
  if (g_mf_heap + n > sizeof g_mf_ar - MF_HEAP) g_mf_heap = 0;
  u8 *r = FB(MF_HEAP) + g_mf_heap; g_mf_heap += n;
  return (s32)r;
}
static s32 mf_alloc(u32 ecx, const u32 *a) { return mfs(0, 7) ? mf_alloc2(ecx, a) : 0; }
static s32 mf_form(u32 ecx, const u32 *a) {
  I32(ecx, 0x90) = mfs(0, 0x48); I32(ecx, 0x94) = mfs(0, 0x100); I32(ecx, 0x60) = mfs(0, 0x40);
  if (a[0] == 0x4d414554 && !mfs(0, 2)) I32(ecx, 0x90) = mfs(0xfc, 0x104);   /* TEAM: around the 64-entry limit */
  return mfs(0, 3) != 0;
}
static s32 mf_read(u32 ecx, const u32 *a) {
  u8 *d = (u8 *)a[0];
  for (u32 i = 0; i < a[1] && i < 0x100; i++) d[i] = (u8)mfs(0, 255);
  I32(ecx, 0x60) += (s32)a[1];
  return 0;
}
static s32 mf_short(u32 ecx, const u32 *a) { return mfs(0, 1) ? mfs(0x4ff, 0x501) : mfs(0, 0xffff); }
static s32 mf_fmt(u32 ecx, const u32 *a, int k) {
  const char *f = (const char *)a[k];
  mf_folds(f);
  int n = mf_pct(f);
  for (int i = 0; i < n && i < 6; i++) mf_fold(a[k + 1 + i]);
  return 0;
}
static s32 mf_error(u32 ecx, const u32 *a) { return mf_fmt(ecx, a, 0); }
static s32 mf_sprintf(u32 ecx, const u32 *a) {
  mf_fmt(ecx, a, 1);
  char *d = (char *)a[0];
  d[0] = 'm'; d[1] = (char)('a' + mfs(0, 25)); d[2] = 0;
  return 2;
}
static s32 mf_strncpy(u32 ecx, const u32 *a) {
  char *d = (char *)a[0];
  const char *s = (const char *)a[1];
  mf_folds(s);
  u32 i = 0;
  for (; i < a[2] && s[i]; i++) d[i] = s[i];
  for (; i < a[2]; i++) d[i] = 0;
  return (s32)d;
}
static s32 g_mf_lenhint;   /* a range under test: lengths at its edge */
static s32 mf_len(u32 ecx, const u32 *a) {
  if (g_mf_lenhint && !mfs(0, 3)) return g_mf_lenhint + mfs(-1, 1);
  return mfs(0, 2) ? mfs(0, 0x40000) : (s32)((a[0] ^ a[1] * 3 ^ a[2] * 5) & 0x7fffff);
}
static s32 mf_vout(u32 ecx, const u32 *a) {   /* thiscall (x, out): out[0..2] */
  s32 *o = (s32 *)a[0];
  for (int i = 0; i < 3; i++) o[i] = mfs(0, 3) ? mfs(-0x8000, 0x8000) : mfs(0x6300, 0x6500);
  return (s32)o;
}
static s32 mf_len1(u32 ecx, const u32 *a) { s32 *o = (s32 *)a[0]; *o = mfs(0, 1) ? mfs(0, 0x10000) : mfs(0x63fe, 0x6402); return (s32)o; }   /* (a length: one word) */
static s32 mf_vin(u32 ecx, const u32 *a, int k) { const s32 *v = (const s32 *)a[k]; for (int i = 0; i < 3; i++) mf_fold((u32)v[i]); return 0; }
static s32 mf_upd(u32 ecx, const u32 *a) { mf_vin(ecx, a, 0); return mfs(0, 2) ? (s32)(FB(MF_SCENE) + 0x30 * mfs(0, 3)) : 0; }
static s32 mf_findat(u32 ecx, const u32 *a) { mf_vin(ecx, a, 0); return mfs(0, 1) ? I32(g_Mission, 0x79) : mfs(0, 1) ? (s32)FB(MF_SCENE) : 0; }
static s32 mf_byobj(u32 ecx, const u32 *a) { return g_mf_x != 0x00452d80 && !mfs(0, 3) ? 0 : (s32)(FB(MF_PARTS) + 0x7e * mfs(0, 5)); }
static s32 mf_pget(u32 ecx, const u32 *a) { return (s32)(FB(MF_PARTS) + 0x7e * (a[0] % 6)); }
static s32 mf_pnav(u32 ecx, const u32 *a) { return mfs(0, 2) ? (s32)(FB(MF_PARTS) + 0x7e * mfs(0, 5)) : 0; }
static s32 mf_player(u32 ecx, const u32 *a) { return (s32)FB(MF_PARTS); }
static s32 mf_sget(u32 ecx, const u32 *a) { return mfs(0, 3) ? (s32)(FB(MF_SCENE) + 0x30 * mfs(0, 3)) : 0; }
static s32 mf_sub(u32 ecx, const u32 *a) { mf_folds((const char *)a[0]); return 0; }
static s32 mf_s0(u32 ecx, const u32 *a) { mf_folds((const char *)a[0]); return mf_r(ecx, a); }
static s32 mf_poll(u32 ecx, const u32 *a) {
  static const s32 k[5] = {0x31, 0x15, 0x18, 0x24, 0};
  g_Key = mfs(0, 3) ? k[mfs(0, 4)] : mfs(0, 0x60);
  return 0;
}
static s32 mf_self(u32 ecx, const u32 *a) { return (s32)ecx; }
static s32 mf_yn(u32 ecx, const u32 *a) { return mfs(0, 3); }
static s32 mf_path(u32 ecx, const u32 *a) {
  for (int i = 0; i < 3; i++) mf_folds((const char *)a[i]);
  char *d = (char *)ecx; d[0] = 'p'; d[1] = (char)('a' + mfs(0, 25)); d[2] = 0;
  return 0;
}
static s32 mf_open(u32 ecx, const u32 *a) { return mfs(0, 5) != 0; }
static s32 mf_movie(u32 ecx, const u32 *a) { mf_fold(a[1] & 0xff); mf_fold(a[2]); mf_fold(a[3] & 0xff); mf_fold(a[4] & 0xff); mf_fold(a[5]); mf_fold(a[6]); return 0; }
static s32 mf_n8(u32 ecx, const u32 *a) { u8 *d = (u8 *)ecx; for (int i = 0; i < 8; i++) d[i] = (u8)('A' + mfs(0, 25)); return 0; }
static s32 mf_objset(u32 ecx, const u32 *a) { *(u32 *)ecx = a[0]; return 0; }
static s32 mf_objclr(u32 ecx, const u32 *a) { *(u32 *)ecx = 0; return 0; }
static s32 mf_level(u32 ecx, const u32 *a) { return mfs(-1, 7); }
static s32 mf_mem(u32 ecx, const u32 *a) { return mfs(0x5b8d7f, 0x5b8d81) + (mfs(0, 1) ? 0 : mfs(-0x100000, 0x100000)); }
static s32 mf_frame(u32 ecx, const u32 *a) {   /* the frame: on or stop, the exit code now and then */
  static const s32 ex[7] = {2, 3, 4, 7, 8, 9, 10};
  if (++g_mf_ff > 40) { g_MissionExit = 2; return 0; }
  if (!mfs(0, 7)) g_MissionExit = ex[mfs(0, 6)];
  return mfs(0, 5) != 0;
}
static s32 mf_over(u32 ecx, const u32 *a) { return !mfs(0, 3); }
static s32 mf_near(u32 ecx, const u32 *a) { mf_vin(ecx, a, 1); return mfs(0, 1) ? 0 : mfs(1, 3); }
static s32 mf_hp(u32 ecx, const u32 *a) { return mfs(0, 100); }

#define D_(a, n, t, c, f) {a, n, t, c, 0, 0, f}
#define C0(a) D_(a, 0, 0, 1, mf_r)
#define C1(a) D_(a, 1, 0, 1, mf_r)
#define T0(a) D_(a, 0, 1, 0, mf_r)
#define T1(a) D_(a, 1, 1, 0, mf_r)
#define T2(a) D_(a, 2, 1, 0, mf_r)
/* common to both groups */
#define MF_COMMON \
  D_(0x491080, 1, 0, 1, mf_alloc), C1(0x490810), D_(0x480b0b, 1, 0, 1, mf_alloc2), C1(0x480c92), \
  D_(0x4835b0, 2, 1, 0, mf_form), D_(0x483830, 2, 1, 0, mf_form), T0(0x483950), D_(0x483c50, 2, 1, 0, mf_read), \
  T0(0x483e30), D_(0x483e50, 0, 1, 0, mf_short), T0(0x483e70), D_(0x4702b0, 1, 0, 1, mf_error), \
  D_(0x490820, 2, 0, 1, mf_sprintf), D_(0x490b20, 3, 0, 1, mf_strncpy), D_(0x44ea80, 1, 1, 0, mf_vout), \
  D_(0x44fd90, 2, 1, 0, mf_upd), D_(0x44f0c0, 1, 1, 0, mf_pget), T1(0x439140), T2(0x40f780), T1(0x434010), \
  T0(0x439520), C0(0x4269b0), D_(0x4735a8, 2, 0, 1, mf_r), T0(0x40f740)
static TraceDef g_mf_defF[] = {
  MF_COMMON,
  D_(0x46f320, 3, 0, 1, mf_len), D_(0x46d4c0, 1, 1, 0, mf_len1), D_(0x44fd00, 1, 1, 0, mf_findat), D_(0x44f150, 1, 1, 0, mf_byobj),
  D_(0x44eaf0, 0, 1, 0, mf_b), D_(0x44c4d0, 1, 1, 0, mf_vout), D_(0x44dbb0, 2, 0, 0, mf_r), T2(0x459450), D_(0x4593f0, 2, 1, 0, mf_sub),
  D_(0x4083f0, 0, 0, 1, mf_poll), C0(0x41f6c0), D_(0x41f550, 0, 0, 1, mf_b), T0(0x4690b0), T0(0x44fb70), T0(0x44f180), T1(0x407f90),
  D_(0x4709e0, 4, 0, 1, mf_r), T1(0x45a460), C1(0x41db50), T0(0x488c60), C0(0x420a90), D_(0x437c10, 1, 1, 0, mf_self), T0(0x4388c0),
  T1(0x45b590), T0(0x434510), T0(0x430020), D_(0x430040, 0, 1, 0, mf_yn), T0(0x430380), T0(0x4393f0), C1(0x407850), T0(0x4818f0),
  D_(0x44ff40, 0, 1, 0, mf_frame), D_(0x450c70, 3, 1, 0, mf_near), D_(0x452d80, 0, 1, 0, mf_over), D_(0x452ee0, 0, 1, 0, mf_hp),
  T0(0x4513b0), T0(0x4514c0), T0(0x451550), T0(0x452c50), D_(0x452eb0, 0, 1, 0, mf_b), C0(0x450be0), C0(0x450c20),
  D_(0, 5, 0, 1, mf_r) /* the present hook */, D_(0, 0, 0, 1, mf_r) /* the flip hook */,
};
static TraceDef g_mf_defL[] = {
  MF_COMMON,
  D_(0x489980, 3, 1, 0, mf_path), T0(0x4834e0), T0(0x484090), D_(0x483a00, 4, 1, 0, mf_open), T0(0x483b10),
  D_(0x471714, 5, 0, 1, mf_r), C0(0x41fac0), T0(0x4560c0), T0(0x44c5d0), T0(0x420a80), T0(0x44db30), T0(0x44fcc0), T0(0x44f070),
  T0(0x44dc80), T0(0x44c450), T0(0x44f870), T0(0x44f6f0), C0(0x433390), T0(0x4397a0), T0(0x4393e0), C0(0x485e90), C0(0x485610),
  C0(0x424b90), C0(0x424bf0), D_(0x41c240, 1, 0, 1, mf_movie), C0(0x420920), D_(0x456100, 1, 1, 0, mf_s0), T0(0x489930),
  D_(0x489900, 1, 1, 0, mf_n8), C1(0x41f9f0), C1(0x41faa0), D_(0x41f930, 2, 0, 1, mf_r), D_(0x41fad0, 2, 0, 1, mf_r), T1(0x44c150),
  T1(0x44dc00), T1(0x44f530), T2(0x44f780), T1(0x44c3d0), T1(0x44c540), T2(0x44dac0), T1(0x44ef50), T2(0x44fbe0), T1(0x44f750),
  D_(0x44fd50, 1, 1, 0, mf_sget), T0(0x44fb50), D_(0x44f0e0, 0, 1, 0, mf_player), D_(0x48cb40, 1, 1, 0, mf_objset),
  D_(0x48cb20, 0, 1, 0, mf_objclr), T1(0x468d50), D_(0x438f60, 4, 1, 0, mf_r), T0(0x40cee0), T0(0x44fb90), D_(0x486010, 0, 0, 1, mf_mem),
  D_(0x4078e0, 1, 0, 1, mf_level), C1(0x407850),
  T0(0x451260), D_(0x451de0, 2, 1, 0, mf_r), T0(0x452d10), T0(0x451740), T0(0x450a00), T0(0x452870), T1(0x451610), T0(0x4528c0),
  C0(0x451380), D_(0x452c20, 0, 1, 0, mf_pnav), C0(0x452d20),
  D_(0, 5, 0, 1, mf_r) /* the present hook */, D_(0, 0, 0, 1, mf_r) /* the flip hook */,
};
static TraceDef g_mf_wd[TRACE_MAX];

static int mf_group(u32 x) {   /* 1: the loading group */
  static const u32 L[] = {0x450a00, 0x451140, 0x451260, 0x4513b0, 0x4514c0, 0x451550, 0x451610, 0x451740, 0x451de0, 0x452870, 0x4528c0, 0x452c50};
  for (u32 i = 0; i < sizeof L / 4; i++) if (L[i] == x) return 1;
  return 0;
}

static int t_mflow(void) {
  static const u32 rg[][2] = {{0x49f6f8, 8}, {0x49f718, 4}, {0x49f744, 4}, {0x49f97c, 4}, {0x49f990, 4}, {0x49f9b8, 8}, {0x4a09d8, 4},
    {0x4a0fdc, 4}, {0x4a26e0, 4}, {0x4a2718, 8}, {0x4a2c94, 4}, {0x4a2d90, 0x1c}, {0x4a2de8, 0xc}, {0x4a333c, 0xc}, {0x4a3524, 4},
    {0x4a3a48, 4}, {0x4a3a84, 4}, {0x4a3a90, 8}, {0x4a3aa8, 4}, {0x4a4198, 0x44}, {0x4a57e8, 4}, {0x4a57f0, 0x14}, {0x4a7b4c, 4},
    {0x4a7e84, 4}, {0x4a7e8c, 4}, {0x4a7f90, 4}, {0x4a80a0, 4}, {0x4a9570, 4}, {0x4a96a0, 4}, {0x4a96a8, 0x20}, {0x4a9720, 4},
    {0x4a9b80, 8}, {0x4aa2a8, 0x20}, {0x4aaa50, 4}, {0x4ab140, 4}, {0x4ab1f8, 4}, {0x4ab280, 4}, {0x4ab3a8, 0x10}, {0x4ab3b8, 4},
    {0x4ab3c0, 4}, {0x4ab870, 0x40}, {0x4ab8d4, 4}, {0x4ab928, 0xc}, {0x4b17c0, 0x60}, {0x4b2000, 0x40}, {0x49f6fc, 4}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0x400 };
  static u8 save[sizeof g_mf_ar], mout[2][sizeof g_mf_ar], gsave[NG], gin[NG], gout[2][NG];
  #define MFG(body) { u32 o = 0; for (u32 kr_ = 0; kr_ < NR; kr_++) for (u32 ki_ = 0; ki_ < rg[kr_][1]; ki_++, o++) { u8 *g = (u8 *)rg[kr_][0] + ki_; body; } }
  #define MFS(a, T, v) MFG(if ((u32)g == (a)) { *(T *)(gin + o) = (T)(v); })
  MFG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof mflow_hooks / sizeof mflow_hooks[0] - 1 };
  static const s32 keys[16] = {2, 3, 4, 5, 0x19, 0x1f, 0x20, 0x21, 0x24, 0x25, 0x2d, 0x2e, 0x2f, 0x32, 0x4b, 0x4d};
  for (int it = 0; it < 30000; it++) {
    const Hook *hk = &mflow_hooks[it % NH];
    u32 x = hk->addr, h[2];
    int grp = mf_group(x);
    const TraceDef *df = grp ? g_mf_defL : g_mf_defF;
    int nd = grp ? (int)(sizeof g_mf_defL / sizeof g_mf_defL[0]) : (int)(sizeof g_mf_defF / sizeof g_mf_defF[0]);
    for (int i = 0; i < nd; i++) { g_mf_wd[i] = df[i]; if (df[i].addr == x) g_mf_wd[i].addr = 0; }
    rng_fill(g_mf_ar, sizeof g_mf_ar);
    u8 *m = FB(MF_MIS);
    /* parts, objects, casts */
    s32 npart = mfr(1, 6), ncast = mfr(1, 8);
    I32(m, 0x3b) = npart; PTR(m, 0x3f) = FB(MF_PARTS);
    I32(m, 0x33) = ncast; PTR(m, 0x37) = FB(MF_CAST); U8(m, 0x19) = (u8)(mfr(0, 1) ? 0 : mfr(1, 255));
    for (int k = 0; k < 6; k++) {
      u8 *pt = FB(MF_PARTS) + 0x7e * k;
      I32(pt, 0x1b) = mfr(0, ncast - 1);   /* (in range: every cast_of caller writes through it unchecked) */
      PTR(pt, 0x20) = FB(MF_AREA);
      I32(pt, 0x3c) = mfr(-1, 2);
      U32(pt, 0x50) = (u32)mfr(0, 0x7f);
      PTR(pt, 0x76) = k == 0 || mfr(0, 2) ? FB(MF_OBJ) + 0xb0 * mfr(0, 3) : 0;
      pt[mfr(0, 8)] = 0;
    }
    for (int k = 0; k < 4; k++) {
      u8 *o = FB(MF_OBJ) + 0xb0 * k;
      U8(o, 0x1c) = (u8)(mfr(0, 2) ? 0x5e | (mfr(0, 1) << 7) : 0x13);
      U8(o, 0x7d) = (u8)!mfr(0, 3);
      PTR(o, 0xa4) = FB(MF_HULL);
    }
    I32(FB(MF_HULL), 0x3c) = mfr(1, 0x4000); I32(FB(MF_HULL), 0x40) = mfr(0, 3) ? mfr(0, 0x4000) : mfr(-0x4000, -1);
    for (int k = 0; k < 8; k++) FB(MF_CAST)[13 * k + mfr(0, 8)] = 0;
    /* scenes, nav points, areas */
    for (int k = 0; k < 4; k++) {
      u8 *sc = FB(MF_SCENE) + 0x30 * k;
      PTR(sc, 6) = mfr(0, 2) ? FB(MF_AREA) : 0;
      u8 *nv = FB(MF_NAV) + 16 * k;
      PTR(nv, 0) = mfr(0, 1) ? FB(MF_AREA) : 0;
    }
    I32(m, 0x23) = mfr(0, 4); PTR(m, 0x27) = FB(MF_NAV); I32(m, 0xa5) = mfr(-1, 4);
    if (x == 0x00450ef0) { I32(m, 0x23) = mfr(1, 4); I32(m, 0xa5) = mfr(0, I32(m, 0x23) - 1); }   /* (no nav point: the original reads stale stack) */
    I32(m, 0xa1) = (s32)(0xfeed00a0u + (u32)mfr(0, 3));
    PTR(m, 0x75) = mfr(0, 2) ? FB(MF_SCENE) + 0x30 * mfr(0, 3) : 0;
    PTR(m, 0x79) = mfr(0, 2) ? FB(MF_SCENE) + 0x30 * mfr(0, 3) : 0;
    PTR(m, 0x81) = mfr(0, 5) ? FB(MF_PARTS) + 0x7e * mfr(0, 5) : 0;
    if (!grp && x != 0x00452c20 && x != 0x00450e20 && !PTR(m, 0x81)) PTR(m, 0x81) = FB(MF_PARTS);
    if (x == 0x00450e20) PTR(m, 0x81) = FB(MF_PARTS) + 0x7e * mfr(0, 5);
    if (x == 0x00451de0) PTR(m, 0x81) = 0;
    I32(m, 0x4f0) = mfr(0, 1) ? 0 : mfr(-0x400, 0x400);
    I32(m, 0x5f4) = mfr(0, 6);
    for (int k = 0; k < 0x40; k++) I32(m, 0x4f4 + 4 * k) = mfr(-1, 6);
    for (int k = 0; k < 14; k++) U8(m, 0x2fc + 9 * k) = 0;
    for (int k = 0; k < 30; k++) U8(m, 0x3ba + 9 * k) = 0;
    PTR(m, 0x6d) = FB(MF_STR); FB(MF_STR)[mfr(0, 12)] = 0;
    U8(m, 0x64) = (u8)(mfr(0, 2) ? 'M' : 0);
    for (int k = 0; k < 12; k++) FB(MF_NAME)[k] = (u8)('A' + mfr(0, 25));
    FB(MF_NAME)[mfr(5, 12)] = 0;
    if (!mfr(0, 2)) FB(MF_NAME)[4] = (u8)(mfr(0, 1) ? 'p' : 'P');
    if (!mfr(0, 3)) for (int k = 0; k < 8; k++) FB(MF_NAME)[k] = ((const u8 *)0x004a4190)[k];
    if (!mfr(0, 3)) for (int k = 0; k < 8; k++) m[k] = ((const u8 *)(mfr(0, 1) ? 0x004a4190 : 0x004a4714))[k];
    if (!mfr(0, 3)) { for (int k = 0; k < 8; k++) m[k] = FB(MF_NAME)[k]; if (mfr(0, 1)) m[4 + mfr(0, 3)] ^= 1; }   /* the same name, or only its second half different */
    I32(FB(MF_SCR), 0xc) = mfr(0, 0x280); I32(FB(MF_SCR), 0x10) = mfr(0, 0x1e0);
    /* globals */
    MFG((void)g; gin[o] = (u8)rng_next());
    MFS(0x4a41ac, u8 *, m); MFS(0x4ab3c0, u8 *, FB(MF_OBJ) + 0xb0 * mfr(0, 3)); MFS(0x49f97c, u8 *, FB(MF_SCR));
    MFS(0x49f9bc, void *, g_trace_thunks[nd - 2]); MFS(0x49f9b8, void *, g_trace_thunks[nd - 1]);
    MFS(0x4a9b80, s32, mfr(0, 3) ? keys[mfr(0, 15)] : mfr(0, 0x60));
    MFS(0x4b17e8, u8, !mfr(0, 5)); MFS(0x4b17cc, u8, !mfr(0, 5));
    MFS(0x4a2d90, u8, !mfr(0, 3)); MFS(0x4a2d94, u8, mfr(0, 1)); MFS(0x4a2d98, u8, !mfr(0, 3)); MFS(0x4a2da0, u8, !mfr(0, 3));
    MFS(0x4a2da4, u8, !mfr(0, 3)); MFS(0x4a3524, u8, !mfr(0, 3)); MFS(0x4a41d4, u8, mfr(0, 1)); MFS(0x4ab8d4, s32, !mfr(0, 3));
    MFS(0x4a41c8, s32, mfr(0, 1) ? 1 : mfr(0, 10)); MFS(0x4a41cc, s32, mfr(-1, 6)); MFS(0x4a9720, s32, mfr(0, 2));
    { static const s32 gl[12] = {0x19, 0x1a, 0x1e, 0x1f, 0x23, 0x24, 0x86, 0x87, 0x88, 0x8c, 0x8d, 0x91}; s32 gm = mfr(0, 1) ? mfr(0x14, 0x96) : gl[mfr(0, 11)]; MFS(0x49f744, s32, gm); }
    MFS(0x4ab898, s32, mfr(-1, 6));
    MFS(0x49f718, u8, mfr(0, 1)); if (mfr(0, 1)) MFS(0x4a9b84, u8, mfr(0, 1) ? 0x10 : mfr(0, 1) ? 0x14 : 0);   /* exact gamma limits; key mods with bit 0x10 alone */ MFS(0x4ab8a0, s32, mfr(-1, 13));
    MFS(0x4ab89c, s32, mfr(-1, 9)); MFS(0x4ab928, s32, mfr(-1, 9)); MFS(0x4ab92c, s32, mfr(-1, 9)); MFS(0x4a7b4c, s32, mfr(-1, 15));
    MFS(0x4a0fdc, s32, mfr(0, 1));
    u32 seed = rng_next();
    s32 a1 = mfr(-1, 2), a2 = mfr(0, 0x13880 << 9), a3 = mfr(0, 3) ? a2 : 0, b1 = mfr(0, 1), b2 = mfr(0, 1), how = mfr(0, 2), vv[3] = {mfr(-0x8000, 0x8000), mfr(-0x8000, 0x8000), mfr(-0x8000, 0x8000)};
    u8 *pa = FB(MF_PARTS) + 0x7e * mfr(0, 5), *ob = FB(MF_OBJ) + 0xb0 * mfr(0, 3);
    for (u32 i = 0; i < sizeof g_mf_ar; i++) save[i] = g_mf_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_mf_ar; i++) g_mf_ar[i] = save[i];
      MFG(*g = gin[o]);
      u32 here; g_mf_sp = (u32)&here;
      g_mf_seen = 0; g_mf_k = seed; g_mf_n = 0; g_mf_heap = 0; g_mf_x = x; g_mf_ff = 0;
      g_mf_lenhint = x == 0x00450c70 ? a3 : 0;
      void *fn = s ? hk->fn : (void *)x;
      s32 out[3] = {0, 0, 0};
      trace_begin(g_mf_wd, nd);
      switch (x) {
        case 0x00450690: case 0x00452ee0: case 0x00452d80: case 0x00452e50: case 0x00452e80: case 0x00452eb0: case 0x0044ff40:
          ret[s] = (u32)((s32(__fastcall *)(u8 *))fn)(m); if (x != 0x00450690 && x != 0x00452ee0) ret[s] &= 0xff; break;
        case 0x00450be0: case 0x00450c20: case 0x00450e20: ret[s] = (u32)((s32(__cdecl *)(void))fn)(); break;
        case 0x00450c70: ret[s] = (u32)((s32(__thiscall *)(u8 *, s32, s32 *, s32))fn)(m, a1, vv, a3); break;
        case 0x00450d60: ret[s] = (u32)((s32 *(__thiscall *)(u8 *, s32 *, u8 *))fn)(m, out, ob) - (u32)out; break;
        case 0x00450e30: ret[s] = (u32)((s32 *(__stdcall *)(s32 *))fn)(out) - (u32)out; break;
        case 0x00450ef0: ret[s] = ((u8(__thiscall *)(u8 *, u8, u8))fn)(m, (u8)b1, (u8)b2); break;
        case 0x00451360: ((void(__thiscall *)(u8 *, s32))fn)(m, a2); break;
        case 0x00452b80: ret[s] = ((u8(__thiscall *)(u8 *, u8 *))fn)(m, pa); break;
        case 0x00452bc0: ret[s] = (u32)((s32(__thiscall *)(u8 *, u8 *P32 *))fn)(m, (u8 *P32 *)FB(MF_OUT)); break;
        case 0x00452c20: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(m); break;
        case 0x00452f10: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(FB(MF_HEAP + 0x100)); break;
        case 0x00451380: case 0x00452d20: case 0x00450ec0: case 0x00452f20: case 0x00452f50: ((void(__cdecl *)(void))fn)(); break;
        case 0x00451610: ((void(__thiscall *)(u8 *, s32))fn)(m, a2); break;
        case 0x00451de0: ((void(__thiscall *)(u8 *, const char *, s32))fn)(m, (const char *)FB(MF_NAME), how); break;
        default: ((void(__fastcall *)(u8 *))fn)(m); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_mf_seen ^ (u32)(out[0] ^ out[1] * 3 ^ out[2] * 5);
      MFG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_mf_ar; i++) mout[s][i] = g_mf_ar[i];
    }
    int d = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    MFG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_mf_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    d |= gd || md;
    if (d && bad < 12) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  MFG(*g = gsave[o]);
  return bad;
}
const Test mflow_tests[] = {{"mission flow", t_mflow}, {0}};
#else
const Test mflow_tests[] = {{0}};
#endif
