/* Cockpit instruments (CockpitInstrument, 0x6c bytes, vtable 0x49bc30;
   bars 0x49bc40, gauges 0x49bc48, the comm video 0x49bc38): reading one
   from the cockpit IFF, the per-type draw (static art, no-target and
   target-image displays, damage and weapon hardpoint lights, autopilot,
   missile-lock and damage-warning lights, the one-shot DETH animation,
   the rear camera, the death / eject animation, the stick and throttle
   hands, the altimeter and the mouse cursor), the power bars, shield /
   armour / gun / fuel gauges, the blinking target shields and the comm
   video. Ported from the assembly.

   Instrument: +0 vtable, +4 cockpit, +8 frame count, +0x10 frame timer,
   +0x14 shape, +0x18 type, +0x1c shape index (-1 none), +0x20 VDU (0xff
   none), +0x24 / +0x28 x / y, +0x2c / +0x30 height / width, +0x34 bar
   direction / lens shape, +0x38 component, +0x3c colour, +0x40 1, +0x44 /
   +0x48 VDU origin, +0x4c / +0x50 position. Bars: +0x54..+0x5a the rect
   (s16), +0x5c / +0x60 origin, +0x64 value, +0x68 max. Gauges: +0x54 /
   +0x58 position, +0x5c value, +0x60 max. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))
#define TAG(a, b, c, d) ((u32)(a) | (u32)(b) << 8 | (u32)(c) << 16 | (u32)(d) << 24)

#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Mem_LargestFreeBlock ORIG(0x00480d7e, s32(__cdecl *)(void))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const void *, const char *, const char *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define Iff_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Shape_Draw ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define Shape_FrameCount ORIG(0x00475dfe, s32(__cdecl *)(u8 *))
#define Surface_DrawLine ORIG(0x00470bd9, void(__cdecl *)(void *, s32, s32, s32, s32, s32, u32))
#define Surface_Blit ORIG(0x00473687, void(__cdecl *)(void *, s32, s32, void *, s32, s32, s32))
#define Lens_Init ORIG(0x004196a0, void(__thiscall *)(u8 *, s32, s32))
#define Lens_Free ORIG(0x004196f0, void(__fastcall *)(u8 *))
#define Lens_Draw ORIG(0x004198e0, void(__thiscall *)(u8 *, s32, s32))
#define Sound_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Autopilot_CanEngage ORIG(0x00450ef0, u8(__thiscall *)(u8 *, s32, s32))
#define Terrain_HeightAt ORIG(0x0045bf10, s32 *(__thiscall *)(u8 *, s32 *, u8 *, s32 *, s32))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, u8 *))
#define Matrix3_ApplyYaw ORIG(0x0046e510, void(__thiscall *)(u8 *, s32 *))
#define Matrix3_GetHeading ORIG(0x0046e8f0, s32 *(__thiscall *)(u8 *, s32 *))
#define FixedMul ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Vec3_MulMatrixT ORIG(0x0046f717, void(__cdecl *)(s32 *, u8 *))
#define Mouse_ReadState ORIG(0x004833f0, u8 *(__cdecl *)(void))
#define Mouse_SetPosImpl ORIG(0x00483350, void(__cdecl *)(s32, s32))
#define ObjectList_RemoveAndDelete ORIG(0x00486970, u8(__thiscall *)(u8 *, u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define View_SetupFromCamera ORIG(0x00486e80, void(__thiscall *)(u8 *, u8 *))
#define Palette_FadeToColour ORIG(0x004891a0, void(__thiscall *)(u8 *, s32 *, s32, s32, s32))
#define Palette_FadeToBase ORIG(0x00489320, void(__thiscall *)(u8 *, s32 *))
#define Movie_Close ORIG(0x0041c040, void(__fastcall *)(u8 *))
#define Movie_Open ORIG(0x0041c090, void(__thiscall *)(u8 *, const char *, u8 *))
#define Movie_DecodeNextFrame ORIG(0x0041c1f0, s32(__thiscall *)(u8 *, u8 *))

#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_ScreenClip GLOBAL(0x0049f980, u8 *P32)
#define g_CockpitShapes GLOBAL(0x004a2208, u8 *P32 *P32)
#define g_CockpitDeath GLOBAL(0x004a220c, const char *P32)
#define g_DethFrame GLOBAL(0x004a2af8, u32)
#define g_TgtImgTarget GLOBAL(0x004a2afc, u8 *P32)
#define g_TgtImgFrame GLOBAL(0x004a2b00, s32)
#define g_DethShotFrame GLOBAL(0x004a2b04, u32)
#define g_GaugeMax ((s32 *)0x004a2b08)            /* 4 shields then 4 armour */
#define g_CommMuted GLOBAL(0x004a2b28, u8)
#define g_CommMusic GLOBAL(0x004a2b2c, u8)
#define g_Ejecting GLOBAL(0x004a2da0, u8)
#define g_ShowSpecial GLOBAL(0x004a2d90, u8)
#define g_MouseCursor GLOBAL(0x004a2dec, u8)
#define g_NoInstruments GLOBAL(0x004a2df4, u8)
#define g_Terrain GLOBAL(0x004a2708, u8 *P32)
#define g_CommVideoOn GLOBAL(0x004a3358, u8 *P32)
#define g_MusicStream GLOBAL(0x004a3a74, u8 *P32)
#define g_SoundVolume GLOBAL(0x004a3a84, s32)
#define g_MusicOn GLOBAL(0x004a3a94, u8)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_Autopilot GLOBAL(0x004a41d0, u8)
#define g_Sound ((u8 *)0x004a9580)
#define g_MouseState ((u8 *)0x004a9b90)
#define g_PathCockpits ((const void *)0x004a9e20)
#define g_PathMovies ((const void *)0x004aa310)
#define g_VduCamera ((u8 *)0x004aab18)
#define g_VduCamPos ((s32 *)0x004aab30)
#define g_VduCamMat ((u8 *)0x004aab3c)
#define g_VduCamBuf GLOBAL(0x004aabd4, u8 *P32)
#define g_VduCamW GLOBAL(0x004aabd8, s32)
#define g_VduCamH GLOBAL(0x004aabdc, s32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_TgtImgTimer GLOBAL(0x004ab288, s32)
#define g_CommTimer GLOBAL(0x004ab28c, s32)
#define g_DeathShape GLOBAL(0x004ab290, u8 *P32)
#define g_TgtShields ((u8 *)0x004ab298)
#define g_DethTimer GLOBAL(0x004ab2c4, s32)
#define g_CommEnd GLOBAL(0x004ab2c8, u32)
#define g_Lens ((u8 *)0x004ab2d8)
#define g_LensReady GLOBAL(0x004ab2f5, u8)
#define g_DeathFrame GLOBAL(0x004ab2f8, u32)
#define g_CommSurf ((u8 *)0x004ab300)
#define g_CommBuf GLOBAL(0x004ab318, u8 *P32)
#define g_CommOpen GLOBAL(0x004ab32c, u8)
#define g_LastPos ((s32 *)0x004ab330)
#define g_CommStart GLOBAL(0x004ab338, s32)
#define g_CommLen GLOBAL(0x004ab33c, u32)
#define g_CommMovie ((u8 *)0x004ab340)
#define g_CommW GLOBAL(0x004ab34c, s32)
#define g_CommH GLOBAL(0x004ab350, s32)
#define g_CommFrame GLOBAL(0x004ab354, u32)
#define g_WarnSounded GLOBAL(0x004ab358, u8)
#define g_DeathMem GLOBAL(0x004ab3b4, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_VduPage GLOBAL(0x004b15bc, u8)
#define g_MissileMode GLOBAL(0x004b16f4, s32)
#define g_DamagePage GLOBAL(0x004b1718, s32)
#define g_MissileSel GLOBAL(0x004b1758, s32)
#define g_Camera GLOBAL(0x004b1844, u8 *P32)
#define g_Objects ((u8 *)0x004b2540)
#define g_View ((u8 *)0x004b3548)
#define g_Palette ((u8 *)0x004b3648)
#define g_Ext ((const char *)0x004a0848)

#define DRAW(in, f) Shape_Draw(g_Screen, PTR(in, 0x14), (f), I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50))
#define PCT(v) (((v) * 100) >> 8)

/* 00421080 */
void __cdecl Surface_FillRect(s32 x0, s32 y0, s32 x1, s32 y1, u32 col) {
  for (s32 y = y0; y <= y1; y++) Surface_DrawLine(g_Screen, x0, y, x1, y, 0, col);
}

