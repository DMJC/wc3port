/* A comm pilot: the radio voice of a ship. Its profile (an IFF "_AI_"
   form) holds a RADI form naming the message / sound / clip sets, the
   menu options and the radio text, then the skill bytes (ATRB) and the
   ship control's own chunks. Ported from the assembly.

   Pilot: +0 vtable, +4 profile file name, +0x54 voice id (a counter),
   +0x58 info byte, +0x5c message set, +0x60 sound set, +0x64 clip set,
   +0x68 has radio, +0x6c line table (0x43 * 20: text offset, clip, three
   clip arguments), +0x5a8 ship, +0x5ac name, +0x5bb callsign, +0x5cc
   menu count, +0x5d0 / +0x5d4 sound counts, +0x5d8 menu items, +0x5f8
   kills, +0x624.. skill bytes (+0x628 / +0x629 applied skill). */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define IffFile_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define File_ReadShort ORIG(0x00483e50, u16(__fastcall *)(u8 *))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define MsgSetCache_Find ORIG(0x00432230, u8 *(__thiscall *)(u8 *, const char *))
#define MsgSetCache_Load ORIG(0x00432280, u8 *(__thiscall *)(u8 *, const char *, u8 *))
#define MsgSetCache_Release ORIG(0x00432350, void(__thiscall *)(u8 *, u8 *))
#define SoundSetCache_Find ORIG(0x00432400, u8 *(__thiscall *)(u8 *, const char *))
#define SoundSetCache_Load ORIG(0x00432450, u8 *(__thiscall *)(u8 *, const char *, u32, u8 *))
#define SoundSet_ReadEntries ORIG(0x00432560, void(__thiscall *)(u8 *, u8 *, u32, u8 *))
#define SoundSetCache_Release ORIG(0x00432610, void(__thiscall *)(u8 *, u8 *))
#define ClipSetCache_Find ORIG(0x00432720, u8 *(__thiscall *)(u8 *, const char *))
#define ClipSetCache_Load ORIG(0x00432770, u8 *(__thiscall *)(u8 *, const char *, u8 *))
#define ClipSet_ReadEntries ORIG(0x00432880, void(__thiscall *)(u8 *, u8 *, u8 *))
#define ClipSetCache_Release ORIG(0x00432a10, void(__thiscall *)(u8 *, u8 *))
#define Comms_StopPilot ORIG(0x004332f0, u8(__fastcall *)(u8 *))
#define Pilot_BuildLineTable_ ORIG(0x00432bf0, void(__fastcall *)(u8 *))
#define Pilot_LoadRadio_ ORIG(0x00432db0, void(__thiscall *)(u8 *, u8 *))
#define Pilot_LoadMessages_ ORIG(0x00433230, void(__thiscall *)(u8 *, const char *, u8 *))
#define MSGS ((u8 *)0x004ab790)
#define CLIPS ((u8 *)0x004ab798)
#define SOUNDS ((u8 *)0x004ab7a8)
#define g_ErrBuf ((char *)0x004aa2a8)
#define g_Difficulty GLOBAL(0x004a9720, s32)
#define g_RadioText GLOBAL(0x004a335c, u8 *P32)
#define g_RadioTextSize GLOBAL(0x004a3368, u32)
#define TAG(a, b, c, d) ((u32)(d) << 24 | (u32)(c) << 16 | (u32)(b) << 8 | (u32)(a))

static void str_copy(char *d, const char *s) { while ((*d++ = *s++)) {} }

u8 *__fastcall Pilot_ctor(u8 *p) {                                                                 /* 00432ba0 */
  U32(p, 0) = 0x0049c7c0;
  GLOBAL(0x004a3348, s32)++;
  U32(p, 0x54) = (GLOBAL(0x004a3348, u32) | 0xffffcd00u) << 16;
  U8(p, 0x68) = 0;
  I32(p, 0x5a8) = 0; I32(p, 0x5cc) = 0; I32(p, 0x5f8) = 0;
  U8(p, 0x5fc) = 0;
  I32(p, 0x5c) = 0; I32(p, 0x60) = 0; I32(p, 0x64) = 0;
  return p;
}
/* 00432bf0: index the message set: records of line, clip, three clip
   arguments, then the text. A line past the table is written before the
   check, and a runaway string reads on past the end, as in the original */
