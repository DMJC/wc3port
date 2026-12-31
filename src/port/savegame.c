/* Savegames and the game data they carry: the save index (WSG_NDX.WSG,
   one 21-byte description per slot), SaveGame_Save / SaveGame_Load of a
   numbered slot file (0000000N.WSG: SAVE form with INFO, STAT, OPTS, FLAG,
   REGS, PILT, KILL, ACE_, PLYR, MISN, HARD and CRED chunks), the
   find-file helper used to rebuild the index, and the loadout ship and
   armory tables (LOADOUT.IFF). Ported from the assembly (WC3W.EXE
   0x406c30-0x4077d2, 0x408830-0x409c35). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))

#define STATE GLOBAL(0x004a3580, s32)
#define SCENE_NO GLOBAL(0x004a3584, s32)
#define MISSION_NO GLOBAL(0x004a3588, s32)
#define NEXT_STATE GLOBAL(0x004a3590, s32)
#define HALT GLOBAL(0x004a3594, s32)
#define FLAGS ((u8 *)0x004aba08)
#define REGS ((u8 *)0x004ab840)
#define SHIP_COUNT GLOBAL(0x004a9ae0, s32)
#define SHIPS GLOBAL(0x004a9ae4, u8 *P32)
#define ARMORY_COUNT GLOBAL(0x004a9adc, s32)
#define ARMORY GLOBAL(0x004a9b30, u8 *P32)
#define LO_SHIP GLOBAL(0x004b1870, s32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define GAME_ID GLOBAL(0x0049f72c, s32)
#define MISSIONS ((u8 *)0x004a9ad0)
#define SOUNDS ((u8 *)0x004a9580)
#define SCENE ((u8 *)0x004b0608)
#define SRC ((const char *)0x004a0054)
#define SRC_GD ((const char *)0x0049faec)
#define S_ZEROS ((const char *)0x004a0000)    /* "00000000" */
#define S_NDX ((const char *)0x004a000c)      /* "WSG_NDX" */
#define S_WSG ((const char *)0x004a0014)      /* ".WSG" */
#define END 0xface7fffu
#define OP(n) (0xface0000u + (n))

#define T_SAVE 0x45564153u
#define T_INFO 0x4f464e49u
#define T_STAT 0x54415453u
#define T_OPTS 0x5354504fu
#define T_FLAG 0x47414c46u
#define T_REGS 0x53474552u
#define T_PILT 0x544c4950u
#define T_KILL 0x4c4c494bu
#define T_ACE 0x5f454341u
#define T_PLYR 0x52594c50u
#define T_MISN 0x4e53494du
#define T_HARD 0x44524148u
#define T_CRED 0x44455243u
#define T_NUM 0x5f4d554eu
#define T_TAGS 0x53474154u
#define T_MAIN 0x4e49414du
#define T_SUBS 0x53425553u
#define T_OBJT 0x544a424fu
#define T_DECY 0x59434544u
#define T_MASK 0x4b53414du
#define T_MAX 0x5f58414du
#define T_CORD 0x44524f43u
#define T_LOAD 0x44414f4cu
#define T_WING 0x474e4957u
#define T_ARMY 0x594d5241u

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define IffFile_WriteFormStart ORIG(0x00486100, void(__thiscall *)(u8 *, u32))
#define IffFile_WriteFormEnd ORIG(0x004861e0, void(__fastcall *)(u8 *))
#define IffFile_WriteChunkStart ORIG(0x004860c0, void(__thiscall *)(u8 *, u32))
#define IffFile_WriteChunkEnd ORIG(0x00486190, void(__fastcall *)(u8 *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_ReadString ORIG(0x004839a0, void(__thiscall *)(u8 *, char *))
#define File_WriteLong ORIG(0x00484010, void(__thiscall *)(u8 *, u32))
#define File_Write ORIG(0x00483e90, void(__thiscall *)(u8 *, const void *, u32))
#define File_ReadMemBlock ORIG(0x004860a0, void(__thiscall *)(u8 *, u8 *, s32))
#define File_OpenMemBlock ORIG(0x00486020, s32(__thiscall *)(u8 *, const char *, u8 *))
#define File_Exists ORIG(0x00485190, s32(__cdecl *)(const char *))
#define Disk_GetFreeSpace ORIG(0x00485320, u32(__cdecl *)(s32))
#define MemBlock_ctor ORIG(0x00484760, u8 *(__fastcall *)(u8 *))
#define MemBlock_dtor ORIG(0x00484780, void(__fastcall *)(u8 *))
#define MemBlock_Alloc ORIG(0x004847c0, s32(__thiscall *)(u8 *, u32))
#define MemBlock_Lock ORIG(0x00484830, void(__thiscall *)(u8 *, s32))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define crt_itoa ORIG(0x0049a990, char *(__cdecl *)(s32, char *, s32))
#define crt_atoi ORIG(0x00490b10, s32(__cdecl *)(const char *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, char *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Pilots_GetStatusArray ORIG(0x004079e0, u8 *(__cdecl *)(void))
#define Pilots_GetKillsArray ORIG(0x00407bd0, u8 *(__cdecl *)(void))
#define Pilots_GetAceKillsArray ORIG(0x00407be0, u8 *(__cdecl *)(void))
#define Player_GetKills ORIG(0x00407c40, u32(__cdecl *)(void))
#define Player_GetAceKills ORIG(0x00407c50, u32(__cdecl *)(void))
#define Player_SetKills ORIG(0x00407bf0, void(__cdecl *)(s32, s32))
#define Player_GetCallsign ORIG(0x00407cd0, char *(__cdecl *)(void))
#define GameShips_Get ORIG(0x00407d20, u8 *(__cdecl *)(s32))
#define Missions_Size ORIG(0x0046c8f0, s32(__fastcall *)(u8 *))
#define Missions_Data ORIG(0x0046c900, u8 *(__fastcall *)(u8 *))
#define Music_SetVolume ORIG(0x00439370, void(__thiscall *)(u8 *, s32))
#define Video_BuildGammaTable ORIG(0x0041db50, void(__cdecl *)(s32))
#define Palette_ApplyFull ORIG(0x0046c6e0, void(__fastcall *)(u8 *))
#define Gameflow_RunInline ORIG(0x00436480, void(__cdecl *)(u32, ...))
#define Int_ToTag4 ORIG(0x00436720, u32(__cdecl *)(s32))
#define LoadoutShip_ctor ORIG(0x00460a00, void(__fastcall *)(u8 *))
#define LoadoutShip_dtor ORIG(0x00460a20, void(__fastcall *)(u8 *))
#define LoadoutShip_Init ORIG(0x00460a30, void(__thiscall *)(u8 *, s32, s32, s32))
#define LoadoutShip_SetName ORIG(0x00460b50, void(__thiscall *)(u8 *, char *))
#define LoadoutShip_SetSubLine ORIG(0x00460b90, void(__thiscall *)(u8 *, s32, char *))
#define LoadoutShip_SetObject ORIG(0x00460be0, void(__thiscall *)(u8 *, char *))
#define ArmoryItem_ctor ORIG(0x00460c50, void(__fastcall *)(u8 *))
#define ArmoryItem_dtor ORIG(0x00460c70, void(__fastcall *)(u8 *))
#define ArmoryItem_Init ORIG(0x00460c80, void(__thiscall *)(u8 *, s32, s32))
#define ArmoryItem_SetName ORIG(0x00460d30, void(__thiscall *)(u8 *, char *))
#define ArmoryItem_SetSubLine ORIG(0x00460d70, void(__thiscall *)(u8 *, s32, char *))
#define ArmoryItem_SetObject ORIG(0x00460dc0, void(__thiscall *)(u8 *, char *))
#define k_FindFirstFileA NAT(*(s32(__stdcall *P32 *)(const char *, void *))0x004b5350)
#define k_FindNextFileA NAT(*(s32(__stdcall *P32 *)(s32, void *))0x004b5330)
#define k_FindClose NAT(*(s32(__stdcall *P32 *)(s32))0x004b5354)
/* the hooks, called through their original addresses */
#define X_FindClose ORIG(0x00409840, void(__fastcall *)(u8 *))
#define X_FindFirst ORIG(0x00409860, s32(__thiscall *)(u8 *, const char *))
#define X_FindNext ORIG(0x00409890, s32(__fastcall *)(u8 *))
#define X_RebuildIndex ORIG(0x004098a0, s32(__cdecl *)(void))
#define X_LoadShips ORIG(0x00406f10, void(__cdecl *)(u8 *))
#define X_LoadArmory ORIG(0x004074a0, void(__cdecl *)(u8 *))

/* the file past the current chunk */
static void skip_chunk(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }

/* ---- the find-file helper: a handle (-1: none) and a WIN32_FIND_DATAA at +4 */
/* 00409840 */
void __fastcall FindFile_Close(u8 *ff) {
  if (I32(ff, 0) != -1) { k_FindClose(I32(ff, 0)); I32(ff, 0) = -1; }
}
/* 00409860 */
s32 __thiscall FindFile_First(u8 *ff, const char *pattern) {
  X_FindClose(ff);
  s32 h = k_FindFirstFileA(pattern, ff + 4);
  I32(ff, 0) = h;
  return h != -1;
}
/* 00409890 */
s32 __fastcall FindFile_Next(u8 *ff) { return k_FindNextFileA(I32(ff, 0), ff + 4); }

/* the slot's description in the language */
static void describe(char *out, s32 slot) {
  if (LANGUAGE == 0) crt_sprintf(out, (const char *)0x0049ff60, slot);
  else if (LANGUAGE == 2) crt_sprintf(out, (const char *)0x0049ff50, slot);
  else if (LANGUAGE == 1) crt_sprintf(out, (const char *)0x0049ff44, slot);
}
static u32 cstrlen(const char *s) { u32 n = 0; while (s[n]) n++; return n; }

/* 004098a0: the index made anew, 101 empty slots, then a description for
   each save file found (its short name's number); 0 when the disk is full */
