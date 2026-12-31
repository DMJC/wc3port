/* The gameflow interpreter's movie commands (WC3W.EXE 0x40fc80-0x410358).
   Gameflow_HandleMovie runs gameflow code from *g_GameflowPc until
   0xFACE7FFF, handling the movie opcodes itself and passing every other
   opcode to Gameflow_ExecuteCommand:
     FACE002D n        movie file: g_PathMovies + LOOKMOVI[n] + ext
     FACE002E          stop (inside a movie: end the branch queue)
     FACE002F n.. 0030 queue branches and play the movie
     FACE0031 n        branch choice: BRANCH<k>.PAK entry n holds the choice
                       gump; the answer goes to gameflow register 7
     FACE005C n.. 005D load branch subtitles (BRNCHSUB/SBF/SBG.IFF, LOOK form)
     FACE005E          free branch subtitles
   Movie_Play calls back into it (argument 0) after each segment, so the
   same code decides which segment plays next. */
#include "../movie.h"
#include "../crt.h"

#define g_GameflowCode ((s32 *)0x004abe08)
#define g_GameflowPc GLOBAL(0x004aaab0, s32 *P32)
#define g_GameflowRegs ((s32 *)0x004ab840)
#define g_MovieBranch ((u32 *)0x004aaa50)
#define g_MovieBranchSubs ((u8 *P32 *)0x004aaa80)       /* 12 slots */
#define g_MovieName ((char *)0x004aaab8)
#define g_PathMovies ((const char *)0x004aa0d0)
#define g_PathGameflow ((const char *)0x004aa4c0)
#define g_InMovie GLOBAL(0x004a0fd8, s32)
#define g_MovieSubtitles GLOBAL(0x004a0fdc, s32)
#define g_MovieFadeOpt GLOBAL(0x004a0fe0, s32)
#define g_MovieFadeMode GLOBAL(0x004a0fe4, s32)
#define g_MovieResult GLOBAL(0x004a0fec, s32)       /* also set by Movie_PickFont */
#define g_BranchSubsLoaded GLOBAL(0x004a0ff0, s32)
#define g_MoviesDisabled GLOBAL(0x004a41d8, u8)
#define g_SoundOn GLOBAL(0x004a3a48, u8)
#define g_SoundMuted GLOBAL(0x0049f280, s32)
#define g_Language GLOBAL(0x004a9720, s32)
#define g_BranchFileNo GLOBAL(0x0049f72c, s32)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define WaveStream_StopAll ORIG(0x004393f0, void(__fastcall *)(void *))
#define Gameflow_DecodeOperand ORIG(0x0045ddf0, s32(__cdecl *)(s32 *))
#define Gameflow_ExecuteCommand ORIG(0x0045df30, s32(__cdecl *)(s32, s32))
#define Gameflow_ReadLookup ORIG(0x00436760, void(__cdecl *)(const char *, s32, char *))
#define Int_ToTag4 ORIG(0x00436720, u32(__cdecl *)(s32))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define IffWriteFile_ctor ORIG(0x00484230, void *(__fastcall *)(void *))
#define Pak_SelectEntry ORIG(0x004846c0, s32(__thiscall *)(void *, s32))
#define Pak_ReadEntry ORIG(0x004844f0, s32(__thiscall *)(void *, s32, void *))
#define ChoiceGump_ctor ORIG(0x00414150, void *(__thiscall *)(void *, IffFile *))
#define Movie_GetBranchAnswer ORIG(0x00482530, s32(__cdecl *)(void *))
#define op_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define Movie_Play ORIG(0x0041c240, s32(__cdecl *)(const char *, u32, s32, u8, u8, u32, u32))
#define crt_itoa ORIG(0x0049a990, char *(__cdecl *)(s32, char *, s32))
#define S_NO_PC ((const char *)0x004a10cc)
#define S_SRCFILE ((const char *)0x004a1118)
#define S_BAD_BRANCH ((const char *)0x004a107c)
#define S_NO_LOOK ((const char *)0x004a1028)
#define S_NO_SUB ((const char *)0x004a0ff4)