void __fastcall Pilot_BuildLineTable(u8 *p) {
  u8 *set = PTR(p, 0x5c), *t = PTR(set, 0x14);
  s32 size = I32(set, 0x18);
  for (int i = 0; i < 0x43; i++) {
    u8 *ln = p + 0x6c + i * 20;
    I32(ln, 0) = 0; U8(ln, 4) = 0xff; I32(ln, 8) = 0; I32(ln, 0xc) = 0; I32(ln, 0x10) = 0;
  }
  s32 i = 0;
  while (i < size) {
    u32 id = t[i];
    u8 *ln = p + 0x6c + id * 20;
    U8(ln, 4) = t[i + 1];
    I32(ln, 0x10) = *(s32 *)(t + i + 2);
    I32(ln, 8) = *(s32 *)(t + i + 6);
    I32(ln, 0xc) = *(s32 *)(t + i + 10);
    i += 14;
    if (id < 0x43) I32(ln, 0) = i;
    else FatalErrorF((const char *)0x004a33e0);
    while (t[i++]) if (i >= size) FatalErrorF((const char *)0x004a33c0);
  }
}
/* 00432cb0: the ship's AI profile (PROF, version 2.00) through the vtable */
void __thiscall Pilot_LoadAIProfile(u8 *p, u8 *ship) {
  u8 f[0xa4];
  char path[0x48];
  PTR(p, 0x5a8) = ship;
  IffFile_ctor(f);
  Path_Build(path, (const char *)0x004a9ef8, (const char *)PTR(p, 0x5a8) + 4, (const char *)0x004a3020);
  File_Open(f, path, 1, 1, 0);
  if (IffFile_FindForm(f, TAG('P', 'R', 'O', 'F'), 0)) {
    s32 ver = 0;
    if (IffFile_FindChunk(f, TAG('V', 'E', 'R', 'S'), 0)) ver = File_ReadShort(f);
    if (ver != 0x200) { crt_sprintf(g_ErrBuf, (const char *)0x004a3440, f); FatalErrorF(g_ErrBuf); }
    NAT(*(void(__thiscall *P32 *)(u8 *, u8 *))PTR(p, 0))(p, f);
  } else { crt_sprintf(g_ErrBuf, (const char *)0x004a3414, f); FatalErrorF(g_ErrBuf); }
  IffFile_dtor(f);
}
static void pick(u8 *iff, u32 base, u32 hard, u32 easy) {   /* the difficulty's chunk, else the plain one */
  if (g_Difficulty == 2) { if (!IffFile_FindChunk(iff, hard, 0)) IffFile_FindChunk(iff, base, 0); }
  else if (g_Difficulty == 1) { if (!IffFile_FindChunk(iff, easy, 0)) IffFile_FindChunk(iff, base, 0); }
}
/* 00432db0: the RADI form: the sets (shared ones by DATA name, else the
   pilot's own chunks), sound counts, radio text and menu options. The
   DATA name is read without a terminator, as in the original */
