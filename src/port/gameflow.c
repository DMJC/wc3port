/* The gameflow: the two interpreter stacks, the script loaders (INIT,
   EXIT and the gumps' CODE chunks of a room), the operand decoder and
   the command interpreter, the room loop (Gameflow_LoadScenes), the
   prologue and epilogue scripts, and the simulator and campaign mission
   launches. Ported from the assembly (WC3W.EXE 0x408750-0x408830,
   0x435220-0x4368c9, 0x45ddf0-0x45f60a). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))

#define END 0xface7fffu
#define OP(n) (0xface0000u + (n))
#define CODE ((u32 *)0x004abe08)        /* 0x1200 words */
#define NCODE GLOBAL(0x004a358c, s32)
#define FLAGS ((u32 *)0x004aba08)       /* 0x100 */
#define REGS ((u32 *)0x004ab840)        /* 0x60 */
#define ACC ((u8 *)0x004b0910)
#define RET ((u8 *)0x004ab9c0)
#define STATE GLOBAL(0x004a3580, s32)
#define SCENE_NO GLOBAL(0x004a3584, s32)
#define MISSION_NO GLOBAL(0x004a3588, s32)
#define NEXT_STATE GLOBAL(0x004a3590, s32)
#define HALT GLOBAL(0x004a3594, s32)
#define GUMP_TOP GLOBAL(0x004a7b4c, s32)
#define GUMP_STACK ((u8 *P32 *)0x004b2000)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define ANIM GLOBAL(0x004a7dfc, u8 *P32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)
#define SCENE ((u8 *)0x004b0608)
#define SOUNDS ((u8 *)0x004a9580)
#define SHIP_COUNT GLOBAL(0x004a9ae0, s32)
#define ARMORY_COUNT GLOBAL(0x004a9adc, s32)
#define LO_SHIP GLOBAL(0x004b1870, s32)
#define LO_HP GLOBAL(0x004b1874, s32)
#define PATH_GF ((const char *)0x004aa4c0)
#define PATH_MOVIES ((const char *)0x004aa0d0)
#define EXT_IFF ((const char *)0x0049fb18)
#define SRC_GF ((const char *)0x004a36e0)
#define SRC_EC ((const char *)0x004a5160)