s32 __cdecl SaveIndex_Rebuild(void) {
  u8 F[0x2c4];
  char *desc = (char *)F + 0x10, *empty = (char *)F + 0xc8, *p_ndx = (char *)F + 0x224, *p_all = (char *)F + 0x274;
  u8 *iff = F + 0x24, *ff = F + 0xe0;
  char *alt = (char *)F + 0x214;   /* WIN32_FIND_DATAA.cAlternateFileName */
  s32 found = 0;
  IffFile_ctor(iff);
  I32(ff, 0) = -1;
  Path_Build(p_ndx, 0, S_NDX, S_WSG);
  empty[0] = 0;
  Path_Build(p_all, 0, (const char *)0x004a0510, S_WSG);
  if (X_FindFirst(ff, p_all)) found = 1;
  if (Disk_GetFreeSpace(0) < 0x1388) {
    X_FindClose(ff);
    File_dtor(iff);
    return 0;
  }
  File_Open(iff, p_ndx, 0, 1, 0);
  IffFile_WriteFormStart(iff, T_SAVE);
  IffFile_WriteChunkStart(iff, T_INFO);
  File_WriteLong(iff, 6);
  IffFile_WriteChunkEnd(iff);
  for (u32 i = 0; i < 0x65; i++) {
    IffFile_WriteChunkStart(iff, i);
    File_Write(iff, empty, 0x15);
    IffFile_WriteChunkEnd(iff);
  }
  IffFile_WriteFormEnd(iff);
  File_Close(iff);
  if (found) {
    File_Open(iff, p_ndx, 3, 1, 0);
    if (!IffFile_FindForm(iff, T_SAVE, 0)) { File_Close(iff); FatalError((const char *)0x0049ff70, SRC, 0x3df); }
    X_FindFirst(ff, p_all);
    s32 line = 0x404;
    do {
      if (alt[0] != 'W') {   /* (not the index itself) */
        alt[8] = 0;
        s32 slot = crt_atoi(alt);
        if (IffFile_FindChunk(iff, (u32)slot, 0)) {
          describe(desc, slot);
          File_Write(iff, desc, cstrlen(desc) + 1);
          skip_chunk(iff);
        } else {
          File_Close(iff);
          FatalError((const char *)0x0049ff0c, slot, SRC, line);
        }
      }
      line = 0x42f;
    } while (X_FindNext(ff));
    IffFile_ExitForm(iff);
  }
  X_FindClose(ff);
  File_dtor(iff);
  return 1;
}

/* (int)log10(n) + 1, as the original's x87 code and _ftol */
static s32 digits(s32 n) {
  s32 r;
#if defined(__x86_64__)   /* (the same x87 operations; fisttp truncates as _ftol) */
  s64 q;
  __asm__ volatile("fldlg2\n\tfildl %1\n\tfyl2x\n\tfisttpll %0" : "=m"(q) : "m"(n) : "memory");
  r = (s32)q;
#else
  __asm__ volatile("fldlg2\n\tfildl %1\n\tfyl2x\n\tcalll *%2" : "=a"(r) : "m"(n), "r"(0x00491110) : "edx", "memory", "cc");
#endif
  return r + 1;
}
/* "0000000N": the slot's file name, the number right-aligned */
static void slot_name(char *name, s32 slot) {
  const char *z = S_ZEROS;
  u32 i = 0;
  do name[i] = z[i]; while (z[i++]);
  s32 d = 1;
  if (slot) d = digits(slot);
  crt_itoa(slot, name + 8 - d, 10);
}

/* 00408830: the game saved to a slot (0x66: the current mission's); 0 when
   the slot file is new and the disk is full. desc: the index text (0: the
   default "SAVE GAME n.") */
s32 __cdecl SaveGame_Save(s32 slot, char *desc) {
  u8 F[0x20c];
  u8 *w = F + 0x10, *ndx = F + 0xc8;
  char *name = (char *)F + 0xb4, *p_slot = (char *)F + 0x16c, *p_ndx = (char *)F + 0x1bc;
  IffFile_ctor(w);
  IffFile_ctor(ndx);
  if (slot < 0 || slot > 0x66) FatalError((const char *)0x004a001c, SRC, 0x76);
  Path_Build(p_ndx, 0, S_NDX, S_WSG);
  if (!File_Exists(p_ndx)) X_RebuildIndex();
  slot_name(name, slot);
  Path_Build(p_slot, 0, name, S_WSG);
  if (!File_Exists(p_slot) && Disk_GetFreeSpace(0) < 0xbb8) {
    File_dtor(ndx);
    File_dtor(w);
    return 0;
  }
  File_Open(w, p_slot, 0, 1, 0);
  IffFile_WriteFormStart(w, T_SAVE);
  IffFile_WriteChunkStart(w, T_INFO);
  File_WriteLong(w, 6);
  File_WriteLong(w, (u32)GAME_ID);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_STAT);
  File_WriteLong(w, (u32)STATE);
  File_WriteLong(w, (u32)SCENE_NO);
  File_WriteLong(w, (u32)MISSION_NO);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_OPTS);
  File_WriteLong(w, GLOBAL(0x0049f280, u32));
  File_WriteLong(w, GLOBAL(0x0049f278, u32));
  File_WriteLong(w, GLOBAL(0x004a3a94, u8));
  File_WriteLong(w, GLOBAL(0x0049f27c, u32));
  File_WriteLong(w, 0);
  File_WriteLong(w, 0);
  u32 gamma = GLOBAL(0x0049f744, u32);
  File_WriteLong(w, gamma >= 0x64 ? 1 : gamma <= 0x41 ? 2 : 0);
  File_WriteLong(w, GLOBAL(0x004ab860, u32));
  File_WriteLong(w, GLOBAL(0x004ab8d0, u32));
  File_WriteLong(w, GLOBAL(0x004a0fdc, u32));
  File_WriteLong(w, (u32)LANGUAGE);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_FLAG);
  File_Write(w, FLAGS, 0x400);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_REGS);
  File_Write(w, REGS, 0x180);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_PILT);
  File_Write(w, Pilots_GetStatusArray(), 0x30);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_KILL);
  File_Write(w, Pilots_GetKillsArray(), 0x30);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_ACE);
  File_Write(w, Pilots_GetAceKillsArray(), 0x30);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_PLYR);
  File_WriteLong(w, Player_GetKills());
  File_WriteLong(w, Player_GetAceKills());
  File_Write(w, Player_GetCallsign(), 0xf);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_MISN);
  {
    u32 n = (u32)Missions_Size(MISSIONS);
    File_Write(w, Missions_Data(MISSIONS), n);
  }
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_HARD);
  for (s32 i = 0; i < SHIP_COUNT; i++) {
    u8 *s = GameShips_Get(i);
    File_Write(w, *(u8 *P32 *)(s + 8), (u32)I32(s, 4) << 5);
    File_WriteLong(w, (u32)I32(s, 0));
  }
  File_WriteLong(w, (u32)LO_SHIP);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteChunkStart(w, T_CRED);
  File_Write(w, (const void *)0x0049fff4, 0xb);
  File_Write(w, (const void *)0x0049ffe8, 0xb);
  File_Write(w, (const void *)0x0049ffdc, 0xc);
  File_Write(w, (const void *)0x0049ffcc, 0xd);
  File_Write(w, (const void *)0x0049ffbc, 0xf);
  File_Write(w, (const void *)0x0049ffb0, 0xc);
  File_Write(w, (const void *)0x0049ff9c, 0x11);
  IffFile_WriteChunkEnd(w);
  IffFile_WriteFormEnd(w);
  File_Close(w);
  if (slot <= 0x65) {   /* the index's description */
    File_Open(ndx, p_ndx, 3, 1, 0);
    if (!IffFile_FindForm(ndx, T_SAVE, 0)) { File_Close(ndx); FatalError((const char *)0x0049ff70, SRC, 0x13e); }
    if (IffFile_FindChunk(ndx, (u32)slot, 0)) {
      char *d = desc;
      if (!d) { describe(name, slot); d = name; }
      u32 n = cstrlen(d) + 1;
      if ((s32)n > 0x15) { d[0x14] = 0; n = 0x15; }
      File_Write(ndx, d, n);
      skip_chunk(ndx);
    } else {
      File_Close(ndx);
      FatalError((const char *)0x0049ff0c, slot, SRC, 0x167);
    }
    IffFile_ExitForm(ndx);
  }
  File_dtor(ndx);
  File_dtor(w);
  return 1;
}

/* a fixed-size chunk read into place */
static void read_block(u8 *f, u32 tag, s32 size, void *(*where)(void), const char *e_size, s32 l_size, const char *e_miss, s32 l_miss) {
  if (IffFile_FindChunk(f, tag, 0)) {
    if (I32(f, 0x90) == size) {
      void *p = where();
      I32(f, 0x60) = I32(f, 0x94) + 8;
      File_Read(f, p, I32(f, 0x90));
      skip_chunk(f);
    } else FatalError(e_size, SRC, l_size);
  } else {
    File_Close(f);
    FatalError(e_miss, SRC, l_miss);
  }
}
static void *at_flags(void) { return FLAGS; }
static void *at_regs(void) { return REGS; }
static void *at_pilots(void) { return Pilots_GetStatusArray(); }
static void *at_kills(void) { return Pilots_GetKillsArray(); }
static void *at_aces(void) { return Pilots_GetAceKillsArray(); }

/* 00408e70: a slot loaded (1), the room loop sent to the saved scene; a
   missing slot file is marked empty in the index (0) */
