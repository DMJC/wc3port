/* The cockpit (0xbc bytes, Cockpit_ctor 0x419a10): loading a cockpit
   from COCKPITS\<name>.IFF (shape table, death art, viewport per view,
   INFO, VDUs and pages (SYS), the target display, gun / missile hard-
   point markers, damage names, text items and instruments), the target
   shapes from TARGSHAP.PAK, the VDU page keys and the per-frame draw.
   Ported from the assembly.

   Cockpit: +0 svga, +4 art, +8 the type 0x18 instrument, +0xc INFO
   colour, +0x10 VDUs (0x19 each: +1 x, +5 y, +9 / +0xd origin, +0x11
   width, +0x15 height), +0x14 nine pages (0x19 each: +0 VDU, +4 damage
   component (hi nibble: list, lo: index; 0xff none), +5 flicker timer,
   +9 shown, +0xd present, +0x11 / +0x15 the VDU origin), +0x18 0xff,
   +0x1c the key helper, +0x20 view, +0x24 viewport, +0x34 / +0x38 / +0x3c
   pages on VDU 0: count, current, list, +0x40 VDU count, +0x44 / +0x48 /
   +0x4c VDU frame, damage frame and static shapes, +0x50 ship, +0x54
   input, +0x58 dynamics, +0x5c weapons, +0x60 shields, +0x64 damage,
   +0x68 damage names (4 lists of 16-byte names, sizes +0x78), +0x88
   target, +0x8c / +0x90 gun points, +0x94 / +0x98 missile points,
   +0x9c / +0xa0 / +0xa4 instruments (count, array, cursor), +0xa8 / +0xac
   / +0xb0 texts, +0xb4 font, +0xb8 a Mem_Alloc block. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))
#define TAG(a, b, c, d) ((u32)(a) | (u32)(b) << 8 | (u32)(c) << 16 | (u32)(d) << 24)   /* "INFO" in file order */

#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define crt_printf ORIG(0x00491000, s32(__cdecl *)(const char *, ...))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define PakFile_ctor ORIG(0x00484230, void(__fastcall *)(u8 *))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const void *, const char *, const char *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define Iff_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_ExitForm ORIG(0x00483950, void(__fastcall *)(u8 *))
#define Pak_ReadHeader ORIG(0x004843d0, void(__fastcall *)(u8 *))
#define Pak_Seek ORIG(0x004846c0, s32(__thiscall *)(u8 *, s32))
#define Pak_Read ORIG(0x004844f0, void(__thiscall *)(u8 *, s32, void *))
#define DamageCode_Split ORIG(0x004199c0, void(__cdecl *)(s32 *, s32 *, u32))
#define CockpitKeys_ctor ORIG(0x00446b40, void(__fastcall *)(u8 *))
#define CockpitKeys_Handle ORIG(0x00446ba0, void(__fastcall *)(u8 *))
#define VduCamera_AllocBuffer ORIG(0x0045a280, void(__thiscall *)(u8 *, s32, s32, s32))
#define VduCamera_FreeBuffer ORIG(0x0045a2d0, void(__fastcall *)(u8 *))
#define CockpitTarget_Read ORIG(0x0045c700, void(__thiscall *)(u8 *, u8 *))
#define CockpitTarget_dtor ORIG(0x0045c7b0, void(__fastcall *)(u8 *))
#define CockpitTarget_Draw ORIG(0x0045c7c0, void(__fastcall *)(u8 *))
#define Instrument_ctor ORIG(0x004210c0, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u32))
#define Instrument_Release ORIG(0x00421100, void(__fastcall *)(u8 *))
#define Radar_ctor ORIG(0x004034f0, u8 *(__thiscall *)(u8 *, u8 *, u8 *))
#define PowerBar_Init ORIG(0x004224d0, void(__fastcall *)(u8 *))
#define CommVideo_Init ORIG(0x00422da0, void(__fastcall *)(u8 *))
#define CommVideo_Stop ORIG(0x00423050, void(__cdecl *)(void))
#define CockpitText_Read ORIG(0x00410a60, void(__thiscall *)(u8 *, u8 *, u8 *))
#define Sound_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Hud_SetFlightModel ORIG(0x00431f00, void(__cdecl *)(u8 *))
#define Shape_Draw ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define Shape_FrameCount ORIG(0x00475dfe, s32(__cdecl *)(u8 *))

#define g_ShapesLoaded GLOBAL(0x004a2204, u8)       /* target shapes read */
#define g_CockpitShapes GLOBAL(0x004a2208, u8 *P32 *P32)   /* 0x65 slots; 0x3c-0x60 target shapes */
#define g_CockpitDeath GLOBAL(0x004a220c, u8 *P32)
#define g_CommPage GLOBAL(0x004a2210, u32)          /* page to restore after the comm video */
#define g_StaticFrame GLOBAL(0x004a2214, s32)
#define g_NoInstruments GLOBAL(0x004a2df4, u8)
#define g_CockpitName ((const char *)0x004b17d8)
#define g_PathCockpits ((const void *)0x004a9e20)
#define g_Fonts GLOBAL(0x004a95d0, u8 *P32 *P32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_Key GLOBAL(0x004a9b80, s32)
#define g_KeyMods GLOBAL(0x004a9b84, s32)
#define g_VduPage GLOBAL(0x004b15bc, u8)
#define g_CommTarget GLOBAL(0x004b1714, s32)
#define g_DamagePage GLOBAL(0x004b1718, s32)
#define g_CommVideoOn GLOBAL(0x004a3358, s32)
#define g_SoundVolume GLOBAL(0x004a3a84, s32)
#define g_Sound ((u8 *)0x004a9580)
#define g_VduCamera ((u8 *)0x004aab18)
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_HideCockpit GLOBAL(0x004a2d98, u8)
#define g_ShowSpecial GLOBAL(0x004a2d90, u8)
#define g_ErrorMsg ((char *)0x004aa2a8)

#define SKIP(f) (I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8)
#define PAGE(c, k) (PTR(c, 0x14) + (k) * 0x19)
#define VDU(c, k) (PTR(c, 0x10) + (k) * 0x19)

