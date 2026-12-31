/* The music: a bank of 34 tunes (WAV streams opened from the TUNE list)
   played by a WAVEPLAYER (XANLIB, port/xanlib.c) on a thread of its own.
   The flight code asks for a tune (+0xc); the player's update callback
   moves to it, at the end of the current tune's loop when the new one
   asks for that, and returns to the previous looping tune when a
   one-shot ends. Ported from the assembly.

   WaveStreamBank (0x1338): +0 flags (1 thread running, 0x20 started,
   0x40 loaded, 0x80 stop), +4 playing tune, +8 the looping tune to
   return to, +0xc requested, +0x10 / +0x14 volume set / wanted, +0x18
   34 slots of 0x90: the file (+0), +0x80 stream, +0x85 loops, +0x8c
   fade unit. MusicPlayer (a WAVEPLAYER, vtable 0x49ce18): +4 time left,
   +8 stream, +0x24 DirectSound buffer, +0x3c 0x4a9a80, +0x60 bank. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VU8(p, o) (*(volatile u8 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)(*(void *P32 *P32 *)(o))[(off) / 4])
#define COM(o, off, T) ((T)(*(void *P32 *P32 *)(o))[(off) / 4])
#define DSound_GetDevice ORIG(0x0041e0e0, u8 *(__cdecl *)(void))
#define DSound_GetPrimaryBuffer ORIG(0x0041e0f0, u8 *(__cdecl *)(void))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define Iff_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_OpenWin32 ORIG(0x00485200, s32(__cdecl *)(const char *, s32, u32 *, u32))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define k_Sleep NAT(*(void(__stdcall *P32 *)(u32))0x004b5310)
#define k_CloseHandle NAT(*(s32(__stdcall *P32 *)(u32))0x004b5314)
#define k_CreateThread NAT(*(u32(__stdcall *P32 *)(u32, u32, void *, void *, u32, u32 *))0x004b5320)
#define XL_WavePlayer_init NAT(*(s32(__thiscall *P32 *)(u8 *, u8 *, u8 *, u8 *, u32))0x004b54b8)
#define XL_WavePlayer_dtor NAT(*(void(__thiscall *P32 *)(u8 *))0x004b54bc)
#define XL_WavePlayer_ctor NAT(*(void(__thiscall *P32 *)(u8 *))0x004b54e8)
#define XL_WavePlayer_play NAT(*(s32(__thiscall *P32 *)(u8 *, s32))0x004b54f0)
#define XL_new NAT(*(u8 *(__cdecl *P32 *)(u32))0x004b54f8)
#define XL_WavePlayer_delete NAT(*(void(__cdecl *P32 *)(void *))0x004b54fc)
#define XL_WaveStream_ctor NAT(*(u8 *(__thiscall *P32 *)(u8 *))0x004b5504)
/* same-file callees by address, so the test can stub them */
#define X_FreeStream ORIG(0x00444b10, void(__fastcall *)(u8 *))
#define X_SlotClose ORIG(0x00444b70, void(__fastcall *)(u8 *))
#define X_SlotCtor ORIG(0x00444e00, u8 *(__fastcall *)(u8 *))
#define X_MusicThread ORIG(0x00444e20, u32(__fastcall *)(u8 *))
#define X_Reopen ORIG(0x004448f0, s32(__fastcall *)(u8 *))
#define CB_READ ((void *)0x00444d20)
#define CB_SEEK ((void *)0x00444d60)
#define CB_THREAD ((void *)0x00444d70)

#define SLOT(b, k) ((b) + 0x18 + (k) * 0x90)
#define STREAM(b, k) PTR(SLOT(b, k), 0x80)
#define LOOPS(b, k) U8(SLOT(b, k), 0x85)
#define FADE(b, k) I32(SLOT(b, k), 0x8c)

/* 004448f0: a tune's file reopened through Win32 (unbuffered when its
   +0x58 flags have none of 0x7ff), keeping the position; 1 when done */
s32 __fastcall WaveFile_Reopen(u8 *f) {
  if (!I32(f, 0x6c) || U8(f, 0x74) & 0x40) return 0;
  const char *name = PTR(f, 0x54) ? (const char *)PTR(f, 0x54) : (const char *)f;
  u32 h;
  if (File_OpenWin32(name, 1, &h, (U32(f, 0x58) & 0x7ff) ? 0 : 0x20000000)) return 0;
  s32 pos = I32(f, 0x60);
  File_Close(f);
  I32(f, 0x5c) = 0;
  I32(f, 0x60) = pos;
  I32(f, 0x50) = 0;
  PTR(f, 0x54) = 0;
  U32(f, 0x70) = h;
  I32(f, 0x6c) = 1;
  return 1;
}