s32 __cdecl SaveGame_Load(s32 slot) {
  u8 F[0x1f4];
  u8 *r = F + 0xc, *ndx = F + 0xb0;
  char *name = (char *)F + 0xb0, *p_ndx = (char *)F + 0x154, *p_slot = (char *)F + 0x1a4;   /* (the name and the index file share their space) */
  IffFile_ctor(r);
  if (slot < 0 || slot > 0x66) FatalError((const char *)0x004a001c, SRC, 0x182);
  slot_name(name, slot);
  Path_Build(p_slot, 0, name, S_WSG);
  if (!File_Exists(p_slot)) {
    IffFile_ctor(ndx);
    Path_Build(p_ndx, 0, S_NDX, S_WSG);
    File_Open(ndx, p_ndx, 3, 1, 0);
    if (!IffFile_FindForm(ndx, T_SAVE, 0)) { File_Close(ndx); FatalError((const char *)0x0049ff70, SRC, 0x1b2); }
    if (IffFile_FindChunk(ndx, (u32)slot, 0)) {
      File_Write(ndx, (const void *)0x004a050c, 1);
      skip_chunk(ndx);
    } else {
      File_Close(ndx);
      FatalError((const char *)0x0049ff0c, slot, SRC, 0x1c0);
    }
    File_dtor(ndx);
    File_dtor(r);
    return 0;
  }
  File_Open(r, p_slot, 1, 1, 0);
  if (!IffFile_FindForm(r, T_SAVE, 0)) { File_Close(r); FatalError((const char *)0x0049ff70, SRC, 0x1ce); }
  s32 ver, id;
  if (IffFile_FindChunk(r, T_INFO, 0)) {
    ver = File_ReadLong(r);
    id = File_ReadLong(r);
    skip_chunk(r);
  } else {
    File_Close(r);
    FatalError((const char *)0x004a04d8, SRC, 0x1d9);
    ver = id = I32(name, 0);   /* (the original's registers hold the name's first word here) */
  }
  if (ver != 6) FatalError((const char *)0x004a0494, SRC, 0x1de);
  if (IffFile_FindChunk(r, T_STAT, 0)) {
    STATE = File_ReadLong(r);
    SCENE_NO = File_ReadLong(r);
    MISSION_NO = File_ReadLong(r);
    skip_chunk(r);
  } else {
    File_Close(r);
    FatalError((const char *)0x004a0464, SRC, 0x1ea);
  }
  if (IffFile_FindChunk(r, T_OPTS, 0)) {
    s32 mute = File_ReadLong(r);
    if (mute == 1 && GLOBAL(0x0049f280, s32) == 0) Gameflow_RunInline(OP(0x34), 0xffffffffu, END);
    else if (mute == 0 && GLOBAL(0x0049f280, s32) != 0) Gameflow_RunInline(OP(0x35), 0xffffffffu, END);
    GLOBAL(0x0049f280, s32) = mute;
    s32 vol = File_ReadLong(r);
    s32 same = vol == GLOBAL(0x0049f278, s32);
    GLOBAL(0x0049f278, s32) = vol;
    if (!same) Gameflow_RunInline(OP(0x36), 0xffffffffu, 0, END);
    GLOBAL(0x004a3a94, u8) = (u8)File_ReadLong(r);
    s32 mv = File_ReadLong(r);
    GLOBAL(0x0049f27c, s32) = mv;
    GLOBAL(0x004ab7b0, s32) = mv;
    Music_SetVolume(SOUNDS, mv);
    File_ReadLong(r);
    File_ReadLong(r);
    s32 g = File_ReadLong(r);
    GLOBAL(0x0049f744, s32) = g == 1 ? 0x64 : g == 2 ? 0x41 : 0x50;
    Video_BuildGammaTable(GLOBAL(0x0049f744, s32));
    Palette_ApplyFull(SCENE);
    GLOBAL(0x004ab860, s32) = File_ReadLong(r);
    GLOBAL(0x004ab8d0, s32) = File_ReadLong(r);
    GLOBAL(0x004a0fdc, s32) = File_ReadLong(r);
    LANGUAGE = File_ReadLong(r);
    skip_chunk(r);
  } else {
    File_Close(r);
    FatalError((const char *)0x004a042c, SRC, 0x242);
  }
  read_block(r, T_FLAG, 0x400, at_flags, (const char *)0x004a03e0, 0x24e, (const char *)0x004a03b0, 0x253);
  read_block(r, T_REGS, 0x180, at_regs, (const char *)0x004a0360, 0x260, (const char *)0x004a0330, 0x265);
  read_block(r, T_PILT, 0x30, at_pilots, (const char *)0x004a02dc, 0x272, (const char *)0x004a02a4, 0x277);
  read_block(r, T_KILL, 0x30, at_kills, (const char *)0x004a0250, 0x284, (const char *)0x004a0224, 0x289);
  read_block(r, T_ACE, 0x30, at_aces, (const char *)0x004a01d4, 0x296, (const char *)0x004a01ac, 0x29b);
  if (IffFile_FindChunk(r, T_PLYR, 0)) {
    if (I32(r, 0x90) == 0x17) {
      s32 k = File_ReadLong(r);
      s32 a = File_ReadLong(r);
      Player_SetKills(k, a);
      File_ReadString(r, Player_GetCallsign());
      skip_chunk(r);
    } else FatalError((const char *)0x004a015c, SRC, 0x2ab);
  } else {
    File_Close(r);
    FatalError((const char *)0x004a0134, SRC, 0x2b0);
  }
  if (IffFile_FindChunk(r, T_MISN, 0)) {
    if (Missions_Size(MISSIONS) == I32(r, 0x90)) {
      u8 *p = Missions_Data(MISSIONS);
      I32(r, 0x60) = I32(r, 0x94) + 8;
      File_Read(r, p, I32(r, 0x90));
      skip_chunk(r);
    } else FatalError((const char *)0x004a00e0, SRC, 0x2cf);
  } else {
    File_Close(r);
    FatalError((const char *)0x004a00a8, SRC, 0x2d4);
  }
  if (IffFile_FindChunk(r, T_HARD, 0)) {
    for (s32 i = 0; i < SHIP_COUNT; i++) {
      u8 *s = GameShips_Get(i);
      File_Read(r, *(u8 *P32 *)(s + 8), I32(s, 4) << 5);
      I32(s, 0) = File_ReadLong(r);
    }
    LO_SHIP = File_ReadLong(r);
    skip_chunk(r);
  } else {
    File_Close(r);
    FatalError((const char *)0x004a0078, SRC, 0x312);
  }
  IffFile_ExitForm(r);
  if (id == GAME_ID) {   /* the same game: straight back into its scene */
    I32(REGS, 0x28) = 1;
    STATE = 4;
    NEXT_STATE = 4;
    HALT = 1;
  } else {
    I32(REGS, 0x54) = id;
    I32(REGS, 0x28) = 1;
    I32(REGS, 0xc) = 0xe;
    NEXT_STATE = 4;
    I32(REGS, 0x50) = SCENE_NO;
  }
  for (int i = 0; i < 0x14; i++) ((s32 *)0x004a1170)[i] = -1;
  File_dtor(r);
  return 1;
}

/* ---- the loadout tables */
/* 00406f10: the WING form: per ship TAGS (name length, sub lines), the
   hardpoint count, name, sub lines, object, decoy count and hardpoints */
void __cdecl GameData_LoadShips(u8 *f) {
  s32 len = 0, nsub = 0, nhp = 0;   /* (kept from the ship before when a chunk is missing, as the original) */
  char objt[12];
  if (IffFile_FindChunk(f, T_NUM, 0)) { SHIP_COUNT = File_ReadLong(f); skip_chunk(f); }
  else { File_Close(f); FatalError((const char *)0x0049fd40, SRC_GD, 0xd2); }
  s32 n = SHIP_COUNT;
  u8 *a = op_new((u32)(n * 0x2c + 4));
  if (a) {
    *(s32 *)a = n;
    for (s32 k = 0; k < n; k++) LoadoutShip_ctor(a + 4 + k * 0x2c);
    SHIPS = a + 4;
  } else SHIPS = 0;
  for (s32 i = 0, o = 0; i < SHIP_COUNT; i++, o += 0x2c) {
    if (!IffFile_FindForm(f, Int_ToTag4(i), 0)) {
      File_Close(f);
      FatalError((const char *)0x0049fb20, i, SRC_GD, 0x17d);
      continue;
    }
    if (IffFile_FindChunk(f, T_TAGS, 0)) { len = File_ReadLong(f); nsub = File_ReadLong(f); skip_chunk(f); }
    else { File_Close(f); FatalError((const char *)0x0049fd0c, SRC_GD, 0xea); }
    if (!IffFile_FindForm(f, T_HARD, 0)) { File_Close(f); FatalError((const char *)0x0049fcd8, SRC_GD, 0xf0); }
    if (IffFile_FindChunk(f, T_NUM, 0)) { nhp = File_ReadLong(f); skip_chunk(f); }
    else { File_Close(f); FatalError((const char *)0x0049fc9c, SRC_GD, 0xfa); }
    IffFile_ExitForm(f);
    LoadoutShip_Init(SHIPS + o, nhp, len, nsub);
    if (len > 0) {
      char *buf = Mem_Alloc((u32)len + 1);
      if (IffFile_FindChunk(f, T_MAIN, 0)) { File_ReadString(f, buf); skip_chunk(f); }
      else { File_Close(f); FatalError((const char *)0x0049fc64, SRC_GD, 0x112); }
      LoadoutShip_SetName(SHIPS + o, buf);
      if (!IffFile_FindChunk(f, T_SUBS, 0)) { File_Close(f); FatalError((const char *)0x0049fc28, SRC_GD, 0x11b); }
      for (s32 k = 0; k < nsub && I32(f, 0x90) + I32(f, 0x94) + 8 > I32(f, 0x60); k++) {
        File_ReadString(f, buf);
        LoadoutShip_SetSubLine(SHIPS + o, k, buf);
      }
      skip_chunk(f);
      Mem_Free(buf);
    }
    if (IffFile_FindChunk(f, T_OBJT, 0)) {
      File_ReadString(f, objt);
      skip_chunk(f);
      LoadoutShip_SetObject(SHIPS + o, objt);
    }
    if (IffFile_FindChunk(f, T_DECY, 0)) {
      s32 v = File_ReadLong(f);
      I32(SHIPS + o, 0xc) = v;
      skip_chunk(f);
    }
    IffFile_FindForm(f, T_HARD, 0);
    for (s32 j = 0, q = 0; j < nhp; j++, q += 0x20) {
      if (IffFile_FindForm(f, Int_ToTag4(j), 0)) {
        if (IffFile_FindChunk(f, T_STAT, 0)) {
          s32 v = File_ReadLong(f);
          I32(*(u8 *P32 *)(SHIPS + o + 8) + q, 0x1c) = v;
          skip_chunk(f);
        } else { File_Close(f); FatalError((const char *)0x0049fbec, SRC_GD, 0x14d); }
        if (IffFile_FindChunk(f, T_MASK, 0)) {
          s32 v = File_ReadLong(f);
          I32(*(u8 *P32 *)(SHIPS + o + 8) + q, 0) = v;
          skip_chunk(f);
        } else { File_Close(f); FatalError((const char *)0x0049fbac, SRC_GD, 0x157); }
        if (IffFile_FindChunk(f, T_MAX, 0)) {
          s32 v = File_ReadLong(f);
          I32(*(u8 *P32 *)(SHIPS + o + 8) + q, 4) = v;
          skip_chunk(f);
        } else { File_Close(f); FatalError((const char *)0x0049fb74, SRC_GD, 0x161); }
        if (IffFile_FindChunk(f, T_CORD, 0)) {
          s32 v = File_ReadLong(f);
          I32(*(u8 *P32 *)(SHIPS + o + 8) + q, 0x10) = v;
          v = File_ReadLong(f);
          I32(*(u8 *P32 *)(SHIPS + o + 8) + q, 0x14) = v;
          v = File_ReadLong(f);
          I32(*(u8 *P32 *)(SHIPS + o + 8) + q, 0x18) = v;
          skip_chunk(f);
        }
      } else {
        File_Close(f);
        FatalError((const char *)0x0049fb48, j, SRC_GD, 0x16e);
      }
      IffFile_ExitForm(f);
    }
    IffFile_ExitForm(f);
    IffFile_ExitForm(f);
  }
}

/* 004074a0: the ARMY form: per weapon the mask, TAGS, name, sub lines and object */
void __cdecl GameData_LoadArmory(u8 *f) {
  s32 len = 0, nsub = 0;   /* (kept from the item before when TAGS is missing) */
  char objt[12];
  if (IffFile_FindChunk(f, T_NUM, 0)) { ARMORY_COUNT = File_ReadLong(f); skip_chunk(f); }
  else { File_Close(f); FatalError((const char *)0x0049fddc, SRC_GD, 0x194); }
  s32 n = ARMORY_COUNT;
  u8 *a = op_new((u32)(n * 0x24 + 4));
  if (a) {
    *(s32 *)a = n;
    for (s32 k = 0; k < n; k++) ArmoryItem_ctor(a + 4 + k * 0x24);
    ARMORY = a + 4;
  } else ARMORY = 0;
  for (s32 i = 0, o = 0; i < ARMORY_COUNT; i++, o += 0x24) {
    if (!IffFile_FindForm(f, Int_ToTag4(i), 0)) {
      File_Close(f);
      FatalError((const char *)0x0049fd7c, i, SRC_GD, 0x1f1);
      continue;
    }
    if (IffFile_FindChunk(f, T_MASK, 0)) {
      s32 v = File_ReadLong(f);
      I32(ARMORY + o, 0) = v;
      skip_chunk(f);
    } else { File_Close(f); FatalError((const char *)0x0049fda8, SRC_GD, 0x1aa); }
    if (IffFile_FindChunk(f, T_TAGS, 0)) { len = File_ReadLong(f); nsub = File_ReadLong(f); skip_chunk(f); }
    else { File_Close(f); FatalError((const char *)0x0049fd0c, SRC_GD, 0x1b6); }
    ArmoryItem_Init(ARMORY + o, len, nsub);
    if (len > 0) {
      char *buf = Mem_Alloc((u32)len + 1);
      if (IffFile_FindChunk(f, T_MAIN, 0)) { File_ReadString(f, buf); skip_chunk(f); }
      else { File_Close(f); FatalError((const char *)0x0049fc64, SRC_GD, 0x1cb); }
      ArmoryItem_SetName(ARMORY + o, buf);
      if (!IffFile_FindChunk(f, T_SUBS, 0)) { File_Close(f); FatalError((const char *)0x0049fc28, SRC_GD, 0x1d4); }
      for (s32 k = 0; k < nsub && I32(f, 0x90) + I32(f, 0x94) + 8 > I32(f, 0x60); k++) {
        File_ReadString(f, buf);
        ArmoryItem_SetSubLine(ARMORY + o, k, buf);
      }
      skip_chunk(f);
      Mem_Free(buf);
    }
    if (IffFile_FindChunk(f, T_OBJT, 0)) {
      File_ReadString(f, objt);
      skip_chunk(f);
      ArmoryItem_SetObject(ARMORY + o, objt);
    }
    IffFile_ExitForm(f);
  }
}