/* 0041a2b0 */
void __cdecl Cockpit_LoadShapes(u8 *f) {
  s32 rec[2], last = 0;   /* "last good" is an uninitialised slot in the original until the first record */
  g_NoInstruments = 0;
  g_CockpitShapes = (u8 *P32 *)op_new(0x194);
  for (int i = 0; i < 0x65; i++) g_CockpitShapes[i] = 0;
  while (I32(f, 0x90) + I32(f, 0x94) + 8 > I32(f, 0x60)) {
    File_Read(f, rec, 8);
    if (rec[0] >= 0x65) {
      crt_sprintf(g_ErrorMsg, (const char *)0x004a23b8, f, last);   /* "Bad shape in cockpit %s; last good shape = %d" */
      FatalErrorF(g_ErrorMsg);
    } else if (rec[0] >= 0x3c && rec[0] <= 0x60) {
      I32(f, 0x60) += rec[1];
    } else if (!g_CockpitShapes[rec[0]]) {
      g_CockpitShapes[rec[0]] = Mem_Alloc((u32)rec[1]);
      File_Read(f, g_CockpitShapes[rec[0]], rec[1]);
    } else {
      crt_printf((const char *)0x004a238c, rec[0], f);   /* "Duplicate shape for slot %d in cockpit %s" */
    }
    last = rec[0];
  }
  SKIP(f);
}
/* 00419f90 */
void __thiscall Cockpit_LoadInfo(u8 *c, u8 *f) {
  if (!Iff_FindChunk(f, TAG('I', 'N', 'F', 'O'), 0)) FatalErrorF((const char *)0x004a2348);
  s32 art = File_ReadLong(f), font = File_ReadLong(f);
  U8(c, 0xc) = (u8)File_ReadLong(f);
  SKIP(f);
  if (art != -1) PTR(c, 4) = g_CockpitShapes[art];
  PTR(c, 0xb4) = 0;
  if (font > -1) PTR(c, 0xb4) = g_Fonts[font];
}
/* 0041a020 */
void __thiscall Cockpit_LoadSystems(u8 *c, u8 *f) {
  s32 h[3];
  for (int i = 0; i < 3; i++) h[i] = File_ReadLong(f);
  I32(c, 0x40) = (s32)((u32)(I32(f, 0x90) - 0xc) / 0x19);
  PTR(c, 0x10) = op_new((u32)I32(c, 0x40) * 0x19);
  for (int i = 0; i < I32(c, 0x40); i++) File_Read(f, PTR(c, 0x10) + i * 0x19, 0x19);
  SKIP(f);
  if (!Iff_FindChunk(f, TAG('S', 'Y', 'S', 0), 0)) FatalErrorF((const char *)0x004a2368);
  PTR(c, 0x14) = op_new(0xe1);   /* nine pages (their ctor does nothing) */
  for (int k = 0; k < 9; k++) {
    u8 *p = PAGE(c, k);
    I32(p, 0xd) = 0; I32(p, 9) = 0; I32(p, 5) = 0; U8(p, 4) = 0xff;
  }
  for (s32 n = I32(f, 0x90) / 10; n > 0; n--) {
    u8 k = File_ReadByte(f);
    u8 *p = PAGE(c, k);
    U8(p, 4) = File_ReadByte(f);
    I32(PAGE(c, k), 0) = File_ReadLong(f);
    I32(PAGE(c, k), 9) = File_ReadLong(f);
    I32(PAGE(c, k), 0xd) = 1;
  }
  SKIP(f);
  for (int k = 0; k < 9; k++) {
    u8 *p = PAGE(c, k);
    if (!I32(p, 0xd)) continue;
    I32(p, 0x11) = I32(VDU(c, I32(p, 0)), 9);
    I32(PAGE(c, k), 0x15) = I32(VDU(c, I32(PAGE(c, k), 0)), 0xd);
    p = PAGE(c, k);
    if (I32(p, 0)) continue;
    I32(c, 0x34)++;
    if (I32(p, 9) && !I32(c, 0x38)) I32(c, 0x38) = k;
  }
  PTR(c, 0x3c) = op_new((u32)I32(c, 0x34) * 4);
  for (int k = 0, j = 0; k < 9; k++) {
    u8 *p = PAGE(c, k);
    if (I32(p, 0xd) && !I32(p, 0)) I32(PTR(c, 0x3c), 4 * j++) = k;
  }
  if (h[0] != -1) PTR(c, 0x44) = g_CockpitShapes[h[0]];
  if (h[1] != -1) PTR(c, 0x48) = g_CockpitShapes[h[1]];
  if (h[2] != -1) PTR(c, 0x4c) = g_CockpitShapes[h[2]];
}
/* 0041a3f0 */
void __thiscall Cockpit_LoadDamage(u8 *c, u8 *f) {
  if (!Iff_FindChunk(f, TAG('I', 'N', 'F', 'O'), 0)) FatalErrorF((const char *)0x004a241c);
  SKIP(f);
  if (!Iff_FindChunk(f, TAG('T', 'E', 'X', 'T'), 0)) FatalErrorF((const char *)0x004a23e8);
  s32 n = I32(f, 0x90) / 16;
  I32(c, 0x84) = 2;
  I32(c, 0x78) = I32(c, 0x7c) = I32(c, 0x80) = 3;
  for (int k = 0; k < 4; k++) {
    u32 sz = (u32)I32(c, 0x78 + 4 * k) << 4;
    u8 *p = op_new(sz);
    PTR(c, 0x68 + 4 * k) = p;
    for (u32 i = 0; i < sz; i++) p[i] = 0;   /* written even when the allocation failed */
  }
  for (; n > 0; n--) {
    s32 list, off;
    DamageCode_Split(&list, &off, File_ReadByte(f));
    File_Read(f, PTR(c, 0x68 + 4 * list) + off, 0xf);
  }
  SKIP(f);
  Iff_ExitForm(f);
}
/* 0041a530: TARGSHAP.PAK entries for the ship types in the mission's cast (and type 0x45) */
void __cdecl Cockpit_LoadTargetShapes(void) {
  u8 pak[0xa4] __attribute__((aligned(4)));
  char path[80];
  s32 n = I32(g_Mission, 0x33);
  u8 *want = op_new(0x25);
  for (int i = 0; i < 0x25; i++) want[i] = 0;
  for (s32 i = 0; i < n; i++) {
    u8 *item = 0;
    if (i < I32(g_Mission, 0x33)) item = PTR(g_Mission, 0x37) + i * 0xd;
    want[I32(item, 9) - 0x3c] = 1;
  }
  want[9] = 1;
  PakFile_ctor(pak);
  Path_Build(path, g_PathCockpits, (const char *)0x004a247c, (const char *)0x004a10a8);   /* "targshap", ".PAK" */
  File_Open(pak, path, 1, 1, 0);
  if (!I32(pak, 0x88)) Pak_ReadHeader(pak);
  n = I32(pak, 0x88);
  if (n != 0x25) FatalErrorF((const char *)0x004a2450);
  for (s32 i = 0; i < n; i++) {
    if (!want[i] || !Pak_Seek(pak, i) || I32(pak, 0x98) == 7) continue;
    g_CockpitShapes[0x3c + i] = Mem_Alloc((u32)I32(pak, 0x9c));
    Pak_Read(pak, i, g_CockpitShapes[0x3c + i]);
  }
  op_delete(want);
  g_ShapesLoaded = 1;
  File_Close(pak);
}
/* 0041a8c0 */
u8 *__thiscall Cockpit_AllocInstruments(u8 *c, u8 *f) {
  I32(c, 0x9c) = 0;
  if (Iff_FindChunk(f, TAG('I', 'N', 'S', 'T'), 0)) {
    I32(c, 0x9c) = I32(f, 0x90) / 0x2a;
    if (I32(c, 0x9c) > 0) PTR(c, 0xa0) = op_new((u32)I32(c, 0x9c) * 4);
  }
  return PTR(c, 0xa0);
}
/* 0041a920 */
void __thiscall Cockpit_LoadInstruments(u8 *c, u8 *f) {
  PTR(c, 0xa4) = PTR(c, 0xa0);
  for (s32 i = 0; i < I32(c, 0x9c); i++) {
    u8 *in = 0, *p;
    u8 t = File_ReadByte(f);
    u32 ta = t | (u32)i << 8;   /* the original passes the type with the loop counter's low bytes above it */
    switch (t) {
      case 1:   /* radar */
        p = op_new(0x8c);
        if (p) in = Radar_ctor(p, f, c);
        break;
      case 2: case 5: case 6:   /* gauges */
        in = op_new(0x64);
        if (!in) break;
        Instrument_ctor(in, f, c, ta);
        PTR(in, 0) = (u8 *)0x0049bc48;
        I32(in, 0x54) = I32(in, 0x24) + I32(in, 0x4c);
        I32(in, 0x58) = I32(in, 0x28) + I32(in, 0x50);
        I32(in, 0x60) = 0;
        for (int k = 0; k < 4; k++) { GLOBAL(0x004a2b18 + 4 * k, s32) = 0; }
        for (int k = 0; k < 4; k++) { GLOBAL(0x004a2b08 + 4 * k, s32) = 0; }
        break;
      case 0xa:   /* power bars */
        in = op_new(0x6c);
        if (!in) break;
        Instrument_ctor(in, f, c, ta);
        PTR(in, 0) = (u8 *)0x0049bc40;
        PowerBar_Init(in);
        break;
      case 0x11:
        g_NoInstruments = 1;
        /* fall through */
      case 0: case 7: case 8: case 0xb: case 0xc: case 0xd: case 0xe: case 0xf: case 0x10:
      case 0x13: case 0x14: case 0x15: case 0x16: case 0x18: case 0x19: case 0x1a:
        p = op_new(0x54);
        if (p) in = Instrument_ctor(p, f, c, ta);
        break;
      case 0x12:   /* comm video */
        in = op_new(0x54);
        if (!in) break;
        Instrument_ctor(in, f, c, ta);
        PTR(in, 0) = (u8 *)0x0049bc38;
        CommVideo_Init(in);
        break;
      case 0x17: {   /* a position kept per view and resolution (reads through null when the allocation failed) */
        p = op_new(0x54);
        if (p) in = Instrument_ctor(p, f, c, ta);
        u32 g = 0;
        switch (I32(c, 0x20)) {
          case 0: g = I32(c, 0) ? 0x004a2d28 : 0x004a2d30; break;
          case 2: g = I32(c, 0) ? 0x004a2d48 : 0x004a2d50; break;
          case 4: g = I32(c, 0) ? 0x004a2d38 : 0x004a2d40; break;
        }
        if (g) { GLOBAL(g, s32) = I32(in, 0x4c); GLOBAL(g + 4, s32) = I32(in, 0x50); }
        break;
      }
      default: break;
    }
    if (!in) FatalErrorF((const char *)0x004a2488, (u32)t);   /* "Cockpit instrument type %ld could not be created" */
    else *(u8 *P32 *)PTR(c, 0xa4) = in;
    if (t == 0x18) { PTR(c, 8) = in; I32(in, 0x40) = 0; }
    PTR(c, 0xa4) += 4;
  }
  SKIP(f);
}
/* 0041ac40 */
u8 *__thiscall Cockpit_AllocTexts(u8 *c, u8 *f) {
  I32(c, 0xa8) = 0;
  if (Iff_FindChunk(f, TAG('T', 'E', 'X', 'T'), 0)) {
    I32(c, 0xa8) = I32(f, 0x90) / 0x22;
    if (I32(c, 0xa8) > 0) PTR(c, 0xac) = op_new((u32)I32(c, 0xa8) * 4);
  }
  return PTR(c, 0xac);
}
/* 0041aca0 */
void __thiscall Cockpit_ReadTexts(u8 *c, u8 *f) {
  PTR(c, 0xb0) = PTR(c, 0xac);
  for (s32 i = 0; i < I32(c, 0xa8); i++) {
    u8 t = File_ReadByte(f);
    u8 *p = op_new(0x50);
    if (p) {
      PTR(p, 0) = (u8 *)0x0049bc50;
      U8(p, 0x14) = t;
      CockpitText_Read(p, f, c);
    }
    *(u8 *P32 *)PTR(c, 0xb0) = p;
    PTR(c, 0xb0) += 4;
  }
  SKIP(f);
}
/* 00419a50 */
void __thiscall Cockpit_Load(u8 *c, s32 view) {
  static const u32 forms[5] = {TAG('F', 'R', 'N', 'T'), TAG('L', 'E', 'F', 'T'), TAG('B', 'A', 'C', 'K'), TAG('R', 'G', 'H', 'T'), TAG('H', 'U', 'D', 0)};
  static const u32 errs[5] = {0x004a22c4, 0x004a2280, 0x004a2240, 0x004a2260, 0x004a2220};
  u8 f[0xa4] __attribute__((aligned(4)));
  char path[80];
  g_ShapesLoaded = 0;
  IffFile_ctor(f);
  Path_Build(path, g_PathCockpits, g_CockpitName, (const char *)0x0049fb18);   /* ".IFF" */
  File_Open(f, path, 1, 1, 0);
  if (!Iff_FindForm(f, TAG('C', 'O', 'C', 'K'), 0)) FatalErrorF((const char *)0x004a2324);
  if (!g_CockpitShapes && Iff_FindChunk(f, TAG('S', 'H', 'A', 'P'), 0)) Cockpit_LoadShapes(f);
  if (!g_CockpitDeath && Iff_FindChunk(f, TAG('D', 'E', 'T', 'H'), 0)) {
    g_CockpitDeath = Mem_Alloc((u32)I32(f, 0x90));
    File_Read(f, g_CockpitDeath, I32(f, 0x90));
    SKIP(f);
  }
  PTR(c, 4) = 0; PTR(c, 0x10) = 0; PTR(c, 0x3c) = 0; PTR(c, 0x44) = 0; PTR(c, 0x48) = 0; PTR(c, 0x4c) = 0;
  PTR(c, 0x14) = 0; I32(c, 0x38) = 0; I32(c, 0x34) = 0; U8(c, 0x18) = 0xff;
  u8 *h = op_new(4);
  if (h) { PTR(h, 0) = c; CockpitKeys_ctor(h); PTR(c, 0x1c) = h; }
  else PTR(c, 0x1c) = 0;
  for (u32 o = 0x78; o <= 0x84; o += 4) I32(c, o) = 0;
  for (u32 o = 0x50; o <= 0x64; o += 4) I32(c, o) = 0;
  for (u32 o = 0x68; o <= 0x74; o += 4) I32(c, o) = 0;
  PTR(c, 0x88) = 0; I32(c, 0x9c) = 0; PTR(c, 0xa0) = 0; PTR(c, 8) = 0; I32(c, 0xa8) = 0; PTR(c, 0xac) = 0;
  PTR(c, 0x90) = 0; PTR(c, 0x98) = 0;
  if (I32(c, 0)) { if (!Iff_FindForm(f, TAG('S', 'V', 'G', 'A'), 0)) FatalErrorF((const char *)0x004a2304); }
  else if (!Iff_FindForm(f, TAG('V', 'G', 'A', 0), 0)) FatalErrorF((const char *)0x004a22e4);
  if ((u32)view <= 4) {
    if (!Iff_FindForm(f, forms[view], 0)) FatalErrorF((const char *)errs[view]);
    if (!Iff_FindChunk(f, TAG('V', 'P', 'R', 'T'), 0)) FatalErrorF((const char *)0x004a22a0);
    for (int i = 0; i < 4; i++) I32(c, 0x24 + 4 * i) = File_ReadLong(f);
    SKIP(f);
  }
  Cockpit_LoadInfo(c, f);
  if (Iff_FindChunk(f, TAG('V', 'D', 'U', 0), 0)) {
    Cockpit_LoadSystems(c, f);
    VduCamera_AllocBuffer(g_VduCamera, I32(PTR(c, 0x10), 0x11), I32(PTR(c, 0x10), 0x15), I32(c, 0));
  }
  if (Iff_FindChunk(f, TAG('T', 'A', 'R', 'G'), 0)) {
    u8 *t = op_new(0x30);
    if (t) { PTR(t, 0) = c; CockpitTarget_Read(t, f); PTR(c, 0x88) = t; }
    else PTR(c, 0x88) = 0;
  }
  if (Iff_FindChunk(f, TAG('W', 'E', 'A', 'P'), 0)) {
    I32(c, 0x8c) = File_ReadLong(f);
    PTR(c, 0x90) = Mem_Alloc((u32)I32(c, 0x8c) << 3);
    for (s32 i = 0; i < I32(c, 0x8c); i++) File_Read(f, PTR(c, 0x90) + i * 8, 8);
    I32(c, 0x94) = File_ReadLong(f);
    PTR(c, 0x98) = Mem_Alloc((u32)I32(c, 0x94) << 3);
    for (s32 i = 0; i < I32(c, 0x94); i++) File_Read(f, PTR(c, 0x98) + i * 8, 8);
    SKIP(f);
  }
  if (Iff_FindForm(f, TAG('D', 'A', 'M', 'G'), 0)) Cockpit_LoadDamage(c, f);
  if (Cockpit_AllocTexts(c, f)) Cockpit_ReadTexts(c, f);
  if (Cockpit_AllocInstruments(c, f)) Cockpit_LoadInstruments(c, f);
  File_Close(f);
}
/* 00419a10 */
u8 *__thiscall Cockpit_ctor(u8 *c, s32 svga, s32 view) {
  I32(c, 0) = svga;
  I32(c, 0x20) = view;
  PTR(c, 0xb8) = 0;
  Cockpit_Load(c, view);
  return c;
}
/* 0041a680 (00419a40 jumps here) */
void __fastcall Cockpit_dtor(u8 *c) {
  if (g_CockpitShapes) {
    for (int i = 0; i < 0x65; i++) { op_delete(g_CockpitShapes[i]); g_CockpitShapes[i] = 0; }
    op_delete(g_CockpitShapes);
    g_CockpitShapes = 0;
  }
  Mem_Free(g_CockpitDeath);
  g_CockpitDeath = 0;
  PTR(c, 0xb0) = PTR(c, 0xac);
  for (s32 i = 0; i < I32(c, 0xa8); i++) {
    op_delete(*(u8 *P32 *)PTR(c, 0xb0));
    *(u8 *P32 *)PTR(c, 0xb0) = 0;
    PTR(c, 0xb0) += 4;
  }
  op_delete(PTR(c, 0xac));
  PTR(c, 0xa4) = PTR(c, 0xa0);
  PTR(c, 0xac) = 0;
  for (s32 i = 0; i < I32(c, 0x9c); i++) {
    u8 *in = *(u8 *P32 *)PTR(c, 0xa4);
    if (in) VT(in, 0, void(__fastcall *)(u8 *))(in);
    in = *(u8 *P32 *)PTR(c, 0xa4);
    if (in) { PTR(in, 0) = (u8 *)0x0049bc30; Instrument_Release(in); op_delete(in); }
    *(u8 *P32 *)PTR(c, 0xa4) = 0;
    PTR(c, 0xa4) += 4;
  }
  op_delete(PTR(c, 0xa0)); PTR(c, 0xa0) = 0;
  op_delete(PTR(c, 0x10)); PTR(c, 0x10) = 0;
  op_delete(PTR(c, 0x14)); PTR(c, 0x14) = 0;
  op_delete(PTR(c, 0x3c)); PTR(c, 0x3c) = 0;
  if (PTR(c, 0x1c)) op_delete(PTR(c, 0x1c));
  PTR(c, 0x1c) = 0;
  u8 *t = PTR(c, 0x88);
  if (t) { CockpitTarget_dtor(t); op_delete(t); }
  PTR(c, 0x88) = 0;
  Mem_Free(PTR(c, 0x90)); PTR(c, 0x90) = 0;
  Mem_Free(PTR(c, 0x98)); PTR(c, 0x98) = 0;
  for (int k = 0; k < 4; k++) { op_delete(PTR(c, 0x68 + 4 * k)); PTR(c, 0x68 + 4 * k) = 0; }
  if (PTR(c, 0xb8)) { Mem_Free(PTR(c, 0xb8)); PTR(c, 0xb8) = 0; }
  VduCamera_FreeBuffer(g_VduCamera);
}
/* 0041ad30 */
void __fastcall Cockpit_BindShip(u8 *c) {
  if (!PTR(c, 0x50)) {
    u8 *s = g_Player;
    PTR(c, 0x50) = s;
    PTR(c, 0x54) = PTR(PTR(s, 0x94), 0x650);
    PTR(c, 0x58) = PTR(s, 0x98); PTR(c, 0x5c) = PTR(s, 0x9c); PTR(c, 0x60) = PTR(s, 0xa0); PTR(c, 0x64) = PTR(s, 0xa4);
  }
  if (!g_ShapesLoaded) Cockpit_LoadTargetShapes();
}