/* a tune's stream rewound unless it loops and has data left */
static void rewind_unless_left(u8 *s) { if (U32(s, 0x14) <= U32(s, 0x50)) VT(s, 0x20, void(__thiscall *)(u8 *, s32))(s, 0); }

/* 00444970 (MusicPlayer vt): the volume; a requested tune started (or a
   fade timed to a multiple of its unit); at the end of a tune, its loop
   again or the previous looping tune. 0 when nothing is asked for. */
s32 __thiscall MusicPlayer_Update(u8 *p, s32 a) {
  u8 *b = PTR(p, 0x60);
  if (I32(b, 0x14) != I32(b, 0x10)) {
    I32(b, 0x10) = I32(b, 0x14);
    COM(PTR(p, 0x24), 0x3c, s32(__stdcall *)(u8 *, s32))(PTR(p, 0x24), I32(PTR(p, 0x60), 0x10));
  }
  b = PTR(p, 0x60);
  if (I32(b, 0xc) < 0) { I32(p, 4) = 0; return 0; }
  s32 rq = I32(b, 0xc);
  if (I32(b, 4) != rq && (u32)rq < 0x22 && STREAM(b, rq)) {
    u8 *s = STREAM(b, rq);
    s32 fade = FADE(b, rq);
    if (fade && I32(p, 4)) {
      if (fade >= I32(p, 4)) return 1;
      I32(p, 4) = fade - (0x7fffffff - I32(p, 4)) % fade;
      return 1;
    }
    if (!LOOPS(b, rq) || !(U32(s, 0x14) > U32(s, 0x50))) VT(s, 0x20, void(__thiscall *)(u8 *, s32))(s, 0);
    PTR(p, 8) = s;
    I32(p, 4) = 0x7fffffff;
    b = PTR(p, 0x60);
    if ((u32)I32(b, 4) < 0x22 && LOOPS(b, I32(b, 4))) I32(b, 8) = I32(b, 4);
    I32(PTR(p, 0x60), 4) = I32(PTR(p, 0x60), 0xc);
  } else I32(b, 0xc) = I32(b, 4);
  if (I32(p, 4) > 0) return 1;
  b = PTR(p, 0x60);
  if ((u32)I32(b, 4) >= 0x22) return 1;
  if (LOOPS(b, I32(b, 4))) {
    u8 *s = STREAM(b, I32(b, 4));
    VT(s, 0x20, void(__thiscall *)(u8 *, s32))(s, 0);
    I32(p, 4) = 0x7fffffff;
    return 1;
  }
  if ((u32)I32(b, 8) >= 0x22) return 1;
  I32(b, 0xc) = I32(b, 8);
  I32(PTR(p, 0x60), 4) = I32(b, 8);
  b = PTR(p, 0x60);
  u8 *s = STREAM(b, I32(b, 4));
  PTR(p, 8) = s;
  rewind_unless_left(s);
  I32(p, 4) = 0x7fffffff;
  return 1;
}

/* 00444b10 */
void __fastcall WaveSlot_FreeStream(u8 *sl) {
  if (PTR(sl, 0x80)) VT(PTR(sl, 0x80), 0, void(__thiscall *)(u8 *, s32))(PTR(sl, 0x80), 1);
  PTR(sl, 0x80) = 0;
}

/* 00444b30: the thread stopped (waited for), the slots closed */
void __fastcall WaveStreamBank_Shutdown(u8 *b) {
  I32(b, 0xc) = -1;
  U8(b, 0) |= 0x80;
  while (VU8(b, 0) & 1) k_Sleep(1);
  for (int k = 0x21; k >= 0; k--) X_SlotClose(SLOT(b, k));
}

/* 00444b70 */
void __fastcall WaveSlot_Close(u8 *sl) { X_FreeStream(sl); File_dtor(sl); }

/* 00444b90: the TUNE records (slot, loops, fade unit, file name): each
   file opened, given a WAV stream reading through the callbacks, and
   reopened through Win32 */