/* the whole file read into a memory block and opened from it */
static void open_from_memory(u8 *iff, u8 *file, u8 *mb, char *path) {
  I32(file, 0x78) = 0; I32(file, 0x7c) = 0; I32(file, 0x6c) = 0;
  U8(file, 0x4f) = 0; U8(file, 0) = 0; U8(file, 0x74) = 0;
  File_Open(file, path, 1, 1, 0);
  MemBlock_Alloc(mb, (u32)I32(file, 0x64));
  File_ReadMemBlock(file, mb, I32(file, 0x64));
  MemBlock_Lock(mb, 1);
  File_dtor(file);
  File_OpenMemBlock(iff, path, mb);
}
/* 00406c30: the pilots and loadout reset, LOADOUT.IFF's ships and armory read */
void __cdecl GameData_Load(void) {
  u8 F[0x18c];
  u8 *mb = F + 0xc, *iff = F + 0x18, *file = F + 0xbc;
  char *path = (char *)F + 0x13c;
  for (int i = 0; i < 12; i++) ((s32 *)0x004a9b38)[i] = 8;
  for (int i = 1; i <= 12; i++) {
    s32 r = crt_rand();
    ((s32 *)0x004a9ae4)[i] = 0;
    ((s32 *)0x004a9a9c)[i] = r % 10 + 1;
  }
  GLOBAL(0x004a9ab8, s32) = 0; GLOBAL(0x004a9ab0, s32) = 0;
  GLOBAL(0x004a9ae8, s32) = -1; GLOBAL(0x004a9aa0, s32) = -1;
  GLOBAL(0x004a9af4, s32) = -1; GLOBAL(0x004a9aac, s32) = -1;
  GLOBAL(0x004a9afc, s32) = -1; GLOBAL(0x004a9ab4, s32) = -1;
  GLOBAL(0x004a9b10, s32) = -1; GLOBAL(0x004a9ac8, s32) = -1;
  GLOBAL(0x004a9b14, s32) = -1; GLOBAL(0x004a9acc, s32) = -1;
  GLOBAL(0x004a9b20, u8) = 0;
  GLOBAL(0x004a9b34, s32) = 0;
  GLOBAL(0x004a9a98, s32) = 0;
  MemBlock_ctor(mb);
  IffFile_ctor(iff);
  Path_Build(path, (const char *)0x004aa4c0, (const char *)0x0049fb10, (const char *)0x0049fb18);
  open_from_memory(iff, file, mb, path);
  if (!IffFile_FindForm(iff, T_LOAD, 0)) { File_Close(iff); FatalError((const char *)0x0049fabc, SRC_GD, 0x8e); }
  if (!IffFile_FindForm(iff, T_WING, 0)) { File_Close(iff); FatalError((const char *)0x0049fa90, SRC_GD, 0x94); }
  X_LoadShips(iff);
  IffFile_ExitForm(iff);
  if (!IffFile_FindForm(iff, T_ARMY, 0)) { File_Close(iff); FatalError((const char *)0x0049fa60, SRC_GD, 0xa0); }
  X_LoadArmory(iff);
  IffFile_ExitForm(iff);
  File_Close(iff);
  File_dtor(iff);
  MemBlock_dtor(mb);
}
/* 00406e80: the ship and armory arrays destroyed (a count before each) */
void __cdecl GameData_Free(void) {
  if (SHIPS) {
    u8 *p = SHIPS;
    s32 n = *(s32 *)(p - 4);
    for (s32 i = n - 1; i >= 0; i--) LoadoutShip_dtor(p + i * 0x2c);
    op_delete(p - 4);
  }
  if (ARMORY) {
    u8 *p = ARMORY;
    s32 n = *(s32 *)(p - 4);
    for (s32 i = n - 1; i >= 0; i--) ArmoryItem_dtor(p + i * 0x24);
    op_delete(p - 4);
  }
}

/* ---- the save / load screen: a list gump of the 101 index descriptions
   (row length 0x15 at +0xa8), the selection at +0xb4, the first row
   shown at +0xb8, the rows shown at +0xbc; while a description is typed
   (+0xc0) it is at +0xc4 with a '_' cursor, its length at +0xdc, the
   scan code to character table at +0xe0; +0x11c: -1, or 1 (no room for
   the index) / 2 (no room for the save) while that message shows.
   Statics: 49ff04 "game saved", 49ff08 "game loaded" (cleared by the
   next input). */
#define SG_SAVED GLOBAL(0x0049ff04, s32)
#define SG_LOADED GLOBAL(0x0049ff08, s32)
#define MUTE GLOBAL(0x0049f280, s32)
#define SFX_VOL GLOBAL(0x0049f278, s32)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define SURFACE GLOBAL(0x0049f97c, u8 *P32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)
#define COL_HI ((const u8 *)0x004aa650)
#define COL_LO ((const u8 *)0x004aa750)
#define ListGump_ctor ORIG(0x00414ee0, void(__thiscall *)(u8 *, s32, s32, s32, s32))
#define ListGump_dtor ORIG(0x00415060, void(__fastcall *)(u8 *))
#define Gump_AddKeyFilter ORIG(0x00481540, void(__cdecl *)(u8 *, s32, s32))
#define Gump_ScreenLeft ORIG(0x004812a0, s32(__fastcall *)(u8 *))
#define Gump_ScreenTop ORIG(0x004812c0, s32(__fastcall *)(u8 *))
#define Gump_ContainsPoint ORIG(0x004813c0, s32(__thiscall *)(u8 *, u8 *))
#define GumpEvent_IsButton1Down ORIG(0x004826a0, s32(__fastcall *)(u8 *))
#define Dispatcher_SetCapture ORIG(0x00482350, void(__thiscall *)(u8 *, u8 *))
#define Dispatcher_ReleaseCapture ORIG(0x00482360, void(__fastcall *)(u8 *))
#define Font_DrawString ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u8 *, const char *, const u8 *))
#define SoundBank_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, u32, s32, s32, s32))
#define X_SGG_dtor ORIG(0x0040a010, void(__fastcall *)(u8 *))
#define SAVE_LOAD ORIG(0x00408e70, s32(__cdecl *)(s32))
#define SAVE_SAVE ORIG(0x00408830, s32(__cdecl *)(s32, char *))

static void click(u32 id) { if (!MUTE) SoundBank_Play(SOUNDS, id, 0x8000, SFX_VOL, 0); }
static char *row_at(u8 *g, s32 i) { return *(char *P32 *)(g + 0xa8) + I32(g, 0xac) * i; }
static void copy_row(char *d, const char *s, u32 n) { for (u32 k = 0; k < n; k++) d[k] = s[k]; }
/* the "saved" / "loaded" message gone (1) */
static int clear_notice(u8 *g) {
  if (SG_SAVED) { SG_SAVED = 0; I32(g, 0x40) = 1; return 1; }
  if (SG_LOADED) { SG_LOADED = 0; I32(g, 0x40) = 1; return 1; }
  return 0;
}
static void end_typing(u8 *g) {
  I32(g, 0xdc) = 0;
  U8(g, 0xc5) = 0;
  I32(g, 0x20) = (I32(g, 0x20) & ~0x80) | 2;
}

/* 00409c40: the list read from the index (made anew when missing) */
u8 *__thiscall SaveGameGump_ctor(u8 *g, s32 a1, s32 a2, s32 a3) {
  u8 F[0xf4];
  u8 *iff = F + 0xc;
  char *path = (char *)F + 0xb0;
  static const u8 keys[][2] = {
    {0x1e, 'A'}, {0x30, 'B'}, {0x2e, 'C'}, {0x20, 'D'}, {0x12, 'E'}, {0x21, 'F'}, {0x22, 'G'}, {0x23, 'H'}, {0x17, 'I'}, {0x24, 'J'},
    {0x25, 'K'}, {0x26, 'L'}, {0x32, 'M'}, {0x31, 'N'}, {0x18, 'O'}, {0x19, 'P'}, {0x10, 'Q'}, {0x13, 'R'}, {0x1f, 'S'}, {0x14, 'T'},
    {0x16, 'U'}, {0x2f, 'V'}, {0x11, 'W'}, {0x2d, 'X'}, {0x15, 'Y'}, {0x2c, 'Z'}, {0x02, '1'}, {0x03, '2'}, {0x04, '3'}, {0x05, '4'},
    {0x06, '5'}, {0x07, '6'}, {0x08, '7'}, {0x09, '8'}, {0x0a, '9'}, {0x0b, '0'}, {0x0c, '-'}, {0x0d, '+'}, {0x35, '/'}, {0x1a, '['},
    {0x1b, ']'}, {0x27, ';'}, {0x28, '\''}, {0x33, ','}, {0x34, '.'}, {0x39, ' '}};
  ListGump_ctor(g, a1, a2, a3, 0x302);
  I32(g, 0x11c) = -1;
  I32(g, 0xc0) = 0;
  *(u32 *)g = 0x0049b4b8;
  U8(g, 0xc4) = '_';
  U8(g, 0xc5) = 0;
  I32(g, 0xdc) = 0;
  Gump_AddKeyFilter(g, -1, 0);
  I32(g, 0x20) &= ~0x80;
  for (int k = 0; k < 0x3a; k++) U8(g, 0xe0 + k) = 0;
  for (u32 k = 0; k < sizeof keys / sizeof keys[0]; k++) U8(g, 0xe0 + keys[k][0]) = keys[k][1];
  IffFile_ctor(iff);
  I32(g, 0xb0) = 0x65;
  I32(g, 0xac) = 0x15;
  *(char *P32 *)(g + 0xa8) = Mem_Alloc(0x849);
  Path_Build(path, 0, S_NDX, S_WSG);
  if (!File_Exists(path) && !X_RebuildIndex()) I32(g, 0x11c) = 1;
  if (I32(g, 0x11c) == -1) {
    File_Open(iff, path, 1, 1, 0);
    if (!IffFile_FindForm(iff, T_SAVE, 0)) { File_Close(iff); FatalError((const char *)0x0049ff70, SRC, 0x4b3); }
    if (IffFile_FindChunk(iff, T_INFO, 0)) {
      if (File_ReadLong(iff) != 6) FatalError((const char *)0x004a054c, SRC, 0x4b9);
      skip_chunk(iff);
    } else {
      File_Close(iff);
      FatalError((const char *)0x004a0514, SRC, 0x4bf);
    }
    for (s32 i = 0; i < 0x65; i++) {
      if (IffFile_FindChunk(iff, (u32)i, 0)) {
        I32(iff, 0x60) = I32(iff, 0x94) + 8;
        File_Read(iff, row_at(g, i), I32(iff, 0x90));
        skip_chunk(iff);
      } else {
        File_Close(iff);
        FatalError((const char *)0x0049ff0c, i, SRC, 0x4ca);
      }
    }
    IffFile_ExitForm(iff);
  }
  File_dtor(iff);
  return g;
}
/* 0040a010 */
void __fastcall SaveGameGump_dtor(u8 *g) {
  *(u32 *)g = 0x0049b4b8;
  if (GLOBAL(0x004ab868, s32) == 0) { SG_SAVED = 0; SG_LOADED = 0; }
  ListGump_dtor(g);
}
/* 00409ff0 */
u8 *__thiscall SaveGameGump_Destroy(u8 *g, u32 flags) {
  X_SGG_dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}