/* 004211a0 */
void __thiscall Instrument_Read(u8 *in, u8 *f) {
  PTR(in, 0x14) = 0; I32(in, 8) = 0; I32(in, 0x40) = 1;
  g_WarnSounded = 0;
  I32(in, 0xc) = 0; I32(in, 0x10) = 0;
  U8(in, 0x20) = File_ReadByte(f);
  I32(in, 0x4c) = File_ReadLong(f); I32(in, 0x50) = File_ReadLong(f);
  I32(in, 0x24) = File_ReadLong(f); I32(in, 0x28) = File_ReadLong(f);
  I32(in, 0x2c) = File_ReadLong(f); I32(in, 0x30) = File_ReadLong(f);
  I32(in, 0x34) = File_ReadLong(f); I32(in, 0x38) = File_ReadLong(f);
  U8(in, 0x3c) = (u8)File_ReadLong(f);
  I32(in, 0x1c) = File_ReadLong(f);
  if (U8(in, 0x20) < 0xff) {
    u8 *pg = PTR(PTR(in, 4), 0x14) + U8(in, 0x20) * 0x19;
    I32(in, 0x44) = I32(pg, 0x11);
    I32(in, 0x48) = I32(PTR(PTR(in, 4), 0x14) + U8(in, 0x20) * 0x19, 0x15);
  } else {
    I32(in, 0x44) = 0; I32(in, 0x48) = 0;
  }
  if (I32(in, 0x4c) && I32(in, 0x50) && !I32(in, 0x38)) { g_LastPos[0] = I32(in, 0x4c); g_LastPos[1] = I32(in, 0x50); }
  if (!I32(in, 0x4c) && !I32(in, 0x50) && I32(in, 0x38)) { I32(in, 0x4c) = g_LastPos[0]; I32(in, 0x50) = g_LastPos[1]; }
  I32(in, 0x4c) += I32(in, 0x44);
  I32(in, 0x50) += I32(in, 0x48);
  if (I32(in, 0x1c) != -1) {
    u8 *shp = g_CockpitShapes[I32(in, 0x1c)];
    PTR(in, 0x14) = shp;
    I32(in, 8) = Shape_FrameCount(shp);
  }
}

/* 004210c0 */
u8 *__thiscall Instrument_ctor(u8 *in, u8 *f, u8 *c, u32 type) {
  PTR(in, 0) = (u8 *)0x0049bc30;
  PTR(in, 4) = c;
  U8(in, 0x18) = (u8)type;
  g_DeathFrame = 0;
  Instrument_Read(in, f);
  return in;
}

/* 00421100 */
void __fastcall Instrument_Release(u8 *in) {
  switch (U8(in, 0x18)) {
    case 0xf: Lens_Free(g_Lens); break;
    case 0x17:
      U32(0x4b0b90, 0) = 0; U32(0x4b0b94, 0) = 0; U32(0x4b0b98, 0) = 0;
      U32(0x4b0ba0, 0) = 0; U32(0x4b0ba4, 0) = 0; U32(0x4b0ba8, 0) = 0;
      break;
    case 0x18: Mem_Free(PTR(in, 0x14)); PTR(in, 0x14) = 0; break;
  }
}

/* 00422bd0: four shield quadrants; a quadrant that dropped blinks
   through its frames. */
void __thiscall TargetShields_Draw(u8 *s, u8 *in, s32 *sh) {
  if (PTR(s, 0x24) != (u8 *)sh || !sh) {
    PTR(s, 0x24) = (u8 *)sh;
    for (s32 i = 0; i < 4; i++) { I32(s, 0x10 + i * 4) = -1; }
    for (s32 i = 0; i < 4; i++) { I32(s, i * 4) = 0; }
  }
  if (!PTR(s, 0x24)) { I32(s, 0x28) = 0x40; return; }
  s32 n = I32(in, 8) >> 2, base = 0;
  s32 ox = I32(in, 0x4c), oy = I32(in, 0x50), x = I32(in, 0x24), y = I32(in, 0x28);
  for (s32 i = 0; i < 4; i++, sh++, base += n) {
    s32 *fr = (s32 *)(s + 0x10 + i * 4);
    if (*fr <= -1) {
      if (I32(s, i * 4) <= *sh) goto next;
      if (*fr == -1) { U8(s, 0x20) = 1; (*fr)++; }
    }
    if (U8(s, 0x20)) {
      if (*fr >= n) *fr = -1;
      else Shape_Draw(g_Screen, PTR(in, 0x14), base + *fr, x + ox, y + oy);
    }
    I32(s, 0x28) -= g_FrameTime;
    if (I32(s, 0x28) <= 0) {
      I32(s, 0x28) = 0x40;
      if (U8(s, 0x20)) (*fr)++;
      U8(s, 0x20) ^= 1;
    }
  next:
    I32(s, i * 4) = *sh;
  }
}

/* The rear / turret camera (type 0x15): render the VDU camera into its
   buffer and blit it, framed on VDU 4. */
static void Instrument_DrawCamera(u8 *in, u8 *c) {
  U8(PTR(c, 0x50), 0xe9) = 1;
  s32 w = g_VduCamW, h = g_VduCamH;
  struct { u8 *P32 buf; s32 r, b, x, y; } sb = {g_VduCamBuf, w - 1, h - 1, 0, 0};
  struct { void *P32 s; s32 x, y, r, b; } sv = {&sb, 0, 0, w - 1, h - 1};
  u8 *scr = g_Screen, *clip = g_ScreenClip;
  g_Screen = (u8 *)&sv;
  g_ScreenClip = (u8 *)&sb;
  VT(g_VduCamera, 0xc, void(__fastcall *)(u8 *))(g_VduCamera);
  g_VduCamPos[0] = I32(g_Camera, 0x18); g_VduCamPos[1] = I32(g_Camera, 0x1c); g_VduCamPos[2] = I32(g_Camera, 0x20);
  Matrix3_Copy(g_VduCamMat, g_Camera + 0x24);
  s32 yaw[3] = {0, 0, 0};
  if (I32(PTR(c, 0x5c), 0x88)) {
    u8 *m = PTR(PTR(PTR(c, 0x5c), 8), 0x3c);
    s32 v[3] = {I32(m, 0x1b), I32(m, 0x1f), I32(m, 0x23)};
    Vec3_MulMatrixT(v, g_VduCamMat);
    g_VduCamPos[0] += v[0];
    g_VduCamPos[1] += v[1];
    yaw[0] = 0xb400;
    g_VduCamPos[2] += v[2];
    Matrix3_ApplyYaw(g_VduCamMat, yaw);
    s32 a = FixedMul(I32(g_VduCamMat, 0xc), 0x1400);
    s32 b = FixedMul(I32(g_VduCamMat, 0x10), 0x1400);
    s32 d = FixedMul(I32(g_VduCamMat, 0x14), 0x1400);
    g_VduCamPos[0] -= a; g_VduCamPos[1] -= b; g_VduCamPos[2] -= d;
    a = FixedMul(I32(g_VduCamMat, 0x18), 0x800);
    b = FixedMul(I32(g_VduCamMat, 0x1c), 0x800);
    d = FixedMul(I32(g_VduCamMat, 0x20), 0x800);
    g_VduCamPos[0] += a; g_VduCamPos[1] += b; g_VduCamPos[2] += d;
  } else {
    yaw[0] = 0xb400;
    Matrix3_ApplyYaw(g_VduCamMat, yaw);
  }
  VT(g_VduCamera, 0x1c, void(__fastcall *)(u8 *))(g_VduCamera);
  g_Screen = scr;
  g_ScreenClip = clip;
  Surface_Blit(&sv, 0, 0, scr, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50), -1);
  if (I32(c, 0x20) == 4) {
    s32 x0 = I32(in, 0x24) + I32(in, 0x4c), y0 = I32(in, 0x28) + I32(in, 0x50), y1 = h + y0;
    Surface_DrawLine(g_Screen, x0, y0, w + x0, y0, 0, 0xf8);
    Surface_DrawLine(g_Screen, w + x0, y0, w + x0, y1, 0, 0xf8);
    Surface_DrawLine(g_Screen, w + x0, y1, x0, y1, 0, 0xf8);
    Surface_DrawLine(g_Screen, x0, y1, x0, y0, 0, 0xf8);
  }
  VT(g_VduCamera, 0x10, void(__fastcall *)(u8 *))(g_VduCamera);
  View_SetupFromCamera(g_View, g_Camera);
  U8(PTR(c, 0x50), 0xe9) = 0;
}