static void page_beep(void) { Sound_Play(g_Sound, 0xdeaf0001, 0x8000, g_SoundVolume, 0); }
/* 0041ad90: the VDU page keys (0 cycles the left VDU; W / G / M weapons,
   P comm, S shields, D damage, C communication, Ctrl-F4 page 8) and the
   comm video's page */
void __fastcall Cockpit_HandleVduKeys(u8 *c) {
  u8 *pg = PTR(c, 0x14);
  u32 sel = 0xff;
  u8 beep = 1;
  if (I32(pg, 0x9f) && g_CommTarget == -1) {   /* the comm page lost its target */
    I32(pg, 0x9f) = 0;
    if (!I32(pg, 0x96)) { I32(c, 0x38) = 0; I32(PAGE(c, I32(PTR(c, 0x3c), 0)), 9) = 1; }
  }
  if (I32(c, 0x38) >= I32(c, 0x34)) {
    I32(c, 0x38) %= I32(c, 0x34);
    I32(PAGE(c, I32(PTR(c, 0x3c), 4 * I32(c, 0x38))), 9) = 1;
    g_VduPage = U8(PTR(c, 0x3c), 4 * I32(c, 0x38));
    if (g_VduPage == 6) g_CommTarget = 0;
  }
  if (g_VduPage != 0xff && !I32(PAGE(c, g_VduPage), 9)) { beep = 0; sel = g_VduPage; }
  switch (g_Key) {
    case 0xb:   /* 0: the next page on the left VDU */
      if (!I32(c, 0x34)) break;
      I32(PAGE(c, I32(PTR(c, 0x3c), 4 * I32(c, 0x38))), 9) = 0;
      I32(c, 0x38) = (I32(c, 0x38) + 1) % I32(c, 0x34);
      I32(PAGE(c, I32(PTR(c, 0x3c), 4 * I32(c, 0x38))), 9) = 1;
      g_VduPage = U8(PTR(c, 0x3c), 4 * I32(c, 0x38));
      if (g_VduPage == 6) g_CommTarget = 0;
      page_beep();
      break;
    case 0x11: case 0x22: case 0x32: if (!g_KeyMods) sel = 3; break;
    case 0x19: if (!g_KeyMods) { sel = 6; if (g_VduPage != 6) g_CommTarget = -1; } break;
    case 0x1f: if (!g_KeyMods) sel = 0; break;
    case 0x20: if (!g_KeyMods) { if (g_VduPage != 5) g_DamagePage = 0; sel = 5; } break;
    case 0x2e: if (!g_KeyMods) sel = 4; break;
    case 0x3e: if (g_KeyMods & 0xc) sel = 8; break;
  }
  if (g_CommVideoOn && sel != 0xff && sel != 4) {
    g_CommVideoOn = 0;
    CommVideo_Stop();
    g_CommPage = 0xff;
  } else if (g_CommVideoOn) {
    if (g_CommPage == 0xff) { sel = 4; g_CommPage = (u32)I32(PTR(c, 0x3c), 4 * I32(c, 0x38)); }
  } else if (g_CommPage != 0xff) {
    beep = 0; sel = g_CommPage; g_CommPage = 0xff;
  }
  if ((s32)sel < 0 || (s32)sel > 9) sel = 0xff;
  if (sel != 0xff && I32(PAGE(c, sel), 0xd)) {
    u32 other = I32(pg, 0x6d) ? 4 : I32(pg, 0x9f) ? 6 : 0xff;
    if (other != 0xff && other != sel) {
      u8 *q = PAGE(c, other);
      I32(q, 9) = 0;
      if (!I32(q, 0)) { I32(c, 0x38) = 0; I32(PAGE(c, I32(PTR(c, 0x3c), 0)), 9) = 1; }
    }
    u8 *p = PAGE(c, sel);
    if (!I32(p, 0))
      for (s32 i = 0; i < I32(c, 0x34); i++) {
        s32 k = I32(PTR(c, 0x3c), 4 * i);
        if (k == (s32)sel) I32(c, 0x38) = i;
        else I32(PAGE(c, k), 9) = 0;
      }
    if (!g_CommVideoOn && beep) page_beep();
    I32(p, 9) = 1;
    g_VduPage = (u8)sel;
  }
  CockpitKeys_Handle(PTR(c, 0x1c));
}
/* 0041b210 */
void __fastcall Cockpit_DrawVduFrames(u8 *c) {
  u8 *v = PTR(c, 0x10);
  for (s32 i = 0; i < I32(c, 0x40); i++, v += 0x19) Shape_Draw(g_Screen, PTR(c, 0x44), i, I32(v, 1), I32(v, 5));
}
static u8 comp(u8 *c, u8 code) { return PTR(PTR(c, 0x64), 0x18 + (code >> 4) * 4)[code & 0xf]; }
/* 0041b250: damaged VDUs: the damage frame over a broken VDU, static over a damaged page */
void __fastcall Cockpit_DrawVduDamage(u8 *c) {
  u8 *dm = PTR(c, 0x64), *p;
  if (*PTR(dm, 0x1c) >= 0x64) *PTR(dm, 0x1c) = 0x63;
  if (PTR(dm, 0x24)[1] >= 0x64) PTR(dm, 0x24)[1] = 0x63;
  if (!(p = PTR(c, 0x10))) return;
  if (PTR(c, 0x48))
    for (s32 i = 0; i < I32(c, 0x40); i++, p += 0x19)
      if (comp(c, U8(p, 0)) >= 0x28) Shape_Draw(g_Screen, PTR(c, 0x48), i, I32(p, 1), I32(p, 5));
  u8 *sc = g_Screen, adv = 0;
  s32 clip[4] = {I32(sc, 4), I32(sc, 8), I32(sc, 0xc), I32(sc, 0x10)}, nf = 1;
  if (PTR(c, 0x4c)) nf = Shape_FrameCount(PTR(c, 0x4c));
  p = PTR(c, 0x14);
  for (int k = 0; k < 9; k++, p += 0x19) {
    s32 v = 0;
    u8 show = 0;
    if (U8(p, 4) != 0xff) { v = comp(c, U8(p, 4)); if (v < 2) v = 0; }
    u8 *vd = VDU(c, I32(p, 0));
    if (!I32(p, 9) || !v) continue;
    if (v == 0x64) show = 1;
    if (I32(p, 5) <= 0) {
      if (v < 0x64) {
        I32(p, 5) = 0x200;
        s32 r = crt_rand() % (v >> 1);
        show = 1;
        I32(p, 5) = I32(p, 5) / (r + 1);
      } else I32(p, 5) = 0x19;
      adv = 1;
    }
    if (show && PTR(c, 0x4c) && I32(vd, 0x11)) {
      I32(g_Screen, 4) = I32(p, 0x11);
      I32(g_Screen, 8) = I32(p, 0x15);
      I32(g_Screen, 0xc) = I32(p, 0x11) + I32(vd, 0x11);
      I32(g_Screen, 0x10) = I32(vd, 0x15) + I32(p, 0x15);
      s32 fr = I32(p, 0) * 4 + g_StaticFrame;
      if (fr >= nf) fr -= nf;
      Shape_Draw(g_Screen, PTR(c, 0x4c), fr, 0, 0);
    }
    I32(p, 5) -= g_FrameTime;
  }
  if (adv) g_StaticFrame = (g_StaticFrame + 1) % nf;
  I32(g_Screen, 4) = clip[0]; I32(g_Screen, 8) = clip[1]; I32(g_Screen, 0xc) = clip[2]; I32(g_Screen, 0x10) = clip[3];
}
/* is the page's VDU working (or flickering on)?  0: hidden */
static u8 page_up(u8 *c, u8 pgi, u8 *vis) {
  u8 *p = PAGE(c, pgi);
  *vis = U8(p, 9);
  if (U8(p, 4) == 0xff) return 1;
  u8 v = comp(c, U8(p, 4));
  if (v == 0x64) return 0;
  if (v && I32(p, 5) <= 0) return 0;
  return 1;
}
/* 0041b4b0 */
void __fastcall Cockpit_DrawInstruments(u8 *c) {
  PTR(c, 0xa4) = PTR(c, 0xa0);
  for (s32 i = 0; i < I32(c, 0x9c); i++, PTR(c, 0xa4) += 4) {
    u8 *in = *(u8 *P32 *)PTR(c, 0xa4), vis = 1;
    if (!in) continue;
    if (U8(in, 0x20) != 0xff && !page_up(c, U8(in, 0x20), &vis)) continue;
    u8 t = U8(in, 0x18);
    if (g_NoInstruments) vis = t == 0 ? vis : (t == 0x11 || t == 0x13 || t == 0x14);
    else if (t == 0x11) {   /* the type 0x11 shape is only shown with instruments off: free it */
      vis = 0;
      Mem_Free(PTR(in, 0x14));
      PTR(*(u8 *P32 *)PTR(c, 0xa4), 0x14) = 0;
      in = *(u8 *P32 *)PTR(c, 0xa4);
      if (in) { PTR(in, 0) = (u8 *)0x0049bc30; Instrument_Release(in); op_delete(in); }
      *(u8 *P32 *)PTR(c, 0xa4) = 0;
    }
    if (vis) { in = *(u8 *P32 *)PTR(c, 0xa4); VT(in, 4, void(__fastcall *)(u8 *))(in); }
  }
}
/* 0041b620 */
void __fastcall Cockpit_DrawTexts(u8 *c) {
  PTR(c, 0xb0) = PTR(c, 0xac);
  for (s32 i = 0; i < I32(c, 0xa8); i++, PTR(c, 0xb0) += 4) {
    u8 *t = *(u8 *P32 *)PTR(c, 0xb0), vis = 1;
    if (U8(t, 0x15) != 0xff && !page_up(c, U8(t, 0x15), &vis)) continue;
    if (g_NoInstruments) vis = 0;
    if (!vis) continue;
    VT(t, 0, void(__fastcall *)(u8 *))(t);
    t = *(u8 *P32 *)PTR(c, 0xb0);
    VT(t, 4, void(__thiscall *)(u8 *, u8 *))(t, PTR(c, 0xb4));
  }
}
/* 0041b160 */
void __fastcall Cockpit_Draw(u8 *c) {
  if (g_HideCockpit) return;
  if (!PTR(c, 0x54)) Cockpit_BindShip(c);
  Hud_SetFlightModel(PTR(PTR(c, 0x50), 0x94) + 0xc);
  if (PTR(c, 0x14)) Cockpit_HandleVduKeys(c);
  if (PTR(c, 0x88)) CockpitTarget_Draw(PTR(c, 0x88));
  if (PTR(c, 4)) Shape_Draw(g_Screen, PTR(c, 4), 0, 0, 0);
  if (PTR(c, 0x44)) Cockpit_DrawVduFrames(c);
  Cockpit_DrawInstruments(c);
  Cockpit_DrawTexts(c);
  Cockpit_DrawVduDamage(c);
  if (g_ShowSpecial && PTR(c, 8)) VT(PTR(c, 8), 4, void(__fastcall *)(u8 *))(PTR(c, 8));
}

