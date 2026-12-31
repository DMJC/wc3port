/* The game's gump base (GameGump, 0x54: +44 frame, +48 kind (1 plain,
   4 sound), +4c focusable, +50 has an image), the id-order focus search,
   the image purge / restore and sound pause / resume over a tree, the
   plain gump (vtable 49b048) and the sound gump (+54 paused, +58 looped,
   +5c volume 0-10 or -1, +60 sound id, +64 voice or -1) read from an IFF
   form. Ported from the assembly (WC3W.EXE 401000-401888). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define SND_PAUSED GLOBAL(0x0049f284, s32)
#define SRC_GG ((const char *)0x0049f31c)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Gump_ctor ORIG(0x004811b0, u8 *(__thiscall *)(u8 *, s32, u8 *, u32))
#define Gump_dtor ORIG(0x00481260, void(__fastcall *)(u8 *))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define Snd_Stop ORIG(0x004390c0, void(__thiscall *)(u8 *, s32, s32))
#define Snd_IsPlaying ORIG(0x004391b0, u32(__thiscall *)(u8 *, s32))
#define Snd_SetVolume ORIG(0x004392d0, void(__thiscall *)(u8 *, s32, s32))
/* the hooks, through their original addresses */
#define X_GameGumpCtor ORIG(0x00401000, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define X_GameGumpDtor ORIG(0x00401120, void(__fastcall *)(u8 *))
#define X_PurgeTree ORIG(0x00401160, void(__thiscall *)(u8 *, s32))
#define X_RestoreTree ORIG(0x004011a0, void(__thiscall *)(u8 *, s32))
#define X_FindNext ORIG(0x00401200, s32(__cdecl *)(u8 *P32 *, u8 *, s32, s32))
#define X_FindPrev ORIG(0x004012b0, s32(__cdecl *)(u8 *P32 *, u8 *, s32, s32))
#define X_PlainCtor ORIG(0x00401360, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define X_PlainDtor ORIG(0x004013c0, void(__fastcall *)(u8 *))
#define X_SoundDtor ORIG(0x00401540, void(__fastcall *)(u8 *))
#define X_Play ORIG(0x00401550, void(__thiscall *)(u8 *, s32))
#define X_Stop ORIG(0x00401600, void(__fastcall *)(u8 *))
#define X_Mute ORIG(0x00401620, void(__fastcall *)(u8 *))
#define X_Unmute ORIG(0x00401650, void(__fastcall *)(u8 *))
#define X_Pause ORIG(0x00401680, void(__fastcall *)(u8 *))
#define X_Resume ORIG(0x004016a0, void(__fastcall *)(u8 *))
#define X_SetVolume ORIG(0x004016e0, void(__thiscall *)(u8 *, s32))
#define X_IsPlaying ORIG(0x00401750, s32(__fastcall *)(u8 *))
#define X_PauseTree ORIG(0x00401810, void(__cdecl *)(u8 *))
#define X_ResumeTree ORIG(0x00401850, void(__cdecl *)(u8 *))