/* a line of a message: big (the title font) or small */
static void say(const char *fmt, int big, s32 x, s32 y) {
  char b[0x40];
  crt_sprintf(b, fmt);
  Font_DrawString(SURFACE, x, y, *(u8 *P32 *)(FONTS + (big ? 0x18 : 0x1c)), b, COL_HI);
}
static void say_n(const char *fmt, s32 n, s32 x, s32 y) {
  char b[0x40];
  crt_sprintf(b, fmt, n);
  Font_DrawString(SURFACE, x, y, *(u8 *P32 *)(FONTS + 0x1c), b, COL_HI);
}
/* 0040a030 */
void __thiscall SaveGameGump_Draw(u8 *g, s32 a, s32 b) {
  s32 y = Gump_ScreenTop(g) + 2, x = Gump_ScreenLeft(g) + 2;
  if (!I32(g, 0xbc) || !I32(g, 0xb0)) return;
  if (I32(g, 0x11c) != -1) {   /* the disk-full messages (the needed space in bytes) */
    click(0xeaea001bu);
    s32 st = I32(g, 0x11c);
    if (st == 1 || st == 2) {
      s32 need = st == 1 ? 0x1388 : 0xbb8;
      if (LANGUAGE == 0) {
        say((const char *)0x004a07a4, 1, x, y);
        say(st == 1 ? (const char *)0x004a076c : (const char *)0x004a0650, 0, x, y + 0x1e);
        say_n(st == 1 ? (const char *)0x004a0750 : (const char *)0x004a0628, need, x, y + 0x32);
        say_n(st == 1 ? (const char *)0x004a0724 : (const char *)0x004a0600, need, x, y + 0x46);
        say((const char *)0x004a0710, 0, x, y + 0x5a);
      } else if (LANGUAGE == 2) {
        say((const char *)0x004a0708, 1, x, y);
        say((const char *)0x004a06e0, 0, x, y + 0x1e);
        say_n((const char *)0x004a06c8, need, x, y + 0x32);
      } else if (LANGUAGE == 1) {
        say((const char *)0x004a06c0, 1, x, y);
        say((const char *)0x004a0698, 0, x, y + 0x1e);
        say_n((const char *)0x004a0680, need, x, y + 0x32);
      }
      if (st == 2) I32(g, 0x11c) = -1;   /* (shown once; the index message stays) */
    }
    I32(g, 0x40) = 0;
    return;
  }
  if (SG_SAVED || SG_LOADED) {
    const char *m = 0;
    s32 dx = 0x6e;
    if (SG_SAVED) {
      if (LANGUAGE == 0) m = (const char *)0x004a05f4;
      else if (LANGUAGE == 2) m = (const char *)0x004a05e8;
      else if (LANGUAGE == 1) { m = (const char *)0x004a05d4; dx = 0x42; }
    } else {
      if (LANGUAGE == 0) m = (const char *)0x004a05c4;
      else if (LANGUAGE == 2) m = (const char *)0x004a05b8;
      else if (LANGUAGE == 1) m = (const char *)0x004a05a8;
    }
    if (m) say(m, 1, x + dx, y + 0x78);
    I32(g, 0x40) = 0;
    return;
  }
  char *line = (char *)op_new((u32)I32(g, 0xac) + 2);
  for (s32 i = I32(g, 0xb8); I32(g, 0xb8) + I32(g, 0xbc) > i; i++) {
    if (I32(g, 0xc0) && I32(g, 0xb4) == i) crt_sprintf(line, (const char *)0x004a05a4, (char *)g + 0xc4);
    else if (row_at(g, i)[0]) crt_sprintf(line, (const char *)0x004a05a4, row_at(g, i));
    else if (LANGUAGE == 0) crt_sprintf(line, (const char *)0x004a059c);   /* (an empty slot) */
    else if (LANGUAGE == 2) crt_sprintf(line, (const char *)0x004a0594);
    else if (LANGUAGE == 1) crt_sprintf(line, (const char *)0x004a058c);
    Font_DrawString(SURFACE, x, y, *(u8 *P32 *)(g + 0xa0), line, I32(g, 0xb4) == i ? COL_HI : COL_LO);
    y += I32(g, 0xa4) + 1;
  }
  op_delete(line);
  if (I32(g, 0x78) == 0) I32(g, 0x40) = 0;
}

/* 0040a880: scrolling (9 up / 10 down by ev+8 rows); the rest to OnCommand */
void __thiscall SaveGameGump_OnMessage(u8 *g, u8 *ev) {
  if (I32(ev, 0xc) != -1) return;
  s32 t = I32(ev, 4);
  if (t != 9 && t != 10) { NAT(*(void(__thiscall *P32 *)(u8 *, u8 *))(*(u8 *P32 *)g + 0x50))(g, ev); return; }
  if (clear_notice(g)) return;
  s32 vis = I32(g, 0xbc), n = I32(ev, 8);
  if (!vis || n < 0) return;
  if (t == 9) {
    if (I32(g, 0xb8) == 0) {
      I32(g, 0xb4) -= n;
      if (I32(g, 0xb4) < 0) I32(g, 0xb4) = 0;
    } else {
      I32(g, 0xb8) -= n;
      if (I32(g, 0xb8) < 0) I32(g, 0xb8) = 0;
      s32 last = I32(g, 0xb8) + vis - 1;
      if (I32(g, 0xb4) > last) I32(g, 0xb4) = last;
    }
  } else {
    s32 cnt = I32(g, 0xb0), top = I32(g, 0xb8);
    if (cnt - top == vis || (top == 0 && cnt < vis)) {   /* at the end: the selection moves */
      I32(g, 0xb4) += n;
      if (cnt - 1 < I32(g, 0xb4)) I32(g, 0xb4) = cnt - 1;
    } else {
      I32(g, 0xb8) = top + n;
      if (top + n + vis - 1 > cnt - 1) I32(g, 0xb8) = cnt - vis;
      if (I32(g, 0xb4) < I32(g, 0xb8)) I32(g, 0xb4) = I32(g, 0xb8);
    }
  }
  I32(g, 0x40) = 1;
}
/* 0040aa40: 0xb save (typing starts), 0xc load, 0x27 the notices off */
void __thiscall SaveGameGump_OnCommand(u8 *g, u8 *ev) {
  if (I32(g, 0x11c) != -1 || I32(ev, 0xc) != -1) return;
  s32 t = I32(ev, 4);
  if (t == 0xb) {
    if (clear_notice(g)) return;
    char *d = (char *)g + 0xc4;
    copy_row(d, row_at(g, I32(g, 0xb4)), (u32)I32(g, 0xac));
    u32 n = cstrlen(d);
    I32(g, 0xdc) = (s32)n;
    d[n] = '_';
    d[I32(g, 0xdc) + 1] = 0;
    Dispatcher_SetCapture(EVQ, g);
    I32(g, 0x20) = (I32(g, 0x20) & ~2) | 0x80;
    I32(g, 0xc0) = 1;
    I32(g, 0x40) = 1;
  } else if (t == 0xc) {
    if (clear_notice(g)) return;
    if (SAVE_LOAD(I32(g, 0xb4))) { SG_LOADED = 1; return; }
    row_at(g, I32(g, 0xb4))[0] = 0;   /* (the file is gone) */
    click(0xeaea001bu);
    I32(g, 0x40) = 1;
  } else if (t == 0x27) {
    SG_SAVED = 0;
    SG_LOADED = 0;
  }
}
/* 0040ac10: a click selects the row under the pointer */
void __thiscall SaveGameGump_OnButton1Down(u8 *g, u8 *ev) {
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev)) return;
  click(0xeaea001du);
  if (clear_notice(g)) return;
  s32 top = I32(g, 0xb8);
  I32(g, 0xb4) = top + (I32(ev, 8) - I32(g, 0x94)) / (I32(g, 0xa4) + 1);
  if (I32(g, 0xbc) + top - 1 < I32(g, 0xb4)) I32(g, 0xb4) = I32(g, 0xbc) + top - 1;
  I32(g, 0x40) = 1;
}
/* 0040ace0: typing the description (Esc off, Backspace, Enter saves) */
void __thiscall SaveGameGump_OnKey(u8 *g, u8 *ev) {
  if (I32(ev, 4) != 1) return;
  u32 code = (u32)I32(ev, 0xc) & 0xff;
  char *d = (char *)g + 0xc4;
  if (code == 1) {
    I32(g, 0xdc) = 0;
    U8(g, 0xc5) = 0;
    I32(g, 0x20) &= ~0x80;
    U8(g, 0xc4) = '_';
    I32(g, 0x20) |= 2;
    Dispatcher_ReleaseCapture(EVQ);
    I32(g, 0xc0) = 0;
  } else if (code == 0xe) {
    if (I32(g, 0xdc) > 0) {
      d[I32(g, 0xdc)] = 0;
      d[--I32(g, 0xdc)] = '_';
    }
  } else if (code == 0x1c) {
    d[I32(g, 0xdc)] = 0;
    if (!SAVE_SAVE(I32(g, 0xb4), d)) I32(g, 0x11c) = 2;
    else {
      copy_row(row_at(g, I32(g, 0xb4)), d, (u32)I32(g, 0xac));
      SG_SAVED = 1;
    }
    d[0] = '_';
    end_typing(g);
    Dispatcher_ReleaseCapture(EVQ);
    I32(g, 0xc0) = 0;
  } else if ((s32)code < 0x3a && I32(g, 0xdc) < 0x14) {
    char c = (char)U8(g, 0xe0 + code);
    if (c) {
      d[I32(g, 0xdc)] = c;
      d[I32(g, 0xdc) + 1] = '_';
      d[I32(g, 0xdc) + 2] = 0;
      I32(g, 0xdc)++;
    }
  }
  click(0xeaea001du);
  I32(g, 0x40) = 1;
}

