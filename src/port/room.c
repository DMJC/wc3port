/* A gameflow room (ROOM.CPP): +0 its gump list, +4 its palette (0x300).
   Loading reads the palette (an entry of the scene PAK named by an _ID_
   chunk, or a PALT chunk), the background gump (BKGD form) and the actors
   (ACTR form) as gumps under it; the extras (XTRA form) go under the
   first gump. Also two FlagSet helpers (the rest are in gamedata.c).
   Ported from the assembly (WC3W.EXE 46c3e0-46c6ce, 46c7c0, 46c8f0). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define SRC ((const char *)0x004a5904)   /* D:\wc3\src\gameflow\ROOM.CPP */
#define TAG_PALT 0x544c4150u
#define TAG_ID 0x5f44495fu
#define TAG_BKGD 0x44474b42u
#define TAG_ACTR 0x52544341u
#define TAG_XTRA 0x41525458u

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, void(__fastcall *)(u8 *))
#define Pak_SelectEntry ORIG(0x004846c0, s32(__thiscall *)(u8 *, s32))
#define Pak_ReadEntry ORIG(0x004844f0, s32(__thiscall *)(u8 *, s32, u8 *))
#define GumpNodeList_ctor ORIG(0x004688a0, u8 **(__fastcall *)(u8 *P32 *))
#define GumpNodeList_Free2 ORIG(0x004688b0, void(__fastcall *)(u8 *P32 *))
#define Gump_Load ORIG(0x004689e0, u8 *(__thiscall *)(u8 *P32 *, u8 *, u8 *, u8 *))
#define GumpNodeList_FindById ORIG(0x004689b0, u8 *(__thiscall *)(u8 *P32 *, s32))
#define Room_Free ORIG(0x0046c410, void(__fastcall *)(u8 *))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))

static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }

/* 0046c3e0 */
u8 *__fastcall Room_ctor(u8 *r) {
  GumpNodeList_ctor((u8 *P32 *)r);
  return r;
}
/* 0046c3f0 */
void __fastcall Room_dtor(u8 *r) {
  Room_Free(r);
  GumpNodeList_Free2((u8 *P32 *)r);
}
/* 0046c420: the palette, the background and the actors. After the fatal
   errors for a missing _ID_ chunk or BKGD form the original goes on with
   a stack word it never set (the one under its return address): the
   entry stub keeps it. */
u32 g_RoomStackWord;
void __fastcall Room_LoadBody(u8 *r, u32 edx, u8 *iff, u8 *pak) {
  (void)edx;
  if (*(u8 *P32 *)r) Room_Free(r);
  s32 id;
  if (pak) {
    if (!FindForm(iff, TAG_PALT, 0)) {
      File_Close(iff);
      File_Close(pak);
      FatalError((const char *)0x004a58bc, SRC, 0x7c);
    } else {
      if (FindChunk(iff, TAG_ID, 0)) {
        id = File_ReadLong(iff);
        iff_skip(iff);
      } else {
        File_Close(iff);
        File_Close(pak);
        FatalError((const char *)0x0049f4bc, SRC, 0x64);
        id = (s32)g_RoomStackWord;
      }
      if (!Pak_SelectEntry(pak, id)) {
        File_Close(iff);
        File_Close(pak);
        FatalError((const char *)0x0049f494, id, SRC, 0x76);
      } else {
        if (I32(pak, 0x9c) > 0x300) FatalError((const char *)0x004a58e8, SRC, 0x6c);
        Pak_ReadEntry(pak, id, r + 4);
      }
    }
    IffFile_ExitForm(iff);
  } else if (!FindChunk(iff, TAG_PALT, 0)) {
    File_Close(iff);
    File_Close(pak);
    FatalError((const char *)0x004a58bc, SRC, 0x8f);
  } else {
    I32(iff, 0x60) = I32(iff, 0x94) + 8;
    File_Read(iff, r + 4, I32(iff, 0x90));
    iff_skip(iff);
  }
  u8 *base;
  if (FindForm(iff, TAG_BKGD, 0)) {
    base = Gump_Load((u8 *P32 *)r, iff, pak, 0);
    if (!base) {
      File_Close(iff);
      File_Close(pak);
      FatalError((const char *)0x004a5898, SRC, 0x9e);
    }
    IffFile_ExitForm(iff);
  } else {
    File_Close(iff);
    File_Close(pak);
    FatalError((const char *)0x004a5860, SRC, 0xa7);
    base = (u8 *)g_RoomStackWord;
  }
  if (FindForm(iff, TAG_ACTR, 0)) {
    while (Gump_Load((u8 *P32 *)r, iff, pak, base)) GumpNodeList_FindById((u8 *P32 *)r, 0x12);
    IffFile_ExitForm(iff);
  }
}
#if defined(__x86_64__)   /* (the stack word is read only on the error paths) */
void __thiscall ScenePalette_Load(u8 *r, u8 *iff, u8 *pak) { g_RoomStackWord = 0; Room_LoadBody(r, 0, iff, pak); }
#else
__attribute__((naked)) void __thiscall ScenePalette_Load(u8 *r, u8 *iff, u8 *pak) {
  __asm__ volatile("movl -4(%esp), %eax\n\tmovl %eax, " SYM(g_RoomStackWord) "\n\tjmp " FASTSYM(Room_LoadBody, 16));
}
#endif
/* 0046c660: the extras, under the first gump */
void __thiscall Room_LoadExtras(u8 *r, u8 *iff, u8 *pak) {
  if (!*(u8 *P32 *)r) {
    File_Close(iff);
    File_Close(pak);
    FatalError((const char *)0x004a5924, SRC, 0xc4);
  }
  u8 *base = P(*(u8 *P32 *)r, 8);
  if (!FindForm(iff, TAG_XTRA, 0)) return;
  while (Gump_Load((u8 *P32 *)r, iff, pak, base)) {}
  IffFile_ExitForm(iff);
}
/* 0046c7c0 */
void __fastcall FlagSet_Free(u8 *f) {
  if (P(f, 8)) { Mem_Free(P(f, 8)); P(f, 8) = 0; }
}
/* 0046c8f0 */
s32 __fastcall FlagSet_ByteCount(u8 *f) { return I32(f, 4); }