const Hook cockpit_hooks[] = {
  {0x00419a10, (void *)Cockpit_ctor, "Cockpit_ctor"},
  {0x00419a50, (void *)Cockpit_Load, "Cockpit_Load"}, {0x00419f90, (void *)Cockpit_LoadInfo, "Cockpit_LoadInfo"},
  {0x0041a020, (void *)Cockpit_LoadSystems, "Cockpit_LoadSystems"}, {0x0041a2b0, (void *)Cockpit_LoadShapes, "Cockpit_LoadShapes"},
  {0x0041a3f0, (void *)Cockpit_LoadDamage, "Cockpit_LoadDamage"}, {0x0041a530, (void *)Cockpit_LoadTargetShapes, "Cockpit_LoadTargetShapes"},
  {0x0041a680, (void *)Cockpit_dtor, "Cockpit_dtor"}, {0x0041a8c0, (void *)Cockpit_AllocInstruments, "Cockpit_AllocInstruments"},
  {0x0041a920, (void *)Cockpit_LoadInstruments, "Cockpit_LoadInstruments"}, {0x0041ac40, (void *)Cockpit_AllocTexts, "Cockpit_AllocTexts"},
  {0x0041aca0, (void *)Cockpit_ReadTexts, "Cockpit_ReadTexts"}, {0x0041ad30, (void *)Cockpit_BindShip, "Cockpit_BindShip"},
  {0x0041ad90, (void *)Cockpit_HandleVduKeys, "Cockpit_HandleVduKeys"}, {0x0041b160, (void *)Cockpit_Draw, "Cockpit_Draw"},
  {0x0041b210, (void *)Cockpit_DrawVduFrames, "Cockpit_DrawVduFrames"}, {0x0041b250, (void *)Cockpit_DrawVduDamage, "Cockpit_DrawVduDamage"},
  {0x0041b4b0, (void *)Cockpit_DrawInstruments, "Cockpit_DrawInstruments"}, {0x0041b620, (void *)Cockpit_DrawTexts, "Cockpit_DrawTexts"},
  {0}};