/* Type 0x11: the one-shot DETH animation (shield / target hit). */
static void Instrument_DrawDethShot(u8 *in) {
  if (!PTR(in, 0x14)) {
    u8 f[0xa4] __attribute__((aligned(4)));
    char path[80];
    IffFile_ctor(f);
    Path_Build(path, g_PathCockpits, g_CockpitDeath, g_Ext);
    File_Open(f, path, 1, 1, 0);
    if (Iff_FindForm(f, TAG('D', 'E', 'T', 'H'), 0)) {
      Iff_FindForm(f, U8(in, 0x20) ? TAG('T', 'A', 'R', 'G') : TAG('S', 'H', 'L', 'D'), 0);
      Iff_FindChunk(f, TAG('S', 'V', 'G', 'A'), 0);
      if (Mem_LargestFreeBlock() > I32(f, 0x90)) {
        PTR(in, 0x14) = Mem_Alloc((u32)I32(f, 0x90));
        File_Read(f, PTR(in, 0x14), I32(f, 0x90));
        I32(in, 8) = Shape_FrameCount(PTR(in, 0x14));
      }
    }
    File_Close(f);
  }
  if (U32(in, 8) > g_DethShotFrame && PTR(in, 0x14)) {
    Shape_Draw(g_Screen, PTR(in, 0x14), (s32)g_DethShotFrame, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50));
    I32(in, 0x10) += g_FrameTime;
    if (I32(in, 0x10) >= 0x17) { g_DethShotFrame++; I32(in, 0x10) = 0; }
    return;
  }
  g_NoInstruments = 0;
}

/* Type 0x18: load the death (or eject) animation, freeing dead ships
   until it fits. */
static s32 Instrument_LoadDeath(u8 *in) {
  u8 f[0xa4] __attribute__((aligned(4)));
  char path[80];
  IffFile_ctor(f);
  Path_Build(path, g_PathCockpits, g_CockpitDeath, g_Ext);
  File_Open(f, path, 1, 1, 0);
  if (!Iff_FindForm(f, TAG('D', 'E', 'T', 'H'), 0)) FatalErrorF((const char *)0x004a2b30);
  Iff_FindChunk(f, g_Ejecting ? TAG('E', 'J', 'C', 'T') : TAG('D', 'E', 'T', 'H'), 0);
  s32 len = I32(f, 0x90);
  u8 *P32 it = 0;
  while (Mem_LargestFreeBlock() < len) {
    if (it && PTR(it, 0x10)) it = PTR(it, 0x10);
    else if (!ObjectList_Next(g_Objects, &it)) break;
    if (VT(it, 0xc, s32(__fastcall *)(u8 *))(it) && g_Player != it && (U8(it, 0x1c) & 0x7f) == 0x5e) {
      ObjectList_RemoveAndDelete(g_Objects, it);
      it = 0;
    }
  }
  if (Mem_LargestFreeBlock() < len) {
    g_DeathMem = 0;
    File_Close(f);
    return 0;
  }
  PTR(in, 0x14) = Mem_Alloc((u32)len);
  File_Read(f, PTR(in, 0x14), len);
  g_DeathShape = PTR(in, 0x14);
  I32(in, 8) = Shape_FrameCount(PTR(in, 0x14));
  s32 lvl = 0x100;
  g_DeathFrame = 0;
  Palette_FadeToBase(g_Palette, &lvl);
  File_Close(f);
  return 1;
}

/* 00421350 */
void __fastcall Instrument_Draw(u8 *in) {
  u8 *c = PTR(in, 4);
  u8 *raw = PTR(PTR(c, 0x5c), 0x68), *tgt = 0;
  if (raw && (U8(raw, 0x1c) & 0x7f) == 0x5e) tgt = raw;
  u32 t = U8(in, 0x18);
  s32 fr;
  switch (t) {
    case 0: case 0x17:
      if (!I32(in, 8)) return;
      if (U8(in, 0x20) == 4 && g_CommVideoOn) return;
      DRAW(in, 0);
      return;
    case 7:
      if (raw) return;
      DRAW(in, 0);
      g_DethTimer += g_FrameTime;
      if (g_DethTimer >= 0x17) { g_DethFrame++; g_DethTimer = 0; }
      if (U32(in, 8) <= g_DethFrame + 1) g_DethFrame = 0;
      DRAW(in, (s32)g_DethFrame + 1);
      return;
    case 8:
      TargetShields_Draw(g_TgtShields, in, tgt ? (s32 *)(PTR(tgt, 0xa0) + 0x20) : 0);
      return;
    case 0xb: {
      if (g_DamagePage) return;
      s32 f = 1;
      DRAW(in, 0);
      for (s32 l = 0; l < 0x10; l += 4) {
        s32 n = I32(c, l + 0x78);
        for (s32 k = 0; k < n; k++, f++)
          if (PTR(PTR(c, 0x64), l + 0x18)[k]) DRAW(in, f);
      }
      return;
    }
    case 0xc: {
      DRAW(in, 0);
      u8 *gp = PTR(c, 0x90), *mp = PTR(c, 0x98);
      u8 *w = PTR(PTR(c, 0x5c), 8);
      s32 ng = I32(w, 4), nm = I32(w, 8);
      if (I32(c, 0x8c) != ng) FatalErrorF((const char *)0x004a2b80);
      if (I32(c, 0x94) != nm) FatalErrorF((const char *)0x004a2b48);
      u8 *g = PTR(PTR(c, 0x5c), 0x14);
      if (ng > 0) {
        g += 9;
        for (s32 k = ng; k; k--, g += 0x40, gp += 8) {
          s32 f = U8(g, 0) * 2 + 1;
          if (!U8(g, 0x17)) f--;
          Shape_Draw(g_Screen, PTR(in, 0x14), f, I32(gp, 0) + I32(in, 0x24) + I32(in, 0x4c), I32(gp, 4) + I32(in, 0x28) + I32(in, 0x50));
        }
      }
      u8 *ms = PTR(PTR(c, 0x5c), 0x18), *p = mp;
      if (nm > 0) {
        u8 *m = ms + 9;
        for (s32 k = nm; k; k--, m += 0x30, p += 8) {
          s32 f = U8(m, 0) * 2 + 1;
          if (!I32(m, 7)) f = -1;
          else if (!U8(m, 0x17)) f--;
          if (f > -1) Shape_Draw(g_Screen, PTR(in, 0x14), f, I32(p, 0) + I32(in, 0x24) + I32(in, 0x4c), I32(p, 4) + I32(in, 0x28) + I32(in, 0x50));
        }
      }
      if (g_VduPage != 3 || g_MissileMode != 1) return;
      if (!I32(ms, g_MissileSel * 0x30 + 0x10)) return;
      p = mp + g_MissileSel * 8;
      Shape_Draw(g_Screen, PTR(in, 0x14), 1, I32(p, 0) + I32(in, 0x24) + I32(in, 0x4c), I32(p, 4) + I32(in, 0x28) + I32(in, 0x50));
      return;
    }
    case 0xd:
      fr = 0;
      if (g_Autopilot && U32(in, 8) > 2) fr = 2;
      else if (Autopilot_CanEngage(g_Mission, 0, 0)) fr = 1;
      DRAW(in, fr);
      return;
    case 0xe:
      DRAW(in, U8(PTR(c, 0x50), 0x82) ? 1 : 0);
      return;
    case 0xf:
      if (I32(PTR(c, 0x64), 0x28)) {
        if (!g_WarnSounded) Sound_Play(g_Sound, 0xdeaf002b, 0x8000, g_SoundVolume, 0);
        g_WarnSounded = 1;
      }
      if (!g_WarnSounded) return;
      if (!g_LensReady) Lens_Init(g_Lens, I32(in, 0x34), 10);
      Lens_Draw(g_Lens, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50));
      DRAW(in, 0);
      return;
    case 0x10: {
      if (!tgt) {
        g_TgtImgTarget = 0;
        if (raw) Shape_Draw(g_Screen, g_CockpitShapes[0x45], 5, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50));
        return;
      }
      s32 k = I32(tgt, 0xd4);
      if (k > 0x60 || k < 0x3c) k = 0x45;
      u8 *shp = g_CockpitShapes[k];
      if (!shp) return;
      if (tgt != g_TgtImgTarget) { g_TgtImgFrame = 0; g_TgtImgTimer = 0; g_TgtImgTarget = tgt; }
      if (g_TgtImgFrame < 5) {
        g_TgtImgTimer += g_FrameTime;
        if (g_TgtImgTimer >= 0x17) { g_TgtImgFrame++; g_TgtImgTimer = 0; }
      }
      Shape_Draw(g_Screen, shp, g_TgtImgFrame, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50));
      if (g_TgtImgFrame != 5) return;
      s32 fa = 6, fb = 0x12;
      for (s32 i = 0; i < 4; i++, fa += 3, fb += 2) {
        u8 *sh = PTR(tgt, 0xa0);
        s32 v = (s32)((u32)I32(sh, I32(tgt, 0xd0) == (s32)0xbeef0003 ? i * 4 + 0x14 : i * 4 + 0x20) << 8);
        s32 pct = PCT(v / I32(PTR(sh, 8), 8 + i * 4));
        s32 n = 0;
        if (pct <= 0x4b) n = 1;
        if (pct <= 0x32) n++;
        if (pct > 0x19) Shape_Draw(g_Screen, shp, fa + n, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50));
        u8 *ar = PTR(tgt, 0xa4);
        if (I32(tgt, 0xd0) == (s32)0xbeef0003) v = (s32)((u32)I32(ar, i * 4 + 0x10) << 8) / (I32(ar, 0x20) >> 2);
        else v = (s32)((u32)I32(ar, i * 4 + 0x28) << 8) / I32(PTR(ar, 8), i * 4 + 0x20);
        v *= 100;
        n = v >= 0x1900 ? 1 : 0;
        if (v >= 0x500) Shape_Draw(g_Screen, shp, fb + n, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50));
      }
      return;
    }
    case 0x11: Instrument_DrawDethShot(in); return;
    case 0x15: Instrument_DrawCamera(in, c); return;
    case 0x18:
      if (!PTR(in, 0x14) && (g_Ejecting || (g_ShowSpecial && g_DeathMem <= 0x380)))
        if (!Instrument_LoadDeath(in)) return;
      /* fall through */
    case 0x13: case 0x14: {
      u32 f;
      if (U8(in, 0x18) == 0x18) {
        if (!PTR(in, 0x14)) return;
        f = g_DeathFrame++;
        u32 n = U32(in, 8);
        if (f < n) {
          if (!g_Ejecting) {
            s32 lvl = (s32)((g_DeathFrame << 8) / n);
            Palette_FadeToColour(g_Palette, &lvl, 0x3f, 0x3f, 0x3f);
          }
        } else f = n - 1;
      } else if (U8(in, 0x18) == 0x14) {
        if (g_DeathFrame) return;
        f = (u32)(I32(PTR(c, 0x54), 8) / 0x19);
      } else {
        if (g_DeathFrame) return;
        u8 *ip = PTR(c, 0x54);
        s32 ty = I32(ip, 0x10) / -6, tx = I32(ip, 0xc) / 5;
        static const u8 xs[7] = {0, 1, 2, 3, 4, 5, 6}, ys[5] = {10, 9, 3, 8, 7};
        f = 3;
        if (tx) { if ((u32)(tx + 3) <= 6) f = xs[tx + 3]; }
        else if (ty && (u32)(ty + 2) <= 4) f = ys[ty + 2];
      }
      DRAW(in, (s32)f);
      return;
    }
    case 0x19: {
      if (!g_Terrain) return;
      Shape_Draw(g_Screen, PTR(in, 0x14), 0, I32(in, 0x4c), I32(in, 0x50));
      u8 *pos = PTR(c, 0x50) + 0x28;
      s32 aux[16], out[8];
      s32 alt = I32(pos, 8);
      alt -= *Terrain_HeightAt(g_Terrain, out, pos, aux, 1);
      s32 dy = (0x1388 - (alt >> 8)) * I32(in, 0x2c) / 0x1388;
      s32 hd = *Matrix3_GetHeading(PTR(c, 0x50) + 0x34, out) >> 8;
      if (hd < 0) hd += 0x168;
      hd = 0x168 - hd;
      if (hd == 0x168) hd = 0;
      Shape_Draw(g_Screen, PTR(in, 0x14), hd / 0x2d + 1, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50) + dy);
      return;
    }
    case 0x1a: {
      if (!g_MouseCursor) return;
      s32 w = I32(in, 0x24), h = I32(in, 0x28);
      s32 x = I32(in, 0x4c) + (s32)U16(g_MouseState, 2) * w / 0x280 - (w >> 1);
      s32 y = (s32)U16(g_MouseState, 4) * h / 0x1e0 - (h >> 1) + I32(in, 0x50);
      Shape_Draw(g_Screen, PTR(in, 0x14), 3, x, y);
      u8 *ms = Mouse_ReadState();
      U32(g_MouseState, 0) = U32(ms, 0);
      U16(g_MouseState, 4) = U16(ms, 4);
      Mouse_SetPosImpl(U16(g_MouseState, 2), U16(g_MouseState, 4));
      return;
    }
  }
}