const Hook savegame_hooks[] = {
  {0x00406c30, (void *)GameData_Load, "GameData_Load"},
  {0x00406e80, (void *)GameData_Free, "GameData_Free"},
  {0x00406f10, (void *)GameData_LoadShips, "GameData_LoadShips"},
  {0x004074a0, (void *)GameData_LoadArmory, "GameData_LoadArmory"},
  {0x00408830, (void *)SaveGame_Save, "SaveGame_Save"},
  {0x00408e70, (void *)SaveGame_Load, "SaveGame_Load"},
  {0x00409840, (void *)FindFile_Close, "FindFile_Close"},
  {0x00409860, (void *)FindFile_First, "FindFile_First"},
  {0x00409890, (void *)FindFile_Next, "FindFile_Next"},
  {0x004098a0, (void *)SaveIndex_Rebuild, "SaveIndex_Rebuild"},
  {0x00409c40, (void *)SaveGameGump_ctor, "SaveGameGump_ctor"},
  {0x00409ff0, (void *)SaveGameGump_Destroy, "SaveGameGump_Destroy"},
  {0x0040a010, (void *)SaveGameGump_dtor, "SaveGameGump_dtor"},
  {0x0040a030, (void *)SaveGameGump_Draw, "SaveGameGump_Draw"},
  {0x0040a880, (void *)SaveGameGump_OnMessage, "SaveGameGump_OnMessage"},
  {0x0040aa40, (void *)SaveGameGump_OnCommand, "SaveGameGump_OnCommand"},
  {0x0040ac10, (void *)SaveGameGump_OnButton1Down, "SaveGameGump_OnButton1Down"},
  {0x0040ace0, (void *)SaveGameGump_OnKey, "SaveGameGump_OnKey"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: the file layer stubbed (nothing reaches the disk), the chunk
   reads answered by tag, the find-file calls redirected through the
   import slots. */
static u32 g_sg_seed, g_sg_fold, g_sg_tag, g_sg_next, g_sg_ntags, g_sg_nnum, g_sg_nnext;
static u8 g_sg_heap[0x800], g_sg_hp[8][8][0x20], g_sg_ships[8][0x10], g_sg_buf[0x900], g_sg_pil[3][0x30], g_sg_call[0x20], g_sg_misn[0x40];
static u8 g_sg_ff[0x150], g_sg_iff[0x100];
static char g_sg_desc[0x20];
static u32 g_sg_glob[0x40], g_sg_flags[0x100], g_sg_regs[0x60];
static u32 sg_rand(void) { g_sg_seed = g_sg_seed * 1103515245u + 12345u; return g_sg_seed >> 8; }
static u32 sg_r(u32 lo, u32 hi) { return lo + sg_rand() % (hi - lo + 1); }
static u32 sg_word(void) { u32 v = sg_rand() << 8; return (v ^ sg_rand()) | 0x10000000u; }
static u32 sg_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void sg_mix(u32 v) { g_sg_fold = g_sg_fold * 31 + v; }
static s32 sg_fatal(u32 ecx, const u32 *a) {
  int file = a[1] == (u32)SRC || a[1] == (u32)SRC_GD;
  sg_mix(a[0] + 3 * a[1] + 5 * a[2] + (file ? 0 : 7 * a[3]));
  return 0;
}
static void sg_iff_init(u8 *f) { I32(f, 0x90) = (s32)sg_r(0, 0x40); I32(f, 0x94) = (s32)sg_r(0, 0x400); I32(f, 0x60) = I32(f, 0x94) + 8; I32(f, 0x64) = (s32)sg_r(0, 0x100); }
static s32 sg_ctor(u32 ecx, const u32 *a) { sg_iff_init((u8 *)ecx); return (s32)ecx; }
static s32 sg_form(u32 ecx, const u32 *a) { sg_mix(a[0] + 3 * a[1]); return (sg_rand() & 7) != 0; }
static s32 sg_chunk(u32 ecx, const u32 *a) {
  sg_mix(a[0] + 3 * a[1]);
  g_sg_tag = a[0]; g_sg_next = 0;
  s32 r = (sg_rand() & 7) != 0;
  if (a[0] == T_TAGS && !g_sg_ntags++) r = 1;   /* (the first ship's TAGS and NUM_ found: the original's counts start uninitialised) */
  if (a[0] == T_NUM && g_sg_nnum < 2) { r = 1; g_sg_nnum++; }
  if (!r) return 0;
  s32 size = (s32)sg_r(0, 0x40);
  if (sg_rand() & 3) switch (a[0]) {
    case T_FLAG: size = 0x400; break;
    case T_REGS: size = 0x180; break;
    case T_PILT: case T_KILL: case T_ACE: size = 0x30; break;
    case T_PLYR: size = 0x17; break;
    case T_MISN: size = 0x20; break;
    case T_SUBS: size = (s32)sg_r(0, 24); break;
  }
  I32(ecx, 0x90) = size; I32(ecx, 0x94) = (s32)sg_r(0, 0x400); I32(ecx, 0x60) = I32(ecx, 0x94) + 8;
  return 1;
}
static s32 sg_long(u32 ecx, const u32 *a) {
  I32(ecx, 0x60) += 4;
  u32 k = g_sg_next++;
  switch (g_sg_tag) {
    case T_NUM: return (s32)sg_r(0, 6);
    case T_TAGS: return k == 0 ? (s32)sg_r(0, 12) - 1 : (s32)sg_r(0, 4);
    case T_INFO: return k == 0 ? (sg_rand() & 3 ? 6 : 5) : (sg_rand() & 1 ? GAME_ID : (s32)sg_r(0, 9));
    case T_OPTS: return k == 0 ? (s32)sg_r(0, 2) : k == 1 ? (s32)sg_r(0, 3) : k == 6 ? (s32)sg_r(0, 3) : (s32)sg_word();
  }
  return (s32)(sg_rand() & 1 ? sg_r(0, 9) : sg_word());
}
static s32 sg_read(u32 ecx, const u32 *a) {
  sg_mix(sg_canon(a[0]) + 3 * a[1]);
  for (u32 k = 0; k < a[1] && k < 0x400; k++) ((u8 *)a[0])[k] = (u8)(sg_rand() % 8 ? sg_rand() : 0);   /* (NULs often: rows are printed with %s) */
  I32(ecx, 0x60) += (s32)a[1];
  return (s32)a[1];
}
static s32 sg_rstr(u32 ecx, const u32 *a) {
  u32 n = sg_r(0, 11);
  for (u32 k = 0; k < n; k++) ((u8 *)a[0])[k] = (u8)('A' + sg_r(0, 25));
  ((u8 *)a[0])[n] = 0;
  I32(ecx, 0x60) += (s32)n + 1;
  return 0;
}
static s32 sg_write(u32 ecx, const u32 *a) {   /* (a stack buffer: only up to its end of string, the rest is uninitialised) */
  int stack = sg_canon(a[0]) != a[0];
  sg_mix(sg_canon(a[0]) + 3 * a[1]);
  for (u32 k = 0; k < a[1] && k < 0x400; k++) { u8 c = ((const u8 *)a[0])[k]; sg_mix(c); if (stack && !c) break; }
  return 0;
}
static s32 sg_open(u32 ecx, const u32 *a) { sg_mix(a[1] + 3 * a[2] + 5 * a[3]); I32(ecx, 0x64) = (s32)sg_r(0, 0x100); return 1; }
static s32 sg_inline(u32 ecx, const u32 *a) { sg_mix(a[0] + 3 * a[1] + 5 * a[2] + (a[2] != END ? 7 * a[3] : 0)); return 0; }
static s32 sg_wlong(u32 ecx, const u32 *a) { sg_mix(a[0]); return 0; }
static s32 sg_bool(u32 ecx, const u32 *a) { sg_mix(sg_canon(a[0])); return sg_rand() & 1; }
static s32 sg_free(u32 ecx, const u32 *a) {
  sg_mix(a[0]);
  u32 k = sg_rand() % 6;
  return k == 0 ? 0xbb7 + sg_r(0, 1) : k == 1 ? 0x1387 + sg_r(0, 1) : k < 4 ? (s32)sg_r(0xb00, 0x1400) : (s32)sg_word();
}
static s32 sg_path(u32 ecx, const u32 *a) {   /* the strings folded (a[0]: a directory or 0) */
  for (int k = 0; k < 3; k++) { sg_mix(k == 0 ? a[k] : 0x77); if (k && a[k]) for (const u8 *t = (const u8 *)a[k]; *t; t++) sg_mix(*t); }
  return 0;
}
static s32 sg_bool0(u32 ecx, const u32 *a) { return sg_rand() & 1; }
static s32 sg_rnd(u32 ecx, const u32 *a) { return (s32)(sg_rand() & 0x7fff); }
static s32 sg_new(u32 ecx, const u32 *a) { sg_mix(a[0]); return (s32)g_sg_heap; }
static s32 sg_alloc(u32 ecx, const u32 *a) { sg_mix(a[0]); return (s32)g_sg_buf; }
static s32 sg_pil(u32 ecx, const u32 *a) { return (s32)g_sg_pil[sg_r(0, 2)]; }
static s32 sg_call(u32 ecx, const u32 *a) { return (s32)g_sg_call; }
static s32 sg_val(u32 ecx, const u32 *a) { return (s32)sg_word(); }
static s32 sg_ship(u32 ecx, const u32 *a) { sg_mix(a[0]); return (s32)g_sg_ships[a[0] & 7]; }
static s32 sg_msize(u32 ecx, const u32 *a) { return sg_rand() & 1 ? 0x20 : (s32)sg_r(0, 0x40); }
static s32 sg_mdata(u32 ecx, const u32 *a) { return (s32)g_sg_misn; }
static s32 sg_tag(u32 ecx, const u32 *a) { sg_mix(a[0]); return (s32)(0x30303030 + a[0]); }
static s32 sg_init(u32 ecx, const u32 *a) {   /* LoadoutShip_Init: its hardpoint array set */
  sg_mix((ecx - (u32)g_sg_heap) + 3 * a[0] + 5 * a[1] + 7 * a[2]);
  I32(ecx, 4) = (s32)a[0];
  *(u8 *P32 *)(ecx + 8) = g_sg_hp[((ecx - (u32)g_sg_heap) / 0x2c) & 7][0];
  return 0;
}
static s32 sg_obj(u32 ecx, const u32 *a) { sg_mix(ecx - (u32)g_sg_heap); return 0; }
static s32 sg_obj1(u32 ecx, const u32 *a) {
  sg_mix((ecx - (u32)g_sg_heap) + 3 * a[0]);
  return 0;
}
static s32 sg_objs(u32 ecx, const u32 *a) {   /* a string argument: its text folded */
  sg_mix(ecx - (u32)g_sg_heap);
  for (const u8 *s = (const u8 *)a[0]; *s; s++) sg_mix(*s);
  return 0;
}
static s32 sg_objks(u32 ecx, const u32 *a) {
  sg_mix((ecx - (u32)g_sg_heap) + 3 * a[0]);
  for (const u8 *s = (const u8 *)a[1]; *s; s++) sg_mix(*s);
  return 0;
}
static const char *const g_sg_names[] = {"00000005", "WSG_NDX", "", "00000101", "00000012.WSG", "0000000"};
static void sg_alt(u8 *ff) {
  const char *s = g_sg_names[sg_r(0, 5)];
  char *alt = (char *)ff + 4 + 0x130;
  int k = 0;
  do alt[k] = s[k]; while (s[k++]);
  for (; k < 14; k++) alt[k] = 'x';
}
static s32 sg_first(u32 ecx, const u32 *a) { sg_alt((u8 *)ecx); return sg_rand() & 3 ? 1 : 0; }
static s32 sg_next(u32 ecx, const u32 *a) { if (++g_sg_nnext > 4 || !(sg_rand() % 3)) return 0; sg_alt((u8 *)ecx); return 1; }
static s32 sg_kfirst(u32 ecx, const u32 *a) { sg_mix(sg_canon(a[0])); sg_alt((u8 *)a[1] - 4); return sg_rand() & 3 ? (s32)sg_r(1, 99) : -1; }
static s32 sg_knext(u32 ecx, const u32 *a) { sg_mix(a[0]); sg_alt((u8 *)a[1] - 4); return sg_rand() & 1; }
static s32 sg_kclose(u32 ecx, const u32 *a) { sg_mix(a[0]); return 1; }

/* the save screen: a fake gump, events, fonts */
static u8 g_sg_g[0x120], g_sg_ev[0x20], g_sg_fonts[0x20];
static void *g_sg_vt[0x18];
static s32 sg_fold4(u32 ecx, const u32 *a) { sg_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3]); return 0; }
static s32 sg_fold3c(u32 ecx, const u32 *a) { sg_mix(sg_canon(a[0]) + 3 * a[1] + 5 * a[2]); return 0; }
static s32 sg_fold1t(u32 ecx, const u32 *a) { sg_mix(sg_canon(ecx) + 3 * sg_canon(a[0])); return 0; }
static s32 sg_small(u32 ecx, const u32 *a) { return (s32)sg_r(0, 300); }
static s32 sg_bool1(u32 ecx, const u32 *a) { sg_mix(sg_canon(a[0])); return sg_rand() & 1; }
static s32 sg_boolt(u32 ecx, const u32 *a) { return sg_rand() & 1; }
static s32 sg_font(u32 ecx, const u32 *a) {   /* Font_DrawString: the text folded */
  sg_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[5]);
  for (const u8 *t = (const u8 *)a[4]; *t; t++) sg_mix(*t);
  return 0;
}
static s32 sg_loadstub(u32 ecx, const u32 *a) { sg_mix(a[0]); return sg_rand() & 1; }
static s32 sg_savestub(u32 ecx, const u32 *a) {
  sg_mix(a[0]);
  if (a[1]) for (const u8 *t = (const u8 *)a[1]; *t; t++) sg_mix(*t);
  return sg_rand() & 1;
}
static s32 sg_vcall(u32 ecx, const u32 *a) { sg_mix(sg_canon(ecx) + 3 * sg_canon(a[0])); return 0; }
static void sg_gump_init(void) {
  u8 *g = g_sg_g;
  for (int k = 0; k < 0x120; k += 4) *(u32 *)(g + k) = sg_word();
  *(void *P32 *P32 *)g = g_sg_vt;
  I32(g, 0xa0) = (s32)sg_word(); I32(g, 0xa4) = (s32)sg_r(5, 12);
  *(u8 *P32 *)(g + 0xa8) = g_sg_buf; I32(g, 0xac) = 0x15;
  { u32 k = sg_rand() % 3; I32(g, 0xb0) = k == 0 ? 0x65 : k == 1 ? (s32)sg_r(0, 10) : (s32)sg_r(0, 0x65); }
  I32(g, 0xbc) = (s32)sg_r(0, 8);
  I32(g, 0xb8) = (s32)sg_r(0, (u32)I32(g, 0xb0));
  if (sg_rand() & 1) { s32 t = I32(g, 0xb0) - I32(g, 0xbc) - (s32)sg_r(0, 3); I32(g, 0xb8) = t < 0 ? 0 : t; }   /* (near the end)*/
  I32(g, 0xb4) = (s32)sg_r(0, 0x65);
  I32(g, 0xc0) = (s32)sg_r(0, 1);
  s32 n = (s32)sg_r(0, 0x14);
  for (s32 k = 0; k < 0x1c; k++) U8(g, 0xc4 + k) = (u8)('A' + sg_r(0, 25));
  U8(g, 0xc4 + n) = '_'; U8(g, 0xc5 + n) = 0;
  I32(g, 0xdc) = n;
  for (int k = 0; k < 0x3a; k++) U8(g, 0xe0 + k) = sg_rand() & 3 ? (u8)('a' + sg_r(0, 25)) : 0;
  I32(g, 0x11c) = sg_rand() & 3 ? -1 : (s32)sg_r(0, 3);
  I32(g, 0x40) = (s32)sg_r(0, 1); I32(g, 0x78) = (s32)sg_r(0, 1); I32(g, 0x94) = (s32)sg_r(0, 300);
  for (int k = 0; k < 0x900; k++) g_sg_buf[k] = sg_rand() & 7 ? (u8)('a' + sg_r(0, 25)) : 0;
  for (int r = 0; r < 0x6e; r++) g_sg_buf[r * 0x15 + 0x14] = 0;
  for (int k = 0; k < 0x20; k += 4) *(u32 *)(g_sg_ev + k) = sg_word();
  I32(g_sg_ev, 4) = (s32)sg_r(0, 12); if (!(sg_rand() & 3)) I32(g_sg_ev, 4) = 0x27;
  I32(g_sg_ev, 8) = sg_rand() & 1 ? (s32)sg_r(0, 6) - 1 : (s32)sg_r(0, 400);
  I32(g_sg_ev, 0xc) = sg_rand() & 3 ? -1 : (s32)sg_r(0, 0x40);
}