#include "trace.h"
#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a cockpit with fake pages / VDUs / instruments / texts, and a
   fake IFF stream (chunk lengths and values shaped by the current tag) */
static u8 g_ck_c[0xc0], g_ck_pages[0x100], g_ck_vdus[0x80], g_ck_cycle[0x40], g_ck_inst[6][0x90], g_ck_insts[0x20],
  g_ck_txt[4][0x50], g_ck_txts[0x10], g_ck_dmg[0x60], g_ck_comp[16][16], g_ck_ship[0xb0], g_ck_sinp[0x660], g_ck_scr[0x20],
  g_ck_mis[0x40], g_ck_items[0x60], g_ck_fonts[0x20], g_ck_shapes[0x200], g_ck_iff[0xa4], g_ck_heap[40][0x100], g_ck_big[2][0x200];
static void *g_ck_ivt[4], *g_ck_tvt[4];
static u8 *const g_ckmem[] = {g_ck_c, g_ck_pages, g_ck_vdus, g_ck_cycle, g_ck_inst[0], g_ck_inst[1], g_ck_inst[2], g_ck_inst[3], g_ck_inst[4],
  g_ck_inst[5], g_ck_insts, g_ck_txt[0], g_ck_txt[1], g_ck_txt[2], g_ck_txt[3], g_ck_txts, g_ck_dmg, (u8 *)g_ck_comp, g_ck_ship, g_ck_scr,
  g_ck_mis, g_ck_items, g_ck_shapes, g_ck_iff, (u8 *)g_ck_heap, (u8 *)g_ck_big};