/* ---- GameGump */
/* 00401000 */
u8 *__thiscall GameGump_ctor(u8 *g, u8 *parent, s32 id, u32 mask) {
  Gump_ctor(g, id, parent, mask);   /* (its first two arguments swapped) */
  *(u32 *)g = 0x0049b000;
  I32(g, 0x24) = 0; I32(g, 0x28) = 0; I32(g, 0x2c) = 0; I32(g, 0x30) = 0;
  I32(g, 0x48) = 0; I32(g, 0x4c) = 0;
  I32(g, 0x44) = -1;
  I32(g, 0x50) = 0;
  return g;
}
/* 00401120 */
void __fastcall GameGump_dtor(u8 *g) { *(u32 *)g = 0x0049b000; Gump_dtor(g); }
/* 00401100 */
u8 *__thiscall GameGump_Destroy(u8 *g, u32 flags) {
  X_GameGumpDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00401130 */
void __thiscall GameGump_Draw(u8 *g, s32 x, s32 y) { I32(g, 0x40) = 0; }
/* 00401140: (hides it) */
void __fastcall GameGump_BlockEvents(u8 *g) { I32(g, 0x38) = 1; }
/* 00401150 */
void __fastcall GameGump_UnblockEvents(u8 *g) { I32(g, 0x38) = 0; }
/* 00401160 */
void __thiscall Gump_PurgeImageTree(u8 *g, s32 all) {
  if (I32(g, 0x50)) ((void(__fastcall *)(u8 *))VT(g, 0x40))(g);
  if (all) for (u8 *c = P(g, 0x18); c; c = P(c, 4)) X_PurgeTree(c, 1);
}
/* 004011a0 */
void __thiscall Gump_RestoreImageTree(u8 *g, s32 all) {
  if (I32(g, 0x50)) ((void(__fastcall *)(u8 *))VT(g, 0x44))(g);
  if (all) for (u8 *c = P(g, 0x18); c; c = P(c, 4)) X_RestoreTree(c, 1);
}
/* 00401200: the visible focusable gump with the next id above `id`
   (best: the distance so far, -1 none) */
s32 __cdecl Gump_FindNextById(u8 *P32 *out, u8 *g, s32 id, s32 best) {
  u8 *P32 found = 0;
  if (I32(g, 0x38)) return best;
  if (I32(g, 0x4c)) {
    s32 c = I32(g, 0xc);
    if (best == -1 && c > id) { *out = g; best = c - id; }
    else if (id < c && c - id < best) { *out = g; best = c - id; }
  }
  for (u8 *ch = P(g, 0x18); ch; ch = P(ch, 4)) best = X_FindNext(&found, ch, id, best);
  if (found) *out = found;
  return best;
}
/* 004012b0: the one below */
s32 __cdecl Gump_FindPrevById(u8 *P32 *out, u8 *g, s32 id, s32 best) {
  u8 *P32 found = 0;
  if (I32(g, 0x38)) return best;
  if (I32(g, 0x4c)) {
    s32 c = I32(g, 0xc);
    if (best == -1 && c < id) { *out = g; best = id - c; }
    else if (id > c && id - c < best) { *out = g; best = id - c; }
  }
  for (u8 *ch = P(g, 0x18); ch; ch = P(ch, 4)) best = X_FindPrev(&found, ch, id, best);
  if (found) *out = found;
  return best;
}

/* ---- the plain gump */
/* 00401360 */
u8 *__thiscall GumpT1F5_ctor(u8 *g, u8 *parent, s32 id, u32 mask) {
  X_GameGumpCtor(g, parent, id, mask);
  *(u32 *)g = 0x0049b048;
  I32(g, 0x48) = 1;
  I32(g, 0x40) = 0;
  return g;
}
/* 004013c0 */
void __fastcall GumpT1F5_dtor(u8 *g) { *(u32 *)g = 0x0049b048; X_GameGumpDtor(g); }
/* 004013a0 */
u8 *__thiscall GumpT1F5_Destroy(u8 *g, u32 flags) {
  X_PlainDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}

/* ---- the sound gump */
/* the IFF reader past the chunk just read (the inlined skip) */
static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }
static void sg_fail(u8 *f, u8 *f2, const char *msg, s32 line) {
  File_Close(f);
  File_Close(f2);
  FatalError(msg, SRC_GG, line);
}
/* 004013d0: the form `form` of the file: _ID_ the sound, VOL_ its volume */
u8 *__thiscall SoundGump_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask, u32 form) {
  X_PlainCtor(g, parent, id, mask);
  *(u32 *)g = 0x0049b090;
  I32(g, 0x54) = 0;
  I32(g, 0x58) = 0;
  I32(g, 0x64) = -1;
  I32(g, 0x5c) = -1;
  if (!FindForm(f, form, 0)) sg_fail(f, f2, (const char *)0x0049f2f0, 0x169);
  if (FindChunk(f, 0x5f44495f, 0)) { I32(g, 0x60) = File_ReadLong(f); iff_skip(f); }
  else sg_fail(f, f2, (const char *)0x0049f2c0, 0x174);
  if (FindChunk(f, 0x5f4c4f56, 0)) {
    I32(g, 0x5c) = File_ReadLong(f);
    iff_skip(f);
    if (I32(g, 0x5c) < 0 || I32(g, 0x5c) > 10) sg_fail(f, f2, (const char *)0x0049f290, 0x182);
  }
  IffFile_ExitForm(f);
  I32(g, 0x48) = 4;
  return g;
}
/* 00401540 */
void __fastcall SoundGump_dtor(u8 *g) { *(u32 *)g = 0x0049b090; X_PlainDtor(g); }
/* 00401520 */
u8 *__thiscall SoundGump_Destroy(u8 *g, u32 flags) {
  X_SoundDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00401750 */
s32 __fastcall SoundGump_IsPlaying(u8 *g) { return I32(g, 0x64) != -1 ? (u8)Snd_IsPlaying(SND, I32(g, 0x60)) : 0; }
/* 00401550: (loop -1 loops) */
void __thiscall SoundGump_Play(u8 *g, s32 loop) {
  if (X_IsPlaying(g)) return;
  I32(g, 0x58) = 1;
  if (loop != -1) I32(g, 0x58) = 0;
  s32 vol;
  if (SND_MUTED) vol = 0;
  else if (I32(g, 0x5c) != -1) vol = SND_VOLUME * I32(g, 0x5c) / 10;
  else vol = SND_VOLUME;
  I32(g, 0x64) = Snd_Play(SND, I32(g, 0x60), 0x8000, vol, loop);
}
/* 00401600 */
void __fastcall SoundGump_Stop(u8 *g) { if (X_IsPlaying(g)) Snd_Stop(SND, I32(g, 0x60), -1); }
/* 00401620 */
void __fastcall SoundGump_Mute(u8 *g) {
  if (X_IsPlaying(g)) Snd_SetVolume(SND, I32(g, 0x64), 0);
  SND_MUTED = 1;
}
/* 00401650 */
void __fastcall SoundGump_Unmute(u8 *g) {
  SND_MUTED = 0;
  if (X_IsPlaying(g)) X_SetVolume(g, -1);
}
/* 00401680 */
void __fastcall SoundGump_Pause(u8 *g) {
  if (X_IsPlaying(g)) { X_Stop(g); I32(g, 0x54) = 1; }
}
/* 004016a0 */
void __fastcall SoundGump_Resume(u8 *g) {
  if (!I32(g, 0x54)) return;
  X_Play(g, I32(g, 0x58) ? -1 : 0);
  I32(g, 0x54) = 0;
}
/* 004016e0: (-1 keeps the gump's volume) */
void __thiscall SoundGump_SetVolume(u8 *g, s32 v) {
  if (v != -1) I32(g, 0x5c) = v;
  if (SND_MUTED || !X_IsPlaying(g)) return;
  if (I32(g, 0x5c) != -1) Snd_SetVolume(SND, I32(g, 0x64), SND_VOLUME * I32(g, 0x5c) / 10);
  else Snd_SetVolume(SND, I32(g, 0x64), SND_VOLUME);
}
/* 00401770: messages 1 play, 2 stop, 3 mute, 4 unmute, 5 volume, 6 pause,
   7 resume (the value at +4) */
void __thiscall SoundGump_OnMessage(u8 *g, u32 *ev) {
  switch (ev[3]) {
    case 1: X_Play(g, (s32)ev[1]); break;
    case 2: X_Stop(g); break;
    case 3: X_Mute(g); break;
    case 4: X_Unmute(g); break;
    case 5: X_SetVolume(g, ev[1] ? (s32)ev[1] : -1); break;
    case 6: X_Pause(g); break;
    case 7: X_Resume(g); break;
  }
}
/* 00401800: as a message */
void __thiscall SoundGump_OnBroadcast(u8 *g, u32 *ev) { ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x24))(g, ev); }
/* 00401810 */
void __cdecl Gump_PauseSoundsTree(u8 *g) {
  if (I32(g, 0x48) == 4) { X_Pause(g); SND_PAUSED = 1; }
  for (u8 *c = P(g, 0x18); c; c = P(c, 4)) X_PauseTree(c);
}
/* 00401850 */
void __cdecl Gump_ResumeSoundsTree(u8 *g) {
  if (I32(g, 0x48) == 4) { X_Resume(g); SND_PAUSED = 0; }
  for (u8 *c = P(g, 0x18); c; c = P(c, 4)) X_ResumeTree(c);
}