#define T_ROOM 0x4d4f4f52u
#define T_INIT 0x54494e49u
#define T_EXIT 0x54495845u
#define T_CODE 0x45444f43u
#define T_ACTV 0x56544341u
#define T_GUMP 0x504d5547u
#define T_ID 0x5f44495fu
#define T_LOOK 0x4b4f4f4cu
#define T_SCNE 0x454e4353u
#define T_STGE 0x45475453u

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define File_ReadLong ORIG(0x00483e70, u32(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_ReadMemBlock ORIG(0x004860a0, void(__thiscall *)(u8 *, u8 *, s32))
#define File_OpenMemBlock ORIG(0x00486020, s32(__thiscall *)(u8 *, const char *, u8 *))
#define IffWriteFile_ctor ORIG(0x00484230, void *(__fastcall *)(void *))
#define MemBlock_ctor ORIG(0x00484760, u8 *(__fastcall *)(u8 *))
#define MemBlock_dtor ORIG(0x00484780, void(__fastcall *)(u8 *))
#define MemBlock_Alloc ORIG(0x004847c0, s32(__thiscall *)(u8 *, u32))
#define MemBlock_Lock ORIG(0x00484830, void(__thiscall *)(u8 *, s32))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define crt_printf ORIG(0x00491000, int(__cdecl *)(const char *, ...))
#define crt_exit ORIG(0x00490ef0, void(__cdecl *)(s32))
#define crt_remove ORIG(0x0049ac80, int(__cdecl *)(const char *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define GumpNodeList_FindById ORIG(0x004689b0, u8 *(__thiscall *)(u8 *, u32))
#define ScenePalette_Load ORIG(0x0046c420, void(__thiscall *)(u8 *, u8 *, u8 *))
#define Room_LoadExtras ORIG(0x0046c660, void(__thiscall *)(u8 *, u8 *, u8 *))
#define Scene_Free ORIG(0x0046c410, void(__fastcall *)(u8 *))
#define Palette_ApplyFull ORIG(0x0046c6e0, void(__fastcall *)(u8 *))
#define Palette_FindBrightest ORIG(0x00411400, void(__cdecl *)(u8 *))
#define Palette_FindClosestGray ORIG(0x004114a0, void(__cdecl *)(u8 *, s32))
#define Palette_Blackout ORIG(0x0044beb0, void(__fastcall *)(u8 *))
#define AnimScreen_Capture ORIG(0x0044bd40, void(__fastcall *)(u8 *))
#define AnimScreen_FreeBuffer ORIG(0x0044be70, void(__fastcall *)(u8 *))
#define AnimScreen_44bea0 ORIG(0x0044bea0, void(__fastcall *)(u8 *))
#define AnimScreen_44be90 ORIG(0x0044be90, void(__fastcall *)(u8 *))
#define BaseGumpStack_Push ORIG(0x00481970, void(__thiscall *)(u8 *, u32))
#define BaseGumpStack_ClearNoDelete ORIG(0x00452f20, void(__fastcall *)(u8 *))
#define BaseGumpStack_PopNoDelete ORIG(0x00452f50, void(__fastcall *)(u8 *))
#define Dispatcher_ProcessEvents ORIG(0x004821a0, void(__fastcall *)(u8 *))
#define Pointer_Hide ORIG(0x00458b10, void(__fastcall *)(u8 *))
#define Pointer_Show ORIG(0x00458b30, void(__fastcall *)(u8 *))
#define Pointer_Center ORIG(0x00458b50, void(__fastcall *)(u8 *))
#define Pointer_SaveRelPos ORIG(0x00458bc0, void(__fastcall *)(u8 *))
#define Pointer_RestoreRelPos ORIG(0x00458c20, void(__fastcall *)(u8 *))
#define Pointer_SetFrame ORIG(0x00458d00, void(__thiscall *)(u8 *, s32))
#define Sound_439120 ORIG(0x00439120, void(__fastcall *)(u8 *))
#define Sound_439440 ORIG(0x00439440, void(__thiscall *)(u8 *, s32))
#define Sound_CountAllPlaying ORIG(0x00439240, s32(__fastcall *)(u8 *))
#define Music_IsPlaying ORIG(0x00439810, u8(__cdecl *)(void))
#define Music_ResumePrevious ORIG(0x004397e0, void(__cdecl *)(void))
#define WaveStream_StopAll ORIG(0x004393f0, void(__fastcall *)(u8 *))
#define SoundBank_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Audio_LoadBank ORIG(0x0040f4a0, void(__thiscall *)(u8 *, u32))
#define Joystick_Calibrate ORIG(0x00407f90, void(__thiscall *)(u8 *, s32))
#define Keyboard_Poll ORIG(0x00482920, void(__cdecl *)(void))
#define Video_Clear ORIG(0x004826d0, void(__cdecl *)(void))
#define Gump_ResumeSoundsTree ORIG(0x00401850, void(__cdecl *)(u8 *))
#define Gump_ClearHoverHint ORIG(0x00415670, void(__cdecl *)(void))
#define Gump_FindById ORIG(0x00481680, u8 *(__thiscall *)(u8 *, s32))
#define Gump_PurgeImageTree ORIG(0x00401160, void(__thiscall *)(u8 *, s32))
#define Gump_RestoreImageTree ORIG(0x004011a0, void(__thiscall *)(u8 *, s32))
#define Gump_PauseSoundsTree ORIG(0x00401810, void(__cdecl *)(u8 *))
#define Gump_402fe0 ORIG(0x00402fe0, void(__cdecl *)(u8 *))
#define GumpEvent_Set ORIG(0x00482650, u8 *(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u8 *, u32))
#define GumpEvent_dtor ORIG(0x00482690, void(__fastcall *)(u8 *))
typedef struct { u32 w[8]; } GEv;
#define GumpEventQueue_Push ORIG(0x00481a00, void(__thiscall *)(u8 *, GEv))
#define Gameflow_HandleMovie ORIG(0x0040fd20, void(__cdecl *)(s32 *))
#define Pilot_GetLevel ORIG(0x004078e0, u32(__cdecl *)(u32))
#define Pilot_IsUnavailable ORIG(0x004079a0, u32(__cdecl *)(u32))   /* (its whole eax passed on) */
#define GameFlags_Get ORIG(0x00407d00, u32(__cdecl *)(u32))
#define Pilot_AdjustLevel ORIG(0x004077e0, void(__cdecl *)(u32, u32))
#define Pilot_Remove ORIG(0x00407850, void(__cdecl *)(u32))
#define Pilot_SetLevel ORIG(0x00407890, void(__cdecl *)(u32, u32))
#define Pilot_SetUnavailable ORIG(0x00407920, void(__cdecl *)(u32))
#define Pilot_SetAvailable ORIG(0x00407960, void(__cdecl *)(u32))
#define GameFlags_Set ORIG(0x00407ce0, void(__cdecl *)(u32, u32))
#define GameFlags_Fill ORIG(0x00407d10, void(__cdecl *)(u32))
#define Pilot_AddKills ORIG(0x004079f0, void(__cdecl *)(u32, u32, u32))
#define Pilots_ShareKills ORIG(0x00407a40, void(__cdecl *)(u32, u32))
#define Player_AddKills ORIG(0x00407c20, void(__cdecl *)(u32, u32))
#define GameShips_Get ORIG(0x00407d20, u8 *(__cdecl *)(s32))
#define Armory_GetEntry ORIG(0x00407d50, u8 *(__cdecl *)(s32))
#define Hardpoint_SetWeapon ORIG(0x00460980, void(__thiscall *)(u8 *, u32, u32))
#define Game_ChangeCD ORIG(0x004042d0, s32(__cdecl *)(u32))
#define Credits_Play ORIG(0x0041d130, s32(__cdecl *)(const char *, const char *, s32, s32))
#define GameData_Free ORIG(0x00406e80, void(__cdecl *)(void))
#define Mission_Fly ORIG(0x00424c50, s32(__cdecl *)(const char *))
#define SaveGame_Save ORIG(0x00408830, void(__cdecl *)(s32, const char *))
#define SaveGame_Load ORIG(0x00408e70, void(__cdecl *)(s32))
/* the hooks, called through their original addresses */
#define X_Push ORIG(0x00408770, void(__thiscall *)(u8 *, u32))
#define X_Pop ORIG(0x004087a0, u32(__fastcall *)(u8 *))
#define X_Clear ORIG(0x00408810, void(__fastcall *)(u8 *))
#define X_Decode ORIG(0x0045ddf0, u32(__cdecl *)(s32 *))
#define X_Execute ORIG(0x0045df30, s32(__cdecl *)(s32, s32))
#define X_Truncate ORIG(0x004366f0, void(__cdecl *)(s32))
#define X_FindRoom ORIG(0x00436160, void(__cdecl *)(u8 *, s32))
#define X_ExitNumbered ORIG(0x004361f0, void(__cdecl *)(u8 *))
#define X_RunInitCode ORIG(0x00436220, void(__cdecl *)(u8 *))
#define X_LoadExitCode ORIG(0x00436350, void(__cdecl *)(u8 *))
#define X_RunInline ORIG(0x00436480, void(__cdecl *)(u32, ...))
#define X_LoadGumpCode ORIG(0x00436510, void(__cdecl *)(u8 *, u8 *))
#define X_ToTag4 ORIG(0x00436720, u32(__cdecl *)(s32))
#define X_ReadLookup ORIG(0x00436760, void(__cdecl *)(const char *, s32, char *))

/* ---- the stacks: 16 words and a count at +0x40 */
/* 00408750 */
u8 *__fastcall GameflowStack_ctor(u8 *s) { I32(s, 0x40) = 0; return s; }
/* 00408770 */
void __thiscall GameflowStack_Push(u8 *s, u32 v) {
  s32 n = I32(s, 0x40);
  if (n < 16) { ((u32 *)s)[n] = v; I32(s, 0x40) = n + 1; return; }
  FatalError((const char *)0x0049fe88, (const char *)0x0049fea4, 0x2e);
}
/* 004087a0 */
u32 __fastcall GameflowStack_Pop(u8 *s) {
  s32 n = I32(s, 0x40);
  if (n > 0) { I32(s, 0x40) = --n; return ((u32 *)s)[n]; }
  FatalError((const char *)0x0049fec4, (const char *)0x0049fea4, 0x40);
  return 0;
}
/* 004087d0 */
u32 __fastcall GameflowStack_Top(u8 *s) {
  s32 n = I32(s, 0x40);
  if (n > 0) return ((u32 *)s)[n - 1];
  FatalError((const char *)0x0049fee0, (const char *)0x0049fea4, 0x52);
  return 0;
}
/* 00408800 */
s32 __fastcall GameflowStack_Count(u8 *s) { return I32(s, 0x40); }
/* 00408810 */
void __fastcall GameflowStack_Clear(u8 *s) { while (I32(s, 0x40) > 0) X_Pop(s); }

/* ---- the code store */
/* 004366f0: the words from n on cleared to -1, n words kept */
void __cdecl Gameflow_TruncateCode(s32 n) {
  if (n < 0x1200) for (s32 i = n; i < 0x1200; i++) CODE[i] = 0xffffffffu;
  NCODE = n;
}
static void code_put(u32 v) { CODE[NCODE++] = v; }
static void code_room(u8 *iff, s32 line) {
  if (NCODE + 1 >= 0x1200) {
    if (iff) File_Close(iff);
    FatalError((const char *)0x004a37e8, SRC_GF, line);
  }
}
/* the CODE chunk's words appended (the file past it) */
static void read_code(u8 *iff, s32 line) {
  while (I32(iff, 0x90) + I32(iff, 0x94) + 8 > I32(iff, 0x60)) {
    code_room(iff, line);
    u32 w = File_ReadLong(iff);
    code_put(w);
  }
  I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8;
}
static s32 in_form(u8 *iff, u32 tag) {
  u8 *f = *(u8 *P32 *)(iff + 0x88);
  return f && U32(f, 0xc) == tag;
}
/* a script form (INIT or EXIT) run and dropped */
static void run_form(u8 *iff, u32 tag, const char *nocode, s32 l_nocode, s32 l_full) {
  s32 start = NCODE;
  if (!in_form(iff, tag) && !IffFile_FindForm(iff, tag, 0)) return;
  if (!IffFile_FindChunk(iff, T_CODE, 0)) {
    File_Close(iff);
    FatalError(nocode, SRC_GF, l_nocode);
  } else read_code(iff, l_full);
  code_put(END);
  X_Execute(start, -1);
  X_Truncate(start);
  IffFile_ExitForm(iff);
}
/* 00436220 */
void __cdecl Gameflow_RunInitCode(u8 *iff) { run_form(iff, T_INIT, (const char *)0x004a37c4, 0x433, 0x428); }
/* 00436350 */
void __cdecl Gameflow_LoadExitCode(u8 *iff) { run_form(iff, T_EXIT, (const char *)0x004a3824, 0x466, 0x45b); }

/* 00436480: the words up to the end marker run as a script */
void __cdecl Gameflow_RunInline(u32 w, ...) {
  __builtin_va_list ap;
  s32 start = NCODE;
  __builtin_va_start(ap, w);
  while (w != END) {
    code_room(0, 0x48d);
    code_put(w);
    w = __builtin_va_arg(ap, u32);
  }
  __builtin_va_end(ap);
  code_put(w);
  X_Execute(start, -1);
  X_Truncate(start);
}

/* 00436510: each GUMP form's CODE stored once, its start in the gump (+0x44) */
void __cdecl Gameflow_LoadGumpCode(u8 *iff, u8 *scene) {
  u8 *g = 0;   /* (the original's is an uninitialised local until the first _ID_) */
  if (U32(*(u8 *P32 *)(iff + 0x88), 0xc) != T_ACTV && !IffFile_FindForm(iff, T_ACTV, 0)) return;
  if (!IffFile_FindForm(iff, T_GUMP, 1)) { IffFile_ExitForm(iff); return; }
  do {
    if (IffFile_FindChunk(iff, T_ID, 0)) {
      u32 id = File_ReadLong(iff);
      I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8;
      g = GumpNodeList_FindById(scene, id);
      if (!g) { File_Close(iff); FatalError((const char *)0x004a388c, id, SRC_GF, 0x4bc); }
    } else {
      File_Close(iff);
      FatalError((const char *)0x004a386c, SRC_GF, 0x4c1);
    }
    if (I32(g, 0x44) == -1) {
      if (IffFile_FindChunk(iff, T_CODE, 0)) {
        I32(g, 0x44) = NCODE;
        read_code(iff, 0x4d8);
        code_put(END);
      } else {
        File_Close(iff);
        FatalError((const char *)0x004a3848, SRC_GF, 0x4e7);
      }
    }
    IffFile_ExitForm(iff);
  } while (IffFile_FindForm(iff, T_GUMP, 1));
  IffFile_ExitForm(iff);
}

/* 00436720: 0-9999 as four ASCII digits, else -1 */
u32 __cdecl Int_ToTag4(s32 n) {
  char b[8];
  if (n < 0 || n > 9999) return 0xffffffffu;
  crt_sprintf(b, (const char *)0x004a38b4, n);
  return *(u32 *)b;
}

/* 004361f0: out of a numbered (room) form */
void __cdecl Iff_ExitNumberedForm(u8 *iff) {
  s32 t = I32(*(u8 *P32 *)(iff + 0x88), 0xc);
  if (t >= 0x30303030 && t <= 0x39393939) IffFile_ExitForm(iff);
}

/* 00436160: into ROOM / <room number> */
void __cdecl Gameflow_FindRoom(u8 *iff, s32 room) {
  if (U32(*(u8 *P32 *)(iff + 0x88), 0xc) != T_ROOM && !IffFile_FindForm(iff, T_ROOM, 0)) return;
  u32 t = X_ToTag4(room);
  if (t == 0xffffffffu) { File_Close(iff); FatalError((const char *)0x004a37a0, room, SRC_GF, 0x3f9); }
  if (!IffFile_FindForm(iff, t, 0)) { File_Close(iff); FatalError((const char *)0x004a3770, room, SRC_GF, 0x3ff); }
}

/* 00436760: entry n of a LOOK file (at most 9 bytes) read into out */
void __cdecl Gameflow_ReadLookup(const char *name, s32 n, char *out) {
  u8 f[0xf4];
  u8 *iff = f;
  char *path = (char *)f + 0xa4;
  IffFile_ctor(iff);
  Path_Build(path, PATH_GF, name, EXT_IFF);
  File_Open(iff, path, 1, 1, 0);
  if (!IffFile_FindForm(iff, T_LOOK, 0)) { File_Close(iff); FatalError((const char *)0x004a1028, SRC_GF, 0x533); }
  u32 t = X_ToTag4(n);
  if (t == 0xffffffffu) { File_Close(iff); FatalError((const char *)0x004a3924, n, SRC_GF, 0x53c); }
  if (IffFile_FindChunk(iff, t, 0)) {
    if (I32(iff, 0x90) > 9) { File_Close(iff); FatalError((const char *)0x004a38ec, SRC_GF, 0x545); }
    I32(iff, 0x60) = I32(iff, 0x94) + 8;
    File_Read(iff, out, I32(iff, 0x90));
    I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8;
  } else {
    File_Close(iff);
    FatalError((const char *)0x004a38bc, n, SRC_GF, 0x54e);
  }
  File_Close(iff);
  File_dtor(iff);
}

/* ---- the prologue and epilogue scripts */
/* 00435220 */
void __cdecl Gameflow_RunPrologue(void) {
  u8 f[0xf4];
  u8 *iff = f;
  char *path = (char *)f + 0xa4;
  IffFile_ctor(iff);
  STATE = 2;
  if (NEXT_STATE == 1) NEXT_STATE = -1;
  Path_Build(path, PATH_GF, (const char *)0x004a359c, EXT_IFF);
  if (File_Open(iff, path, 1, 0, 0) == 1) {
    X_Truncate(0);
    X_Clear(ACC);
    X_Clear(RET);
    X_RunInitCode(iff);
    File_Close(iff);
  }
  if (NEXT_STATE != -1 && NEXT_STATE != 1) STATE = NEXT_STATE;
  File_dtor(iff);
}
/* 004352e0 */
void __cdecl Gameflow_SetStartState(void) {
  STATE = 4;
  if (NEXT_STATE != -1 && NEXT_STATE != 2) STATE = NEXT_STATE;
}
/* 00435e70: the EXIT script, the game data freed, and out */
void __cdecl Gameflow_RunEpilogue(void) {
  u8 f[0xf4];
  u8 *iff = f;
  char *path = (char *)f + 0xa4;
  IffFile_ctor(iff);
  Path_Build(path, PATH_GF, (const char *)0x004a3738, EXT_IFF);
  if (File_Open(iff, path, 1, 0, 0) == 1) {
    X_Truncate(0);
    X_Clear(ACC);
    X_Clear(RET);
    X_LoadExitCode(iff);
    File_Close(iff);
  }
  GameData_Free();
  Video_Clear();
  crt_printf((const char *)0x004a370c);
  crt_exit(0);
  File_dtor(iff);
}

/* ---- the missions */
static void mission_name(char *name, s32 n) {
  if (GLOBAL(0x0049f720, u8)) {
    crt_strncpy(name, (const char *)0x0049f720, 9);
    GLOBAL(0x0049f720, u8) = 0;
  } else X_ReadLookup((const char *)0x004a3744, n, name);
}
static void after_mission(s32 r) {
  if (r == -1) { STATE = 0; NEXT_STATE = -1; }
  else if (NEXT_STATE != -1) STATE = NEXT_STATE;
}
/* 00435f20: a simulator mission, the registers kept round it */
void __cdecl Simulator_FlyMission(void) {
  char name[12];
  STATE = 4;
  mission_name(name, I32(REGS, 0x9c));
  u32 *keep = (u32 *)Mem_Alloc(0x180);
  for (int i = 0; i < 0x60; i++) keep[i] = REGS[i];
  s32 mission = MISSION_NO;
  I32(REGS, 0x94) = 1;
  I32(REGS, 0x80) = 0;
  MISSION_NO = I32(REGS, 0x9c);
  I32(REGS, 0x58) = -1; I32(REGS, 0x5c) = -1;
  I32(REGS, 0x88) = 0;
  I32(REGS, 0x60) = -1;
  s32 r = Mission_Fly(name);
  s32 r12 = I32(REGS, 0x30);
  I32(REGS, 0x34) = r;
  GLOBAL(0x004a11d0, s32) = I32(REGS, 0x80) + I32(REGS, 0x88);
  MISSION_NO = mission;
  I32(REGS, 0x94) = 0;
  for (int i = 0; i < 0x60; i++) REGS[i] = keep[i];
  Mem_Free(keep);
  SCENE_NO = I32(REGS, 0x98);
  REGS[3] = 9;
  if (SCENE_NO == 0xc) I32(REGS, 0x30) = r12;
  after_mission(r);
}
/* 00436080: a campaign mission, the game saved first (and reloaded on 7) */
void __cdecl Campaign_FlyMission(void) {
  char name[12];
  STATE = 4;
  SaveGame_Save(0x66, (const char *)0x004a3760);
  mission_name(name, MISSION_NO);
  s32 r = Mission_Fly(name);
  I32(REGS, 0x34) = r;
  after_mission(r);
  if (I32(REGS, 0x34) == 7) {
    SaveGame_Load(0x66);
    STATE = 5;
    NEXT_STATE = -1;
    I32(REGS, 0x28) = 0;
    return;
  }
  crt_remove((const char *)0x004a3750);
}

/* ---- the operand decoder */
/* 0045ddf0 */
u32 __cdecl Gameflow_DecodeOperand(s32 *pc) {
  s32 i = *pc;
  u32 v = CODE[i];
  *pc = i + 1;
  switch (v) {
    case OP(0x0b): return FLAGS[X_Decode(pc)];
    case OP(0x0c): return REGS[X_Decode(pc)];
    case OP(0x0d): return (u32)SCENE_NO;
    case OP(0x12): *pc = i + 2; return CODE[i + 1];
    case OP(0x14): return X_Pop(ACC);
    case OP(0x3d): return Pilot_GetLevel(X_Decode(pc));
    case OP(0x40): return Pilot_IsUnavailable(X_Decode(pc));
    case OP(0x45): return GameFlags_Get(X_Decode(pc));
    case OP(0x54): return GLOBAL(0x0049f72c, u32);
  }
  return v;
}

/* ---- the interpreter */
static u8 *top_gump(void) { return GUMP_TOP != -1 ? GUMP_STACK[GUMP_TOP] : 0; }
/* an event to the top gump (id -1) or one of its gumps */
static void gump_event(u8 *top, s32 id, u32 a, u32 b, u32 c, const char *err, s32 line) {
  u8 ev[0x20], *t;
  u32 type;
  if (id == -1) { t = top; type = 0x200; }
  else {
    t = Gump_FindById(top, id);
    if (!t) { FatalError(err, id, SRC_EC, line); return; }
    type = 0x100;
  }
  GEv e = *(GEv *)GumpEvent_Set(ev, type, a, b, c, 0, t, 0);
  GumpEventQueue_Push(EVQ, e);
  GumpEvent_dtor(ev);
}
static void push(u32 v) { X_Push(ACC, v); }
static u32 pop(void) { return X_Pop(ACC); }
static s32 hp_status(u8 *ship, s32 o) { return I32(*(u8 *P32 *)(ship + 8) + o, 0x1c); }

/* 0045df30: from ip, at most n commands (n < 0: to the end marker); the ip returned */
s32 __cdecl Gameflow_ExecuteCommand(s32 ip, s32 n) {
  s32 redraw = 0;
  if (ip < 0 || ip >= 0x1200) FatalError((const char *)0x004a5138, SRC_EC, 0xf6);
  u8 *top = top_gump();
  if (CODE[ip] != END) {
    while (n != 0) {
      s32 at = ip;
      u32 op = CODE[ip++] - 0xface0000u;
      u32 a, b, c, d;
      s32 x, y;
      switch (op) {
        case 0x00: case 0x0b: case 0x0c: case 0x0d: case 0x12: case 0x14: case 0x17: case 0x2e:
        case 0x30: case 0x3d: case 0x40: case 0x45: case 0x54: case 0x5d: case 0x5e:
          break;
        case 0x01: HALT = 1; break;
        case 0x02: a = X_Decode(&ip); b = X_Decode(&ip); NEXT_STATE = (s32)a; HALT = 1; STATE = (s32)b; break;
        case 0x03: STATE = (s32)X_Decode(&ip); break;
        case 0x04: SCENE_NO = (s32)X_Decode(&ip); break;
        case 0x05: a = X_Decode(&ip); MISSION_NO = (s32)a; REGS[0x28] = a; break;
        case 0x06: REGS[3] = X_Decode(&ip); break;
        case 0x07:
          a = X_Decode(&ip); b = X_Decode(&ip);
          if ((s32)a < 0 || (s32)a >= 0x100) FatalError((const char *)0x004a5104, SRC_EC, 0x153);
          FLAGS[a] = b;
          break;
        case 0x08:
          a = X_Decode(&ip); b = X_Decode(&ip);
          if ((s32)a < 0 || (s32)a >= 0x60) FatalError((const char *)0x004a50cc, SRC_EC, 0x163);
          REGS[a] = b;
          break;
        case 0x09:
          a = X_Decode(&ip); b = X_Decode(&ip);
          if ((s32)a < 0 || (s32)a >= 0x60) FatalError((const char *)0x004a5090, SRC_EC, 0x173);
          if ((s32)b < 0 || (s32)b >= 0x100) FatalError((const char *)0x004a5058, SRC_EC, 0x178);
          FLAGS[b] = REGS[a];
          break;
        case 0x0a:
          a = X_Decode(&ip); b = X_Decode(&ip);
          if ((s32)a < 0 || (s32)a >= 0x100) FatalError((const char *)0x004a5020, SRC_EC, 0x188);
          if ((s32)b < 0 || (s32)b >= 0x60) FatalError((const char *)0x004a4fe4, SRC_EC, 0x18d);
          REGS[b] = FLAGS[a];
          break;
        case 0x0e:
          a = X_Decode(&ip); b = X_Decode(&ip);
          if ((s32)a < 0 || (s32)a >= 0x100) FatalError((const char *)0x004a5104, SRC_EC, 0x1a9);
          FLAGS[a] += b;
          break;
        case 0x0f:
          a = X_Decode(&ip); b = X_Decode(&ip);
          if ((s32)a < 0 || (s32)a >= 0x60) FatalError((const char *)0x004a50cc, SRC_EC, 0x1b9);
          REGS[a] += b;
          break;
        case 0x10: for (int i = 0; i < 0x100; i++) FLAGS[i] = 0; break;
        case 0x11: for (int i = 0; i < 0x60; i++) REGS[i] = 0; break;
        case 0x13: push(X_Decode(&ip)); break;
        case 0x15: X_Clear(ACC); break;
        case 0x16:   /* if: skipped to the matching end when the accumulator is 0 */
          if (REGS[0] == 0) {
            s32 depth = 1;
            do {
              u32 w = CODE[ip];
              if (w == END) break;
              if (w == OP(0x16)) depth++;
              else if (w == OP(0x17)) depth--;
              ip++;
            } while (depth);
          }
          break;
        case 0x18: REGS[0] = pop(); break;
        case 0x19: REGS[0] = REGS[0] == 0; break;
        case 0x1a: X_Push(RET, (u32)at); break;
        case 0x1b: a = X_Pop(RET); if (REGS[1]) ip = (s32)a; break;
        case 0x1c: ip = (s32)X_Pop(RET) + 1; break;
        case 0x1d: a = pop(); REGS[0] = a; REGS[1] = a; break;
        case 0x1e: push(pop() == 0); break;
        case 0x1f: x = (s32)pop(); y = (s32)pop(); push(x == y); break;
        case 0x20: x = (s32)pop(); y = (s32)pop(); push(x < y); break;
        case 0x21: x = (s32)pop(); y = (s32)pop(); push(x <= y); break;
        case 0x22: x = (s32)pop(); y = (s32)pop(); push(x > y); break;
        case 0x23: x = (s32)pop(); y = (s32)pop(); push(x >= y); break;
        case 0x24: x = (s32)pop(); y = (s32)pop(); push(x && y); break;
        case 0x25: x = (s32)pop(); y = (s32)pop(); push(x || y); break;
        case 0x26: x = (s32)pop(); y = (s32)pop(); push(!x != !y); break;
        case 0x27: x = (s32)pop(); y = (s32)pop(); push((u32)(y + x)); break;
        case 0x28: x = (s32)pop(); y = (s32)pop(); push((u32)(x - y)); break;
        case 0x29: x = (s32)pop(); y = (s32)pop(); push((u32)(x * y)); break;
        case 0x2a: x = (s32)pop(); y = (s32)pop(); push((u32)(x / y)); break;
        case 0x2b: x = (s32)pop(); y = (s32)pop(); push((u32)(x % y)); break;
        case 0x2c:
          a = X_Decode(&ip); b = X_Decode(&ip); c = X_Decode(&ip);
          if (top) gump_event(top, (s32)a, b, c, 0xffffffffu, (const char *)0x004a4f9c, 0x341);
          break;
        case 0x2d:   /* a movie (the operands read by the movie code) */
          if (GLOBAL(0x004a0fe4, s32) == -1 || GLOBAL(0x004a0fe8, s32) != 0) {
            Pointer_Hide(POINTER);
            AnimScreen_44bea0(ANIM);
            if (top) {
              Gump_PurgeImageTree(top, 1);
              if (top) Gump_PauseSoundsTree(top);
            }
          }
          ip--;
          Gameflow_HandleMovie(&ip);
          if (GLOBAL(0x004a0fe4, s32) > 1) {
            GLOBAL(0x004a0fe8, s32) = 0;
            GLOBAL(0x004a0fe4, s32)--;
            break;
          }
          GLOBAL(0x004a0fe4, s32) = -1;
          if (top) Gump_RestoreImageTree(top, 1);
          AnimScreen_44be90(ANIM);
          GLOBAL(0x004a3574, u8) = 1;
          if (top) Gump_402fe0(top);
          redraw = 1;
          break;
        case 0x2f: while (CODE[ip] != OP(0x30) && CODE[ip] != END) ip++; break;
        case 0x31: ip++; break;
        case 0x32:
          a = X_Decode(&ip); b = X_Decode(&ip);
          if (top) gump_event(top, (s32)a, b, 0, 1, (const char *)0x004a4f58, 0x3d5);
          break;
        case 0x33:
          a = X_Decode(&ip);
          if (top) gump_event(top, (s32)a, 0, 0, 2, (const char *)0x004a4f14, 0x3f6);
          break;
        case 0x34:
          a = X_Decode(&ip);
          if (top) gump_event(top, (s32)a, 0, 0, 3, (const char *)0x004a4ed0, 0x417);
          break;
        case 0x35:
          a = X_Decode(&ip);
          if (top) gump_event(top, (s32)a, 0, 0, 4, (const char *)0x004a4e88, 0x438);
          break;
        case 0x36:
          a = X_Decode(&ip); b = X_Decode(&ip);
          if (top) gump_event(top, (s32)a, b, 0, 5, (const char *)0x004a4e40, 0x45a);
          break;
        case 0x37: case 0x38: {   /* hide, show */
          a = X_Decode(&ip);
          if (!top) break;
          u8 *g = Gump_FindById(top, (s32)a);
          if (g) NAT(*(void(__fastcall *P32 *)(u8 *))(*(u8 *P32 *)g + (op == 0x37 ? 0x38 : 0x3c)))(g);
          else if (op == 0x37) FatalError((const char *)0x004a4dfc, a, SRC_EC, 0x473);
          else FatalError((const char *)0x004a4db8, a, SRC_EC, 0x48e);
          REGS[2] = 1;
          break;
        }
        case 0x39: {   /* a background frame (two-state gumps) */
          a = X_Decode(&ip); b = X_Decode(&ip);
          if (!top) break;
          u8 *g = Gump_FindById(top, (s32)a);
          if (!g) { FatalError((const char *)0x004a4d68, a, SRC_EC, 0x4b1); break; }
          if (I32(g, 0x48) != 2) break;
          NAT(*(void(__thiscall *P32 *)(u8 *, u32))(*(u8 *P32 *)g + 0x48))(g, b);
          REGS[2] = 1;
          break;
        }
        case 0x3a: a = X_Decode(&ip); b = X_Decode(&ip); Pilot_AdjustLevel(a, b); break;
        case 0x3b: Pilot_Remove(X_Decode(&ip)); break;
        case 0x3c: a = X_Decode(&ip); b = X_Decode(&ip); Pilot_SetLevel(a, b); break;
        case 0x3e: Pilot_SetUnavailable(X_Decode(&ip)); break;
        case 0x3f: Pilot_SetAvailable(X_Decode(&ip)); break;
        case 0x44: a = X_Decode(&ip); b = X_Decode(&ip); GameFlags_Set(a, b); break;
        case 0x46: GameFlags_Fill(0); break;
        case 0x4a:   /* a hardpoint's state */
          a = X_Decode(&ip); b = X_Decode(&ip); c = X_Decode(&ip);
          if ((s32)a < 0 || (s32)a >= SHIP_COUNT || (s32)b < 0) break;
          if ((s32)b >= I32(GameShips_Get((s32)a), 4) || (s32)c < 0 || (s32)c >= 3) break;
          I32(*(u8 *P32 *)(GameShips_Get((s32)a) + 8) + b * 0x20, 0x1c) = (s32)c;
          break;
        case 0x4b:   /* a hardpoint's weapon */
          a = X_Decode(&ip); b = X_Decode(&ip); c = X_Decode(&ip); d = X_Decode(&ip);
          if ((s32)a < 0 || (s32)a >= SHIP_COUNT || (s32)b < 0) break;
          if ((s32)b >= I32(GameShips_Get((s32)a), 4) || (s32)c < 0 || (s32)c >= ARMORY_COUNT) break;
          Hardpoint_SetWeapon(*(u8 *P32 *)(GameShips_Get((s32)a) + 8) + b * 0x20, c, d);
          break;
        case 0x4c: case 0x4d:
          a = X_Decode(&ip);
          if ((s32)a >= 0 && (s32)a < SHIP_COUNT) I32(GameShips_Get((s32)a), 0) = op == 0x4c;
          break;
        case 0x4e: case 0x4f:
          a = X_Decode(&ip);
          if ((s32)a >= 0 && (s32)a < ARMORY_COUNT) I32(Armory_GetEntry((s32)a), 4) = op == 0x4e;
          break;
        case 0x50: {   /* the loadout ship, its hardpoint kept on a visible one */
          a = X_Decode(&ip);
          if ((s32)a >= 0 && (s32)a < SHIP_COUNT) LO_SHIP = (s32)a;
          u8 *s = GameShips_Get(LO_SHIP);
          s32 cnt = I32(s, 4);
          if (cnt > LO_HP && hp_status(s, LO_HP * 0x20) <= 1) break;
          LO_HP = cnt - 1;
          s32 o = LO_HP * 0x20;
          if (hp_status(s, o) > 1) {
            do {
              if (o < 0) break;
              o -= 0x20;
              LO_HP--;
            } while (hp_status(s, o) > 1);
          }
          if (LO_HP < 0) FatalError((const char *)0x004a4d30, LO_SHIP, SRC_EC, 0x5ac);
          break;
        }
        case 0x51:
          a = X_Decode(&ip);
          if ((s32)a >= 0 && (s32)a < I32(GameShips_Get(LO_SHIP), 4)) LO_HP = (s32)a;
          break;
        case 0x52: WaveStream_StopAll(SOUNDS); X_Decode(&ip); break;
        case 0x53:   /* a CD change */
          a = X_Decode(&ip);
          X_RunInline(OP(0x38), 7, END);
          X_RunInline(OP(0x37), (u32)-3, END);
          I32(top, 0x40) = 1;
          NAT(*(void(__fastcall *P32 *)(u8 *))*(u8 *P32 *)ANIM)(ANIM);
          x = Game_ChangeCD(a);
          REGS[0xb] = x > 0;
          if (REGS[0xb] == 0) {
            if (GLOBAL(0x0049f280, s32) == 0) SoundBank_Play(SOUNDS, 0xeaea001bu, 0x8000, GLOBAL(0x0049f278, s32), 0);
            X_RunInline(OP(0x37), 7, END);
            X_RunInline(OP(0x38), (u32)-3, END);
          } else {
            Audio_LoadBank((u8 *)0x004a9578, GLOBAL(0x004b0968, u8));
            Music_ResumePrevious();
          }
          break;
        case 0x55: GLOBAL(0x0049f72c, u32) = X_Decode(&ip); break;
        case 0x56: GLOBAL(0x004a0fe0, s32) = 1; break;
        case 0x57: GLOBAL(0x004a0fe0, s32) = 0; break;
        case 0x58:
          a = X_Decode(&ip);
          if ((s32)a > 0) { GLOBAL(0x004a0fe8, s32) = 1; GLOBAL(0x004a0fe4, s32) = (s32)a; }
          break;
        case 0x59: a = X_Decode(&ip); b = X_Decode(&ip); c = X_Decode(&ip); Pilot_AddKills(a, b, c); break;
        case 0x5a: a = X_Decode(&ip); b = X_Decode(&ip); Pilots_ShareKills(a, b); break;
        case 0x5b: a = X_Decode(&ip); b = X_Decode(&ip); Player_AddKills(a, b); break;
        case 0x5c: while (CODE[ip] != OP(0x5d) && CODE[ip] != END) ip++; break;
        case 0x5f: {   /* the credits */
          char iffp[0x50], wavp[0x50];
          Path_Build(iffp, PATH_MOVIES, (const char *)0x004a4d28, EXT_IFF);
          Path_Build(wavp, PATH_MOVIES, (const char *)0x004a4d28, (const char *)0x004a4d20);
          s32 snd = GLOBAL(0x004a3a48, u8) && GLOBAL(0x0049f280, s32) == 0;
          I32(REGS, 0xe4) = Credits_Play(iffp, wavp, snd, 1);
          redraw = 1;
          break;
        }
        case 0x60:   /* joystick calibration */
          Video_Clear();
          Joystick_Calibrate((u8 *)0x004a957c, -1);
          Pointer_Center(POINTER);
          Keyboard_Poll();
          redraw = 1;
          break;
        case 0x61:
          if (GLOBAL(0x004a4cdc, u8)) {
            char p[0x50];
            Path_Build(p, PATH_GF, (const char *)0x004a4d14, EXT_IFF);
            I32(REGS, 0xe4) = Credits_Play(p, 0, 0, 1);
            GLOBAL(0x004a4cdc, u8) = 0;
            redraw = 1;
          }
          break;
        default:
          FatalError((const char *)0x004a4ce0, CODE[ip - 1], SRC_EC, 0x69a);
          break;
      }
      if (n > 0) n--;
      if (CODE[ip] == END) break;
    }
  }
  if (redraw) {
    if (GLOBAL(0x004a0fec, s32)) GLOBAL(0x004a4048, u8) = 1;
    else GLOBAL(0x004a0fec, s32) = 1;
    if (top) I32(top, 0x40) = 1;
  }
  return ip;
}

/* ---- the room loop */
static void fade_scene(void) {
  Palette_Blackout(ANIM);
  Video_Clear();
  Palette_ApplyFull(SCENE);
  Palette_FindBrightest(SCENE + 4);
  Palette_FindClosestGray(SCENE + 4, 0x1f);
}
static void reset_pointer(void) {
  I32(POINTER, 0x18) = -1;
  I32(POINTER, 0x1c) = -1;
  Pointer_SetFrame(POINTER, 0);
}
/* the file's inline-constructed fields (the original builds it in place) */
static void file_init(u8 *f) {
  I32(f, 0x78) = 0; I32(f, 0x7c) = 0; I32(f, 0x6c) = 0;
  U8(f, 0x4f) = 0; U8(f, 0) = 0; U8(f, 0x74) = 0;
}
/* the whole file read into a memory block and opened from it */
static void open_from_memory(u8 *iff, u8 *file, u8 *mb, char *path) {
  file_init(file);
  File_Open(file, path, 1, 1, 0);
  MemBlock_Alloc(mb, (u32)I32(file, 0x64));
  File_ReadMemBlock(file, mb, I32(file, 0x64));
  MemBlock_Lock(mb, 1);
  File_dtor(file);
  File_OpenMemBlock(iff, path, mb);
}
static s32 has_form(u8 *iff, u32 tag) { return IffFile_FindForm(iff, tag, 0); }
static void either_form(u8 *a, u8 *b, u32 tag, void(__cdecl *fn)(u8 *)) {
  if (has_form(a, tag)) fn(a);
  else if (has_form(b, tag)) fn(b);
}
static void load_room(u8 *scn, u8 *stg, u8 *pal, s32 fatal) {
  if (fatal) {
    if (has_form(stg, T_ROOM)) {
      X_FindRoom(stg, REGS[3]);
      ScenePalette_Load(SCENE, stg, pal);
    } else { File_Close(stg); FatalError((const char *)0x004a35dc, SRC_GF, 0x155); }
    if (has_form(scn, T_ROOM)) {
      X_FindRoom(scn, REGS[3]);
      Room_LoadExtras(SCENE, scn, pal);
    } else { File_Close(scn); FatalError((const char *)0x004a35a8, SRC_GF, 0x15f); }
  } else {
    X_ExitNumbered(stg);
    X_FindRoom(stg, REGS[3]);
    ScenePalette_Load(SCENE, stg, pal);
    X_ExitNumbered(scn);
    X_FindRoom(scn, REGS[3]);
    Room_LoadExtras(SCENE, scn, pal);
  }
  BaseGumpStack_Push(EVQ, U32(*(u8 *P32 *)SCENE, 8));
}

/* 00435300: the scene's rooms run until the script halts */
void __cdecl Gameflow_LoadScenes(void) {
  u8 F[0x38c];
  u8 *mbB = F + 0xc, *mbA = F + 0x18, *scn = F + 0x30, *stg = F + 0xd4, *file = F + 0x178, *pal = F + 0x1f8;
  char *name = (char *)F + 0x24, *p1 = (char *)F + 0x29c, *p2 = (char *)F + 0x2ec, *p3 = (char *)F + 0x33c;
  MemBlock_ctor(mbA);
  MemBlock_ctor(mbB);
  IffFile_ctor(scn);
  IffFile_ctor(stg);
  IffWriteFile_ctor(pal);
  STATE = 0;
  HALT = 0;
  X_ReadLookup((const char *)0x004a3700, SCENE_NO, name);
  Path_Build(p1, PATH_GF, name, EXT_IFF);
  open_from_memory(scn, file, mbA, p1);
  if (!IffFile_FindForm(scn, T_SCNE, 0)) { File_Close(scn); FatalError((const char *)0x004a36b0, SRC_GF, 0xf3); }
  if (IffFile_FindChunk(scn, T_STGE, 0)) {
    if (I32(scn, 0x90) > 9) { File_Close(scn); FatalError((const char *)0x004a3678, SRC_GF, 0x100); }
    I32(scn, 0x60) = I32(scn, 0x94) + 8;
    File_Read(scn, name, I32(scn, 0x90));
    I32(scn, 0x60) = ((I32(scn, 0x90) + 1) & ~1) + I32(scn, 0x94) + 8;
    Path_Build(p2, PATH_GF, name, EXT_IFF);
    open_from_memory(stg, file, mbB, p2);
    if (!IffFile_FindForm(stg, T_STGE, 0)) { File_Close(stg); FatalError((const char *)0x004a3648, SRC_GF, 0x11e); }
  } else { File_Close(scn); FatalError((const char *)0x004a3618, SRC_GF, 0x123); }
  X_Truncate(0);
  X_Clear(ACC);
  X_Clear(RET);
  if (NEXT_STATE != 4) either_form(scn, stg, T_INIT, X_RunInitCode);
  else NEXT_STATE = -1;
  if (HALT) goto done;
  Path_Build(p3, PATH_GF, (const char *)0x004a3610, (const char *)0x004a10a8);
  File_Open(pal, p3, 1, 1, 0);
  U8(pal, 0x74) |= 1;
  load_room(scn, stg, pal, 1);
  either_form(scn, stg, T_INIT, X_RunInitCode);
  if (HALT) goto out;
  X_LoadGumpCode(scn, SCENE);
  X_LoadGumpCode(stg, SCENE);
  if (!((GLOBAL(0x004ab868, s32) || GLOBAL(0x004ab920, s32)) && GLOBAL(0x004ab86c, s32) == 0)) fade_scene();
  GLOBAL(0x004ab86c, s32) = 0;
  GLOBAL(0x004ab868, s32) = 0;
  GLOBAL(0x004ab920, s32) = 0;
  GLOBAL(0x004a4048, u8) = 0;
  AnimScreen_Capture(ANIM);
  Pointer_RestoreRelPos(POINTER);
  Pointer_Show(POINTER);
  reset_pointer();
  Sound_439120(SOUNDS);
  Dispatcher_ProcessEvents(EVQ);
  s32 room = (s32)REGS[3];
  REGS[2] = 0;
  GLOBAL(0x004a3578, u8) = 1;
  while (!HALT) {
    if (GLOBAL(0x004a4048, u8)) fade_scene();
    GLOBAL(0x004a3598, u8) = room >= 8 && room <= 0xb;
    if (GLOBAL(0x004a3574, u8) && GLOBAL(0x004ab868, s32) == 0) {
      Pointer_Show(POINTER);
      GLOBAL(0x004a3574, u8) = 0;
    }
    NAT(*(void(__fastcall *P32 *)(u8 *))*(u8 *P32 *)ANIM)(ANIM);
    GLOBAL(0x004a4048, u8) = 0;
    if (GLOBAL(0x0049f284, s32)) Gump_ResumeSoundsTree(top_gump());
    if (GLOBAL(0x004a3a94, u8)) Sound_439440(SOUNDS, room);
    if (I32(POINTER, 0x1c) != I32(POINTER, 0x18)) {
      reset_pointer();
      if (GLOBAL(0x004a11c0, s32)) Gump_ClearHoverHint();
    }
    I32(POINTER, 0x1c) = -1;
    Dispatcher_ProcessEvents(EVQ);
    if (!GLOBAL(0x004a357c, u8) && (Sound_CountAllPlaying(SOUNDS) || Music_IsPlaying())) {
      Joystick_Calibrate((u8 *)0x004a957c, 1);
      GLOBAL(0x004a357c, u8) = 1;
    }
    if (room != (s32)REGS[3] && !(GLOBAL(0x004ab868, s32) == 1 && GLOBAL(0x004ab86c, s32) != 0)) {
      /* into another room */
      GLOBAL(0x004a7b50, s32) = 0;
      GLOBAL(0x004a7b54, s32) = 0;
      GLOBAL(0x004a3578, u8) = 0;
      Pointer_Hide(POINTER);
      either_form(scn, stg, T_EXIT, X_LoadExitCode);
      if (HALT) break;
      room = (s32)REGS[3];
      BaseGumpStack_PopNoDelete(EVQ);
      X_Truncate(0);
      X_Clear(ACC);
      X_Clear(RET);
      load_room(scn, stg, pal, 0);
      Sound_439120(SOUNDS);
      either_form(scn, stg, T_INIT, X_RunInitCode);
      if (HALT) break;
      X_LoadGumpCode(scn, SCENE);
      X_LoadGumpCode(stg, SCENE);
      fade_scene();
      GLOBAL(0x004a4048, u8) = 0;
      AnimScreen_Capture(ANIM);
      REGS[2] = 0;
      reset_pointer();
      Pointer_Show(POINTER);
      Dispatcher_ProcessEvents(EVQ);
      GLOBAL(0x004a3578, u8) = 1;
    } else if (REGS[2] == 1) {
      AnimScreen_Capture(ANIM);
      I32(top_gump(), 0x40) = 1;
      REGS[2] = 0;
    }
  }
  GLOBAL(0x004a3578, u8) = 0;
  if (GLOBAL(0x004ab868, s32) == 0 && GLOBAL(0x004ab920, s32) == 0) Pointer_Hide(POINTER);
  Pointer_SaveRelPos(POINTER);
  WaveStream_StopAll(SOUNDS);
  if (GLOBAL(0x004ab868, s32) == 0 && GLOBAL(0x004ab920, s32) == 0) Sound_439120(SOUNDS);
out:
  either_form(scn, stg, T_EXIT, X_LoadExitCode);
  X_ExitNumbered(stg);
  X_ExitNumbered(scn);
  IffFile_ExitForm(stg);
  IffFile_ExitForm(scn);
  BaseGumpStack_ClearNoDelete(EVQ);
done:
  if (NEXT_STATE != 4) either_form(scn, stg, T_EXIT, X_LoadExitCode);
  Scene_Free(SCENE);
  GLOBAL(0x004a7b54, s32) = 0;
  GLOBAL(0x004a7b50, s32) = 0;
  File_Close(stg);
  File_Close(scn);
  File_Close(pal);
  AnimScreen_FreeBuffer(ANIM);
  if (NEXT_STATE != -1 && NEXT_STATE != 4) STATE = NEXT_STATE;
  File_dtor(pal);
  File_dtor(stg);
  File_dtor(scn);
  MemBlock_dtor(mbB);
  MemBlock_dtor(mbA);
}

const Hook gameflow_hooks[] = {
  {0x00408750, (void *)GameflowStack_ctor, "GameflowStack_ctor"},
  {0x00408770, (void *)GameflowStack_Push, "GameflowStack_Push"},
  {0x004087a0, (void *)GameflowStack_Pop, "GameflowStack_Pop"},
  {0x004087d0, (void *)GameflowStack_Top, "GameflowStack_Top"},
  {0x00408800, (void *)GameflowStack_Count, "GameflowStack_Count"},
  {0x00408810, (void *)GameflowStack_Clear, "GameflowStack_Clear"},
  {0x00435220, (void *)Gameflow_RunPrologue, "Gameflow_RunPrologue"},
  {0x004352e0, (void *)Gameflow_SetStartState, "Gameflow_SetStartState"},
  {0x00435300, (void *)Gameflow_LoadScenes, "Gameflow_LoadScenes"},
  {0x00435e70, (void *)Gameflow_RunEpilogue, "Gameflow_RunEpilogue"},
  {0x00435f20, (void *)Simulator_FlyMission, "Simulator_FlyMission"},
  {0x00436080, (void *)Campaign_FlyMission, "Campaign_FlyMission"},
  {0x00436160, (void *)Gameflow_FindRoom, "Gameflow_FindRoom"},
  {0x004361f0, (void *)Iff_ExitNumberedForm, "Iff_ExitNumberedForm"},
  {0x00436220, (void *)Gameflow_RunInitCode, "Gameflow_RunInitCode"},
  {0x00436350, (void *)Gameflow_LoadExitCode, "Gameflow_LoadExitCode"},
  {0x00436480, (void *)Gameflow_RunInline, "Gameflow_RunInline"},
  {0x00436510, (void *)Gameflow_LoadGumpCode, "Gameflow_LoadGumpCode"},
  {0x004366f0, (void *)Gameflow_TruncateCode, "Gameflow_TruncateCode"},
  {0x00436720, (void *)Int_ToTag4, "Int_ToTag4"},
  {0x00436760, (void *)Gameflow_ReadLookup, "Gameflow_ReadLookup"},
  {0x0045ddf0, (void *)Gameflow_DecodeOperand, "Gameflow_DecodeOperand"},
  {0x0045df30, (void *)Gameflow_ExecuteCommand, "Gameflow_ExecuteCommand"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test 1: the interpreter. Scripts are generated so that every
   jump lands on a command (the return stack holds command starts, a
   skipped word is a no-op), indexes stay in range and a divide's operands
   are pushed just before it; the callees are stubbed, the stacks and the
   operand decoder run as the original. */
static u32 g_gi_seed, g_gi_fold, g_gi_k;
static u8 g_gi_gump[4][0x60], g_gi_anim[8], g_gi_ptr[0x40], g_gi_evq[8], g_gi_stk[0x80];
static void *g_gi_vt[0x20], *g_gi_avt[2];
static u8 g_gi_ship[3][0x10], g_gi_hp[3][9][0x20], g_gi_arm[4][0x10];
static u32 g_gi_code[0x1200], g_gi_save[0x30];
static u32 gi_rand(void) { g_gi_seed = g_gi_seed * 1103515245u + 12345u; return g_gi_seed >> 8; }
static u32 gi_word(void) { u32 v = gi_rand() << 8; return (v ^ gi_rand()) | 0x10000000u; }   /* (a full word, away from the stacks) */
static u32 gi_r(u32 lo, u32 hi) { return lo + gi_rand() % (hi - lo + 1); }
static u32 gi_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }   /* (stack addresses differ between the sides) */
static s32 gi_fold(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + gi_canon(a[0]) + 7 * gi_canon(a[1]); return (s32)gi_rand(); }
/* FatalError(fmt, [value,] file, line): the value only when the second word is not a file name */
static s32 gi_fatal(u32 ecx, const u32 *a) {
  int file = a[1] == (u32)SRC_EC || a[1] == (u32)SRC_GF || a[1] == 0x0049fea4u;
  g_gi_fold = g_gi_fold * 31 + a[0] + 3 * a[1] + 5 * a[2] + (file ? 0 : 7 * a[3]);
  return 0;
}
static s32 gi_fold1(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + a[0]; u32 k = gi_rand() % 3; return k == 0 ? 0 : k == 1 ? -1 : (s32)gi_rand(); }
static s32 gi_ret(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + 1; return (s32)(gi_rand() & 0xff); }
static s32 gi_movie(u32 ecx, const u32 *a) {
  (*(s32 *)a[0])++;
  if (!(gi_rand() & 3)) GLOBAL(0x004a0fe4, s32) = (s32)gi_r(0, 3) - 1;
  return 0;
}
static s32 gi_find(u32 ecx, const u32 *a) {
  g_gi_k++;
  if ((a[0] + g_gi_k) % 5 == 0) return 0;
  return (s32)g_gi_gump[1 + (a[0] + g_gi_k) % 3];
}
static s32 gi_evset(u32 ecx, const u32 *a) {
  for (int k = 0; k < 7; k++) ((u32 *)ecx)[k] = a[k];
  ((u32 *)ecx)[7] = 0x5a5a;
  return (s32)ecx;
}
static s32 gi_evpush(u32 ecx, const u32 *a) { for (int k = 0; k < 8; k++) g_gi_fold = g_gi_fold * 31 + a[k]; return 0; }
static s32 gi_ship(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + a[0]; return (s32)g_gi_ship[a[0] % 3]; }
static s32 gi_arm(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + a[0]; return (s32)g_gi_arm[a[0] % 4]; }
static s32 gi_exec(u32 ecx, const u32 *a) {
  g_gi_fold = g_gi_fold * 31 + a[0] + 3 * a[1];
  for (u32 i = a[0]; i < 0x1200 && CODE[i] != END; i++) g_gi_fold = g_gi_fold * 31 + CODE[i];
  return (s32)a[0] + 1;
}
static s32 gi_vt48(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + (ecx - (u32)g_gi_gump) + a[0]; return 0; }
static s32 gi_vt(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + (ecx - (u32)g_gi_gump); return 0; }

/* an operand: an index (in range) or any value */
static u32 g_gi_n;
static void gi_put(u32 w) { if (g_gi_n < 0x1100) CODE[g_gi_n++] = w; }
static void gi_index(u32 lim) {   /* (the last index often: the range checks' edge) */
  u32 v = gi_rand() % 5 ? gi_r(0, lim - 1) : lim - 1;
  if (gi_rand() & 1) gi_put(OP(0x12));
  gi_put(v);
}
static void gi_value(int depth) {
  switch (gi_r(0, depth > 1 ? 5 : 9)) {
    case 0: case 1: gi_put(OP(0x12)); gi_put(gi_rand() & 1 ? (u32)gi_r(0, 12) - 1 : gi_word()); break;
    case 2: case 3: gi_put(gi_r(0, 0x5f)); break;
    case 4: gi_put(OP(0x14)); break;
    case 5: gi_put(OP(0x0d + 0x47 * (gi_rand() & 1))); break;   /* scene number / 0x54 */
    case 6: gi_put(OP(0x0b)); gi_index(0x100); break;
    case 7: gi_put(OP(0x0c)); gi_index(0x60); break;
    case 8: gi_put(OP(0x3d + 3 * gi_r(0, 1))); gi_value(depth + 1); break;
    default: gi_put(OP(0x45)); gi_value(depth + 1); break;
  }
}
static void gi_small(u32 lo, u32 hi) { gi_put(OP(0x12)); gi_put(gi_r(lo, hi) - 1); }
/* a script; its command starts kept for the return stack */
static u32 g_gi_starts[0x100], g_gi_ns;
static void gi_script(int loops, int has_top) {
  static const u8 noarg[] = {0x00, 0x01, 0x10, 0x11, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1d, 0x1e, 0x1f, 0x20, 0x21, 0x22, 0x23, 0x24, 0x25,
                             0x26, 0x27, 0x28, 0x29, 0x2d, 0x2f, 0x30, 0x46, 0x56, 0x57, 0x5c, 0x5d, 0x5f, 0x60, 0x61, 0x0b, 0x2e, 0x41, 0x62};
  static const u8 val1[] = {0x03, 0x04, 0x05, 0x06, 0x13, 0x13, 0x3b, 0x3e, 0x3f, 0x52, 0x55, 0x58};
  static const u8 val2[] = {0x02, 0x3a, 0x3c, 0x44, 0x5a, 0x5b};
  g_gi_n = 0; g_gi_ns = 0;
  gi_put(OP(0)); gi_put(OP(0));
  g_gi_starts[g_gi_ns++] = 0; g_gi_starts[g_gi_ns++] = 1;
  u32 len = gi_r(4, 120);
  while (g_gi_n < len) {
    if (g_gi_ns < 0x100) g_gi_starts[g_gi_ns++] = g_gi_n;
    u32 k = gi_r(0, 21);
    if (k < 5) gi_put(OP(noarg[gi_r(0, sizeof noarg - 1)]));
    else if (k == 5) { u32 o = val1[gi_r(0, sizeof val1 - 1)]; gi_put(OP(o)); gi_value(0); }
    else if (k == 6) { u32 o = val2[gi_r(0, sizeof val2 - 1)]; gi_put(OP(o)); gi_value(0); gi_value(0); }
    else if (k == 7) { u32 o = gi_r(0, 5); static const u8 ix[] = {0x07, 0x08, 0x09, 0x0a, 0x0e, 0x0f};
      gi_put(OP(ix[o]));
      gi_index(o == 1 || o == 2 || o == 5 ? 0x60 : 0x100);
      if (o == 2) { if (gi_rand() % 6) gi_index(0x100); else gi_put(0x100); }   /* (flag 0x100: a read of the code's first word) */ else if (o == 3) gi_index(0x60); else gi_value(0);
    }
    else if (k == 8) {   /* a divide */
      gi_put(OP(0x15)); gi_put(OP(0x15)); gi_put(OP(0x13)); gi_small(2, 50);   /* (a jump to the start + 1 still clears) */ gi_put(OP(0x13)); gi_put(OP(0x12)); gi_put(gi_word()); gi_put(OP(0x2a + (gi_rand() & 1)));   /* (not a pop: that would take the divisor) */
    }
    else if (k == 9) { gi_put(OP(0x31)); gi_put(OP(0)); }
    else if (k == 10 && loops) gi_put(OP(0x1a + gi_r(0, 2)));
    else if (k == 11) {   /* a gump command */
      static const u8 g1[] = {0x33, 0x34, 0x35, 0x37, 0x38}, g2[] = {0x32, 0x36, 0x39};
      u32 t = gi_r(0, 8);
      if (t < 5) { gi_put(OP(g1[t])); }
      else if (t < 8) { gi_put(OP(g2[t - 5])); }
      else gi_put(OP(0x2c));
      if (gi_rand() & 1) gi_small(0, 6); else gi_value(1);
      if (t >= 5) gi_value(1);
      if (t == 8) gi_value(1);
    }
    else if (k == 12) {   /* loadout */
      u32 o = 0x4a + gi_r(0, 7);
      gi_put(OP(o));
      gi_small(0, 4);
      if (o == 0x4a || o == 0x4b) { gi_small(0, 6); gi_small(0, o == 0x4a ? 4 : 5); }
      if (o == 0x4b) gi_value(1);
    }
    else if (k == 13) { gi_put(OP(0x59)); gi_value(0); gi_value(0); gi_value(0); }
    else if (k == 14 && has_top) { gi_put(OP(0x53)); gi_value(1); }
    else if (k == 15) { gi_put(OP(0x50 + gi_r(0, 1))); gi_small(0, 7); }
    else if (k == 16) gi_put(gi_word());   /* not a command */
    else gi_put(OP(noarg[gi_r(0, 14)]));
  }
  for (int i = 0; i < 64; i++) gi_put(END);
}

static const u32 g_gi_glob[] = {0x4a3580, 0x4a3584, 0x4a3588, 0x4a3590, 0x4a3594, 0x4a358c, 0x4a7b4c, 0x4a7b48, 0x4a7dfc, 0x4b19a4, 0x4a9ae0,
                                0x4a9adc, 0x4b1870, 0x4b1874, 0x4a0fe0, 0x4a0fe4, 0x4a0fe8, 0x4a0fec, 0x4a4048, 0x4a3574, 0x49f72c, 0x4a4cdc,
                                0x4a3a48, 0x49f280, 0x49f278, 0x4b0968, 0x4b2000, 0x4b2004, 0x4b2008, 0x4b200c};
enum { GI_NG = sizeof g_gi_glob / sizeof g_gi_glob[0] };
static u32 g_gi_regs[0x60 + 0x100 + 0x22], g_gi_scn[8];
static u32 gi_state(void) {
  u32 h = 0;
  for (int i = 0; i < 0x1200; i++) h = h * 31 + CODE[i];
  for (int i = 0; i < 0x60; i++) h = h * 31 + REGS[i];
  for (int i = 0; i < 0x100; i++) h = h * 31 + FLAGS[i];
  for (int i = 0; i < 0x11; i++) h = h * 31 + ((u32 *)ACC)[i] + 3 * ((u32 *)RET)[i];
  for (int i = 0; i < GI_NG; i++) h = h * 31 + *(u32 *)g_gi_glob[i];
  for (int i = 0; i < 8; i++) h = h * 31 + ((u32 *)SCENE)[i];
  for (int g = 0; g < 4; g++) h = h * 31 + I32(g_gi_gump[g], 0x40);
  for (int s = 0; s < 3; s++) { h = h * 31 + I32(g_gi_ship[s], 0); for (int k = 0; k < 9; k++) h = h * 31 + I32(g_gi_hp[s][k], 0x1c); }
  for (int s = 0; s < 4; s++) h = h * 31 + I32(g_gi_arm[s], 4);
  for (int i = 0; i < 0x20; i++) h = h * 31 + ((u32 *)g_gi_stk)[i];
  return h;
}

static int t_gf_interp(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gi_fatal}, {0x0040fd20, 1, 0, 1, 0, 0, gi_movie}, {0x004078e0, 1, 0, 1, 0, 0, gi_ret}, {0x004079a0, 1, 0, 1, 0, 0, gi_ret},
    {0x00407d00, 1, 0, 1, 0, 0, gi_ret}, {0x004077e0, 2, 0, 1}, {0x00407850, 1, 0, 1}, {0x00407890, 2, 0, 1}, {0x00407920, 1, 0, 1},
    {0x00407960, 1, 0, 1}, {0x00407ce0, 2, 0, 1}, {0x00407d10, 1, 0, 1}, {0x004079f0, 3, 0, 1}, {0x00407a40, 2, 0, 1}, {0x00407c20, 2, 0, 1},
    {0x00407d20, 1, 0, 1, 0, 0, gi_ship}, {0x00407d50, 1, 0, 1, 0, 0, gi_arm}, {0x00460980, 2, 1, 0}, {0x004042d0, 1, 0, 1, 0, 0, gi_fold1},
    {0x0041d130, 4, 0, 1, 0, 0, gi_fold}, {0x00489980, 3, 1, 0}, {0x00481680, 1, 1, 0, 0, 0, gi_find}, {0x00401160, 1, 1, 0}, {0x004011a0, 1, 1, 0},
    {0x00401810, 1, 0, 1}, {0x00402fe0, 1, 0, 1}, {0x00482650, 7, 1, 0, 0, 0, gi_evset}, {0x00482690, 0, 1, 0}, {0x00481a00, 8, 1, 0, 0, 0, gi_evpush},
    {0x00458b10, 0, 1, 0}, {0x00458b50, 0, 1, 0}, {0x0044bea0, 0, 1, 0}, {0x0044be90, 0, 1, 0}, {0x004393f0, 0, 1, 0}, {0x00438f60, 4, 1, 0},
    {0x0040f4a0, 1, 1, 0}, {0x004397e0, 0, 0, 1}, {0x00407f90, 1, 1, 0}, {0x00482920, 0, 0, 1}, {0x004826d0, 0, 0, 1},
    {0x00436480, 3, 0, 1, 0, 0, gi_fold}, {0x0045df30, 2, 0, 1, 0, 0, gi_exec},
    {0, 0, 1, 0, 0, 0, gi_vt}, {0, 0, 1, 0, 0, 0, gi_vt}, {0, 1, 1, 0, 0, 0, gi_vt48}, {0, 0, 1, 0, 0, 0, gi_vt},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  for (int i = 0; i < 0x1200; i++) g_gi_code[i] = CODE[i];
  for (int i = 0; i < 0x60; i++) g_gi_regs[i] = REGS[i];
  for (int i = 0; i < 0x100; i++) g_gi_regs[0x60 + i] = FLAGS[i];
  for (int i = 0; i < 0x11; i++) { g_gi_regs[0x160 + i] = ((u32 *)ACC)[i]; g_gi_regs[0x171 + i] = ((u32 *)RET)[i]; }
  for (int i = 0; i < GI_NG; i++) g_gi_save[i] = *(u32 *)g_gi_glob[i];
  for (int i = 0; i < 8; i++) g_gi_scn[i] = ((u32 *)SCENE)[i];
  enum { NH = sizeof gameflow_hooks / sizeof gameflow_hooks[0] - 1 };
  static const u32 tested[] = {0x408750, 0x408770, 0x4087a0, 0x4087d0, 0x408800, 0x408810, 0x4366f0, 0x436480, 0x436720, 0x45ddf0, 0x45df30, 0x45df30, 0x45df30};
  enum { NT = sizeof tested / sizeof tested[0] };
  int bad = 0;
  for (int it = 0; it < 6000; it++) {
    u32 x = tested[it % NT], seed = rng_next();
    const char *name = "?";
    void *port = 0;
    for (int k = 0; k < NH; k++) if (gameflow_hooks[k].addr == x) { name = gameflow_hooks[k].name; port = gameflow_hooks[k].fn; }
    u32 h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gi_seed = seed; g_gi_fold = 0; g_gi_k = 0;
      /* the state */
      for (int i = 0; i < 0x1200; i++) CODE[i] = 0xffffffffu;
      for (int i = 0; i < 0x60; i++) REGS[i] = gi_rand() & 1 ? gi_r(0, 5) : gi_word();
      for (int i = 0; i < 0x100; i++) FLAGS[i] = gi_rand() & 1 ? gi_r(0, 5) : gi_word();
      for (int i = 0; i < GI_NG; i++) *(u32 *)g_gi_glob[i] = gi_rand() & 1 ? gi_r(0, 3) : gi_word();
      s32 top = (s32)gi_r(0, 4) - 1;
      GUMP_TOP = top;
      for (int g = 0; g < 4; g++) { GUMP_STACK[g] = g_gi_gump[g]; *(void *P32 *)g_gi_gump[g] = g_gi_vt; I32(g_gi_gump[g], 0x40) = 0; I32(g_gi_gump[g], 0x48) = (s32)gi_r(1, 3); }
      EVQ = g_gi_evq; ANIM = g_gi_anim; *(void *P32 *)g_gi_anim = g_gi_avt; POINTER = g_gi_ptr;
      SHIP_COUNT = 3; ARMORY_COUNT = 4; LO_SHIP = (s32)gi_r(0, 3) - 1; LO_HP = (s32)gi_r(0, 7) - 1;
      GLOBAL(0x004a0fe4, s32) = (s32)gi_r(0, 4) - 1;
      for (int sh = 0; sh < 3; sh++) {
        I32(g_gi_ship[sh], 0) = (s32)gi_r(0, 1); I32(g_gi_ship[sh], 4) = (s32)gi_r(1, 7); *(u8 *P32 *)(g_gi_ship[sh] + 8) = g_gi_hp[sh][1];
        for (int k = 0; k < 9; k++) I32(g_gi_hp[sh][k], 0x1c) = (s32)gi_r(0, 3);
      }
      for (int a = 0; a < 4; a++) I32(g_gi_arm[a], 4) = (s32)gi_r(0, 1);
      for (int i = 0; i < 0x20; i++) ((u32 *)g_gi_stk)[i] = gi_word();
      int loops = (gi_rand() & 3) != 0;
      gi_script(loops, top >= 0);
      s32 nacc = (s32)gi_r(0, 5), nret = (s32)gi_r(0, 4);
      for (int i = 0; i < 16; i++) { ((u32 *)ACC)[i] = gi_rand() & 1 ? gi_r(0, 4) : gi_word(); ((u32 *)RET)[i] = g_gi_starts[gi_r(0, g_gi_ns - 1)]; }
      I32(ACC, 0x40) = nacc; I32(RET, 0x40) = nret;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      trace_begin(wd, ND);
      g_gi_vt[0x38 / 4] = g_trace_thunks[ND - 4]; g_gi_vt[0x3c / 4] = g_trace_thunks[ND - 3]; g_gi_vt[0x48 / 4] = g_trace_thunks[ND - 2];
      g_gi_avt[0] = g_trace_thunks[ND - 1];
      void *fn = s ? port : (void *)x;
      u8 *stk = g_gi_stk + 0x20;
      I32(stk, 0x40) = (s32)gi_r(0, 19) - 2;
      u32 arg = gi_word(), ret = 0;
      switch (x) {
        case 0x408750: ret = (u32)((u8 *(__fastcall *)(u8 *))fn)(stk) - (u32)stk; break;
        case 0x408770: ((void(__thiscall *)(u8 *, u32))fn)(stk, arg); break;
        case 0x4087a0: case 0x4087d0: case 0x408800: ret = ((u32(__fastcall *)(u8 *))fn)(stk); break;
        case 0x408810: ((void(__fastcall *)(u8 *))fn)(stk); break;
        case 0x4366f0: ((void(__cdecl *)(s32))fn)((s32)gi_r(0, 0x1208)); break;
        case 0x436480: {
          NCODE = gi_rand() & 7 ? (s32)gi_r(0, 0x200) : (s32)gi_r(0x11fa, 0x11ff);
          u32 w[6]; for (int k = 0; k < 6; k++) w[k] = gi_rand() & 1 ? OP(gi_r(0, 0x61)) : gi_r(0, 9);
          void(__cdecl *f)(u32, ...) = (void(__cdecl *)(u32, ...))fn;
          switch (gi_r(0, 4)) {
            case 0: f(END); break;
            case 1: f(w[0], END); break;
            case 2: f(w[0], w[1], END); break;
            case 3: f(w[0], w[1], w[2], w[3], END); break;
            default: f(w[0], w[1], w[2], w[3], w[4], w[5], END); break;
          }
          break;
        }
        case 0x436720: { s32 v = gi_rand() & 3 ? (s32)gi_r(0, 10005) - 3 : (s32)gi_rand(); ret = ((u32(__cdecl *)(s32))fn)(v); break; }
        case 0x45ddf0: {
          s32 pc = 0;
          if (gi_rand() & 3) { g_gi_n = 0; gi_value(0); }
          else { CODE[0] = OP(gi_r(0, 0x60)); CODE[1] = OP(0x12); CODE[2] = gi_r(0, 0x5f); CODE[3] = gi_r(0, 0x5f); }
          ret = ((u32(__cdecl *)(s32 *))fn)(&pc);
          ret = ret * 31 + (u32)pc;
          break;
        }
        default: {
          s32 ip = gi_rand() & 3 ? 0 : (s32)g_gi_starts[gi_r(0, g_gi_ns - 1)];
          s32 n = loops || (gi_rand() & 1) ? (s32)gi_r(1, 300) : -1;
          ret = (u32)((s32(__cdecl *)(s32, s32))fn)(ip, n);
          break;
        }
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gi_state(); rv[s] = ret; fo[s] = g_gi_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < 0x1200; i++) CODE[i] = g_gi_code[i];
  for (int i = 0; i < 0x60; i++) REGS[i] = g_gi_regs[i];
  for (int i = 0; i < 0x100; i++) FLAGS[i] = g_gi_regs[0x60 + i];
  for (int i = 0; i < 0x11; i++) { ((u32 *)ACC)[i] = g_gi_regs[0x160 + i]; ((u32 *)RET)[i] = g_gi_regs[0x171 + i]; }
  for (int i = 0; i < GI_NG; i++) *(u32 *)g_gi_glob[i] = g_gi_save[i];
  for (int i = 0; i < 8; i++) ((u32 *)SCENE)[i] = g_gi_scn[i];
  return bad;
}

/* ---- test 2: the loaders, the room loop and the missions. The file
   objects are built by stub constructors (the original's are on its
   stack), the stubs set the chunk fields the code reads inline, and the
   room loop is ended by the dispatcher stub. */
static u8 g_gr_form[8][0x10], g_gr_iff[2][0x100], g_gr_scene[0x10], g_gr_gump[4][0x60], g_gr_out[16];
static u32 g_gr_heap[0x80], g_gr_ndisp, g_gr_ngump, g_gr_nform;
static const u32 g_gr_tags[] = {T_ROOM, T_INIT, T_EXIT, T_CODE, T_ACTV, T_GUMP, T_ID, T_LOOK, T_SCNE, T_STGE, 0x30303031, 0x30303030,
                                0x39393939, 0x2fffffff, 0x3939393a, 0x12345678};
static void gr_iff_init(u8 *f) {
  *(u8 *P32 *)(f + 0x88) = gi_rand() & 7 ? g_gr_form[gi_r(0, 7)] : 0;
  I32(f, 0x90) = (s32)gi_r(0, 14); I32(f, 0x94) = (s32)gi_r(0, 0x400); I32(f, 0x60) = I32(f, 0x94) + 8;
  I32(f, 0x64) = (s32)gi_r(0, 0x100); U8(f, 0x74) = (u8)gi_rand();
}
static s32 gr_ctor(u32 ecx, const u32 *a) { gr_iff_init((u8 *)ecx); return (s32)ecx; }
static s32 gr_form(u32 ecx, const u32 *a) {
  g_gi_fold = g_gi_fold * 31 + a[0] + 3 * a[1];
  if (a[0] == T_GUMP && ++g_gr_nform > 5) return 0;
  s32 r = (gi_rand() & 7) != 0;
  if (r) { u8 *f = g_gr_form[gi_r(0, 7)]; U32(f, 0xc) = gi_rand() & 1 ? a[0] : g_gr_tags[gi_r(0, 15)]; *(u8 *P32 *)(ecx + 0x88) = f; }
  return r;
}
static s32 gr_chunk(u32 ecx, const u32 *a) {
  g_gi_fold = g_gi_fold * 31 + a[0] + 3 * a[1];
  s32 r = (gi_rand() & 7) != 0;
  if (a[0] == T_ID && !g_gr_ngump++) r = 1;   /* (the original reads an uninitialised gump when the first is missing) */
  if (r) { I32(ecx, 0x90) = (s32)gi_r(0, a[0] == T_STGE ? 11 : 40); I32(ecx, 0x94) = (s32)gi_r(0, 0x400); I32(ecx, 0x60) = I32(ecx, 0x94) + 8; }
  return r;
}
static s32 gr_long(u32 ecx, const u32 *a) { I32(ecx, 0x60) += 4; return (s32)(gi_rand() & 1 ? OP(gi_r(0, 0x61)) : gi_word()); }
static s32 gr_read(u32 ecx, const u32 *a) {
  u32 n = a[1] < 12 ? a[1] : 12;
  for (u32 k = 0; k < n; k++) ((u8 *)a[0])[k] = (u8)('A' + gi_r(0, 25));
  g_gi_fold = g_gi_fold * 31 + a[1];
  return (s32)n;
}
static s32 gr_open(u32 ecx, const u32 *a) {
  g_gi_fold = g_gi_fold * 31 + a[1] + 3 * a[2] + 5 * a[3];
  I32(ecx, 0x64) = (s32)gi_r(0, 0x100);
  return gi_rand() & 3 ? 1 : (s32)gi_r(0, 2);
}
static s32 gr_alloc(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + a[0]; return (s32)g_gr_heap; }
static s32 gr_gump(u32 ecx, const u32 *a) {
  g_gi_fold = g_gi_fold * 31 + a[0];
  u8 *g = g_gr_gump[gi_r(0, 3)];
  return (s32)g;
}
static s32 gr_halt(u32 ecx, const u32 *a) {   /* a script: sometimes halts */
  g_gi_fold = g_gi_fold * 31 + gi_canon(a[0]);
  if (!(gi_rand() % 6)) HALT = 1;
  if (!(gi_rand() & 3)) REGS[3] = gi_r(6, 12);
  if (!(gi_rand() % 5)) NEXT_STATE = (s32)gi_r(0, 6) - 1;
  return 0;
}
static s32 gr_exec(u32 ecx, const u32 *a) {
  g_gi_fold = g_gi_fold * 31 + a[0] + 3 * a[1];
  for (u32 i = a[0]; i < 0x1200 && CODE[i] != END; i++) g_gi_fold = g_gi_fold * 31 + CODE[i];
  if (!(gi_rand() % 5)) HALT = 1;
  if (!(gi_rand() % 5)) NEXT_STATE = (s32)gi_r(0, 6) - 1;
  return 0;
}
static s32 gr_disp(u32 ecx, const u32 *a) {   /* the events: a room change, a redraw, or the end */
  g_gi_fold = g_gi_fold * 31 + 17;
  u32 r = gi_r(0, 9);
  if (++g_gr_ndisp > 12 || r == 0) HALT = 1;
  else if (r < 3) REGS[3] = gi_r(6, 12);
  else if (r < 5) REGS[2] = gi_r(0, 2);
  else if (r == 5) GLOBAL(0x004ab868, s32) = (s32)gi_r(0, 1);
  else if (r == 6) GLOBAL(0x004a4048, u8) = (u8)gi_r(0, 1);
  else if (r == 7) GLOBAL(0x004ab920, s32) = (s32)gi_r(0, 1);
  if (!(gi_rand() & 3)) I32(POINTER, 0x18) = (s32)gi_r(0, 2);
  return 0;
}
static s32 gr_tag(u32 ecx, const u32 *a) { g_gi_fold = g_gi_fold * 31 + a[0]; return gi_rand() % 6 ? (s32)(0x30303030 + a[0]) : -1; }
static s32 gr_lookup(u32 ecx, const u32 *a) {
  g_gi_fold = g_gi_fold * 31 + a[0] + 3 * a[1];
  for (int k = 0; k < 9; k++) ((u8 *)a[2])[k] = (u8)(k < 8 ? 'a' + gi_r(0, 25) : 0);
  return 0;
}
static s32 gr_fly(u32 ecx, const u32 *a) {
  for (int k = 0; k < 9; k++) g_gi_fold = g_gi_fold * 31 + ((u8 *)a[0])[k];
  for (int k = 0; k < 0x60; k++) REGS[k] = gi_rand() & 1 ? REGS[k] : gi_word();
  return gi_rand() & 3 ? (s32)gi_r(0, 9) - 1 : 7;
}
static s32 gr_bool(u32 ecx, const u32 *a) { return (s32)(gi_rand() & 3 ? 0 : (gi_rand() | 1)); }

static const u32 g_gr_glob[] = {0x4a3580, 0x4a3584, 0x4a3588, 0x4a3590, 0x4a3594, 0x4a358c, 0x4a7b4c, 0x4a7b48, 0x4a7dfc, 0x4b19a4,
                                0x4a3578, 0x4a3598, 0x4a357c, 0x4a7b50, 0x4a7b54, 0x49f284, 0x4a3a94, 0x4a11c0, 0x4a11d0, 0x49f720,
                                0x4a4048, 0x4a3574, 0x4b2000, 0x4b2004, 0x4b2008, 0x4b200c};
enum { GR_NG = sizeof g_gr_glob / sizeof g_gr_glob[0] };
static u32 g_gr_save[GR_NG];
static u32 gr_state(void) {
  u32 h = gi_state();
  for (int i = 0; i < GR_NG; i++) h = h * 31 + *(u32 *)g_gr_glob[i];
  for (int g = 0; g < 4; g++) h = h * 31 + I32(g_gr_gump[g], 0x40) + 3 * I32(g_gr_gump[g], 0x44);
  for (int k = 0; k < 2; k++) h = h * 31 + I32(g_gr_iff[k], 0x60) + 3 * (u32)*(u8 *P32 *)(g_gr_iff[k] + 0x88);
  h = h * 31 + I32(g_gi_ptr, 0x18) + 3 * I32(g_gi_ptr, 0x1c);
  for (int k = 0; k < 16; k++) h = h * 31 + g_gr_out[k];
  for (int k = 0; k < 0x60; k++) h = h * 31 + g_gr_heap[k];
  return h;
}

static int t_gf_rooms(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gi_fatal}, {0x004834e0, 0, 1, 0, 0, 0, gr_ctor}, {0x004835b0, 2, 1, 0, 0, 0, gr_form},
    {0x00483830, 2, 1, 0, 0, 0, gr_chunk}, {0x00483950, 0, 1, 0}, {0x00483e70, 0, 1, 0, 0, 0, gr_long}, {0x00483c50, 2, 1, 0, 0, 0, gr_read},
    {0x00483a00, 4, 1, 0, 0, 0, gr_open}, {0x00483b10, 0, 1, 0}, {0x00484090, 0, 1, 0}, {0x004860a0, 2, 1, 0}, {0x00486020, 2, 1, 0},
    {0x00484230, 0, 1, 0, 0, 0, gr_ctor}, {0x00484760, 0, 1, 0}, {0x00484780, 0, 1, 0}, {0x004847c0, 1, 1, 0}, {0x00484830, 1, 1, 0},
    {0x00489980, 3, 1, 0}, {0x00491000, 1, 0, 1}, {0x00490ef0, 1, 0, 1}, {0x0049ac80, 1, 0, 1}, {0x00480b0b, 1, 0, 1, 0, 0, gr_alloc},
    {0x00480c92, 1, 0, 1}, {0x004689b0, 1, 1, 0, 0, 0, gr_gump}, {0x0046c420, 2, 1, 0}, {0x0046c660, 2, 1, 0}, {0x0046c410, 0, 1, 0},
    {0x0046c6e0, 0, 1, 0}, {0x00411400, 1, 0, 1}, {0x004114a0, 2, 0, 1}, {0x0044beb0, 0, 1, 0}, {0x0044bd40, 0, 1, 0}, {0x0044be70, 0, 1, 0},
    {0x00481970, 1, 1, 0}, {0x00452f20, 0, 1, 0}, {0x00452f50, 0, 1, 0}, {0x004821a0, 0, 1, 0, 0, 0, gr_disp}, {0x00458b10, 0, 1, 0},
    {0x00458b30, 0, 1, 0}, {0x00458bc0, 0, 1, 0}, {0x00458c20, 0, 1, 0}, {0x00458d00, 1, 1, 0}, {0x00439120, 0, 1, 0}, {0x00439440, 1, 1, 0},
    {0x00439240, 0, 1, 0, 0, 0, gr_bool}, {0x00439810, 0, 0, 1, 0, 0, gr_bool}, {0x004393f0, 0, 1, 0}, {0x00407f90, 1, 1, 0},
    {0x004826d0, 0, 0, 1}, {0x00401850, 1, 0, 1}, {0x00415670, 0, 0, 1}, {0x00406e80, 0, 0, 1}, {0x00424c50, 1, 0, 1, 0, 0, gr_fly},
    {0x00408830, 2, 0, 1}, {0x00408e70, 1, 0, 1}, {0x0045df30, 2, 0, 1, 0, 0, gr_exec}, {0x00436160, 2, 0, 1}, {0x004361f0, 1, 0, 1},
    {0x00436220, 1, 0, 1, 0, 0, gr_halt}, {0x00436350, 1, 0, 1, 0, 0, gr_halt}, {0x00436510, 2, 0, 1}, {0x00436720, 1, 0, 1, 0, 0, gr_tag},
    {0x00436760, 3, 0, 1, 0, 0, gr_lookup}, {0, 0, 1, 0},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  for (int i = 0; i < 0x1200; i++) g_gi_code[i] = CODE[i];
  for (int i = 0; i < 0x60; i++) g_gi_regs[i] = REGS[i];
  for (int i = 0; i < 0x100; i++) g_gi_regs[0x60 + i] = FLAGS[i];
  for (int i = 0; i < 0x11; i++) { g_gi_regs[0x160 + i] = ((u32 *)ACC)[i]; g_gi_regs[0x171 + i] = ((u32 *)RET)[i]; }
  for (int i = 0; i < GI_NG; i++) g_gi_save[i] = *(u32 *)g_gi_glob[i];
  for (int i = 0; i < GR_NG; i++) g_gr_save[i] = *(u32 *)g_gr_glob[i];
  for (int i = 0; i < 8; i++) g_gi_scn[i] = ((u32 *)SCENE)[i];
  enum { NH = sizeof gameflow_hooks / sizeof gameflow_hooks[0] - 1 };
  static const u32 tested[] = {0x435220, 0x4352e0, 0x435300, 0x435300, 0x435300, 0x435e70, 0x435f20, 0x436080, 0x436160, 0x4361f0,
                               0x436220, 0x436350, 0x436510, 0x436760, 0x436720};
  enum { NT = sizeof tested / sizeof tested[0] };
  int bad = 0;
  for (int it = 0; it < 4200; it++) {
    u32 x = tested[it % NT], seed = rng_next();
    const char *name = "?";
    void *port = 0;
    for (int k = 0; k < NH; k++) if (gameflow_hooks[k].addr == x) { name = gameflow_hooks[k].name; port = gameflow_hooks[k].fn; }
    u32 h[2], st[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gi_seed = seed; g_gi_fold = 0; g_gr_ndisp = 0; g_gr_ngump = 0; g_gr_nform = 0;
      for (int i = 0; i < 0x1200; i++) CODE[i] = gi_rand() & 1 ? 0xffffffffu : OP(gi_r(0, 0x61));
      for (int i = 0; i < 0x60; i++) REGS[i] = gi_rand() & 1 ? gi_r(0, 12) : gi_word();
      for (int i = 0; i < GI_NG; i++) *(u32 *)g_gi_glob[i] = gi_rand() & 1 ? gi_r(0, 3) : gi_word();
      for (int i = 0; i < GR_NG; i++) *(u32 *)g_gr_glob[i] = gi_rand() & 1 ? gi_r(0, 3) : gi_word();
      NCODE = (s32)gi_r(0, 0x300);
      NEXT_STATE = (s32)gi_r(0, 6) - 1; HALT = gi_rand() % 5 == 0;
      REGS[3] = gi_r(6, 12);
      GLOBAL(0x004ab868, s32) = (s32)gi_r(0, 1); GLOBAL(0x004ab920, s32) = (s32)gi_r(0, 1);
      GUMP_TOP = (s32)gi_r(0, 3);
      for (int g = 0; g < 4; g++) { GUMP_STACK[g] = g_gr_gump[g]; I32(g_gr_gump[g], 0x40) = 0; I32(g_gr_gump[g], 0x44) = gi_rand() & 1 ? -1 : (s32)gi_r(0, 99); }
      EVQ = g_gi_evq; ANIM = g_gi_anim; *(void *P32 *)g_gi_anim = g_gi_avt; POINTER = g_gi_ptr;
      I32(g_gi_ptr, 0x18) = (s32)gi_r(0, 2) - 1; I32(g_gi_ptr, 0x1c) = (s32)gi_r(0, 2) - 1;
      *(u8 *P32 *)SCENE = g_gr_scene; I32(g_gr_scene, 8) = (s32)gi_word();
      for (int k = 0; k < 8; k++) U32(g_gr_form[k], 0xc) = g_gr_tags[gi_r(0, 15)];
      for (int k = 0; k < 2; k++) gr_iff_init(g_gr_iff[k]);
      for (int k = 0; k < 16; k++) g_gr_out[k] = 0;
      for (int k = 0; k < 0x80; k++) g_gr_heap[k] = 0;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      trace_begin(wd, ND);
      g_gi_avt[0] = g_trace_thunks[ND - 1];
      void *fn = s ? port : (void *)x;
      u8 *iff = g_gr_iff[0];
      if ((x == 0x436160 || x == 0x4361f0 || x == 0x436510) && !*(u8 *P32 *)(iff + 0x88)) *(u8 *P32 *)(iff + 0x88) = g_gr_form[0];   /* (no null check in these) */
      switch (x) {
        case 0x436160: ((void(__cdecl *)(u8 *, s32))fn)(iff, (s32)gi_r(0, 10010) - 5); break;
        case 0x4361f0: case 0x436220: case 0x436350: ((void(__cdecl *)(u8 *))fn)(iff); break;
        case 0x436510: ((void(__cdecl *)(u8 *, u8 *))fn)(iff, g_gr_scene); break;
        case 0x436760: ((void(__cdecl *)(const char *, s32, char *))fn)((const char *)0x004a3744, (s32)gi_r(0, 40), (char *)g_gr_out); break;
        case 0x436720: { static const s32 nv[] = {-1, 0, 1, 9998, 9999, 10000}; s32 n = gi_rand() & 1 ? nv[gi_r(0, 5)] : (s32)gi_r(0, 12000) - 100;
          g_gi_fold = g_gi_fold * 31 + ((u32(__cdecl *)(s32))fn)(n); break; }
        default: ((void(__cdecl *)(void))fn)(); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gr_state(); fo[s] = g_gi_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x fold %x/%x\n", name, it, h[0], h[1], g_trace_n, st[0], st[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < 0x1200; i++) CODE[i] = g_gi_code[i];
  for (int i = 0; i < 0x60; i++) REGS[i] = g_gi_regs[i];
  for (int i = 0; i < 0x100; i++) FLAGS[i] = g_gi_regs[0x60 + i];
  for (int i = 0; i < 0x11; i++) { ((u32 *)ACC)[i] = g_gi_regs[0x160 + i]; ((u32 *)RET)[i] = g_gi_regs[0x171 + i]; }
  for (int i = 0; i < GI_NG; i++) *(u32 *)g_gi_glob[i] = g_gi_save[i];
  for (int i = 0; i < GR_NG; i++) *(u32 *)g_gr_glob[i] = g_gr_save[i];
  for (int i = 0; i < 8; i++) ((u32 *)SCENE)[i] = g_gi_scn[i];
  return bad;
}
const Test gameflow_tests[] = {{"gameflow interpreter", t_gf_interp}, {"gameflow rooms", t_gf_rooms}, {0}};
#else
const Test gameflow_tests[] = {{0}};
#endif