void __thiscall Pilot_LoadRadio(u8 *p, u8 *iff) {
  str_copy((char *)p + 4, (const char *)iff);
  if (!IffFile_FindForm(iff, TAG('R', 'A', 'D', 'I'), 0)) return;
  U8(p, 0x68) = 1;
  U8(p, 0x58) = 0;
  if (IffFile_FindChunk(iff, TAG('I', 'N', 'F', 'O'), 0)) {
    U8(p, 0x58) = File_ReadByte(iff);
    File_ReadByte(iff);
    File_Read(iff, p + 0x5ac, 0xf);
    File_Read(iff, p + 0x5bb, 0xf);
  }
  GLOBAL(0x004ab7a0, u8) = 0;
  if (IffFile_FindChunk(iff, TAG('C', 'T', 'R', 'L'), 0)) GLOBAL(0x004ab7a0, u8) = 1;
  char name[16];
  name[0] = 0;
  if (IffFile_FindChunk(iff, TAG('D', 'A', 'T', 'A'), 0)) File_Read(iff, name, 0xf);
  const char *cs = (const char *)p + 0x5bb;
  if (name[0]) {
    PTR(p, 0x60) = SoundSetCache_Find(SOUNDS, name);
    PTR(p, 0x64) = ClipSetCache_Find(CLIPS, name);
    PTR(p, 0x5c) = MsgSetCache_Find(MSGS, name);
    if (!PTR(p, 0x60) || !PTR(p, 0x64) || !PTR(p, 0x5c)) {
      u8 f[0xa4];
      char path[0x48];
      IffFile_ctor(f);
      Path_Build(path, (const char *)0x004aa478, name, (const char *)0x004a3020);
      File_Open(f, path, 1, 1, 0);
      if (IffFile_FindForm(f, TAG('P', 'R', 'O', 'F'), 0)) {
        if (!PTR(p, 0x60) && IffFile_FindChunk(f, TAG('S', 'O', 'N', 'D'), 0)) PTR(p, 0x60) = SoundSetCache_Load(SOUNDS, name, U32(p, 0x54), f);
        if (!PTR(p, 0x64) && IffFile_FindChunk(f, 0x564d46, 0)) PTR(p, 0x64) = ClipSetCache_Load(CLIPS, name, f);
        if (!PTR(p, 0x5c)) Pilot_LoadMessages_(p, name, f);
      }
      IffFile_dtor(f);
    }
    if (PTR(p, 0x5c)) Pilot_BuildLineTable_(p);
  } else {
    PTR(p, 0x60) = SoundSetCache_Find(SOUNDS, cs);
    PTR(p, 0x64) = ClipSetCache_Find(CLIPS, cs);
    PTR(p, 0x5c) = MsgSetCache_Find(MSGS, cs);
    if (PTR(p, 0x5c)) Pilot_BuildLineTable_(p);
  }
  if (IffFile_FindChunk(iff, TAG('S', 'O', 'N', 'D'), 0)) {
    if (!PTR(p, 0x60)) PTR(p, 0x60) = SoundSetCache_Load(SOUNDS, cs, U32(p, 0x54), iff);
    else SoundSet_ReadEntries(SOUNDS, PTR(p, 0x60), U32(p, 0x54), iff);
  }
  if (IffFile_FindChunk(iff, 0x564d46, 0)) {   /* "FMV" */
    if (!PTR(p, 0x64)) PTR(p, 0x64) = ClipSetCache_Load(CLIPS, cs, iff);
    else ClipSet_ReadEntries(CLIPS, PTR(p, 0x64), iff);
  }
  if (!PTR(p, 0x5c)) {
    Pilot_LoadMessages_(p, cs, iff);
    if (PTR(p, 0x5c)) Pilot_BuildLineTable_(p);
  }
  I32(p, 0x5d0) = 0;
  I32(p, 0x5d4) = 0;
  u8 *snd = PTR(p, 0x60);
  if (snd) {   /* sounds 0x6e..0x7e, else 0x21..0x2a; and 0x39..0x42 */
    for (u32 o = 0xa50; o <= 0xbd0; o += 0x18) if (I32(PTR(snd, 0x14), o)) I32(p, 0x5d0)++;
    if (!I32(p, 0x5d0)) for (u32 o = 0x318; o <= 0x3f0; o += 0x18) if (I32(PTR(snd, 0x14), o)) I32(p, 0x5d0)++;
    for (u32 o = 0x558; o <= 0x630; o += 0x18) if (I32(PTR(snd, 0x14), o)) I32(p, 0x5d4)++;
  }
  if (IffFile_FindChunk(iff, TAG('A', 'S', 'K', 'S'), 0)) {
    pick(iff, TAG('A', 'S', 'K', 'S'), TAG('A', 'S', 'K', 'F'), TAG('A', 'S', 'K', 'G'));
    Mem_Free(g_RadioText);
    g_RadioText = Mem_Alloc(U32(iff, 0x90));
    g_RadioTextSize = U32(iff, 0x90);
    I32(iff, 0x60) = I32(iff, 0x94) + 8;
    File_Read(iff, g_RadioText, U32(iff, 0x90));
  }
  if (IffFile_FindChunk(iff, TAG('O', 'P', 'T', 'S'), 0)) {
    s32 n = I32(iff, 0x90);
    I32(p, 0x5cc) = n > 8 ? 8 : n;
    for (s32 i = 0; i < I32(p, 0x5cc); i++) I32(p, 0x5d8 + i * 4) = File_ReadByte(iff);
  }
  IffFile_ExitForm(iff);
}
/* 00433230 */
void __thiscall Pilot_LoadMessages(u8 *p, const char *name, u8 *iff) {
  if (!IffFile_FindChunk(iff, TAG('M', 'S', 'G', 'S'), 0)) return;
  pick(iff, TAG('M', 'S', 'G', 'S'), TAG('M', 'S', 'G', 'F'), TAG('M', 'S', 'G', 'G'));
  PTR(p, 0x5c) = MsgSetCache_Load(MSGS, name, iff);
}
/* 004332b0: the pointers are left as they were */
void __fastcall Pilot_ReleaseRadio(u8 *p) {
  Comms_StopPilot(p);
  if (PTR(p, 0x60)) SoundSetCache_Release(SOUNDS, PTR(p, 0x60));
  if (PTR(p, 0x64)) ClipSetCache_Release(CLIPS, PTR(p, 0x64));
  if (PTR(p, 0x5c)) MsgSetCache_Release(MSGS, PTR(p, 0x5c));
}
/* 00433890: the whole profile: radio, skills, then the ship control's chunks */
void __thiscall Pilot_LoadProfile(u8 *p, u8 *iff) {
  u8 b[8];
  Pilot_LoadRadio_(p, iff);
  if (!IffFile_FindForm(iff, TAG('_', 'A', 'I', '_'), 0)) {
    crt_sprintf(g_ErrBuf, (const char *)0x004a3474, iff);
    FatalErrorF(g_ErrBuf);
    return;
  }
  if (IffFile_FindChunk(iff, TAG('A', 'T', 'R', 'B'), 0)) {
    if (I32(iff, 0x90) == 8) {
      File_Read(iff, b, 8);
      for (int i = 0; i < 8; i++) U8(p, 0x624 + i) = b[i];
      U8(p, 0x62c) = b[4];
      U8(p, 0x62d) = b[5];
      I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8;
      goto ctl;
    }
    crt_sprintf(g_ErrBuf, (const char *)0x004a34c4, iff);
  } else crt_sprintf(g_ErrBuf, (const char *)0x004a349c, iff);
  FatalErrorF(g_ErrBuf);
ctl:;
  u8 *c = PTR(PTR(p, 0x5a8), 0x94);
  NAT(*(void(__thiscall *P32 *)(u8 *, u8 *))(PTR(c, 0) + 8))(c, iff);
}
/* 004339d0: the skill for the difficulty. Levels 1 and 4 derive the
   second from the first skill byte, as in the original */