/* ---- the framed gump (vtable 49b0d8): its rectangle from the CORD chunk
   of its form (+54-+60 a copy), a debug frame and position */
#define DrawLine ORIG(0x00470bd9, void(__cdecl *)(u8 *, s32, s32, s32, s32, s32, u32))
#define FillRect ORIG(0x00421080, void(__cdecl *)(s32, s32, s32, s32, u32))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define GumpEvent_IsButton1Down ORIG(0x004826a0, s32(__fastcall *)(u32 *))
#define Gump_ContainsPoint ORIG(0x004813c0, s32(__thiscall *)(u8 *, u32 *))
#define Dispatcher_SetCapture ORIG(0x00482350, void(__thiscall *)(u8 *, u8 *))
#define Dispatcher_ReleaseCapture ORIG(0x00482360, void(__fastcall *)(u8 *))
#define GumpEvent_Set ORIG(0x00482650, u8 *(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u32, u32))
#define GumpEvent_dtor ORIG(0x00482690, void(__fastcall *)(u8 *))
typedef struct { u32 w[8]; } GEv;
#define GumpEvent_Send ORIG(0x00481ad0, void(__thiscall *)(u8 *, GEv))
#define Mission_Command45df30 ORIG(0x0045df30, void(__cdecl *)(s32, s32))
#define Pointer_SetFrame ORIG(0x00458d00, void(__thiscall *)(u8 *, s32))
#define Gump_SetHoverHint ORIG(0x00415690, void(__cdecl *)(s32))
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)
#define X_FramedCtor ORIG(0x00401890, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))
#define X_FramedDtor ORIG(0x004019b0, void(__fastcall *)(u8 *))
#define X_SetRect ORIG(0x004019c0, void(__thiscall *)(u8 *, s32, s32, s32, s32))
#define X_ButtonDtor ORIG(0x00401ce0, void(__fastcall *)(u8 *))