void __thiscall WaveStreamBank_Load(u8 *b, u8 *f) {
  char path[0x50], name[0x51];
  I32(b, 0xc) = -1;
  I32(b, 8) = -1;
  I32(b, 4) = -1;
  for (int k = 0; k < 0x22; k++) {
    if (STREAM(b, k)) VT(STREAM(b, k), 0, void(__thiscall *)(u8 *, s32))(STREAM(b, k), 1);
    STREAM(b, k) = 0;
    File_Close(SLOT(b, k));
  }
  while (I32(f, 0x90) + I32(f, 0x94) + 8 > I32(f, 0x60)) {
    s32 k = File_ReadLong(f);
    if (k >= 0x22) continue;
    u8 *sl = SLOT(b, k);
    U8(sl, 0x85) = Iff_ReadByte(f);
    I32(sl, 0x8c) = File_ReadLong(f);
    File_Read(f, name, 0x51);
    Path_Build(path, 0, name, 0);
    if (!File_Open(sl, path, 1, 0, 0)) continue;
    if (PTR(sl, 0x80)) VT(PTR(sl, 0x80), 0, void(__thiscall *)(u8 *, s32))(PTR(sl, 0x80), 1);
    u8 *s = XL_new(0xb0);
    PTR(sl, 0x80) = s ? XL_WaveStream_ctor(s) : 0;
    if (!VT(PTR(sl, 0x80), 8, s32(__thiscall *)(u8 *, void *, u8 *, void *, u8 *, s32))(PTR(sl, 0x80), CB_READ, sl, CB_SEEK, sl, 1)) {
      const u32 *w = (const u32 *)path;   /* (the path passed by value) */
      FatalError((const char *)0x004a2608, w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7], w[8], w[9],
                 w[10], w[11], w[12], w[13], w[14], w[15], w[16], w[17], w[18], w[19]);
    }
    X_Reopen(sl);
  }
  U8(b, 0) |= 0x40;
}

/* 00444d20: the streams' read callback (the 0x4a7e60 flag held clear
   during the read) */
s32 __cdecl WaveFile_ReadCb(u8 *f, void *buf, s32 n) {
  s32 was = GLOBAL(0x004a7e60, s32);
  GLOBAL(0x004a7e60, s32) = 0;
  s32 r = File_Read(f, buf, n);
  if (was) GLOBAL(0x004a7e60, s32) = 1;
  return r;
}
/* 00444d60: and its seek */
s32 __cdecl WaveFile_SeekCb(u8 *f, s32 pos) { I32(f, 0x60) = pos; return pos; }

/* 00444d70: the thread's entry */
u32 __stdcall WaveStreamBank_ThreadMain(u8 *b) { return U8(b, 0) ? 0 : X_MusicThread(b); }

/* 00444d90: the slots, then the thread, waited for until it runs */
u8 *__fastcall WaveStreamBank_ctor(u8 *b) {
  for (int k = 0; k < 0x22; k++) X_SlotCtor(SLOT(b, k));
  U8(b, 0) = 0;
  I32(b, 0xc) = -1;
  I32(b, 8) = -1;
  I32(b, 4) = -1;
  I32(b, 0x14) = 0;
  I32(b, 0x10) = 0;
  u32 tid;
  k_CloseHandle(k_CreateThread(0, 0, CB_THREAD, b, 0, &tid));
  while (!VU8(b, 0)) k_Sleep(1);
  return b;
}

/* 00444e00 */
u8 *__fastcall WaveSlot_ctor(u8 *sl) {
  I32(sl, 0x78) = 0;
  I32(sl, 0x7c) = 0;
  I32(sl, 0x6c) = 0;
  U8(sl, 0x4f) = 0;
  U8(sl, 0) = 0;
  U8(sl, 0x74) = 0;
  PTR(sl, 0x80) = 0;
  return sl;
}

/* 00444e20: the music thread: waits for the bank, starts a player on the
   first tune's stream, then plays each requested tune until asked to
   stop */