const Hook room_hooks[] = {
  {0x0046c3e0, (void *)Room_ctor, "Room_ctor"},
  {0x0046c3f0, (void *)Room_dtor, "Room_dtor"},
  {0x0046c420, (void *)ScenePalette_Load, "ScenePalette_Load"},
  {0x0046c660, (void *)Room_LoadExtras, "Room_LoadExtras"},
  {0x0046c7c0, (void *)FlagSet_Free, "FlagSet_Free"},
  {0x0046c8f0, (void *)FlagSet_ByteCount, "FlagSet_ByteCount"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test */
static u32 g_rm_seed, g_rm_fold, g_rm_nload, g_rm_maxload;
static u8 g_rm_room[0x310], g_rm_iff[0xa4], g_rm_pak[0xa4], g_rm_gump[0x20];
static u32 rm_rand(void) { g_rm_seed = g_rm_seed * 1103515245u + 12345u; return g_rm_seed >> 8; }
static s32 rm_r(s32 lo, s32 hi) { return lo + (s32)(rm_rand() % (u32)(hi - lo + 1)); }
static u32 rm_word(void) { return ((rm_rand() << 8) ^ rm_rand()) | 0x10000000u; }
static u32 rm_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void rm_mix(u32 v) { g_rm_fold = g_rm_fold * 31 + v; }
static s32 rm_fold_n(u32 ecx, const u32 *a, int n) { u32 v = rm_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + rm_canon(a[i]); rm_mix(v); return (s32)rm_word(); }
static s32 rm_f0(u32 ecx, const u32 *a) { rm_fold_n(ecx, a, 0); return 0; }
static s32 rm_f1(u32 ecx, const u32 *a) { return rm_fold_n(ecx, a, 1); }
static s32 rm_f2(u32 ecx, const u32 *a) { return rm_fold_n(ecx, a, 2); }
static s32 rm_fatal(u32 ecx, const u32 *a) { rm_fold_n(ecx, a, a[0] == 0x0049f494 ? 4 : 3); return 0; }
static s32 rm_find(u32 ecx, const u32 *a) {
  rm_fold_n(ecx, a, 2);
  I32(ecx, 0x90) = rm_r(0, 0x300); I32(ecx, 0x94) = rm_r(0, 0x1000);
  return rm_rand() % 4 ? (s32)rm_word() : 0;
}
static s32 rm_read(u32 ecx, const u32 *a) { rm_mix(I32(ecx, 0x60)); return rm_fold_n(ecx, a, 2); }   /* where it reads from */
static s32 rm_select(u32 ecx, const u32 *a) { rm_fold_n(ecx, a, 1); I32(ecx, 0x9c) = rm_r(0x2fe, 0x302); return rm_rand() % 5 ? 1 : 0; }
static s32 rm_load(u32 ecx, const u32 *a) {   /* a few gumps, then none */
  rm_fold_n(ecx, a, 3);
  return ++g_rm_nload <= g_rm_maxload ? (s32)g_rm_gump : 0;
}
static u32 rm_state(void) {
  u32 h = g_rm_nload;
  for (u32 i = 0; i < sizeof g_rm_room; i++) h = h * 31 + g_rm_room[i];
  for (u32 i = 0; i < sizeof g_rm_iff; i++) h = h * 31 + g_rm_iff[i];
  for (u32 i = 0; i < sizeof g_rm_pak; i++) h = h * 31 + g_rm_pak[i];
  return h;
}
/* a call with the word under the callee's return address set */
__attribute__((naked)) static void __cdecl rm_call_slot(void *fn, u8 *r, u8 *iff, u8 *pak, u32 slot) {
  __asm__ volatile("movl 4(%esp), %edx\n\tmovl 8(%esp), %ecx\n\tmovl 20(%esp), %eax\n\tmovl %eax, -16(%esp)\n\t"
                   "pushl 16(%esp)\n\tpushl 16(%esp)\n\tcall *%edx\n\tret");
}
static int t_room(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 1, 0, 1, 0, 0, rm_fatal}, {0x004835b0, 2, 1, 0, 0, 0, rm_find}, {0x00483830, 2, 1, 0, 0, 0, rm_find},
    {0x00483e70, 0, 1, 0, 0, 0, rm_f0}, {0x00483c50, 2, 1, 0, 0, 0, rm_read}, {0x00483b10, 0, 1, 0, 0, 0, rm_f0},
    {0x00483950, 0, 1, 0, 0, 0, rm_f0}, {0x004846c0, 1, 1, 0, 0, 0, rm_select}, {0x004844f0, 2, 1, 0, 0, 0, rm_f2},
    {0x004688a0, 0, 1, 0, 0, 0, rm_f0}, {0x004688b0, 0, 1, 0, 0, 0, rm_f0}, {0x004689e0, 3, 1, 0, 0, 0, rm_load},
    {0x004689b0, 1, 1, 0, 0, 0, rm_f1}, {0x0046c410, 0, 1, 0, 0, 0, rm_f0}, {0x00480c92, 1, 0, 1, 0, 0, rm_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof room_hooks / sizeof room_hooks[0] - 1 };
  int bad = 0;
  for (int it = 0; it < 6000; it++) {
    const Hook *hk = &room_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], fo[2], rv[2];
    for (int s = 0; s < 2; s++) {
      g_rm_seed = seed; g_rm_fold = 0; g_rm_nload = 0;
      g_rm_maxload = (u32)(rm_rand() % 3 ? rm_r(0, 4) : 0);
      for (u32 i = 0; i < sizeof g_rm_room; i += 4) *(u32 *)(g_rm_room + i) = rm_word();
      for (u32 i = 0; i < sizeof g_rm_iff; i += 4) *(u32 *)(g_rm_iff + i) = rm_word();
      for (u32 i = 0; i < sizeof g_rm_pak; i += 4) *(u32 *)(g_rm_pak + i) = rm_word();
      *(u8 *P32 *)g_rm_room = rm_rand() % 3 ? g_rm_gump : 0;
      P(g_rm_gump, 8) = (u8 *)rm_word();
      u8 *pak = rm_rand() % 3 ? g_rm_pak : 0;
      u32 slot = rm_word();
      trace_begin(defs, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x0046c3e0: r = (u32)((u8 *(__fastcall *)(u8 *))fn)(g_rm_room); break;
        case 0x0046c3f0: case 0x0046c7c0: ((void(__fastcall *)(u8 *))fn)(g_rm_room); break;
        case 0x0046c420: rm_call_slot(fn, g_rm_room, g_rm_iff, pak, slot); break;
        case 0x0046c660: if (*(u8 *P32 *)g_rm_room) ((void(__thiscall *)(u8 *, u8 *, u8 *))fn)(g_rm_room, g_rm_iff, pak); break;
        case 0x0046c8f0: r = (u32)((s32(__fastcall *)(u8 *))fn)(g_rm_room); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = rm_state(); fo[s] = g_rm_fold; rv[s] = r;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1] || rv[0] != rv[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x fold %x/%x ret %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], fo[0], fo[1], rv[0], rv[1]);
    bad += dd;
  }
  return bad;
}
const Test room_tests[] = {{"room loading", t_room}, {0}};
#else
const Test room_tests[] = {{0}};
#endif