/* 004224d0 */
void __fastcall Bar_InitRect(u8 *in) {
  s32 x = I32(in, 0x24) + I32(in, 0x4c), y = I32(in, 0x28) + I32(in, 0x50);
  I32(in, 0x5c) = x; I32(in, 0x60) = y; I32(in, 0x68) = 0;
  switch (U32(in, 0x34)) {
    case 0: I16(in, 0x54) = (s16)x; I16(in, 0x56) = (s16)y; I16(in, 0x58) = (s16)(x + I32(in, 0x30)); break;
    case 1: I16(in, 0x54) = (s16)x; I16(in, 0x58) = (s16)(x + I32(in, 0x30)); I16(in, 0x5a) = (s16)(y + I32(in, 0x2c)); break;
    case 2: I16(in, 0x54) = (s16)x; I16(in, 0x56) = (s16)y; I16(in, 0x5a) = (s16)(y + I32(in, 0x2c)); break;
    case 3: I16(in, 0x56) = (s16)y; I16(in, 0x58) = (s16)(x + I32(in, 0x30)); I16(in, 0x5a) = (s16)(y + I32(in, 0x2c)); break;
  }
}

/* 00422570 */
void __fastcall Bar_CacheMax(u8 *in) {
  u8 *c = PTR(in, 4);
  switch (U8(in, 0x18)) {
    case 2: if (U32(in, 0x38) <= 3) I32(in, 0x68) = I32(PTR(PTR(c, 0x60), 8), 8 + I32(in, 0x38) * 4); break;
    case 3: I32(in, 0x68) = I32(PTR(c, 0x60), I32(in, 0x38) * 4 + 0x40); break;
    case 5: I32(in, 0x68) = I32(PTR(PTR(c, 0x5c), 8), 0x1c); break;
    case 6: case 0xa: I32(in, 0x68) = 0x64; break;
  }
}

/* 00422640 */
void __fastcall Bar_Draw(u8 *in) {
  u8 *c = PTR(in, 4);
  u32 t = U8(in, 0x18);
  if (t == 2 || t == 3 || t == 5 || t == 6 || t == 0xa) {
    if (PTR(in, 0x14)) Shape_Draw(g_Screen, PTR(in, 0x14), 0, I32(in, 0x4c), I32(in, 0x50));
    if (!I32(in, 0x68)) Bar_CacheMax(in);
    switch (t) {
      case 2: I32(in, 0x64) = I32(PTR(c, 0x60), I32(in, 0x38) * 4 + 0x20); break;
      case 3: I32(in, 0x64) = I32(PTR(c, 0x60), I32(in, 0x38) * 4 + 0x40); break;
      case 5: I32(in, 0x64) = I32(PTR(c, 0x5c), 0x4c); break;
      case 6: I32(in, 0x64) = 0x64; break;
      case 0xa: {
        s32 v;
        switch (U32(in, 0x38)) {
          case 0: v = I32(PTR(c, 0x58), 0x14); break;
          case 1: v = I32(PTR(c, 0x5c), 0x48); break;
          case 2: v = I32(PTR(c, 0x60), 0x14); break;
          case 3: v = I32(PTR(c, 0x64), 0x14); break;
          default: goto fill;
        }
        I32(in, 0x64) = PCT(v);
        break;
      }
    }
  }
fill:;
  s32 mx = I32(in, 0x68), v = I32(in, 0x64);
  if (mx <= v) return;
  switch (U32(in, 0x34)) {
    case 0: I16(in, 0x5a) = (s16)(I16(in, 0x56) + (s16)((mx - v) * I32(in, 0x2c) / mx)); break;
    case 1: I16(in, 0x56) = (s16)(I16(in, 0x5a) + (s16)((v - mx) * I32(in, 0x2c) / mx)); break;
    case 2: I16(in, 0x58) = (s16)(I16(in, 0x54) + (s16)((mx - v) * I32(in, 0x30) / mx)); break;
    case 3: I16(in, 0x54) = (s16)(I16(in, 0x58) + (s16)((v - mx) * I32(in, 0x30) / mx)); break;
  }
  Surface_FillRect(I16(in, 0x54), I16(in, 0x56), I16(in, 0x58), I16(in, 0x5a), U8(in, 0x3c));
}

/* 004228b0 */
void __fastcall Gauge_CacheMax(u8 *in) {
  u8 *c = PTR(in, 4);
  switch (U8(in, 0x18)) {
    case 2: {
      g_GaugeMax[0] = I32(PTR(PTR(c, 0x60), 8), 8);
      g_GaugeMax[2] = I32(PTR(PTR(c, 0x60), 8), 0x10);
      g_GaugeMax[3] = I32(PTR(PTR(c, 0x60), 8), 0x14);
      g_GaugeMax[1] = I32(PTR(PTR(c, 0x60), 8), 0xc);
      g_GaugeMax[4] = I32(PTR(PTR(c, 0x60), 8), 0x18);
      g_GaugeMax[6] = I32(PTR(PTR(c, 0x60), 8), 0x1c);
      g_GaugeMax[7] = I32(PTR(PTR(c, 0x60), 8), 0x20);
      g_GaugeMax[5] = I32(PTR(PTR(c, 0x60), 8), 0x24);
      break;
    }
    case 5: I32(in, 0x60) = I32(PTR(PTR(c, 0x5c), 8), 0x1c); break;
    case 6: I32(in, 0x60) = I32(PTR(PTR(c, 0x50), 0x24), 0x68); break;
    case 0xa: I32(in, 0x60) = 0x64; break;
  }
}