static const u32 g_cklen[] = {0xc0, 0x100, 0x80, 0x40, 0x90, 0x90, 0x90, 0x90, 0x90, 0x90, 0x20, 0x50, 0x50, 0x50, 0x50, 0x10, 0x60, 0x100,
  0xb0, 0x20, 0x40, 0x60, 0x200, 0xa4, 40 * 0x100, 0x400};
enum { NCKM = sizeof g_cklen / sizeof g_cklen[0] };
static const u32 g_ckglob[] = {0x4a2204, 0x4a2208, 0x4a220c, 0x4a2210, 0x4a2214, 0x4a2df4, 0x4a2d28, 0x4a2d2c, 0x4a2d30, 0x4a2d34,
  0x4a2d38, 0x4a2d3c, 0x4a2d40, 0x4a2d44, 0x4a2d48, 0x4a2d4c, 0x4a2d50, 0x4a2d54, 0x4a2b08, 0x4a2b0c, 0x4a2b10, 0x4a2b14, 0x4a2b18,
  0x4a2b1c, 0x4a2b20, 0x4a2b24, 0x4b1714, 0x4b1718, 0x4b15bc, 0x4a9b80, 0x4a9b84, 0x4a3358, 0x4a3a84, 0x4ab3c0, 0x4a41ac, 0x4a95d0,
  0x4a2d98, 0x4a2d90, 0x49f97c, 0x4ab280};