u32 __fastcall WaveStreamBank_MusicThread(u8 *b) {
  u8 pl[0x64];
  XL_WavePlayer_ctor(pl);
  U8(b, 0) |= 0x21;
  I32(pl, 0) = 0x0049ce18;
  PTR(pl, 0x60) = 0;
  while (!(VU8(b, 0) & 0xc0)) k_Sleep(100);
  int k = 0;
  while (k < 0x22 && !STREAM(b, k)) k++;
  if (k < 0x22) {
    PTR(pl, 0x60) = b;
    if (XL_WavePlayer_init(pl, DSound_GetDevice(), DSound_GetPrimaryBuffer(), STREAM(b, k), 0x80)) {
      I32(pl, 0x3c) = 0x004a9a80;
      while (!(VU8(b, 0) & 0x80)) {
        k_Sleep(100);
        u8 *s;
        if ((u32)I32(b, 0xc) < 0x22 && (s = STREAM(b, I32(b, 0xc))) != 0) {
          rewind_unless_left(s);
          I32(pl, 4) = 0x7fffffff;
          PTR(pl, 8) = s;
          if ((u32)I32(b, 4) < 0x22 && LOOPS(b, I32(b, 4))) I32(b, 8) = I32(b, 4);
          I32(b, 4) = I32(b, 0xc);
          I32(b, 0x10) = I32(b, 0x14);
          COM(PTR(pl, 0x24), 0x3c, s32(__stdcall *)(u8 *, s32))(PTR(pl, 0x24), I32(b, 0x10));
          XL_WavePlayer_play(pl, 0x7fffffff);
          if ((u32)I32(b, 4) < 0x22 && LOOPS(b, I32(b, 4))) I32(b, 8) = I32(b, 4);
          I32(b, 0xc) = -1;
          I32(b, 4) = -1;
        }
      }
    }
  }
  XL_WavePlayer_dtor(pl);
  U8(b, 0) &= 0xfe;
  return 0;
}

/* 00444fa0 */
u8 *__thiscall MusicPlayer_DeletingDtor(u8 *p, u32 flags) {
  XL_WavePlayer_dtor(p);
  if (flags & 1) XL_WavePlayer_delete(p);
  return p;
}