static const u32 g_sg_gl[] = {0x4a3580, 0x4a3584, 0x4a3588, 0x4a3590, 0x4a3594, 0x49f280, 0x49f278, 0x4a3a94, 0x49f27c, 0x4ab7b0, 0x49f744,
                              0x4a0fdc, 0x4a9720, 0x49f72c, 0x4b1870, 0x49ff04, 0x49ff08, 0x4ab868};
enum { SG_NG = sizeof g_sg_gl / sizeof g_sg_gl[0] };
static u32 g_sg_gd[0x34 + 0x14];   /* 0x4a9a98-0x4a9b68 and 0x4a1170 */
static u32 sg_state(void) {
  u32 h = 0;
  for (int i = 0; i < 0x100; i++) h = h * 31 + ((u32 *)FLAGS)[i];
  for (int i = 0; i < 0x60; i++) h = h * 31 + ((u32 *)REGS)[i];
  for (int i = 0; i < SG_NG; i++) h = h * 31 + *(u32 *)g_sg_gl[i];
  for (int i = 0; i < 0x34; i++) h = h * 31 + ((u32 *)0x004a9a98)[i];
  for (int i = 0; i < 0x14; i++) h = h * 31 + ((u32 *)0x004a1170)[i];
  for (u32 i = 0; i < sizeof g_sg_heap / 4; i++) h = h * 31 + ((u32 *)g_sg_heap)[i];
  for (int s = 0; s < 8; s++) for (int k = 0; k < 0x40; k++) h = h * 31 + ((u32 *)g_sg_hp[s])[k];
  for (int s = 0; s < 8; s++) h = h * 31 + I32(g_sg_ships[s], 0);
  for (int i = 0; i < 0x20; i++) h = h * 31 + (u8)g_sg_desc[i] + 3 * g_sg_call[i];
  for (int i = 0; i < 0x150; i += 4) h = h * 31 + *(u32 *)(g_sg_ff + i);
  for (int i = 4; i < 0x120; i += 4) h = h * 31 + *(u32 *)(g_sg_g + i);
  h = h * 31 + (*(u32 *)g_sg_g == 0x0049b4b8);
  for (int i = 0; i < 0x900; i += 4) h = h * 31 + *(u32 *)(g_sg_buf + i);
  return h;
}
static int t_savegame(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, sg_fatal}, {0x004834e0, 0, 1, 0, 0, 0, sg_ctor}, {0x004835b0, 2, 1, 0, 0, 0, sg_form},
    {0x00483830, 2, 1, 0, 0, 0, sg_chunk}, {0x00483950, 0, 1, 0}, {0x00486100, 1, 1, 0}, {0x004861e0, 0, 1, 0}, {0x004860c0, 1, 1, 0},
    {0x00486190, 0, 1, 0}, {0x00483a00, 4, 1, 0, 0, 0, sg_open}, {0x00483b10, 0, 1, 0}, {0x00484090, 0, 1, 0}, {0x00483e70, 0, 1, 0, 0, 0, sg_long},
    {0x00483c50, 2, 1, 0, 0, 0, sg_read}, {0x004839a0, 1, 1, 0, 0, 0, sg_rstr}, {0x00484010, 1, 1, 0, 0, 0, sg_wlong},
    {0x00483e90, 2, 1, 0, 0, 0, sg_write}, {0x004860a0, 2, 1, 0}, {0x00486020, 2, 1, 0}, {0x00485190, 1, 0, 1, 0, 0, sg_bool},
    {0x00485320, 1, 0, 1, 0, 0, sg_free}, {0x00484760, 0, 1, 0}, {0x00484780, 0, 1, 0}, {0x004847c0, 1, 1, 0}, {0x00484830, 1, 1, 0},
    {0x00489980, 3, 1, 0, 0, 0, sg_path}, {0x00491050, 0, 0, 1, 0, 0, sg_rnd}, {0x00491080, 1, 0, 1, 0, 0, sg_new}, {0x00490810, 1, 0, 1},
    {0x00480b0b, 1, 0, 1, 0, 0, sg_alloc}, {0x00480c92, 1, 0, 1}, {0x004079e0, 0, 0, 1, 0, 0, sg_pil}, {0x00407bd0, 0, 0, 1, 0, 0, sg_pil},
    {0x00407be0, 0, 0, 1, 0, 0, sg_pil}, {0x00407c40, 0, 0, 1, 0, 0, sg_val}, {0x00407c50, 0, 0, 1, 0, 0, sg_val}, {0x00407bf0, 2, 0, 1},
    {0x00407cd0, 0, 0, 1, 0, 0, sg_call}, {0x00407d20, 1, 0, 1, 0, 0, sg_ship}, {0x0046c8f0, 0, 1, 0, 0, 0, sg_msize},
    {0x0046c900, 0, 1, 0, 0, 0, sg_mdata}, {0x00439370, 1, 1, 0}, {0x0041db50, 1, 0, 1}, {0x0046c6e0, 0, 1, 0}, {0x00436480, 3, 0, 1, 0, 0, sg_inline},
    {0x00436720, 1, 0, 1, 0, 0, sg_tag}, {0x00460a00, 0, 1, 0, 0, 0, sg_obj}, {0x00460a20, 0, 1, 0, 0, 0, sg_obj},
    {0x00460a30, 3, 1, 0, 0, 0, sg_init}, {0x00460b50, 1, 1, 0, 0, 0, sg_objs}, {0x00460b90, 2, 1, 0, 0, 0, sg_objks},
    {0x00460be0, 1, 1, 0, 0, 0, sg_objs}, {0x00460c50, 0, 1, 0, 0, 0, sg_obj}, {0x00460c70, 0, 1, 0, 0, 0, sg_obj},
    {0x00460c80, 2, 1, 0, 0, 0, sg_obj1}, {0x00460d30, 1, 1, 0, 0, 0, sg_objs}, {0x00460d70, 2, 1, 0, 0, 0, sg_objks},
    {0x00460dc0, 1, 1, 0, 0, 0, sg_objs}, {0x00409840, 0, 1, 0}, {0x00409860, 1, 1, 0, 0, 0, sg_first}, {0x00409890, 0, 1, 0, 0, 0, sg_next},
    {0x004098a0, 0, 0, 1, 0, 0, sg_bool0}, {0x00406f10, 1, 0, 1}, {0x004074a0, 1, 0, 1},
    {0x00414ee0, 4, 1, 0, 0, 0, sg_fold4}, {0x00415060, 0, 1, 0}, {0x00481540, 3, 0, 1, 0, 0, sg_fold3c}, {0x004812a0, 0, 1, 0, 0, 0, sg_small},
    {0x004812c0, 0, 1, 0, 0, 0, sg_small}, {0x004813c0, 1, 1, 0, 0, 0, sg_bool1}, {0x004826a0, 0, 1, 0, 0, 0, sg_boolt},
    {0x00482350, 1, 1, 0, 0, 0, sg_fold1t}, {0x00482360, 0, 1, 0}, {0x004753e1, 6, 0, 1, 0, 0, sg_font}, {0x00438f60, 4, 1, 0},
    {0x00408e70, 1, 0, 1, 0, 0, sg_loadstub}, {0x00408830, 2, 0, 1, 0, 0, sg_savestub}, {0x0040a010, 0, 1, 0},
    {0, 2, 0, 0, 0, 0, sg_kfirst}, {0, 2, 0, 0, 0, 0, sg_knext}, {0, 1, 0, 0, 0, 0, sg_kclose}, {0, 1, 1, 0, 0, 0, sg_vcall},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  for (int i = 0; i < 0x100; i++) g_sg_flags[i] = ((u32 *)FLAGS)[i];
  for (int i = 0; i < 0x60; i++) g_sg_regs[i] = ((u32 *)REGS)[i];
  for (int i = 0; i < SG_NG; i++) g_sg_glob[i] = *(u32 *)g_sg_gl[i];
  u8 *fonts = FONTS;
  for (int i = 0; i < 0x34; i++) g_sg_gd[i] = ((u32 *)0x004a9a98)[i];
  for (int i = 0; i < 0x14; i++) g_sg_gd[0x34 + i] = ((u32 *)0x004a1170)[i];
  u32 iat[3] = {*(u32 *)0x004b5350, *(u32 *)0x004b5330, *(u32 *)0x004b5354};
  enum { NH = sizeof savegame_hooks / sizeof savegame_hooks[0] - 1 };
  int bad = 0;
  for (int it = 0; it < 7200; it++) {
    const Hook *hk = &savegame_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_sg_seed = seed; g_sg_fold = 0; g_sg_tag = 0; g_sg_next = 0; g_sg_ntags = 0; g_sg_nnum = 0; g_sg_nnext = 0;
      for (int i = 0; i < 0x100; i++) ((u32 *)FLAGS)[i] = sg_word();
      for (int i = 0; i < 0x60; i++) ((u32 *)REGS)[i] = sg_rand() & 1 ? sg_r(0, 9) : sg_word();
      for (int i = 0; i < SG_NG; i++) *(u32 *)g_sg_gl[i] = sg_rand() & 1 ? sg_r(0, 3) : sg_word();
      for (int i = 0; i < 0x34; i++) ((u32 *)0x004a9a98)[i] = sg_word();
      for (int i = 0; i < 0x14; i++) ((u32 *)0x004a1170)[i] = sg_word();
      GLOBAL(0x0049f744, u32) = sg_r(0x30, 0x80);
      LANGUAGE = sg_rand() & 7 ? (s32)sg_r(0, 2) : (s32)sg_r(3, 4);
      if (x == 0x004098a0 && LANGUAGE > 2) LANGUAGE = 1;   /* (the original's description buffer is uninitialised otherwise) */
      SHIP_COUNT = (s32)sg_r(0, 6); ARMORY_COUNT = (s32)sg_r(0, 6);
      for (u32 i = 0; i < sizeof g_sg_heap / 4; i++) ((u32 *)g_sg_heap)[i] = sg_word();
      SHIPS = sg_rand() & 3 ? g_sg_heap + 4 : 0; ARMORY = sg_rand() & 3 ? g_sg_heap + 0x404 : 0;
      *(s32 *)g_sg_heap = (s32)sg_r(0, 6); *(s32 *)(g_sg_heap + 0x400) = (s32)sg_r(0, 6);
      for (int sh = 0; sh < 8; sh++) {
        I32(g_sg_ships[sh], 0) = (s32)sg_r(0, 1); I32(g_sg_ships[sh], 4) = (s32)sg_r(0, 8); *(u8 *P32 *)(g_sg_ships[sh] + 8) = g_sg_hp[sh][0];
        for (int k = 0; k < 0x40; k++) ((u32 *)g_sg_hp[sh])[k] = sg_word();
      }
      for (int k = 0; k < 0x30; k++) { g_sg_pil[0][k] = (u8)sg_rand(); g_sg_pil[1][k] = (u8)sg_rand(); g_sg_pil[2][k] = (u8)sg_rand(); }
      for (int k = 0; k < 0x20; k++) { g_sg_call[k] = (u8)('a' + sg_r(0, 25)); g_sg_desc[k] = (char)('A' + sg_r(0, 25)); }
      g_sg_call[0x1f] = 0;
      g_sg_desc[sg_r(0, 0x1f)] = 0;
      for (int k = 0; k < 0x40; k++) g_sg_misn[k] = (u8)sg_rand();
      sg_gump_init();
      SG_SAVED = sg_rand() & 3 ? 0 : 1; SG_LOADED = sg_rand() & 3 ? 0 : (s32)sg_word();
      FONTS = g_sg_fonts;
      for (int k = 0; k < 0x20; k += 4) *(u32 *)(g_sg_fonts + k) = sg_word();
      for (int k = 0; k < 0x150; k += 4) *(u32 *)(g_sg_ff + k) = sg_word();
      sg_iff_init(g_sg_iff);
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      trace_begin(wd, ND);
      *(void *P32 *)0x004b5350 = g_trace_thunks[ND - 4]; *(void *P32 *)0x004b5330 = g_trace_thunks[ND - 3]; *(void *P32 *)0x004b5354 = g_trace_thunks[ND - 2];
      g_sg_vt[0x14] = g_trace_thunks[ND - 1];
      void *fn = s ? hk->fn : (void *)x;
      u32 ret = 0;
      switch (x) {
        case 0x00406f10: case 0x004074a0: ((void(__cdecl *)(u8 *))fn)(g_sg_iff); break;
        case 0x00408830: {
          s32 slot = sg_rand() & 3 ? (s32)sg_r(0, 0x66) : (s32)(sg_rand() & 1 ? 0x65 + sg_r(0, 1) : sg_r(0, 1) * 10 + 9 * sg_r(0, 11));
          if (slot > 0x66) slot = 0x66;
          ret = (u32)((s32(__cdecl *)(s32, char *))fn)(slot, sg_rand() & 1 ? g_sg_desc : 0);
          break;
        }
        case 0x00408e70: ret = (u32)((s32(__cdecl *)(s32))fn)((s32)sg_r(0, 0x66)); break;
        case 0x00409840: case 0x00409890: I32(g_sg_ff, 0) = sg_rand() & 3 ? (s32)sg_r(1, 99) : -1;
          ret = (u32)((s32(__fastcall *)(u8 *))fn)(g_sg_ff); break;
        case 0x00409860: I32(g_sg_ff, 0) = sg_rand() & 1 ? (s32)sg_r(1, 99) : -1;
          ret = (u32)((s32(__thiscall *)(u8 *, const char *))fn)(g_sg_ff, (const char *)0x004a0510); break;
        case 0x004098a0: ret = (u32)((s32(__cdecl *)(void))fn)(); break;
        case 0x00409c40: ret = (u32)((u8 *(__thiscall *)(u8 *, s32, s32, s32))fn)(g_sg_g, (s32)sg_word(), (s32)sg_r(0, 9), (s32)sg_word()) - (u32)g_sg_g; break;
        case 0x00409ff0: ret = (u32)((u8 *(__thiscall *)(u8 *, u32))fn)(g_sg_g, sg_r(0, 3)) - (u32)g_sg_g; break;
        case 0x0040a010: ((void(__fastcall *)(u8 *))fn)(g_sg_g); break;
        case 0x0040a030: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_sg_g, (s32)sg_word(), (s32)sg_word()); break;
        case 0x0040a880: case 0x0040aa40: case 0x0040ac10: case 0x0040ace0:
          if (x == 0x0040ace0) { I32(g_sg_ev, 4) = sg_rand() & 7 ? 1 : 0; static const u8 kc[] = {1, 0xe, 0x1c, 0x1c}; I32(g_sg_ev, 0xc) = (s32)(sg_rand() & 1 ? kc[sg_r(0, 3)] + 0x80 * sg_r(0, 1) : sg_r(0, 0x45)) | (s32)(sg_rand() & 0xff00); }
          ((void(__thiscall *)(u8 *, u8 *))fn)(g_sg_g, g_sg_ev); break;
        default: ((void(__cdecl *)(void))fn)(); break;
      }
      *(u32 *)0x004b5350 = iat[0]; *(u32 *)0x004b5330 = iat[1]; *(u32 *)0x004b5354 = iat[2];
      trace_end();
      h[s] = trace_hash(); st[s] = sg_state(); rv[s] = ret; fo[s] = g_sg_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < 0x100; i++) ((u32 *)FLAGS)[i] = g_sg_flags[i];
  for (int i = 0; i < 0x60; i++) ((u32 *)REGS)[i] = g_sg_regs[i];
  for (int i = 0; i < SG_NG; i++) *(u32 *)g_sg_gl[i] = g_sg_glob[i];
  for (int i = 0; i < 0x34; i++) ((u32 *)0x004a9a98)[i] = g_sg_gd[i];
  for (int i = 0; i < 0x14; i++) ((u32 *)0x004a1170)[i] = g_sg_gd[0x34 + i];
  FONTS = fonts;
  return bad;
}
const Test savegame_tests[] = {{"savegames", t_savegame}, {0}};
#else
const Test savegame_tests[] = {{0}};
#endif