enum { NCKG = sizeof g_ckglob / sizeof g_ckglob[0] };
static u32 g_ck_seen, g_ck_heapn, g_ck_bign, g_ck_fmask, g_ck_fi, g_ck_tag, g_ck_ri, g_ck_bi, g_ck_k, g_ck_rnd, g_ck_fail;
static u32 ckh(u32 k) { u32 x = g_ck_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 ckr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 cks(u32 k, s32 lo, s32 hi) { return lo + (s32)(ckh(k) % (u32)(hi - lo + 1)); }
static s32 ck_find(u32 ecx, const u32 *a) {   /* FindChunk: success from the mask; the chunk's length by tag */
  u8 *f = (u8 *)ecx;
  u32 tag = a[0], ok = g_ck_fmask >> (g_ck_fi++ & 31) & 1;
  g_ck_tag = tag; g_ck_ri = g_ck_bi = 0;   /* a missing chunk is fatal in the game: keep later reads in range */
  if (!ok) return 0;
  s32 len;
  switch (tag) {
    case TAG('S', 'H', 'A', 'P'): len = 0x60; break;
    case TAG('I', 'N', 'F', 'O'): len = 12; break;
    case TAG('V', 'D', 'U', 0): len = 0xc + 0x19 * cks(1, 1, 3); break;
    case TAG('S', 'Y', 'S', 0): len = 10 * cks(2, 0, 6); break;
    case TAG('V', 'P', 'R', 'T'): len = 16; break;
    case TAG('I', 'N', 'S', 'T'): len = 0x2a * cks(3, 0, 5) + cks(4, 0, 0x29); break;
    case TAG('T', 'E', 'X', 'T'): len = 0x22 * cks(5, 0, 4) + cks(6, 0, 0x21); break;
    default: len = cks(7, 0, 0x60); break;
  }
  g_ck_tag = tag; g_ck_ri = g_ck_bi = 0;
  I32(f, 0x90) = len; I32(f, 0x94) = cks(8, 0, 0x1000); I32(f, 0x60) = I32(f, 0x94) + 8;
  return 1;
}
static s32 ck_form(u32 ecx, const u32 *a) { return (s32)(g_ck_fmask >> (g_ck_fi++ & 31) & 1); }
static s32 ck_long(u32 ecx, const u32 *a) {
  u32 i = g_ck_ri++;
  switch (g_ck_tag) {
    case TAG('I', 'N', 'F', 'O'): return i == 0 ? cks(10 + i, -1, 100) : i == 1 ? cks(11, -1, 7) : (s32)ckh(12);
    case TAG('V', 'D', 'U', 0): return cks(13 + i, -1, 100);
    case TAG('S', 'Y', 'S', 0): return i & 1 ? cks(20 + i, 0, 1) : cks(20 + i, 0, 2);
    case TAG('W', 'E', 'A', 'P'): return cks(40 + i, 0, 6);
    default: return (s32)ckh(50 + i);
  }
}
static s32 ck_byte(u32 ecx, const u32 *a) {
  u32 i = g_ck_bi++;
  switch (g_ck_tag) {
    case TAG('S', 'Y', 'S', 0): return i & 1 ? (cks(60 + i, 0, 3) ? cks(80 + i, 0, 0x3f) : 0xff) : cks(60 + i, 0, 8);
    case TAG('I', 'N', 'S', 'T'): return cks(100 + i, 0, 0x1c);
    case TAG('T', 'E', 'X', 'T'): { u32 hi = (u32)cks(120 + i, 0, 3); return (s32)(hi << 4 | (u32)cks(140 + i, 0, hi == 3 ? 1 : 2)); }
    default: return (s32)(ckh(160 + i) & 0xff);
  }
}
static s32 ck_read(u32 ecx, const u32 *a) {
  u8 *f = (u8 *)ecx, *d = (u8 *)a[0];
  u32 n = a[1], i0 = g_ck_ri++;
  if (g_ck_tag == TAG('S', 'H', 'A', 'P') && n == 8) {
    s32 k = cks(200 + i0, 0, 9);
    s32 id = k < 5 ? cks(220 + i0, 0, 0x3b) : k < 8 ? cks(220 + i0, 0x3c, 0x60) : k < 9 ? cks(220 + i0, 0x61, 0x64) : 0x65 + cks(220 + i0, 0, 3);
    I32(d, 0) = id; I32(d, 4) = cks(240 + i0, 0, 0x30);
  } else
    for (u32 i = 0; i < n && i < 0x100; i++) d[i] = (u8)ckh(300 + i0 * 64 + i);
  g_ck_seen = g_ck_seen * 31 + n;
  I32(f, 0x60) += (s32)n;
  return (s32)n;
}
static u8 *ck_alloc(u32 n) {
  if (n > 0x100) return g_ck_big[g_ck_bign++ & 1];
  return g_ck_heap[g_ck_heapn++ % 40];
}
static s32 ck_new(u32 ecx, const u32 *a) {   /* the target and texts may fail */
  u32 n = a[0];
  if ((n == 0x30 && g_ck_tag == TAG('T', 'A', 'R', 'G') && (g_ck_fail & 2)) || (n == 0x50 && (g_ck_fail & 4))) return 0;
  return (s32)ck_alloc(n);
}
static s32 ck_memalloc(u32 ecx, const u32 *a) { return (s32)ck_alloc(a[0]); }
static s32 ck_ictor(u32 ecx, const u32 *a) {   /* an instrument: fields from the type and the stream */
  u8 *in = (u8 *)ecx;
  if (g_trace_n - 1 < TRACE_LOG) g_trace_log[g_trace_n - 1].a[2] &= 0xff;   /* stale bytes above the type in the original */
  PTR(in, 0) = (u8 *)g_ck_ivt; U8(in, 0x18) = (u8)a[2]; U8(in, 0x20) = (u8)(cks(400 + g_ck_ri, 0, 3) ? 0xff : cks(401, 0, 8));
  for (int i = 0; i < 6; i++) I32(in, 0x24 + 4 * i) = cks(410 + i + g_ck_ri, -100, 100);
  I32(in, 0x4c) = cks(420 + g_ck_ri, 0, 640); I32(in, 0x50) = cks(421 + g_ck_ri, 0, 480);
  g_ck_ri++;
  return (s32)ecx;
}
static s32 ck_ret_ecx(u32 ecx, const u32 *a) { return (s32)ecx; }
static s32 ck_sprintf(u32 ecx, const u32 *a) { if (g_trace_n - 1 < TRACE_LOG) g_trace_log[g_trace_n - 1].a[3] = 0; return 0; }   /* "last good" may be stale */
static s32 ck_fatal(u32 ecx, const u32 *a) {   /* only the instrument message has a second argument */
  if (a[0] != 0x004a2488 && g_trace_n - 1 < TRACE_LOG) g_trace_log[g_trace_n - 1].a[1] = 0;
  return 0;
}
static s32 ck_iffinit(u32 ecx, const u32 *a) { for (u32 i = 0; i < 0xa4; i++) ((u8 *)ecx)[i] = (u8)i; return (s32)ecx; }
static s32 ck_open(u32 ecx, const u32 *a) { I32(ecx, 0x88) = (g_ck_fmask >> 30 & 1) ? 0x25 : 0; return 1; }
static s32 ck_pakhdr(u32 ecx, const u32 *a) { I32(ecx, 0x88) = (g_ck_fmask >> 29 & 1) ? 0x25 : 0x24; return 0; }
static s32 ck_pakseek(u32 ecx, const u32 *a) {
  I32(ecx, 0x98) = cks(500 + a[0], 5, 8); I32(ecx, 0x9c) = cks(540 + a[0], 0, 0x40);
  return cks(580 + a[0], 0, 3) != 0;
}
static s32 ck_frames(u32 ecx, const u32 *a) { return cks(600, 1, 8); }
static s32 ck_rand(u32 ecx, const u32 *a) { g_ck_rnd = g_ck_rnd * 1103515245u + 12345u; return (s32)(g_ck_rnd >> 16 & 0x7fff); }
static u8 *ckp(void) { return g_ck_heap[ckr(0, 39)]; }
static int t_cockpit(void) {
  static TraceDef defs[] = {
    {0x491080, 1, 0, 1, 0, 0, ck_new}, {0x490810, 1, 0, 1}, {0x490820, 4, 0, 1, 0, 0, ck_sprintf}, {0x491000, 3, 0, 1},
    {0x491050, 0, 0, 1, 0, 0, ck_rand}, {0x4702b0, 2, 0, 1, 0, 0, ck_fatal}, {0x480b0b, 1, 0, 1, 0, 0, ck_memalloc}, {0x480c92, 1, 0, 1},
    {0x4834e0, 0, 1, 0, 0, 0, ck_iffinit}, {0x484230, 0, 1, 0, 0, 0, ck_iffinit}, {0x489980, 3, 1, 0}, {0x483a00, 4, 1, 0, 0, 0, ck_open},
    {0x484090, 0, 1, 0}, {0x483c50, 2, 1, 0, 0, 0, ck_read}, {0x483e70, 0, 1, 0, 0, 0, ck_long}, {0x483e30, 0, 1, 0, 0, 0, ck_byte},
    {0x4835b0, 2, 1, 0, 0, 0, ck_form}, {0x483830, 2, 1, 0, 0, 0, ck_find}, {0x483950, 0, 1, 0}, {0x4843d0, 0, 1, 0, 0, 0, ck_pakhdr},
    {0x4846c0, 1, 1, 0, 0, 0, ck_pakseek}, {0x4844f0, 2, 1, 0}, {0x446b40, 0, 1, 0}, {0x446ba0, 0, 1, 0},
    {0x45a280, 3, 1, 0}, {0x45a2d0, 0, 1, 0}, {0x45c700, 1, 1, 0}, {0x45c7b0, 0, 1, 0},
    {0x45c7c0, 0, 1, 0}, {0x4210c0, 3, 1, 0, 0, 0, ck_ictor}, {0x421100, 0, 1, 0}, {0x4034f0, 2, 1, 0, 0, 0, ck_ret_ecx},
    {0x4224d0, 0, 1, 0}, {0x422da0, 0, 1, 0}, {0x423050, 0, 0, 1}, {0x410a60, 2, 1, 0},
    {0x438f60, 4, 1, 0}, {0x431f00, 1, 0, 1}, {0x471714, 5, 0, 1}, {0x475dfe, 1, 0, 1, 0, 0, ck_frames},
    {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 0, 1, 0}, {0, 1, 1, 0},   /* 40-43: instrument vt +0 / +4, text vt +0 / +4 */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static u8 save[NCKM][40 * 0x100], mout[2][NCKM][40 * 0x100];
  static u32 gsave[NCKG], gin[NCKG], gout[2][NCKG];
  for (u32 k = 0; k < NCKG; k++) gsave[k] = GLOBAL(g_ckglob[k], u32);
  int bad = 0;
  enum { NH = sizeof cockpit_hooks / sizeof cockpit_hooks[0] - 1 };
  for (int it = 0; it < 8000; it++) {
    const Hook *hk = &cockpit_hooks[it % NH];
    u32 x = hk->addr, a = rng_next(), h[2];
    for (u32 m = 0; m < NCKM; m++) rng_fill(g_ckmem[m], g_cklen[m]);
    g_ck_ivt[0] = g_trace_thunks[40]; g_ck_ivt[1] = g_trace_thunks[41]; g_ck_tvt[0] = g_trace_thunks[42]; g_ck_tvt[1] = g_trace_thunks[43];
    u8 *c = g_ck_c;
    I32(c, 0) = ckr(0, 1); PTR(c, 4) = ckr(0, 1) ? ckp() : 0; I32(c, 0x20) = ckr(0, 5);
    PTR(c, 0x10) = ckr(0, 9) ? g_ck_vdus : 0; I32(c, 0x40) = PTR(c, 0x10) ? ckr(0, 3) : 0; PTR(c, 0x14) = g_ck_pages;
    for (int k = 0; k < 10; k++) {
      u8 *p = g_ck_pages + k * 0x19;
      I32(p, 0) = ckr(0, 2) ? 0 : ckr(1, 2); U8(p, 4) = ckr(0, 2) ? 0xff : (u8)ckr(0, 0xff);
      I32(p, 5) = ckr(-0x40, 0x40); I32(p, 9) = ckr(0, 1); I32(p, 0xd) = ckr(0, 3) != 0;
    }
    int nc = ckr(1, 4);   /* every cockpit has left-VDU pages (with none the original divides by zero) */
    I32(c, 0x34) = nc; I32(c, 0x38) = ckr(0, nc + 1); PTR(c, 0x3c) = g_ck_cycle + 8;
    for (int i = -2; i < 8; i++) I32(g_ck_cycle + 8, 4 * i) = ckr(0, 8);
    PTR(c, 0x1c) = ckp(); PTR(c, 0x44) = ckr(0, 1) ? ckp() : 0; PTR(c, 0x48) = ckr(0, 1) ? ckp() : 0; PTR(c, 0x4c) = ckr(0, 1) ? ckp() : 0;
    PTR(c, 0x50) = g_ck_ship; PTR(c, 0x54) = ckr(0, 1) ? ckp() : 0; PTR(c, 0x64) = g_ck_dmg;
    PTR(g_ck_ship, 0x94) = g_ck_sinp;
    for (int k = 0; k < 18; k++) PTR(g_ck_dmg, 0x18 + 4 * k) = g_ck_comp[k & 15];
    for (int k = 0; k < 16; k++) for (int j = 0; j < 16; j++) { s32 r = ckr(0, 6); g_ck_comp[k][j] = (u8)(r == 0 ? 0 : r == 1 ? 0x64 : r == 2 ? ckr(0, 3) : r == 3 ? ckr(0x27, 0x29) : ckr(0, 0xff)); }
    PTR(c, 0x88) = ckr(0, 1) ? ckp() : 0;
    int ni = ckr(0, 6);
    I32(c, 0x9c) = ni; PTR(c, 0xa0) = g_ck_insts;
    for (int i = 0; i < 6; i++) {
      u8 *in = g_ck_inst[i];
      static const u8 types[] = {0, 0x11, 0x13, 0x14, 5, 0x18, 1, 0x12};
      PTR(g_ck_insts, 4 * i) = ckr(0, 5) ? in : 0;
      PTR(in, 0) = (u8 *)g_ck_ivt; U8(in, 0x18) = types[ckr(0, 7)]; U8(in, 0x20) = ckr(0, 1) ? 0xff : (u8)ckr(0, 8);
    }
    PTR(c, 8) = ckr(0, 1) ? g_ck_inst[0] : 0;
    if (PTR(c, 8)) U8(g_ck_inst[0], 0x18) = 0x18;   /* +8 is the type 0x18 instrument (a freed type 0x11 one gets the base vtable) */
    int nt = ckr(0, 4);
    I32(c, 0xa8) = nt; PTR(c, 0xac) = g_ck_txts;
    for (int i = 0; i < 4; i++) { PTR(g_ck_txts, 4 * i) = g_ck_txt[i]; PTR(g_ck_txt[i], 0) = (u8 *)g_ck_tvt; U8(g_ck_txt[i], 0x15) = ckr(0, 1) ? 0xff : (u8)ckr(0, 8); }
    I32(g_ck_mis, 0x33) = ckr(0, 6); PTR(g_ck_mis, 0x37) = g_ck_items;
    for (int i = 0; i < 6; i++) I32(g_ck_items + i * 0xd, 9) = ckr(0x3c, 0x60);
    for (int i = 0; i < 8; i++) PTR(g_ck_fonts, 4 * i) = ckp();
    /* the fake IFF for direct loader calls */
    g_ck_tag = TAG('S', 'H', 'A', 'P'); I32(g_ck_iff, 0x90) = 0x60; I32(g_ck_iff, 0x94) = ckr(0, 0x100); I32(g_ck_iff, 0x60) = I32(g_ck_iff, 0x94) + 8;
    u32 tags[] = {TAG('S', 'H', 'A', 'P'), TAG('S', 'Y', 'S', 0), TAG('I', 'N', 'S', 'T'), TAG('T', 'E', 'X', 'T'), TAG('V', 'D', 'U', 0)};
    u32 tag0 = tags[ckr(0, 4)];
    if (x == 0x0041a020) { tag0 = TAG('V', 'D', 'U', 0); I32(g_ck_iff, 0x90) = 0xc + 0x19 * ckr(1, 3); }
    if (x == 0x0041a920) { tag0 = TAG('I', 'N', 'S', 'T'); I32(g_ck_iff, 0x90) = 0x2a * ni; }
    if (x == 0x0041aca0) { tag0 = TAG('T', 'E', 'X', 'T'); I32(g_ck_iff, 0x90) = 0x22 * nt; }
    if (x == 0x0041a2b0) tag0 = TAG('S', 'H', 'A', 'P');
    /* globals */
    for (u32 k = 0; k < NCKG; k++) gin[k] = rng_next();
    gin[0] = (u32)ckr(0, 1); gin[1] = ckr(0, 3) ? (u32)g_ck_shapes : 0; gin[2] = ckr(0, 1) ? (u32)ckp() : 0;
    gin[3] = ckr(0, 1) ? 0xff : (u32)ckr(0, 10); gin[4] = (u32)ckr(0, 12); gin[5] = (u32)ckr(0, 1);
    gin[26] = ckr(0, 1) ? 0xffffffffu : (u32)ckr(0, 3); gin[28] = ckr(0, 2) ? (u32)ckr(0, 8) : 0xff;
    static const s32 keys[] = {0xb, 0x11, 0x19, 0x1f, 0x20, 0x22, 0x2e, 0x32, 0x3e, 0, 0x30};
    gin[29] = (u32)keys[ckr(0, 10)]; gin[30] = ckr(0, 1) ? 0 : (u32)ckr(0, 15); gin[31] = (u32)(ckr(0, 2) == 0);
    gin[33] = (u32)g_ck_ship; gin[34] = (u32)g_ck_mis; gin[35] = (u32)g_ck_fonts; gin[36] = (u32)(ckr(0, 5) == 0); gin[37] = (u32)ckr(0, 1);
    gin[38] = (u32)g_ck_scr; gin[39] = (u32)ckr(1, 0x40);
    if (x != 0x00419a10 && x != 0x00419a50 && x != 0x0041a2b0 && x != 0x0041a680) gin[1] = (u32)g_ck_shapes;   /* the target shapes need the table */
    u32 fmask = rng_next() | rng_next(), seed = rng_next(), fail = rng_next() & rng_next() & 7;
    if (!gin[1]) fmask |= 3;   /* no shape table yet: the cockpit's SHAP chunk must be there (the original reads through null) */
    for (u32 mm = 0; mm < NCKM; mm++) for (u32 i = 0; i < g_cklen[mm]; i++) save[mm][i] = g_ckmem[mm][i];
    for (int s = 0; s < 2; s++) {
      for (u32 mm = 0; mm < NCKM; mm++) for (u32 i = 0; i < g_cklen[mm]; i++) g_ckmem[mm][i] = save[mm][i];
      for (u32 k = 0; k < NCKG; k++) GLOBAL(g_ckglob[k], u32) = gin[k];
      g_ck_seen = 0; g_ck_heapn = 0; g_ck_bign = 0; g_ck_fmask = fmask; g_ck_fi = 0; g_ck_tag = tag0; g_ck_ri = g_ck_bi = 0;
      g_ck_k = seed; g_ck_rnd = seed; g_ck_fail = fail;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x00419a10: ((u8 *(__thiscall *)(u8 *, s32, s32))fn)(c, (s32)(a & 1), (s32)(a >> 1) % 6); break;
        case 0x00419a50: ((void(__thiscall *)(u8 *, s32))fn)(c, (s32)(a % 6)); break;
        case 0x00419f90: case 0x0041a020: case 0x0041a3f0: case 0x0041a920: case 0x0041aca0:
          ((void(__thiscall *)(u8 *, u8 *))fn)(c, g_ck_iff); break;
        case 0x0041a8c0: case 0x0041ac40: g_ck_seen ^= (u32)((u8 *(__thiscall *)(u8 *, u8 *))fn)(c, g_ck_iff); break;
        case 0x0041a2b0: ((void(__cdecl *)(u8 *))fn)(g_ck_iff); break;
        case 0x0041a530: ((void(__cdecl *)(void))fn)(); break;
        default: ((void(__fastcall *)(u8 *))fn)(c); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_ck_seen;
      for (u32 k = 0; k < NCKG; k++) gout[s][k] = GLOBAL(g_ckglob[k], u32);
      for (u32 mm = 0; mm < NCKM; mm++) for (u32 i = 0; i < g_cklen[mm]; i++) mout[s][mm][i] = g_ckmem[mm][i];
    }
    int d = h[0] != h[1], gd = 0, md = 0;
    for (u32 k = 0; k < NCKG; k++) if (gout[0][k] != gout[1][k]) gd = (int)k + 1;
    for (u32 mm = 0; mm < NCKM && !md; mm++) for (u32 i = 0; i < g_cklen[mm]; i++) if (mout[0][mm][i] != mout[1][mm][i]) { md = (int)(mm << 16 | i) + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x globals %d mem %x\n", hk->name, it, h[0], h[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  for (u32 k = 0; k < NCKG; k++) GLOBAL(g_ckglob[k], u32) = gsave[k];
  return bad;
}
const Test cockpit_tests[] = {{"cockpit", t_cockpit}, {0}};
#else
const Test cockpit_tests[] = {{0}};
#endif