/* 00401890 */
u8 *__thiscall GumpB_00401890_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask, u32 form) {
  X_PlainCtor(g, parent, id, mask);
  *(u32 *)g = 0x0049b0d8;
  if (!FindForm(f, form, 0)) sg_fail(f, f2, (const char *)0x0049f2f0, 0x2b6);
  if (FindChunk(f, 0x44524f43, 0)) {
    I32(g, 0x54) = File_ReadLong(f);
    I32(g, 0x58) = File_ReadLong(f);
    I32(g, 0x5c) = File_ReadLong(f);
    I32(g, 0x60) = File_ReadLong(f);
    iff_skip(f);
  } else sg_fail(f, f2, (const char *)0x0049f33c, 0x2c4);
  IffFile_ExitForm(f);
  X_SetRect(g, I32(g, 0x54), I32(g, 0x58), I32(g, 0x5c), I32(g, 0x60));
  return g;
}
/* 004019b0 */
void __fastcall GumpB_00401890_dtor(u8 *g) { *(u32 *)g = 0x0049b0d8; X_PlainDtor(g); }
/* 00401990 */
u8 *__thiscall GumpB_00401890_Destroy(u8 *g, u32 flags) {
  X_FramedDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 004019c0 */
void __thiscall GumpB_00401890_SetRect(u8 *g, s32 l, s32 t, s32 r, s32 b) {
  I32(g, 0x24) = l; I32(g, 0x28) = t; I32(g, 0x2c) = r; I32(g, 0x30) = b;
}
/* 004019e0: (with the debug flag) the frame, and the position in a box */
void __thiscall GumpB_00401890_Draw(u8 *g, s32 x, s32 y) {
  char buf[0x50];
  if (!GLOBAL(0x0049f270, s32)) return;
  s32 l = I32(g, 0x54), t = I32(g, 0x58), r = I32(g, 0x5c), b = I32(g, 0x60);
  DrawLine(SCREEN, l, t, r, t, 0, GLOBAL(0x004aa650, u8));
  DrawLine(SCREEN, r, t, r, b, 0, GLOBAL(0x004aa650, u8));
  DrawLine(SCREEN, r, b, l, b, 0, GLOBAL(0x004aa650, u8));
  DrawLine(SCREEN, l, b, l, t, 0, GLOBAL(0x004aa650, u8));
  FillRect(x + 2, y + 2, x + 0x6b, y + 0x12, GLOBAL(0x004a9f88, u8));
  crt_sprintf(buf, (const char *)0x0049f368, x, y);
  DrawText(SCREEN, x + 4, y + 6, GLOBAL(0x004a1158, u32), buf, (u8 *)0x004aa650);
  I32(g, 0x40) = 0;
}

/* ---- the screen button (vtable 49b120): +64 pressed, +68 its pointer
   frame, +6c its hint, +70 its sound (forms PNTR, TITL, SOND) */
/* one optional form holding an _ID_ */
static s32 btn_form(u8 *f, u8 *f2, u32 form, s32 *dst, const char *msg, s32 line) {
  if (!FindForm(f, form, 0)) return 0;
  if (FindChunk(f, 0x5f44495f, 0)) { *dst = File_ReadLong(f); iff_skip(f); }
  else sg_fail(f, f2, msg, line);
  return 1;
}
/* 00401b00 */
u8 *__thiscall GumpT1F4_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_FramedCtor(g, f, f2, parent, id, mask, 0x4e524353);
  I32(g, 0x4c) = 1;
  I32(g, 0x64) = 0;
  *(u32 *)g = 0x0049b120;
  I32(g, 0x68) = 0;
  I32(g, 0x6c) = -1;
  I32(g, 0x70) = 0;
  if (btn_form(f, f2, 0x52544e50, (s32 *)(g + 0x68), (const char *)0x0049f37c, 0x318)) { I32(g, 0x20) |= 0x800; IffFile_ExitForm(f); }
  if (btn_form(f, f2, 0x4c544954, (s32 *)(g + 0x6c), (const char *)0x0049f37c, 0x32e)) { I32(g, 0x20) |= 0x800; IffFile_ExitForm(f); }
  if (btn_form(f, f2, 0x444e4f53, (s32 *)(g + 0x70), (const char *)0x0049f2c0, 0x343)) IffFile_ExitForm(f);
  return g;
}
/* 00401ce0 */
void __fastcall GumpT1F4_dtor(u8 *g) { *(u32 *)g = 0x0049b120; X_FramedDtor(g); }
/* 00401cc0 */
u8 *__thiscall GumpT1F4_Destroy(u8 *g, u32 flags) {
  X_ButtonDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00401cf0: pressed: the sound, and the pointer captured */
void __thiscall GumpT1F4_OnButton1Down(u8 *g, u32 *ev) {
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev) || I32(g, 0x64)) return;
  if (!SND_MUTED && I32(g, 0x70)) Snd_Play(SND, I32(g, 0x70), 0x8000, SND_VOLUME, 0);
  I32(g, 0x64) = 1;
  Dispatcher_SetCapture(EVQ, g);
  GLOBAL(0x004a7b60, s32) = 1;
  I32(g, 0x20) |= 0x60;
}
/* 00401d70: pressed while the pointer is on it */
void __thiscall GumpT1F4_OnPointerMove(u8 *g, u32 *ev) {
  if (Gump_ContainsPoint(g, ev) && !I32(g, 0x64)) { I32(g, 0x64) = 1; return; }
  if (!Gump_ContainsPoint(g, ev) && I32(g, 0x64)) I32(g, 0x64) = 0;
}
/* 00401dc0: released on it: a 100 event (this, the parent) to the parent,
   the id to 4ab858 and the gump's command */
void __thiscall GumpT1F4_OnButtonUp(u8 *g, u32 *ev) {
  u8 e[0x20];
  if (I32(g, 0x64) && Gump_ContainsPoint(g, ev) && (ev[3] & 0xffff) == 1) {
    GumpEvent_Send(EVQ, *(GEv *)GumpEvent_Set(e, 0x100, 0, 0, 0, (u32)g, (u32)P(g, 0x10), 0));
    GumpEvent_dtor(e);
    GLOBAL(0x004ab858, s32) = I32(g, 0xc);
    if (I32(g, 0x44) != -1) Mission_Command45df30(I32(g, 0x44), -1);
  }
  I32(g, 0x64) = 0;
  GLOBAL(0x004a7b60, s32) = 0;
  Dispatcher_ReleaseCapture(EVQ);
  I32(g, 0x20) &= ~0x60;
}
/* 00401e70: the pointer's frame and the hint on entering */
void __thiscall GumpT1F4_OnHover(u8 *g, u32 *ev) {
  if (!Gump_ContainsPoint(g, ev)) return;
  if (I32(POINTER, 0x18) != I32(g, 0xc)) {
    Pointer_SetFrame(POINTER, I32(g, 0x68));
    I32(POINTER, 0x18) = I32(g, 0xc);
    I32(POINTER, 0x1c) = I32(g, 0xc);
    Gump_SetHoverHint(I32(g, 0x6c));
  } else I32(POINTER, 0x1c) = I32(g, 0xc);
}