void __fastcall Pilot_ApplySkill(u8 *p) {
  u8 a = U8(p, 0x62c);
  switch (GLOBAL(0x004a2ca0, u8)) {
    case 0: U8(p, 0x628) = 0; U8(p, 0x629) = 0; break;
    case 1: U8(p, 0x628) = a ? a - 1 : 0; U8(p, 0x629) = U8(p, 0x62d) ? a - 1 : 0; break;
    case 2: U8(p, 0x628) = a; U8(p, 0x629) = U8(p, 0x62d); break;
    case 3: U8(p, 0x628) = 1; U8(p, 0x629) = 1; break;
    case 4: U8(p, 0x628) = a == 2 ? 2 : a + 1; U8(p, 0x629) = U8(p, 0x62d) == 2 ? 2 : a + 1; break;
    case 5: U8(p, 0x628) = 2; U8(p, 0x629) = 2; break;
  }
}

const Hook pilot_hooks[] = {
  {0x00432ba0, (void *)Pilot_ctor, "Pilot_ctor"}, {0x00432bf0, (void *)Pilot_BuildLineTable, "Pilot_BuildLineTable"},
  {0x00432cb0, (void *)Pilot_LoadAIProfile, "Pilot_LoadAIProfile"}, {0x00432db0, (void *)Pilot_LoadRadio, "Pilot_LoadRadio"},
  {0x00433230, (void *)Pilot_LoadMessages, "Pilot_LoadMessages"}, {0x004332b0, (void *)Pilot_ReleaseRadio, "Pilot_ReleaseRadio"},
  {0x00433890, (void *)Pilot_LoadProfile, "Pilot_LoadProfile"}, {0x004339d0, (void *)Pilot_ApplySkill, "Pilot_ApplySkill"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test */
typedef struct {
  u8 pad[0x10], pilot[0x1500], ship[0x100], ctrl[0x10], iff[0xa8], msgset[0x20], sndset[0x20], clipset[0x20], text[0x300], sndarr[0xc20], heap[0x400];
  u8 vt[0x10], cvt[0x10];
} PSide;
static PSide g_ps[2];
static int g_psd;
static u32 g_plog[2][512], g_pln[2], g_pstream[64], g_ppos[2], g_pstk;
static void plog(u32 v) { if (g_pln[g_psd] < 512) g_plog[g_psd][g_pln[g_psd]] = v; g_pln[g_psd]++; }
static u32 poff(const void *p) {
  const u8 *b = (const u8 *)&g_ps[g_psd];
  if ((u32)p < g_pstk && (u32)p > g_pstk - 0x20000) return 0x57ac0000u;
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(PSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 pnext(void) { return g_pstream[g_ppos[g_psd]++ & 63]; }
static void pstr(const char *n) { u32 w = 0; for (int i = 0; i < 64 && n[i]; i++) w = w * 31 + (u8)n[i]; plog(w); }
static u8 *pset(int kind) {   /* a set the caches hand back, or none */
  PSide *S = &g_ps[g_psd];
  if (pnext() % 3 == 0) return 0;
  return kind == 0 ? S->msgset : kind == 1 ? S->sndset : S->clipset;
}
static s32 __thiscall pr_form(u8 *f, u32 tag, s32 n) { plog(0x300); plog(poff(f)); plog(tag); return pnext() % 5 != 0; }
static s32 __thiscall pr_chunk(u8 *f, u32 tag, s32 n) {
  plog(0x301); plog(poff(f)); plog(tag);
  s32 r = pnext() % 3 != 0;
  if (r && (tag == TAG('O', 'P', 'T', 'S') || tag == TAG('A', 'S', 'K', 'S'))) I32(f, 0x90) = (s32)(pnext() % 12) - 1;
  if (r && tag == TAG('A', 'T', 'R', 'B')) I32(f, 0x90) = pnext() % 4 ? 8 : 6;
  return r;
}
static s32 __fastcall pr_exit(u8 *f) { plog(0x302); plog(poff(f)); return 1; }
static void __fastcall pr_ctor(u8 *f) { plog(0x303); plog(poff(f)); U32(f, 0x60) = 0; U32(f, 0x90) = 4; U32(f, 0x94) = 0x40; }
static void __fastcall pr_dtor(u8 *f) { plog(0x304); plog(poff(f)); }
static s32 __thiscall pr_open(u8 *f, const char *path, s32 a, s32 b, s32 c) { plog(0x305); plog(poff(f)); pstr(path); plog((u32)(a | b << 4 | c << 8)); return 1; }
static u32 __thiscall pr_read(u8 *f, void *d, u32 n) {
  plog(0x306); plog(poff(f)); plog(poff(d)); plog(n);
  for (u32 i = 0; i < n && i < 0x40; i++) ((u8 *)d)[i] = (u8)('a' + pnext() % 26);
  if (n == 0xf) { ((u8 *)d)[pnext() % 15] = 0; if (pnext() % 4 == 0) ((u8 *)d)[0] = 0; }   /* the DATA name has no terminator of its own */
  I32(f, 0x60) += (s32)n;
  return n;
}
static u8 __fastcall pr_byte(u8 *f) { plog(0x307); plog(poff(f)); return (u8)pnext(); }
static u16 __fastcall pr_short(u8 *f) { plog(0x308); plog(poff(f)); return pnext() % 3 ? 0x200 : (u16)pnext(); }
static void __thiscall pr_path(char *out, const char *a, const char *b, const char *c) {
  plog(0x309); plog((u32)a); pstr(b); plog((u32)c);
  int i = 0;
  for (; i < 15 && b[i]; i++) out[i] = b[i];
  out[i] = 0;
}
static int __cdecl pr_sprintf(char *d, const char *f, const u8 *a) { plog(0x30a); plog((u32)d); plog((u32)f); plog(poff(a)); return 0; }
static void __cdecl pr_fatal(const char *f) { plog(0x30b); plog((u32)f); }
static u8 *__cdecl pr_alloc(u32 n) { plog(0x30c); plog(n); return g_ps[g_psd].heap; }
static void __cdecl pr_free(void *p) { plog(0x30d); plog(poff(p)); }
static u8 *__thiscall pr_mfind(u8 *c, const char *n) { plog(0x310); plog((u32)c); pstr(n); return pset(0); }
static u8 *__thiscall pr_sfind(u8 *c, const char *n) { plog(0x311); plog((u32)c); pstr(n); return pset(1); }
static u8 *__thiscall pr_cfind(u8 *c, const char *n) { plog(0x312); plog((u32)c); pstr(n); return pset(2); }
static u8 *__thiscall pr_mload(u8 *c, const char *n, u8 *f) { plog(0x313); pstr(n); plog(poff(f)); return pset(0); }
static u8 *__thiscall pr_sload(u8 *c, const char *n, u32 fl, u8 *f) { plog(0x314); pstr(n); plog(fl); plog(poff(f)); return pset(1); }
static u8 *__thiscall pr_cload(u8 *c, const char *n, u8 *f) { plog(0x315); pstr(n); plog(poff(f)); return pset(2); }
static void __thiscall pr_sread(u8 *c, u8 *s, u32 fl, u8 *f) { plog(0x316); plog(poff(s)); plog(fl); plog(poff(f)); }
static void __thiscall pr_cread(u8 *c, u8 *s, u8 *f) { plog(0x317); plog(poff(s)); plog(poff(f)); }
static void __thiscall pr_rel(u8 *c, u8 *s) { plog(0x318); plog((u32)c); plog(poff(s)); }
static u8 __fastcall pr_stop(u8 *p) { plog(0x319); plog(poff(p)); return 0; }
static void __thiscall pr_vt0(u8 *p, u8 *f) { plog(0x31a); plog(poff(p)); plog(poff(f)); }
static void __thiscall pr_cvt2(u8 *c, u8 *f) { plog(0x31b); plog(poff(c)); plog(poff(f)); }
/* random bytes that read (at any alignment) as an address in the sides or
   the stack would be relocated in one copy and not the other: move them off */
static void p_clean(u8 *b, u32 n) {
  for (u32 i = 0; i + 4 <= n; i++) {
    u32 v = *(const u32 *)(b + i);
    if (v - (u32)&g_ps[0] < 2 * sizeof(PSide) || v - (g_pstk - 0x20000) < 0x20000) b[i + 3] ^= 0x40;
  }
}
static s32 prr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void p_build(PSide *S) {
  rng_fill(S, sizeof(PSide));
  p_clean((u8 *)S, sizeof(PSide));
  u8 *p = S->pilot;
  PTR(p, 0) = S->vt; PTR(S->vt, 0) = (u8 *)pr_vt0;
  PTR(p, 0x5a8) = S->ship;
  PTR(S->ship, 0x94) = S->ctrl; PTR(S->ctrl, 0) = S->cvt; PTR(S->cvt, 8) = (u8 *)pr_cvt2;
  U8(S->ship, 4 + prr(0, 12)) = 0;
  U8(S->iff, prr(0, 30)) = 0;
  U8(p, 0x5bb + prr(0, 14)) = 0;
  I32(S->iff, 0x94) = prr(0, 0x100);
  PTR(p, 0x5c) = prr(0, 3) ? S->msgset : 0;
  PTR(p, 0x60) = prr(0, 3) ? S->sndset : 0;
  PTR(p, 0x64) = prr(0, 3) ? S->clipset : 0;
  PTR(S->sndset, 0x14) = S->sndarr;
  for (u32 o = 0; o < 0xc18; o += 4) I32(S->sndarr, o) = prr(0, 2) ? 0 : (s32)rng_next();
  /* the message text: records of line, clip, 12 bytes, a string */
  PTR(S->msgset, 0x14) = S->text;
  u32 at = 0;
  int n = prr(0, 12);
  for (int k = 0; k < n && at < 0x200; k++) {
    S->text[at++] = (u8)(prr(0, 15) ? prr(0, 0x42) : prr(0x43, 0xff));
    at += 13;
    int len = prr(0, 10);
    for (int j = 0; j < len; j++) S->text[at++] = (u8)('a' + prr(0, 25));
    S->text[at++] = 0;
  }
  for (u32 i = at; i < sizeof S->text; i++) S->text[i] = 0;
  I32(S->msgset, 0x18) = prr(0, 7) ? (s32)at : prr(0, (s32)at);   /* sometimes cut inside a string */
  p_clean(S->text, sizeof S->text); p_clean(S->sndarr, sizeof S->sndarr);
}
static int t_pilot(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x4835b0, (void *)pr_form}, {0x483830, (void *)pr_chunk}, {0x483950, (void *)pr_exit}, {0x4834e0, (void *)pr_ctor},
    {0x484090, (void *)pr_dtor}, {0x483a00, (void *)pr_open}, {0x483c50, (void *)pr_read}, {0x483e30, (void *)pr_byte},
    {0x483e50, (void *)pr_short}, {0x489980, (void *)pr_path}, {0x490820, (void *)pr_sprintf}, {0x4702b0, (void *)pr_fatal},
    {0x480b0b, (void *)pr_alloc}, {0x480c92, (void *)pr_free}, {0x432230, (void *)pr_mfind}, {0x432400, (void *)pr_sfind},
    {0x432720, (void *)pr_cfind}, {0x432280, (void *)pr_mload}, {0x432450, (void *)pr_sload}, {0x432770, (void *)pr_cload},
    {0x432560, (void *)pr_sread}, {0x432880, (void *)pr_cread}, {0x432350, (void *)pr_rel}, {0x432610, (void *)pr_rel},
    {0x432a10, (void *)pr_rel}, {0x4332f0, (void *)pr_stop}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  static const u32 ga[6] = {0x004a3348, 0x004ab7a0, 0x004a9720, 0x004a2ca0, 0x004a335c, 0x004a3368};
  u32 gsave[6], gval[6], gres[2][6];
  for (int i = 0; i < 6; i++) gsave[i] = GLOBAL(ga[i], u32);
  u8 here; g_pstk = (u32)&here + 0x1000;
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 24000; it++) {
    int op = it % 8;
    p_build(&g_ps[0]);
    for (int i = 0; i < 64; i++) g_pstream[i] = rng_next();
    for (int i = 0; i < 6; i++) gval[i] = rng_next();
    gval[2] = (u32)prr(0, 3); gval[3] = (u32)prr(0, 6);
    gval[4] = (u32)g_ps[0].heap;
    const u8 *A = (const u8 *)&g_ps[0]; u8 *Bp = (u8 *)&g_ps[1];
    for (u32 i = 0; i + 4 <= sizeof(PSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v - (u32)A < sizeof(PSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    u32 r[2];
    for (int s = 0; s < 2; s++) {
      PSide *S = &g_ps[s];
      g_psd = s; g_pln[s] = 0; g_ppos[s] = 0;
      for (int i = 0; i < 6; i++) GLOBAL(ga[i], u32) = gval[i];
      if (s) GLOBAL(0x004a335c, u8 *P32) = S->heap;
      u8 *p = S->pilot;
      r[s] = 0;
      switch (op) {
        case 0: r[s] = poff(s ? Pilot_ctor(p) : ORIG(0x00432ba0, u8 *(__fastcall *)(u8 *))(p)); break;
        case 1: PTR(p, 0x5c) = S->msgset;   /* the original takes a set for granted */
          if (s) Pilot_BuildLineTable(p); else Pilot_BuildLineTable_(p); break;
        case 2: if (s) Pilot_LoadAIProfile(p, S->ship); else ORIG(0x00432cb0, void(__thiscall *)(u8 *, u8 *))(p, S->ship); break;
        case 3: if (s) Pilot_LoadRadio(p, S->iff); else Pilot_LoadRadio_(p, S->iff); break;
        case 4: if (s) Pilot_LoadMessages(p, (const char *)p + 0x5bb, S->iff); else Pilot_LoadMessages_(p, (const char *)p + 0x5bb, S->iff); break;
        case 5: if (s) Pilot_ReleaseRadio(p); else ORIG(0x004332b0, void(__fastcall *)(u8 *))(p); break;
        case 6: if (s) Pilot_LoadProfile(p, S->iff); else ORIG(0x00433890, void(__thiscall *)(u8 *, u8 *))(p, S->iff); break;
        case 7: if (s) Pilot_ApplySkill(p); else ORIG(0x004339d0, void(__fastcall *)(u8 *))(p); break;
      }
      for (int i = 0; i < 6; i++) gres[s][i] = GLOBAL(ga[i], u32);
      gres[s][4] = poff((void *)gres[s][4]);
    }
    int ld = g_pln[0] != g_pln[1];
    for (u32 i = 0; !ld && i < g_pln[0] && i < 512; i++) ld = g_plog[0][i] != g_plog[1][i];
    int gd = 0;
    for (int i = 0; i < 6; i++) if (gres[0][i] != gres[1][i]) gd = i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(PSide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(PSide); j++) {
        u32 x = *(const u32 *)(A + j), y = *(const u32 *)(Bp + j);
        if (x - (u32)A < sizeof(PSide) && x - (u32)A == y - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10) {
      u32 k = 0;
      while (k < g_pln[0] && k < g_pln[1] && k < 512 && g_plog[0][k] == g_plog[1][k]) k++;
      log_fmt("  op %d step %d: log %d (%u/%u at %u: %x/%x) globals %d mem %x ret %x/%x\n", op, it, ld, g_pln[0], g_pln[1], k,
              k < 512 ? g_plog[0][k] : 0, k < 512 ? g_plog[1][k] : 0, gd, md ? md - 1 : 0, r[0], r[1]);
    }
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (int i = 0; i < 6; i++) GLOBAL(ga[i], u32) = gsave[i];
  return bad;
}
const Test pilot_tests[] = {{"pilots", t_pilot}, {0}};
#else
const Test pilot_tests[] = {{0}};
#endif