/* 004229b0 */
void __fastcall Gauge_Draw(u8 *in) {
  u8 *c = PTR(in, 4);
  u32 t = U8(in, 0x18);
  if (t == 2) {
    if (!g_GaugeMax[0]) Gauge_CacheMax(in);
    s32 fa = 0, fb = 0xc;
    for (s32 i = 0; i < 4; i++, fb += 3) {
      s32 p = PCT((s32)((u32)I32(PTR(c, 0x60), i * 4 + 0x20) << 8) / g_GaugeMax[i]), n = 0;
      I32(in, 0x5c) = p;
      if (p < 0x42) n++;
      if (p < 0x21) n++;
      if (p) Shape_Draw(g_Screen, PTR(in, 0x14), fa + n, I32(in, 0x54), I32(in, 0x58));
      fa += 3;
      p = PCT((s32)((u32)I32(PTR(c, 0x60), i * 4 + 0x40) << 8) / g_GaugeMax[4 + i]); n = 0;
      I32(in, 0x5c) = p;
      if (p < 0x42) n++;
      if (p < 0x21) n++;
      if (p) Shape_Draw(g_Screen, PTR(in, 0x14), fb + n, I32(in, 0x54), I32(in, 0x58));
    }
    return;
  }
  if (t != 5 && t != 6) return;
  if (!I32(in, 0x60)) Gauge_CacheMax(in);
  s32 v = t == 5 ? I32(PTR(c, 0x5c), 0x4c) : I32(PTR(c, 0x50), 0xc0) >> 8;
  I32(in, 0x5c) = v;
  if (v <= 0) return;
  u32 n = U32(in, 8), f = (n - 1) * (u32)v / U32(in, 0x60);
  I32(in, 0x5c) = (s32)f;
  if (f >= n) I32(in, 0x5c) = (s32)(n - 1);
  Shape_Draw(g_Screen, PTR(in, 0x14), I32(in, 0x5c), I32(in, 0x54), I32(in, 0x58));
}

/* 004230d0: frames (at 15 a second) from timecode a to b, each HHMMSSFF
   in decimal digit pairs at 30 frames a second. */
s32 __thiscall Timecode_FramesBetween(u8 *self, u32 a, u32 b) {
  (void)self;
  s32 fa = (s32)(a % 100 + a / 100 % 100 * 30 + a / 10000 % 100 * 1800 + a / 1000000 * 108000) >> 1;
  s32 fb = (s32)(b % 100 + b / 100 % 100 * 30 + b / 10000 % 100 * 1800 + b / 1000000 * 108000) >> 1;
  return fb - fa;
}

/* 00422da0 */
void __fastcall CommVideo_Init(u8 *in) {
  (void)in;
  g_CommTimer = 0; g_CommStart = 0; g_CommEnd = 0; g_CommLen = 0; g_CommBuf = 0; g_CommOpen = 0;
}

/* 00423050 */
void __cdecl CommVideo_Stop(void) {
  g_CommTimer = 0; g_CommStart = 0; g_CommEnd = 0; g_CommLen = 0;
  if (g_CommMuted) g_MusicOn = g_CommMusic;
  g_CommMuted = 0;
  if (g_CommBuf) {
    if (port_movie_hook) port_movie_hook(COMM_STOP, 0, 0, 0, 0, 0);
    Mem_Free(g_CommBuf);
    g_CommBuf = 0;
    Movie_Close(g_CommMovie);
    g_CommOpen = 0;
  }
}

/* 00422dd0: play the requested comm video clip on the VDU. */
void __fastcall CommVideo_Draw(u8 *in) {
  u8 *rq = g_CommVideoOn;
  if (!rq) goto done;
  if (U8(rq, 5)) {
    if (!g_CommOpen) {
      Movie_Open(g_CommMovie, 0, rq + 0x2c);
      g_CommOpen = 1;
      if (port_movie_hook) port_movie_hook(COMM_OPEN, rq, 0, 0, 0, 0);
    }
  } else if (!g_CommOpen) {
    char path[80];
    Path_Build(path, g_PathMovies, (const char *)rq + 0x1c, g_Ext);
    Movie_Open(g_CommMovie, path, 0);
    if (port_movie_hook) port_movie_hook(COMM_OPEN, rq, 0, 0, 0, 0);
    if (I32(GLOBAL(0x004ab344, u8 *P32), 0x64) > 0x249f0) {
      g_CommMuted = 1;
      if (g_MusicStream) I32(g_MusicStream, 0xc) = -1;
      u8 m = g_MusicOn;
      g_MusicOn = 0;
      g_CommMusic = m;
    }
    g_CommOpen = 1;
    g_CommTimer = 0;
    U8(0x4a26e0, 0) = 0;
  }
  if (!g_CommBuf) {
    s32 w = g_CommW, h = g_CommH;
    g_CommBuf = Mem_Alloc((u32)(h * w));
    I32(0x4ab31c, 0) = w - 1; I32(0x4ab320, 0) = h - 1; I32(0x4ab324, 0) = 0; I32(0x4ab328, 0) = 0;
    I32(0x4ab30c, 0) = w - 1; I32(0x4ab310, 0) = h - 1;
    PTR(g_CommSurf, 0) = (u8 *)0x004ab318; I32(g_CommSurf, 4) = 0; I32(g_CommSurf, 8) = 0;
    s32 len = Timecode_FramesBetween(in, U32(rq, 8), U32(rq, 0x14));
    g_CommLen = (u32)len;
    if (len < 0) g_CommLen = 0;
    s32 st = (s32)g_CommLen - I32(rq, 0x10);
    g_CommStart = st;
    if (st < 0) g_CommStart = 0;
    s32 d = Timecode_FramesBetween(in, 0, U32(rq, 0xc));
    g_CommEnd = (u32)(g_CommStart + d);
    g_CommTimer = g_CommStart * 17;
  } else g_CommTimer += g_FrameTime;
  {
    u8 stop = 0;
    s32 ok = 1;
    do {
      if (g_CommTimer >= 0x11) { ok = Movie_DecodeNextFrame(g_CommMovie, g_CommBuf); g_CommTimer -= 0x11; }
      else stop = 1;
      if (!ok || g_CommEnd <= g_CommFrame) { g_CommVideoOn = 0; stop = 1; }
    } while (!stop);
  }
  if (g_CommLen <= g_CommFrame) I32(rq, 0x14) = 0;
  if (!g_CommVideoOn) goto stop;
  if (!g_CommFrame) goto done;
  if (port_movie_hook)
    port_movie_hook(COMM_FRAME, g_CommBuf, (s32)g_CommFrame, (s32)g_CommLen,
                    (I32(in, 0x24) + I32(in, 0x4c)) | (I32(in, 0x28) + I32(in, 0x50)) << 16, g_CommW | g_CommH << 16);
  Surface_Blit(g_CommSurf, 0, 0, g_Screen, I32(in, 0x24) + I32(in, 0x4c), I32(in, 0x28) + I32(in, 0x50), -1);
done:
  if (g_CommVideoOn) return;
stop:
  if (g_CommBuf) CommVideo_Stop();
}