/* 0040fc80 */
void __cdecl MovieBuffers_Clear(void) { for (int i = 0; i < 12; i++) g_MovieBranchSubs[i] = 0; }

/* 0040fca0 */
void __cdecl MovieBuffers_Free(void) {
  for (int i = 0; i < 12; i++)
    if (g_MovieBranchSubs[i]) { Mem_Free(g_MovieBranchSubs[i]); g_MovieBranchSubs[i] = 0; }
  g_BranchSubsLoaded = 0;
}

/* 0040fce0: records its argument and always returns font 1. */
u32 __cdecl Movie_PickFont(s32 v) { g_MovieResult = v; return 1; }

static void str_cat(char *d, const char *s) { str_cpy(d + str_len(d), s); }

typedef struct { char s[80]; } Name80;          /* passed by value to FatalError */

/* FACE0031 */
static void branch_choice(void) {
  IffFile mem;
  u8 pak[0xa4];
  MemBlock mb;
  char base[12];
  char path[80];
  IffFile_ctor(&mem);
  IffWriteFile_ctor(pak);
  MemBlock_ctor(&mb);
  s32 n = Gameflow_DecodeOperand(g_GameflowPc);
  str_ncpy(base, (const char *)0x004a10b0, 9);          /* "BRANCH" */
  crt_itoa(g_BranchFileNo, base + str_len(base), 10);
  Path_Build(path, g_PathGameflow, base, (const char *)0x004a10a8);
  File_Open((FileBase *)pak, path, 1, 1, 0);
  if (!Pak_SelectEntry(pak, n)) {
    Name80 p;
    mem_cpy(p.s, path, 80);
    FatalError(S_BAD_BRANCH, n, p);
  }
  MemBlock_Alloc(&mb, *(s32 *)(pak + 0x9c));             /* unpacked size */
  MemBlock_LockAll(&mb);
  Pak_ReadEntry(pak, n, MemBlock_GetPtr(&mb));
  MemBlock_UnlockAll(&mb);
  void *gump = 0;
  File_OpenMemBlock(&mem.file, path, &mb);
  void *obj = op_new(0x2c0);
  if (obj) gump = ChoiceGump_ctor(obj, &mem);
  File_Close(&mem.file);
  g_GameflowRegs[7] = Movie_GetBranchAnswer(gump);         /* the gump is not freed */
  log_fmt("gameflow: branch choice %s entry %d -> %d\n", base, n, g_GameflowRegs[7]);
  MemBlock_dtor(&mb);
  File_Close((FileBase *)pak);
  File_Close(&mem.file);
}

/* FACE005C: one subtitle string per queued branch. With a language other
   than 0-2 the path is left uninitialised, as in the original. */
static void branch_subtitles(void) {
  IffFile f;
  char path[80];
  char str[44];
  IffFile_ctor(&f);
  const char *n = 0;
  if (g_Language == 0) n = (const char *)0x004a1070;      /* BRNCHSUB */
  else if (g_Language == 2) n = (const char *)0x004a1064; /* BRNCHSBF */
  else if (g_Language == 1) n = (const char *)0x004a1058; /* BRNCHSBG */
  if (n) Path_Build(path, g_PathGameflow, n, (const char *)0x0049fb18);
  File_Open(&f.file, path, 1, 1, 0);
  if (!IffFile_FindForm(&f, 0x4b4f4f4c, 0)) {             /* LOOK */
    File_Close(&f.file);
    FatalError(S_NO_LOOK, S_SRCFILE, 0x1b2);
  }
  u8 *P32 *slot = g_MovieBranchSubs;
  while (g_GameflowCode[*g_GameflowPc] != (s32)0xface005d) {
    if (slot >= g_MovieBranchSubs + 12) continue;          /* original spins here */
    s32 v = Gameflow_DecodeOperand(g_GameflowPc);
    if (IffFile_FindChunk(&f, Int_ToTag4(v), 0)) {
      *slot = Mem_Alloc(0x2a);
      File_ReadString(&f.file, str);
      u32 len = str_len(str) + 1;
      (*slot)[0] = (u8)len;
      mem_cpy(*slot + 1, str, len);
      f.file.pos = ((f.chunk_len + 1) & ~1) + f.chunk_start + 8;
    } else {
      File_Close(&f.file);
      FatalError(S_NO_SUB, v, S_SRCFILE, 0x1dc);
    }
    slot++;
  }
  File_Close(&f.file);
  g_BranchSubsLoaded = 1;
  File_Close(&f.file);
}