const Hook gumpbase_hooks[] = {
  {0x00401000, (void *)GameGump_ctor, "GameGump_ctor"},
  {0x00401100, (void *)GameGump_Destroy, "GameGump_Destroy"},
  {0x00401120, (void *)GameGump_dtor, "GameGump_dtor"},
  {0x00401130, (void *)GameGump_Draw, "GameGump_Draw"},
  {0x00401140, (void *)GameGump_BlockEvents, "GameGump_BlockEvents"},
  {0x00401150, (void *)GameGump_UnblockEvents, "GameGump_UnblockEvents"},
  {0x00401160, (void *)Gump_PurgeImageTree, "Gump_PurgeImageTree"},
  {0x004011a0, (void *)Gump_RestoreImageTree, "Gump_RestoreImageTree"},
  {0x00401200, (void *)Gump_FindNextById, "Gump_FindNextById"},
  {0x004012b0, (void *)Gump_FindPrevById, "Gump_FindPrevById"},
  {0x00401360, (void *)GumpT1F5_ctor, "GumpT1F5_ctor"},
  {0x004013a0, (void *)GumpT1F5_Destroy, "GumpT1F5_Destroy"},
  {0x004013c0, (void *)GumpT1F5_dtor, "GumpT1F5_dtor"},
  {0x004013d0, (void *)SoundGump_ctor, "SoundGump_ctor"},
  {0x00401520, (void *)SoundGump_Destroy, "SoundGump_Destroy"},
  {0x00401540, (void *)SoundGump_dtor, "SoundGump_dtor"},
  {0x00401550, (void *)SoundGump_Play, "SoundGump_Play"},
  {0x00401600, (void *)SoundGump_Stop, "SoundGump_Stop"},
  {0x00401620, (void *)SoundGump_Mute, "SoundGump_Mute"},
  {0x00401650, (void *)SoundGump_Unmute, "SoundGump_Unmute"},
  {0x00401680, (void *)SoundGump_Pause, "SoundGump_Pause"},
  {0x004016a0, (void *)SoundGump_Resume, "SoundGump_Resume"},
  {0x004016e0, (void *)SoundGump_SetVolume, "SoundGump_SetVolume"},
  {0x00401750, (void *)SoundGump_IsPlaying, "SoundGump_IsPlaying"},
  {0x00401770, (void *)SoundGump_OnMessage, "SoundGump_OnMessage"},
  {0x00401800, (void *)SoundGump_OnBroadcast, "SoundGump_OnBroadcast"},
  {0x00401810, (void *)Gump_PauseSoundsTree, "Gump_PauseSoundsTree"},
  {0x00401850, (void *)Gump_ResumeSoundsTree, "Gump_ResumeSoundsTree"},
  {0x00401890, (void *)GumpB_00401890_ctor, "GumpB_00401890_ctor"},
  {0x00401990, (void *)GumpB_00401890_Destroy, "GumpB_00401890_Destroy"},
  {0x004019b0, (void *)GumpB_00401890_dtor, "GumpB_00401890_dtor"},
  {0x004019c0, (void *)GumpB_00401890_SetRect, "GumpB_00401890_SetRect"},
  {0x004019e0, (void *)GumpB_00401890_Draw, "GumpB_00401890_Draw"},
  {0x00401b00, (void *)GumpT1F4_ctor, "GumpT1F4_ctor"},
  {0x00401cc0, (void *)GumpT1F4_Destroy, "GumpT1F4_Destroy"},
  {0x00401ce0, (void *)GumpT1F4_dtor, "GumpT1F4_dtor"},
  {0x00401cf0, (void *)GumpT1F4_OnButton1Down, "GumpT1F4_OnButton1Down"},
  {0x00401d70, (void *)GumpT1F4_OnPointerMove, "GumpT1F4_OnPointerMove"},
  {0x00401dc0, (void *)GumpT1F4_OnButtonUp, "GumpT1F4_OnButtonUp"},
  {0x00401e70, (void *)GumpT1F4_OnHover, "GumpT1F4_OnHover"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
enum { GB_NG = 8, GB_GSZ = 0x70 };
static u32 g_gb_seed, g_gb_fold;
static u8 g_gb_g[GB_NG][GB_GSZ], g_gb_iff[0xa0], *g_gb_out;
static u32 g_gb_ev[8], g_gb_vt[20], g_gb_keep[3];
static u32 gb_rand(void) { g_gb_seed = g_gb_seed * 1103515245u + 12345u; return g_gb_seed >> 8; }
static s32 gb_r(s32 lo, s32 hi) { return lo + (s32)(gb_rand() % (u32)(hi - lo + 1)); }
static u32 gb_word(void) { return ((gb_rand() << 8) ^ gb_rand()) | 0x10000000u; }
static u32 gb_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gb_mix(u32 v) { g_gb_fold = g_gb_fold * 31 + v; }
static u8 *gb_gump(void) { return g_gb_g[gb_r(0, GB_NG - 1)]; }
static s32 gb_fatal(u32 ecx, const u32 *a) { gb_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gb_fold0t(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx)); return (s32)gb_word(); }
static s32 gb_fold1t(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * gb_canon(a[0])); return (s32)gb_word(); }
static s32 gb_fold2t(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * a[0] + 5 * a[1]); return (s32)gb_word(); }
static s32 gb_fold3t(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * a[2]); return (s32)ecx; }
static s32 gb_fold4t(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * a[0] + 5 * a[1] + 7 * a[2] + 11 * a[3]); return gb_rand() & 1 ? -1 : gb_r(0, 9); }
static s32 gb_fold1(u32 ecx, const u32 *a) { gb_mix(gb_canon(a[0])); return (s32)gb_word(); }
static s32 gb_bool(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx)); return gb_rand() % 5 ? (s32)gb_word() : (s32)(gb_word() & ~0xffu); }
static s32 gb_bool32(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx)); return gb_rand() & 1 ? (s32)gb_word() : 0; }
static s32 gb_find(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * a[0] + 5 * a[1]); return gb_rand() % 6 ? 1 : 0; }
static s32 gb_long(u32 ecx, const u32 *a) {
  gb_mix(gb_canon(ecx));
  I32(ecx, 0x90) = gb_r(0, 99); I32(ecx, 0x94) = gb_r(0, 9999);
  return gb_rand() & 3 ? gb_r(0, 10) : gb_r(-2, 12);
}
static s32 gb_next(u32 ecx, const u32 *a) {   /* a focus search below: the best may change */
  gb_mix(gb_canon(a[0]) + 3 * gb_canon(a[1]) + 5 * a[2] + 7 * a[3]);
  if (!(gb_rand() & 3)) *(u8 *P32 *)a[0] = gb_gump();
  return gb_rand() & 1 ? (s32)a[3] : gb_r(-1, 9);
}
static s32 gb_line(u32 ecx, const u32 *a) { gb_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[4] + 13 * a[5] + 17 * a[6]); return 0; }
static s32 gb_fill(u32 ecx, const u32 *a) { gb_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[4]); return 0; }
static s32 gb_sprintf(u32 ecx, const u32 *a) {
  gb_mix(gb_canon(a[0]) + 3 * a[1] + 5 * a[2] + 7 * a[3]);
  char *b = (char *)a[0];
  int n = gb_r(0, 12);
  for (int i = 0; i < n; i++) b[i] = (char)('0' + gb_r(0, 9));
  b[n] = 0;
  return n;
}
static s32 gb_text(u32 ecx, const u32 *a) {
  gb_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * gb_canon(a[4]) + 13 * a[5]);
  for (const char *t = (const char *)a[4]; *t; t++) gb_mix((u8)*t);
  return 0;
}
static s32 gb_set(u32 ecx, const u32 *a) {   /* GumpEvent_Set: the event really set */
  gb_mix(gb_canon(ecx));
  for (int i = 0; i < 7; i++) { gb_mix(gb_canon(a[i])); ((u32 *)ecx)[i] = a[i]; }
  return (s32)ecx;
}
static s32 gb_send(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * a[6]); return 0; }
static s32 gb_fold6t(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * gb_canon(a[0]) + 5 * gb_canon(a[1]) + 7 * a[2] + 11 * a[3] + 13 * a[4] + 17 * a[5]); return (s32)ecx; }
static s32 gb_fold2(u32 ecx, const u32 *a) { gb_mix(a[0] + 3 * a[1]); return 0; }
static u8 g_gb_ptr[0x20];
static u32 g_gb_keep2[5];
static void gb_setup(void) {
  for (int i = 0; i < GB_NG; i++) {
    u8 *g = g_gb_g[i];
    for (int o = 0; o < GB_GSZ; o += 4) I32(g, o) = gb_rand() & 1 ? gb_r(-2, 12) : (s32)gb_word();
    *(u32 *P32 *)g = g_gb_vt;
    P(g, 4) = 0; P(g, 0x18) = 0; P(g, 0x1c) = 0;
    I32(g, 0xc) = gb_r(0, 12);
    I32(g, 0x38) = !(gb_rand() % 4); I32(g, 0x48) = gb_rand() & 1 ? 4 : gb_r(0, 5); I32(g, 0x4c) = gb_rand() & 1;
    I32(g, 0x50) = gb_rand() & 1; I32(g, 0x54) = gb_rand() & 1; I32(g, 0x58) = gb_rand() & 1;
    I32(g, 0x5c) = gb_rand() & 3 ? gb_r(0, 10) : -1; I32(g, 0x64) = gb_rand() & 3 ? gb_r(0, 9) : -1;
  }
  for (int i = 1; i < GB_NG; i++)
    if (gb_rand() % 4) {
      u8 *p = g_gb_g[gb_r(0, i - 1)], *c = g_gb_g[i];
      if (P(p, 0x1c)) P(P(p, 0x1c), 4) = c; else P(p, 0x18) = c;
      P(p, 0x1c) = c;
    }
  for (u32 i = 0; i < sizeof g_gb_iff; i += 4) *(u32 *)(g_gb_iff + i) = gb_word();
  for (int i = 0; i < 8; i++) g_gb_ev[i] = gb_rand() & 1 ? (u32)gb_r(0, 9) : gb_word();
  if (gb_rand() & 1) g_gb_ev[3] = (gb_rand() & 1 ? gb_word() & 0xffff0000u : 0) | (u32)gb_r(0, 2);
  SND_MUTED = gb_rand() % 3 ? 0 : (s32)gb_word();
  SND_VOLUME = gb_r(0, 127);
  SND_PAUSED = gb_r(0, 2);
  g_gb_out = gb_rand() & 1 ? gb_gump() : 0;
  GLOBAL(0x0049f270, s32) = gb_rand() & 3 ? (s32)gb_word() : 0;
  for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_gb_ptr + i) = gb_rand() & 1 ? (u32)gb_r(0, 12) : gb_word();
  POINTER = g_gb_ptr;
  GLOBAL(0x004a7b60, s32) = (s32)gb_word(); GLOBAL(0x004ab858, s32) = (s32)gb_word();
}
static u32 gb_state(void) {
  u32 h = 0;
  for (int i = 0; i < GB_NG; i++) for (int o = 0; o < GB_GSZ; o += 4) h = h * 31 + (u32)I32(g_gb_g[i], o);
  for (u32 i = 0; i < sizeof g_gb_iff; i += 4) h = h * 31 + *(u32 *)(g_gb_iff + i);
  for (int i = 0; i < 0x20; i += 4) h = h * 31 + *(u32 *)(g_gb_ptr + i);
  h = h * 31 + (u32)GLOBAL(0x004a7b60, s32) + 7 * (u32)GLOBAL(0x004ab858, s32);
  return ((h * 31 + (u32)g_gb_out) * 31 + (u32)SND_MUTED) * 31 + (u32)SND_PAUSED;
}
static int gb_void(u32 x) {
  static const u32 v[] = {0x401120, 0x401130, 0x401140, 0x401150, 0x401160, 0x4011a0, 0x4013c0, 0x401540, 0x401550, 0x401600,
                          0x401620, 0x401650, 0x401680, 0x4016a0, 0x4016e0, 0x401770, 0x401800, 0x401810, 0x401850,
                          0x4019b0, 0x4019c0, 0x4019e0, 0x401ce0, 0x401cf0, 0x401d70, 0x401dc0, 0x401e70};
  for (u32 i = 0; i < sizeof v / sizeof v[0]; i++) if (v[i] == x) return 1;
  return 0;
}
static int t_gumpbase(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gb_fatal}, {0x00490810, 1, 0, 1, 0, 0, gb_fold1}, {0x004811b0, 3, 1, 0, 0, 0, gb_fold3t},
    {0x00481260, 0, 1, 0, 0, 0, gb_fold0t}, {0x004835b0, 2, 1, 0, 0, 0, gb_find}, {0x00483830, 2, 1, 0, 0, 0, gb_find},
    {0x00483e70, 0, 1, 0, 0, 0, gb_long}, {0x00483b10, 0, 1, 0, 0, 0, gb_fold0t}, {0x00483950, 0, 1, 0, 0, 0, gb_fold0t},
    {0x00438f60, 4, 1, 0, 0, 0, gb_fold4t}, {0x004390c0, 2, 1, 0, 0, 0, gb_fold2t}, {0x004391b0, 1, 1, 0, 0, 0, gb_bool},
    {0x004392d0, 2, 1, 0, 0, 0, gb_fold2t},
    {0x00401000, 3, 1, 0, 0, 0, gb_fold3t}, {0x00401120, 0, 1, 0, 0, 0, gb_fold0t}, {0x00401160, 1, 1, 0, 0, 0, gb_fold1t},
    {0x004011a0, 1, 1, 0, 0, 0, gb_fold1t}, {0x00401200, 4, 0, 1, 0, 0, gb_next}, {0x004012b0, 4, 0, 1, 0, 0, gb_next},
    {0x00401360, 3, 1, 0, 0, 0, gb_fold3t}, {0x004013c0, 0, 1, 0, 0, 0, gb_fold0t}, {0x00401540, 0, 1, 0, 0, 0, gb_fold0t},
    {0x00401550, 1, 1, 0, 0, 0, gb_fold1t}, {0x00401600, 0, 1, 0, 0, 0, gb_fold0t}, {0x00401620, 0, 1, 0, 0, 0, gb_fold0t},
    {0x00401650, 0, 1, 0, 0, 0, gb_fold0t}, {0x00401680, 0, 1, 0, 0, 0, gb_fold0t}, {0x004016a0, 0, 1, 0, 0, 0, gb_fold0t},
    {0x004016e0, 1, 1, 0, 0, 0, gb_fold1t}, {0x00401750, 0, 1, 0, 0, 0, gb_bool32}, {0x00401810, 1, 0, 1, 0, 0, gb_fold1},
    {0x00401850, 1, 0, 1, 0, 0, gb_fold1},
    {0x00470bd9, 7, 0, 1, 0, 0, gb_line}, {0x00421080, 5, 0, 1, 0, 0, gb_fill}, {0x00490820, 4, 0, 1, 0, 0, gb_sprintf},
    {0x004753e1, 6, 0, 1, 0, 0, gb_text}, {0x004826a0, 0, 1, 0, 0, 0, gb_bool32}, {0x004813c0, 1, 1, 0, 0, 0, gb_bool32},
    {0x00482350, 1, 1, 0, 0, 0, gb_fold1t}, {0x00482360, 0, 1, 0, 0, 0, gb_fold0t}, {0x00481ad0, 8, 1, 0, 0, 0, gb_send},
    {0x00482650, 7, 1, 0, 0, 0, gb_set}, {0x0045df30, 2, 0, 1, 0, 0, gb_fold2}, {0x00458d00, 1, 1, 0, 0, 0, gb_fold1t},
    {0x00415690, 1, 0, 1, 0, 0, gb_fold1}, {0x00401890, 6, 1, 0, 0, 0, gb_fold6t}, {0x004019b0, 0, 1, 0, 0, 0, gb_fold0t},
    {0x004019c0, 4, 1, 0, 0, 0, gb_fold4t}, {0x00401ce0, 0, 1, 0, 0, 0, gb_fold0t},
    /* the vtable's purge, restore and broadcast */
    {0, 0, 1, 0, 0, 0, gb_fold0t}, {0, 0, 1, 0, 0, 0, gb_fold0t}, {0, 1, 1, 0, 0, 0, gb_fold1t},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpbase_hooks / sizeof gumpbase_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_gb_vt[0x40 / 4] = (u32)g_trace_thunks[ND - 3];
  g_gb_vt[0x44 / 4] = (u32)g_trace_thunks[ND - 2];
  g_gb_vt[0x24 / 4] = (u32)g_trace_thunks[ND - 1];
  g_gb_keep2[0] = GLOBAL(0x0049f270, u32); g_gb_keep2[1] = (u32)POINTER; g_gb_keep2[2] = GLOBAL(0x004a7b60, u32); g_gb_keep2[3] = GLOBAL(0x004ab858, u32);
  g_gb_keep[0] = (u32)SND_MUTED; g_gb_keep[1] = (u32)SND_VOLUME; g_gb_keep[2] = (u32)SND_PAUSED;
  int bad = 0;
  for (int it = 0; it < 5600; it++) {
    const Hook *hk = &gumpbase_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gb_seed = seed; g_gb_fold = 0;
      gb_setup();
      u8 *g = gb_gump(), *g2 = gb_rand() & 3 ? gb_gump() : 0;
      s32 a0 = gb_r(-1, 12), a1 = gb_rand() & 1 ? -1 : gb_r(0, 12);
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00401000: case 0x00401360: r = ((u32(__thiscall *)(u8 *, u8 *, s32, u32))fn)(g, g2, a0, gb_word()); break;
        case 0x00401100: case 0x004013a0: case 0x00401520: case 0x00401160: case 0x004011a0: case 0x00401550: case 0x004016e0:
          r = ((u32(__thiscall *)(u8 *, s32))fn)(g, x == 0x00401550 || x == 0x004016e0 ? a1 : gb_r(0, 3)); break;
        case 0x00401130: r = ((u32(__thiscall *)(u8 *, s32, s32))fn)(g, a0, a1); break;
        case 0x00401200: case 0x004012b0: r = ((u32(__cdecl *)(u8 *P32 *, u8 *, s32, s32))fn)(&g_gb_out, g, a0, a1); break;
        case 0x004013d0: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))fn)(g, g_gb_iff, g_gb_iff + 4, g2, a0, gb_word(), gb_word()); break;
        case 0x00401890: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))fn)(g, g_gb_iff, g_gb_iff + 4, g2, a0, gb_word(), gb_word()); break;
        case 0x00401b00: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))fn)(g, g_gb_iff, g_gb_iff + 4, g2, a0, gb_word()); break;
        case 0x00401990: case 0x00401cc0: r = ((u32(__thiscall *)(u8 *, s32))fn)(g, gb_r(0, 3)); break;
        case 0x004019c0: r = ((u32(__thiscall *)(u8 *, s32, s32, s32, s32))fn)(g, a0, a1, gb_r(0, 99), gb_r(0, 99)); break;
        case 0x004019e0: r = ((u32(__thiscall *)(u8 *, s32, s32))fn)(g, gb_r(-5, 300), gb_r(-5, 200)); break;
        case 0x00401cf0: case 0x00401d70: case 0x00401dc0: case 0x00401e70:
        case 0x00401770: case 0x00401800: r = ((u32(__thiscall *)(u8 *, u32 *))fn)(g, g_gb_ev); break;
        case 0x00401810: case 0x00401850: ((void(__cdecl *)(u8 *))fn)(g); break;
        default: r = ((u32(__fastcall *)(u8 *))fn)(g); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gb_state(); rv[s] = r; fo[s] = g_gb_fold;
    }
    if (gb_void(x)) rv[0] = rv[1] = 0;
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  GLOBAL(0x0049f270, u32) = g_gb_keep2[0]; POINTER = (u8 *)g_gb_keep2[1]; GLOBAL(0x004a7b60, u32) = g_gb_keep2[2]; GLOBAL(0x004ab858, u32) = g_gb_keep2[3];
  SND_MUTED = (s32)g_gb_keep[0]; SND_VOLUME = (s32)g_gb_keep[1]; SND_PAUSED = (s32)g_gb_keep[2];
  return bad;
}
const Test gumpbase_tests[] = {{"gump base", t_gumpbase}, {0}};
#else
const Test gumpbase_tests[] = {{0}};
#endif