const Hook instrument_hooks[] = {
  {0x00421080, (void *)Surface_FillRect, "Surface_FillRect"}, {0x004210c0, (void *)Instrument_ctor, "CockpitInstrument_ctor"},
  {0x00421100, (void *)Instrument_Release, "CockpitInstrument_Release"}, {0x004211a0, (void *)Instrument_Read, "CockpitInstrument_Read"},
  {0x00421350, (void *)Instrument_Draw, "CockpitInstrument_Draw"}, {0x004224d0, (void *)Bar_InitRect, "CockpitInstrument_InitBarRect"},
  {0x00422570, (void *)Bar_CacheMax, "CockpitInstrument_CacheBarMax"}, {0x00422640, (void *)Bar_Draw, "CockpitInstrument_DrawBar"},
  {0x004228b0, (void *)Gauge_CacheMax, "CockpitInstrument_CacheGaugeMax"}, {0x004229b0, (void *)Gauge_Draw, "CockpitInstrument_DrawGauge"},
  {0x00422bd0, (void *)TargetShields_Draw, "CockpitInstrument_DrawTargetShields"}, {0x00422da0, (void *)CommVideo_Init, "CommVideo_Init"},
  {0x00422dd0, (void *)CommVideo_Draw, "CommVideo_Draw"}, {0x00423050, (void *)CommVideo_Stop, "CommVideo_Stop"},
  {0x004230d0, (void *)Timecode_FramesBetween, "Timecode_FramesBetween"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a fake instrument on a fake cockpit (ship, weapons, shields,
   damage, input, a target), fake shapes, an IFF stream, the comm movie,
   the VDU camera and an object list. */
static u8 g_in_in[0x80], g_in_c[0xc0], g_in_pages[0x100], g_in_ws[0x100], g_in_w[0x40], g_in_mo[0x30], g_in_guns[0x120], g_in_mis[0x120],
  g_in_obj[0x100], g_in_op[0x80], g_in_inp[0x20], g_in_dyn[0x20], g_in_sh[0x60], g_in_shm[0x40], g_in_dmg[0x40], g_in_dl[4][16],
  g_in_gp[0x40], g_in_mp[0x40], g_in_tgt[0x100], g_in_tsh[0x40], g_in_tshm[0x20], g_in_tar[0x40], g_in_tarm[0x40], g_in_shapes[0x65 * 4],
  g_in_rq[0x40], g_in_cam[0x60], g_in_mv[0x80], g_in_scr[0x20], g_in_pool[6][0x20], g_in_iff[0xa4], g_in_mouse[8], g_in_heap[24][0x100];
static void *g_in_cvt[8], *g_in_ovt[4];
static u8 *const g_inmem[] = {g_in_in, g_in_c, g_in_pages, g_in_ws, g_in_w, g_in_mo, g_in_guns, g_in_mis, g_in_obj, g_in_op, g_in_inp,
  g_in_dyn, g_in_sh, g_in_shm, g_in_dmg, (u8 *)g_in_dl, g_in_gp, g_in_mp, g_in_tgt, g_in_tsh, g_in_tshm, g_in_tar, g_in_tarm, g_in_shapes,
  g_in_rq, g_in_cam, g_in_mv, g_in_scr, (u8 *)g_in_pool, g_in_iff, g_in_mouse, (u8 *)g_in_heap};
static const u32 g_inlen[] = {0x80, 0xc0, 0x100, 0x100, 0x40, 0x30, 0x120, 0x120, 0x100, 0x80, 0x20, 0x20, 0x60, 0x40, 0x40, 0x40, 0x40,
  0x40, 0x100, 0x40, 0x20, 0x40, 0x40, 0x65 * 4, 0x40, 0x60, 0x80, 0x20, 6 * 0x20, 0xa4, 8, 24 * 0x100};
enum { NINM = sizeof g_inlen / sizeof g_inlen[0] };
static const u32 g_inrg[][2] = {{0x49f97c, 8}, {0x4a2208, 8}, {0x4a2af8, 0x38}, {0x4a2d90, 4}, {0x4a2da0, 4}, {0x4a2dec, 4}, {0x4a2df4, 4},
  {0x4a2708, 4}, {0x4a26e0, 4}, {0x4a3358, 4}, {0x4a3a74, 4}, {0x4a3a84, 4}, {0x4a3a94, 4}, {0x4a41ac, 4}, {0x4a41d0, 4}, {0x4a9b90, 8},
  {0x4aab18, 0xc8}, {0x4ab280, 0xe0}, {0x4ab3b4, 4}, {0x4ab3c0, 4}, {0x4b15bc, 4}, {0x4b16f4, 4}, {0x4b1718, 4}, {0x4b1758, 4},
  {0x4b1844, 4}, {0x4b0b90, 0x1c}};
enum { NINR = sizeof g_inrg / sizeof g_inrg[0], NING = 0x2a0 };
static u32 g_in_seen, g_in_heapn, g_in_k, g_in_fmask, g_in_fi, g_in_ri, g_in_nx, g_in_lf;
static u32 inh(u32 k) { u32 x = g_in_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 inr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 ins(u32 k, s32 lo, s32 hi) { return lo + (s32)(inh(k) % (u32)(hi - lo + 1)); }
static u8 *inp(void) { return g_in_heap[inr(0, 23)]; }
static void in_fold(u32 v) { g_in_seen = g_in_seen * 31 + v; }
static s32 in_alloc(u32 ecx, const u32 *a) { in_fold(a[0]); return (s32)g_in_heap[g_in_heapn++ % 24]; }
static s32 g_in_lastsz;
static s32 in_largest(u32 ecx, const u32 *a) { u32 k = g_in_lf++; return ins(690 + k, 0, 1) ? ins(700 + k, 0, 0x180) : g_in_lastsz + ins(710 + k, -1, 1); }   /* often at the chunk size */
static s32 in_iffinit(u32 ecx, const u32 *a) { for (u32 i = 0; i < 0xa4; i++) ((u8 *)ecx)[i] = (u8)i; return (s32)ecx; }
static s32 in_form(u32 ecx, const u32 *a) { return (s32)(g_in_fmask >> (g_in_fi++ & 31) & 1); }
static s32 in_chunk(u32 ecx, const u32 *a) { I32(ecx, 0x90) = g_in_lastsz = ins(720 + g_in_fi, 0, 0x100); return (s32)(g_in_fmask >> (g_in_fi++ & 31) & 1); }
static s32 in_read(u32 ecx, const u32 *a) { u8 *d = (u8 *)a[0]; for (u32 i = 0; i < a[1] && i < 0x100; i++) d[i] = (u8)inh(800 + i); return (s32)a[1]; }
static s32 in_byte(u32 ecx, const u32 *a) { return inh(900) & 3 ? ins(901, 0, 9) : 0xff; }
static s32 in_long(u32 ecx, const u32 *a) {
  u32 i = g_in_ri++;
  if (i == 9) return ins(910, 0, 3) ? ins(911, 0, 0x64) : -1;   /* the shape index */
  return ins(920 + i, 0, 2) ? ins(930 + i, -50, 300) : 0;
}
static s32 in_frames(u32 ecx, const u32 *a) { return ins(940 + (a[0] & 0xff), 0, 9); }
static s32 in_retp(u32 ecx, const u32 *a) { *(s32 *)a[0] = ins(950 + g_in_fi++, -0x40000, 0x40000); return (s32)a[0]; }
static s32 in_hdg(u32 ecx, const u32 *a) { u32 i = g_in_fi++; *(s32 *)a[0] = ins(970 + i, 0, 3) ? ins(960 + i, -0x20000, 0x20000) : ins(980 + i, -0x100, 0x1ff); return (s32)a[0]; }   /* (near 0: the 360 wrap) */
static s32 in_fixmul(u32 ecx, const u32 *a) { return (s32)(((long long)(s32)a[0] * (s32)a[1]) >> 16); }
static s32 in_vecmul(u32 ecx, const u32 *a) { s32 *v = (s32 *)a[0]; for (int i = 0; i < 3; i++) v[i] ^= 0x5555 << i; return 0; }
static s32 in_yaw(u32 ecx, const u32 *a) { in_fold(*(u32 *)a[0]); return 0; }
static s32 in_mouse(u32 ecx, const u32 *a) { return (s32)g_in_mouse; }
static s32 in_next(u32 ecx, const u32 *a) {
  if (g_in_nx++ >= 4 || !ins(970 + g_in_nx, 0, 4)) return 0;
  *(u8 *P32 *)a[0] = g_in_pool[ins(980 + g_in_nx, 0, 5)];
  return 1;
}
static s32 in_ovt(u32 ecx, const u32 *a) { return ins(990 + (ecx & 0xff), 0, 2); }
static s32 in_decode(u32 ecx, const u32 *a) { g_CommFrame++; return ins(1000 + g_CommFrame, 0, 9) != 0; }
static s32 in_line(u32 ecx, const u32 *a) { in_fold(a[6]); return 0; }   /* the 7th argument is not logged */
static s32 in_blit(u32 ecx, const u32 *a) { const s32 *c = (const s32 *)a[0]; in_fold(a[6]); for (int i = 1; i < 5; i++) in_fold((u32)c[i]); return 0; }   /* the source clip may be on the stack */
static s32 in_lvl(u32 ecx, const u32 *a) { in_fold(*(u32 *)a[0]); return 0; }
static s32 in_rand(u32 ecx, const u32 *a) { return ins(1100 + g_in_fi++, 0, 1); }
static int t_instrument(void) {
  static TraceDef defs[] = {
    {0x471714, 5, 0, 1}, {0x475dfe, 1, 0, 1, 0, 0, in_frames}, {0x4702b0, 1, 0, 1}, {0x480b0b, 1, 0, 1, 0, 0, in_alloc},
    {0x480c92, 1, 0, 1}, {0x480d7e, 0, 0, 1, 0, 0, in_largest}, {0x4834e0, 0, 1, 0, 0, 0, in_iffinit}, {0x489980, 3, 1, 0},
    {0x483a00, 4, 1, 0}, {0x484090, 0, 1, 0}, {0x483c50, 2, 1, 0, 0, 0, in_read}, {0x483e70, 0, 1, 0, 0, 0, in_long},
    {0x483e30, 0, 1, 0, 0, 0, in_byte}, {0x4835b0, 2, 1, 0, 0, 0, in_form}, {0x483830, 2, 1, 0, 0, 0, in_chunk}, {0x470bd9, 6, 0, 1, 0, 0, in_line},
    {0x473687, 6, 0, 1, 0, 0, in_blit}, {0x4196a0, 2, 1, 0}, {0x4196f0, 0, 1, 0}, {0x4198e0, 2, 1, 0},
    {0x438f60, 4, 1, 0}, {0x450ef0, 2, 1, 0, 0, 0, in_rand}, {0x45bf10, 4, 1, 0, 0, 0, in_retp}, {0x46e130, 1, 1, 0},
    {0x46e510, 1, 1, 0, 0, 0, in_yaw}, {0x46e8f0, 1, 1, 0, 0, 0, in_hdg}, {0x46eacf, 2, 0, 1, 0, 0, in_fixmul}, {0x46f717, 2, 0, 1, 0, 0, in_vecmul},
    {0x4833f0, 0, 0, 1, 0, 0, in_mouse}, {0x483350, 2, 0, 1}, {0x486970, 1, 1, 0}, {0x486a40, 1, 1, 0, 0, 0, in_next},
    {0x486e80, 1, 1, 0}, {0x4891a0, 4, 1, 0, 0, 0, in_lvl}, {0x489320, 1, 1, 0, 0, 0, in_lvl}, {0x41c040, 0, 1, 0},
    {0x41c090, 2, 1, 0}, {0x41c1f0, 1, 1, 0, 0, 0, in_decode},
    {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0, 0, 0, in_ovt},   /* 38-40: VDU camera vt +0xc / +0x10 / +0x1c, 41: object vt +0xc */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static u8 save[NINM][24 * 0x100], mout[2][NINM][24 * 0x100], gsave[NING], gin[NING], gout[2][NING];
  #define INGLOOP(body) { u32 o = 0; for (u32 r = 0; r < NINR; r++) for (u32 i = 0; i < g_inrg[r][1]; i++, o++) { u8 *g = (u8 *)g_inrg[r][0] + i; body; } }
  INGLOOP(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof instrument_hooks / sizeof instrument_hooks[0] - 1 };
  for (int it = 0; it < 36000; it++) {
    const Hook *hk = &instrument_hooks[it % NH];
    u32 x = hk->addr, h[2];
    for (u32 m = 0; m < NINM; m++) rng_fill(g_inmem[m], g_inlen[m]);
    for (int i = 0; i < 8; i++) g_in_cvt[i] = 0;
    g_in_cvt[3] = g_trace_thunks[38]; g_in_cvt[4] = g_trace_thunks[39]; g_in_cvt[7] = g_trace_thunks[40]; g_in_ovt[3] = g_trace_thunks[41];
    u8 *in = g_in_in, *c = g_in_c;
    static const u8 types[] = {0, 2, 3, 5, 6, 7, 8, 0xa, 0xb, 0xc, 0xd, 0xe, 0xf, 0x10, 0x11, 0x13, 0x14, 0x15, 0x17, 0x18, 0x19, 0x1a, 1, 0x12};
    PTR(in, 4) = c; I32(in, 8) = inr(0, 8); I32(in, 0x10) = inr(0, 0x30); PTR(in, 0x14) = inr(0, 3) ? inp() : 0;
    U8(in, 0x18) = types[inr(0, sizeof types - 1)];
    s32 dth = !inr(0, 5);   /* often the death animation, not loaded yet (its loader frees dead ships) */
    if (dth) { U8(in, 0x18) = 0x18; PTR(in, 0x14) = 0; }
    else if (!inr(0, 5)) { U8(in, 0x18) = 7; I32(in, 8) = inr(0, 10); }   /* the no-target animation's frame wrap */
    else if (!inr(0, 5)) { U8(in, 0x18) = 0xd; I32(in, 8) = inr(0, 4); }   /* autopilot light frames */ U8(in, 0x20) = inr(0, 1) ? 0xff : (u8)inr(0, 9);
    I32(in, 0x24) = inr(-50, 300); I32(in, 0x28) = inr(-50, 300); I32(in, 0x2c) = inr(0, 60); I32(in, 0x30) = inr(0, 60);
    I32(in, 0x34) = inr(0, 4); I32(in, 0x38) = inr(0, 4); I32(in, 0x4c) = inr(0, 300); I32(in, 0x50) = inr(0, 300);
    for (int k = 0; k < 4; k++) I16(in, 0x54 + 2 * k) = (s16)inr(0, 100);
    I32(in, 0x60) = inr(0, 2) ? inr(1, 200) : 0; I32(in, 0x64) = inr(0, 200); I32(in, 0x68) = inr(0, 3) ? inr(1, 200) : 0;
    PTR(c, 0x14) = g_in_pages; I32(c, 0x20) = inr(3, 5);
    PTR(c, 0x50) = g_in_obj; PTR(c, 0x54) = g_in_inp; PTR(c, 0x58) = g_in_dyn; PTR(c, 0x5c) = g_in_ws; PTR(c, 0x60) = g_in_sh; PTR(c, 0x64) = g_in_dmg;
    for (int k = 0; k < 4; k++) { I32(c, 0x78 + 4 * k) = inr(0, 4); PTR(g_in_dmg, 0x18 + 4 * k) = g_in_dl[k]; }
    for (int k = 0; k < 4; k++) for (int j = 0; j < 16; j++) g_in_dl[k][j] = (u8)(inr(0, 1) ? 0 : inr(0, 0xff));
    I32(g_in_dmg, 0x28) = inr(0, 1); I32(g_in_dmg, 0x14) = inr(0, 0x10000);
    PTR(g_in_ws, 8) = g_in_w; PTR(g_in_ws, 0x14) = g_in_guns; PTR(g_in_ws, 0x18) = g_in_mis;
    I32(g_in_ws, 0x48) = inr(0, 0x10000); I32(g_in_ws, 0x4c) = inr(0, 3) ? inr(-5, 300) : 0; I32(g_in_ws, 0x88) = inr(0, 1);
    s32 ng = inr(0, 4), nm = inr(0, 4), tk = inr(0, 3);
    I32(g_in_w, 4) = ng; I32(g_in_w, 8) = nm; I32(g_in_w, 0x1c) = inr(1, 300); PTR(g_in_w, 0x3c) = g_in_mo;
    I32(c, 0x8c) = inr(0, 7) ? ng : ng + 1; I32(c, 0x94) = inr(0, 7) ? nm : nm + 1; PTR(c, 0x90) = g_in_gp; PTR(c, 0x98) = g_in_mp;
    for (int k = 0; k < 16; k++) { I32(g_in_gp, 4 * k) = inr(-100, 100); I32(g_in_mp, 4 * k) = inr(-100, 100); }
    for (int k = 0; k < 5; k++) { U8(g_in_guns, 9 + k * 0x40) = (u8)inr(0, 3); U8(g_in_guns, 0x20 + k * 0x40) = (u8)inr(0, 1);
      U8(g_in_mis, 9 + k * 0x30) = (u8)inr(0, 3); I32(g_in_mis, 0x10 + k * 0x30) = inr(0, 2) ? inr(0, 1) : 0x100 << inr(0, 16); U8(g_in_mis, 0x20 + k * 0x30) = (u8)inr(0, 1); }
    PTR(g_in_ws, 0x68) = tk == 0 ? 0 : g_in_tgt;
    U8(g_in_tgt, 0x1c) = (u8)(tk == 1 ? 0x12 : inr(0, 1) ? 0x5e : 0xde);
    PTR(g_in_tgt, 0xa0) = g_in_tsh; PTR(g_in_tgt, 0xa4) = g_in_tar; I32(g_in_tgt, 0xd0) = inr(0, 1) ? (s32)0xbeef0003 : inr(0, 9);
    I32(g_in_tgt, 0xd4) = inr(0, 2) ? inr(0x30, 0x70) : inr(0, 1) ? inr(0x5f, 0x61) : inr(0x3b, 0x3d);
    PTR(g_in_tsh, 8) = g_in_tshm; PTR(g_in_tar, 8) = g_in_tarm;
    for (int k = 0; k < 8; k++) { I32(g_in_tshm, 4 * k) = inr(1, 400); I32(g_in_tsh, 0x14 + 4 * k) = inr(0, 400); }
    for (int k = 0; k < 8; k++) { I32(g_in_tarm, 0x20 + 4 * k) = inr(1, 400); I32(g_in_tar, 0x10 + 4 * k) = inr(0, 400); }
    I32(g_in_tar, 0x20) = inr(4, 400);
    if (inr(0, 1)) {   /* the 25% steps exactly */
      for (int k = 0; k < 8; k++) { I32(g_in_tshm, 4 * k) = 100; I32(g_in_tsh, 0x14 + 4 * k) = 25 * inr(1, 3) + (inr(0, 1) ? 0 : inr(-1, 1));
        I32(g_in_tarm, 0x20 + 4 * k) = 100; I32(g_in_tar, 0x10 + 4 * k) = 25 * inr(1, 3) + (inr(0, 1) ? 0 : inr(-1, 1)); }
      I32(g_in_tar, 0x20) = 400;
    }
    PTR(g_in_obj, 0x24) = g_in_op; I32(g_in_op, 0x68) = inr(1, 300); U8(g_in_obj, 0x82) = (u8)inr(0, 1); I32(g_in_obj, 0xc0) = inr(0, 3) ? inr(-0x1000, 0x20000) : inr(0, 0xff);
    PTR(g_in_sh, 8) = g_in_shm;
    for (int k = 0; k < 8; k++) { I32(g_in_shm, 8 + 4 * k) = inr(1, 400); I32(g_in_sh, 0x20 + 4 * k) = inr(0, 3) ? inr(0, 400) : 0; }
    for (int k = 0; k < 4; k++) I32(g_in_sh, 0x40 + 4 * k) = inr(0, 3) ? inr(0, 400) : 0;
    I32(g_in_sh, 0x14) = inr(0, 0x10000); I32(g_in_dyn, 0x14) = inr(0, 0x10000);
    I32(g_in_inp, 8) = inr(-0x100, 0x100); I32(g_in_inp, 0xc) = inr(-0x40, 0x40); I32(g_in_inp, 0x10) = inr(-0x40, 0x40);
    if (!inr(0, 2)) { I32(g_in_inp, 0xc) = inr(-4, 4); I32(g_in_inp, 0x10) = inr(-20, 20); }   /* the pitch frames' edges */
    for (int k = 0; k < 0x65; k++) PTR(g_in_shapes, 4 * k) = inr(0, 4) ? inp() : 0;
    U8(g_in_rq, 5) = (u8)inr(0, 1);
    for (int k = 0; k < 4; k++) I32(g_in_rq, 8 + 4 * k) = inr(0, 3) ? inr(0, 400) : inr(0, 0x7fffffff);
    I32(g_in_rq, 0x10) = inr(-50, 200); I32(g_in_mv, 0x64) = inr(0, 2) ? inr(0x24000, 0x25000) : inr(0x249ef, 0x249f1);
    for (int k = 0; k < 6; k++) { PTR(g_in_pool[k], 0) = (u8 *)g_in_ovt; PTR(g_in_pool[k], 0x10) = k < 5 && inr(0, 1) ? g_in_pool[k + 1] : 0;
      U8(g_in_pool[k], 0x1c) = (u8)(inr(0, 1) ? 0x5e : 0x12); }
    /* globals */
    INGLOOP((void)g; gin[o] = (u8)rng_next());
    #define GS(a, v) INGLOOP(if ((u32)g == (a)) { *(u32 *)(gin + o) = (u32)(v); })
    GS(0x49f97c, g_in_scr); GS(0x4a2208, g_in_shapes); GS(0x4a220c, inp());
    GS(0x4a2af8, inr(0, 9)); GS(0x4a2afc, inr(0, 3) ? g_in_tgt : 0); GS(0x4a2b00, inr(0, 1) ? 5 : inr(0, 6)); GS(0x4a2b04, inr(0, 9));
    for (int k = 0; k < 8; k++) GS(0x4a2b08 + 4 * k, k == 0 && !inr(0, 5) ? 0 : inr(1, 400));   /* only slot 0 is checked before the divides */
    GS(0x4a2b28, inr(0, 1)); GS(0x4a2b2c, inr(0, 1)); GS(0x4a2d90, inr(0, 1)); GS(0x4a2da0, inr(0, 1)); GS(0x4a2dec, inr(0, 1)); GS(0x4a2df4, inr(0, 1));
    GS(0x4a2708, inr(0, 1) ? inp() : 0); GS(0x4a3358, inr(0, 3) ? g_in_rq : 0); GS(0x4a3a74, inr(0, 1) ? inp() : 0); GS(0x4a3a94, inr(0, 1));
    GS(0x4a41ac, inp()); GS(0x4a41d0, inr(0, 1));
    GS(0x4aab18, g_in_cvt); GS(0x4aabd8, inr(1, 100)); GS(0x4aabdc, inr(1, 100));
    GS(0x4ab280, inr(1, 0x40)); GS(0x4ab288, inr(0, 0x20)); GS(0x4ab28c, inr(0, 200)); GS(0x4ab2c4, inr(0, 0x20)); GS(0x4ab2f4, inr(0, 1) << 8);
    GS(0x4ab2f8, inr(0, 9)); GS(0x4ab2b8, inr(0, 1)); GS(0x4ab2bc, inr(0, 1) ? g_in_tsh + 0x20 : 0); GS(0x4ab2c0, inr(-8, 0x40));
    for (int k = 0; k < 4; k++) { GS(0x4ab298 + 4 * k, inr(0, 400)); GS(0x4ab2a8 + 4 * k, inr(-3, 6)); }
    GS(0x4ab318, inr(0, 1) ? inp() : 0); GS(0x4ab32c, inr(0, 1)); GS(0x4ab338, inr(0, 100)); GS(0x4ab33c, inr(0, 200)); GS(0x4ab2c8, inr(0, 200));
    GS(0x4ab344, g_in_mv); GS(0x4ab34c, inr(1, 40)); GS(0x4ab350, inr(1, 40)); GS(0x4ab354, inr(0, 300)); GS(0x4ab358, inr(0, 1));
    GS(0x4ab3b4, inr(0, 2) ? inr(0, 0x500) : inr(0x37f, 0x381)); GS(0x4ab3c0, inr(0, 1) ? g_in_pool[inr(0, 5)] : 0);
    if (dth) GS(0x4a2da0, 1);
    GS(0x4b15bc, inr(2, 4)); GS(0x4b16f4, inr(0, 2)); GS(0x4b1718, inr(0, 2) == 0); GS(0x4b1758, inr(0, 4)); GS(0x4b1844, g_in_cam);
    u32 fmask = rng_next() | rng_next(), seed = rng_next(), a0 = (u32)inr(0, 1), a1 = (u32)inr(0, 400), a2 = (u32)inr(0, 400);
    if (a0) { a1 = rng_next(); a2 = rng_next(); }
    for (u32 mm = 0; mm < NINM; mm++) for (u32 i = 0; i < g_inlen[mm]; i++) save[mm][i] = g_inmem[mm][i];
    for (int s = 0; s < 2; s++) {
      for (u32 mm = 0; mm < NINM; mm++) for (u32 i = 0; i < g_inlen[mm]; i++) g_inmem[mm][i] = save[mm][i];
      INGLOOP(*g = gin[o]);
      g_in_seen = 0; g_in_heapn = 0; g_in_k = seed; g_in_fmask = fmask; g_in_fi = 0; g_in_ri = 0; g_in_nx = 0; g_in_lf = 0; g_in_lastsz = 0;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x00421080: ((void(__cdecl *)(s32, s32, s32, s32, u32))fn)(I16(in, 0x54), I16(in, 0x56), I16(in, 0x58), I16(in, 0x5a), a1); break;
        case 0x004210c0: in_fold((u32)((u8 *(__thiscall *)(u8 *, u8 *, u8 *, u32))fn)(in, g_in_iff, c, U8(in, 0x18) | 0x1200)); break;
        case 0x004211a0: ((void(__thiscall *)(u8 *, u8 *))fn)(in, g_in_iff); break;
        case 0x00422bd0: ((void(__thiscall *)(u8 *, u8 *, s32 *))fn)((u8 *)0x004ab298, in, a1 & 1 ? 0 : (s32 *)(g_in_tsh + 0x20)); break;
        case 0x004230d0: in_fold((u32)((s32(__thiscall *)(u8 *, u32, u32))fn)(in, a1, a2)); break;
        case 0x00423050: ((void(__cdecl *)(void))fn)(); break;
        default: ((void(__fastcall *)(u8 *))fn)(in); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_in_seen;
      INGLOOP(gout[s][o] = *g);
      for (u32 mm = 0; mm < NINM; mm++) for (u32 i = 0; i < g_inlen[mm]; i++) mout[s][mm][i] = g_inmem[mm][i];
    }
    int d = h[0] != h[1], gd = 0, md = 0;
    INGLOOP(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 mm = 0; mm < NINM && !md; mm++) for (u32 i = 0; i < g_inlen[mm]; i++) if (mout[0][mm][i] != mout[1][mm][i]) { md = (int)(mm << 16 | i) + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d type %x: hash %x/%x global %x mem %x\n", hk->name, it, U8(save[0], 0x18), h[0], h[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  INGLOOP(*g = gsave[o]);
  return bad;
}
const Test instrument_tests[] = {{"instruments", t_instrument}, {0}};
#else
const Test instrument_tests[] = {{0}};
#endif