const Hook musicbank_hooks[] = {
  {0x004448f0, (void *)WaveFile_Reopen, "FUN_004448f0"},
  {0x00444970, (void *)MusicPlayer_Update, "MusicPlayer_Update"},
  {0x00444b10, (void *)WaveSlot_FreeStream, "WaveSlot_FreeStream"},
  {0x00444b30, (void *)WaveStreamBank_Shutdown, "WaveStreamBank_Shutdown"},
  {0x00444b70, (void *)WaveSlot_Close, "WaveSlot_Close"},
  {0x00444b90, (void *)WaveStreamBank_Load, "WaveStreamBank_Load"},
  {0x00444d20, (void *)WaveFile_ReadCb, "WaveFile_ReadCb"},
  {0x00444d60, (void *)WaveFile_SeekCb, "WaveFile_SeekCb"},
  {0x00444d70, (void *)WaveStreamBank_ThreadMain, "WaveStreamBank_ThreadMain"},
  {0x00444d90, (void *)WaveStreamBank_ctor, "WaveStreamBank_ctor"},
  {0x00444e00, (void *)WaveSlot_ctor, "WaveSlot_ctor"},
  {0x00444e20, (void *)WaveStreamBank_MusicThread, "WaveStreamBank_MusicThread"},
  {0x00444fa0, (void *)MusicPlayer_DeletingDtor, "MusicPlayer_DeletingDtor"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a bank, streams (vtables of thunks), a player and an IFF
   file in an arena; the imports swapped for thunks. Sleep advances the
   bank's flags so the waits end (and gives the thread its requests). */
static u8 g_mu_ar[0x2000] __attribute__((aligned(16)));
enum { U_BANK = 0, U_STRM = 0x1400 /* 8 x 0x60 */, U_SVT = 0x1700, U_BVT = 0x1740, U_DSB = 0x1780, U_PL = 0x1800, U_F = 0x1880, U_HEAP = 0x1940 };
static u32 g_mu_seed, g_mu_n, g_mu_heap, g_mu_sleeps, g_mu_fold, g_mu_x;
static u32 muh(u32 k) { u32 h = g_mu_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; return h ^ (h >> 16); }
static s32 mus(s32 lo, s32 hi) { return lo + (s32)(muh(g_mu_n++) % (u32)(hi - lo + 1)); }
static s32 mur(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define UB(o) (g_mu_ar + (o))
static s32 mu_sleep(u32 ecx, const u32 *a) {
  u8 *b = UB(U_BANK);
  g_mu_sleeps++;
  switch (g_mu_x) {
    case 0x00444d90: if (g_mu_sleeps > (u32)mus(0, 2)) U8(b, 0) = (u8)(mus(0, 1) ? 0x21 : 1); break;
    case 0x00444b30: if (g_mu_sleeps > (u32)mus(0, 2)) U8(b, 0) &= 0xfe; break;
    default:
      if (!(U8(b, 0) & 0xc0)) { if (mus(0, 2) == 0) U8(b, 0) |= mus(0, 3) ? 0x40 : 0x80; }
      else {
        I32(b, 0xc) = mus(0, 2) ? mus(-1, 0x23) : (s32)muh(0x77 + g_mu_n++);
        I32(b, 0x14) = mus(0, 1) ? I32(b, 0x10) : mus(-10000, 0);
        if (g_mu_sleeps > 12 || !mus(0, 4)) U8(b, 0) |= 0x80;
      }
      break;
  }
  return 0;
}
static s32 mu_hr(u32 ecx, const u32 *a) { return mus(0, 3) != 0; }
static s32 mu_new(u32 ecx, const u32 *a) { if (g_mu_heap > 0x2000 - 0x60) g_mu_heap = U_HEAP; u8 *p = UB(g_mu_heap); g_mu_heap += 0x60; return (s32)p; }
static s32 mu_sctor(u32 ecx, const u32 *a) { PTR(ecx, 0) = UB(U_SVT); I32(ecx, 0x14) = mus(0, 9); I32(ecx, 0x50) = mus(0, 9); return (s32)ecx; }
static s32 mu_long(u32 ecx, const u32 *a) { I32(ecx, 0x60) += 4; return mus(0, 3) ? mus(0, 0x23) : mus(0x22, 0x40); }   /* (a negative slot passes the original's signed check: kept out) */
static s32 mu_byte(u32 ecx, const u32 *a) { I32(ecx, 0x60) += 1; return mus(0, 2); }
static s32 mu_read(u32 ecx, const u32 *a) {
  u8 *d = (u8 *)a[0];
  for (u32 i = 0; i < a[1] && i < 0x60; i++) d[i] = (u8)('a' + mus(0, 25));
  if (a[1] > 4) d[mus(1, (s32)a[1] - 1)] = 0;
  if (ecx - (u32)g_mu_ar < sizeof g_mu_ar) I32(ecx, 0x60) += (s32)a[1];
  return mus(0, 3) ? (s32)a[1] : mus(-1, 4);
}
static s32 mu_path(u32 ecx, const u32 *a) {   /* thiscall (path, 0, name, 0) */
  char *p = (char *)ecx;
  const char *n = (const char *)a[1];
  int i = 0;
  for (; i < 0x40 && n[i]; i++) p[i] = n[i];
  for (; i < 0x50; i++) p[i] = (char)i;
  return 0;
}
static s32 mu_fatal(u32 ecx, const u32 *a) { for (int i = 0; i < 21; i++) g_mu_fold = g_mu_fold * 31 + a[i]; return 0; }
static s32 mu_win32(u32 ecx, const u32 *a) { *(u32 *)a[2] = muh(0x300); return mus(0, 3) ? 0 : 2; }
static s32 mu_init(u32 ecx, const u32 *a) { PTR(ecx, 0x24) = UB(U_DSB); return mus(0, 4) != 0; }
static s32 mu_thread(u32 ecx, const u32 *a) { *(u32 *)a[5] = 77; return 0x1234; }
enum { UT_SDEL, UT_SOPEN, UT_SREW, UT_BVOL, UT_SLEEP, UT_CLOSEH, UT_CTHREAD, UT_INIT, UT_DTOR, UT_CTOR, UT_PLAY, UT_NEW, UT_DEL, UT_WSCTOR, NUT };
static int t_musicbank(void) {
  int bad = 0;
  static const TraceDef defs[] = {
    {0, 1, 1, 0}, {0, 5, 1, 0, 0, 0, mu_hr}, {0, 1, 1, 0}, {0, 2, 0, 0},
    {0, 1, 0, 0, 0, 0, mu_sleep}, {0, 1, 0, 0}, {0, 6, 0, 0, 0, 0, mu_thread}, {0, 4, 1, 0, 0, 0, mu_init}, {0, 0, 1, 0}, {0, 0, 1, 0},
    {0, 1, 1, 0}, {0, 1, 0, 1, 0, 0, mu_new}, {0, 1, 0, 1}, {0, 0, 1, 0, 0, 0, mu_sctor},
    {0x0041e0e0, 0, 0, 1, 0x00abc000}, {0x0041e0f0, 0, 0, 1, 0x00abd000}, {0x004702b0, 21, 0, 1, 0, 0, mu_fatal},
    {0x00483a00, 4, 1, 0, 0, 0, mu_hr}, {0x00483b10, 0, 1, 0}, {0x00483c50, 2, 1, 0, 0, 0, mu_read}, {0x00483e30, 0, 1, 0, 0, 0, mu_byte},
    {0x00483e70, 0, 1, 0, 0, 0, mu_long}, {0x00484090, 0, 1, 0}, {0x00485200, 4, 0, 1, 0, 0, mu_win32}, {0x00489980, 3, 1, 0, 0, 0, mu_path},
    {0x00444b10, 0, 1, 0}, {0x00444b70, 0, 1, 0}, {0x00444e00, 0, 1, 0}, {0x00444e20, 0, 1, 0, 0}, {0x004448f0, 0, 1, 0, 0, 0, mu_hr},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  static const u32 iat[] = {0x4b5310, 0x4b5314, 0x4b5320, 0x4b54b8, 0x4b54bc, 0x4b54e8, 0x4b54f0, 0x4b54f8, 0x4b54fc, 0x4b5504};
  static const u8 iatd[] = {UT_SLEEP, UT_CLOSEH, UT_CTHREAD, UT_INIT, UT_DTOR, UT_CTOR, UT_PLAY, UT_NEW, UT_DEL, UT_WSCTOR};
  enum { NI = sizeof iat / sizeof iat[0] };
  u32 isave[NI];
  for (int k = 0; k < NI; k++) isave[k] = *(u32 *)iat[k];
  static u8 save[sizeof g_mu_ar], mout[2][sizeof g_mu_ar];
  s32 g60 = GLOBAL(0x004a7e60, s32);
  enum { NH = sizeof musicbank_hooks / sizeof musicbank_hooks[0] - 1 };
  for (int it = 0; it < 20000; it++) {
    const Hook *hk = &musicbank_hooks[it % NH];
    u32 x = hk->addr;
    rng_fill(g_mu_ar, sizeof g_mu_ar);
    u8 *b = UB(U_BANK), *p = UB(U_PL), *f = UB(U_F);
    U8(b, 0) = (u8)(x == 0x00444b30 ? (mur(0, 1) ? 1 : 0) : x == 0x00444e20 ? (mur(0, 3) ? 0x21 : 0x41) : mur(0, 3) ? mur(0, 1) : (s32)rng_next());
    for (int k = 1; k < 4; k++) I32(b, 4 * k) = mur(0, 3) ? mur(-1, 0x23) : (s32)rng_next();
    I32(b, 0x14) = mur(0, 1) ? I32(b, 0x10) : mur(-10000, 0);
    for (int k = 0; k < 0x22; k++) {
      STREAM(b, k) = mur(0, 2) ? UB(U_STRM + 0x60 * mur(0, 7)) : 0;
      LOOPS(b, k) = (u8)(mur(0, 2) ? mur(0, 1) : (s32)rng_next());
      FADE(b, k) = mur(0, 1) ? 0 : mur(0, 3) ? mur(1, 0x40) : (s32)rng_next() | 1;
    }
    if (x == 0x00444e20 && mur(0, 1)) STREAM(b, mur(0, 0x21)) = UB(U_STRM);
    if (x == 0x00444970) {   /* (the playing and the return tunes' streams are used unchecked) */
      if ((u32)I32(b, 4) < 0x22) STREAM(b, I32(b, 4)) = UB(U_STRM + 0x60 * mur(0, 7));
      if ((u32)I32(b, 8) < 0x22) STREAM(b, I32(b, 8)) = UB(U_STRM + 0x60 * mur(0, 7));
    }
    for (int k = 0; k < 8; k++) { u8 *s = UB(U_STRM + 0x60 * k); PTR(s, 0) = UB(U_SVT); I32(s, 0x14) = mur(0, 9); I32(s, 0x50) = mur(0, 9); }
    PTR(UB(U_DSB), 0) = UB(U_BVT);
    PTR(p, 0x60) = b; PTR(p, 0x24) = UB(U_DSB); I32(p, 4) = mur(0, 2) ? mur(-2, 0x80) : mur(0, 1) ? 0x7fffffff : (s32)rng_next();
    /* the file: a TUNE chunk, or (Reopen) a tune's file */
    I32(f, 0x94) = mur(0, 0x40); I32(f, 0x90) = mur(0, 0x180); I32(f, 0x60) = I32(f, 0x94) + 8;
    I32(f, 0x6c) = mur(0, 3) != 0; U8(f, 0x74) = (u8)(mur(0, 3) ? 0 : 0x40); PTR(f, 0x54) = mur(0, 1) ? UB(U_HEAP) : 0;
    U32(f, 0x58) = mur(0, 1) ? 0 : rng_next();
    s32 n = mur(0, 0x40), pos = (s32)rng_next(), g = mur(0, 2) ? mur(0, 1) : (s32)rng_next();
    u32 flags = rng_next(), seed = rng_next();
    for (u32 i = 0; i < sizeof g_mu_ar; i++) save[i] = g_mu_ar[i];
    u32 ret[2] = {0, 0}, h[2], fo[2], go[2];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_mu_ar; i++) g_mu_ar[i] = save[i];
      GLOBAL(0x004a7e60, s32) = g;
      g_mu_seed = seed; g_mu_n = 0; g_mu_heap = U_HEAP; g_mu_sleeps = 0; g_mu_fold = 0; g_mu_x = x;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(wd, ND);
      PTR(UB(U_SVT), 0) = (u8 *)g_trace_thunks[UT_SDEL]; PTR(UB(U_SVT), 8) = (u8 *)g_trace_thunks[UT_SOPEN];
      PTR(UB(U_SVT), 0x20) = (u8 *)g_trace_thunks[UT_SREW]; PTR(UB(U_BVT), 0x3c) = (u8 *)g_trace_thunks[UT_BVOL];
      for (int k = 0; k < NI; k++) *(void *P32 *)iat[k] = g_trace_thunks[iatd[k]];
      switch (x) {
        case 0x004448f0: ret[s] = (u32)((s32(__fastcall *)(u8 *))fn)(f); break;
        case 0x00444970: ret[s] = (u32)((s32(__thiscall *)(u8 *, s32))fn)(p, n); break;
        case 0x00444b10: case 0x00444b70: ((void(__fastcall *)(u8 *))fn)(SLOT(b, n % 0x22)); break;
        case 0x00444b30: ((void(__fastcall *)(u8 *))fn)(b); break;
        case 0x00444b90: ((void(__thiscall *)(u8 *, u8 *))fn)(b, f); break;
        case 0x00444d20: ret[s] = (u32)((s32(__cdecl *)(u8 *, void *, s32))fn)(f, UB(U_HEAP), n); break;
        case 0x00444d60: ret[s] = (u32)((s32(__cdecl *)(u8 *, s32))fn)(f, pos); break;
        case 0x00444d70: ret[s] = ((u32(__stdcall *)(u8 *))fn)(b); break;
        case 0x00444d90: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(b) - (u32)g_mu_ar; break;
        case 0x00444e00: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(SLOT(b, n % 0x22)) - (u32)g_mu_ar; break;
        case 0x00444e20: ret[s] = ((u32(__fastcall *)(u8 *))fn)(b); break;
        default: ret[s] = (u32)((u8 *(__thiscall *)(u8 *, u32))fn)(p, flags) - (u32)g_mu_ar; break;
      }
      for (int k = 0; k < NI; k++) *(u32 *)iat[k] = isave[k];
      trace_end();
      h[s] = trace_hash(); fo[s] = g_mu_fold; go[s] = (u32)GLOBAL(0x004a7e60, s32);
      for (u32 i = 0; i < sizeof g_mu_ar; i++) mout[s][i] = g_mu_ar[i];
    }
    int dd = h[0] != h[1] || ret[0] != ret[1] || fo[0] != fo[1] || go[0] != go[1], md = 0;
    for (u32 i = 0; i < sizeof g_mu_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= md != 0;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x fold %d mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], fo[0] != fo[1], md ? md - 1 : 0);
    bad += dd;
  }
  GLOBAL(0x004a7e60, s32) = g60;
  return bad;
}
const Test musicbank_tests[] = {{"music bank", t_musicbank}, {0}};
#else
const Test musicbank_tests[] = {{0}};
#endif