/* 0040fd20 */
void credits_debug(void);

void __cdecl Gameflow_HandleMovie(s32 *pc) {
  static int once;
  if (!once++) { port_run_late_tests(); if (port_env("WC3PORT_CREDITS")) credits_debug(); }
  if (g_MoviesDisabled) { g_MovieBranch[0] = 0xffffffff; return; }
  if (pc) g_GameflowPc = pc;
  else if (!g_GameflowPc) FatalError(S_NO_PC, S_SRCFILE, 0xba);
  WaveStream_StopAll((void *)0x004a9580);
  while (g_GameflowCode[*g_GameflowPc] != (s32)0xface7fff) {
    u32 op = g_GameflowCode[(*g_GameflowPc)++];
    switch (op) {
    case 0xface002d:
      if (!g_InMovie) {
        char look[16];
        s32 n = Gameflow_DecodeOperand(g_GameflowPc);
        str_cpy(g_MovieName, g_PathMovies);
        Gameflow_ReadLookup((const char *)0x004a10c0, n, look);  /* LOOKMOVI */
        str_cat(look, (const char *)0x004a10b8);
        str_cat(g_MovieName, look);
      }
      break;
    case 0xface002e:
      if (g_InMovie) g_MovieBranch[0] = 0xffffffff;
      return;
    case 0xface002f: {
      s32 i = 0;
      u32 *p = g_MovieBranch;
      while (g_GameflowCode[*g_GameflowPc] != (s32)0xface0030)
        if (p < g_MovieBranch + 11) { *p++ = Gameflow_DecodeOperand(g_GameflowPc); i++; }
      g_MovieBranch[i] = 0xffffffff;
      if (g_InMovie) return;
      u8 sound = g_SoundOn && !g_SoundMuted;
      s32 lang = g_MovieSubtitles ? g_Language : -1;
      u8 fade = g_MovieFadeOpt && (g_MovieFadeMode == 1 || g_MovieFadeMode == -1);
      log_fmt("gameflow: movie %s branch %u (%d queued)\n", g_MovieName, g_MovieBranch[0], i);
      g_InMovie = 1;
      g_MovieResult = Movie_Play(g_MovieName, 1, lang, sound, fade, 0x12f, 0x87);
      g_InMovie = 0;
      if (g_BranchSubsLoaded) MovieBuffers_Free();
      return;
    }
    case 0xface0030: case 0xface005d: break;
    case 0xface0031: branch_choice(); break;
    case 0xface005c: branch_subtitles(); break;
    case 0xface005e: MovieBuffers_Free(); break;
    default:
      (*g_GameflowPc)--;
      *g_GameflowPc = Gameflow_ExecuteCommand(*g_GameflowPc, 1);
      break;
    }
  }
  if (g_InMovie) g_MovieBranch[0] = 0xffffffff;
}

const Hook gfmovie_hooks[] = {
  {0x0040fc80, (void *)MovieBuffers_Clear, "MovieBuffers_Clear"},
  {0x0040fca0, (void *)MovieBuffers_Free, "MovieBuffers_Free"},
  {0x0040fce0, (void *)Movie_PickFont, "Movie_PickFont"},
  {0x0040fd20, (void *)Gameflow_HandleMovie, "Gameflow_HandleMovie"},
  {0}};
