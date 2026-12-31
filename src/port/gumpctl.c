/* Animated controls built on the animation gumps (gumpimg.c): the keyed
   animated button (GumpT003), the hotspots with a pointer frame and a hint
   (GumpT008 on the timed animation, GumpT009 on the back-and-forth one),
   the hover animations with sounds (GumpT00A) and with a random idle
   (GumpT00B), and the animations played n times on a message (GumpT006,
   GumpT007). Ported from the assembly (WC3W.EXE 412e00-41414a). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

#define SRC_GC ((const char *)0x004a19d0)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define CAPTURE GLOBAL(0x004a7b58, u8 *P32)
#define CAPTURING GLOBAL(0x004a7b60, s32)
#define FOCUS_ID GLOBAL(0x004ab858, s32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Gump_AddKeyFilter ORIG(0x00481540, u8 *(__cdecl *)(u8 *, ...))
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
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define Snd_IsPlaying ORIG(0x004391b0, u8(__thiscall *)(u8 *, s32))
#define Snd_Stop ORIG(0x004390c0, void(__thiscall *)(u8 *, s32, s32))
#define X_T002Ctor ORIG(0x00402a40, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))
#define X_T002Dtor ORIG(0x00402c30, void(__fastcall *)(u8 *))
#define X_T004Ctor ORIG(0x00402ea0, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))
#define X_T004Dtor ORIG(0x00402fd0, void(__fastcall *)(u8 *))
#define X_T005Ctor ORIG(0x00403340, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))
#define X_T005Dtor ORIG(0x004033b0, void(__fastcall *)(u8 *))
#define X_T005SetFrame ORIG(0x004033c0, void(__thiscall *)(u8 *, s32))
#define X_T009Ctor ORIG(0x00413510, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))
#define X_T009Dtor ORIG(0x00413680, void(__fastcall *)(u8 *))

static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }
static void gc_fail(u8 *f, u8 *f2, const char *msg, s32 line) { File_Close(f); File_Close(f2); FatalError(msg, SRC_GC, line); }
static void anim_frame(u8 *g, s32 n) { ((void(__thiscall *)(u8 *, s32))VT(g, 0x48))(g, n); }
static void click_sound(u8 *g, s32 id) { if (!SND_MUTED && id) Snd_Play(SND, id, 0x8000, SND_VOLUME, 0); }
/* the 100 event to the parent, the gump's id as the focus, its command */
static void fire(u8 *g) {
  u8 e[0x20];
  GumpEvent_Send(EVQ, *(GEv *)GumpEvent_Set(e, 0x100, 0, 0, 0, (u32)g, (u32)P(g, 0x10), 0));
  GumpEvent_dtor(e);
  FOCUS_ID = I32(g, 0xc);
  if (I32(g, 0x44) != -1) Mission_Command45df30(I32(g, 0x44), -1);
}
#define DESTROY(name, dtor_addr) \
  u8 *__thiscall name(u8 *g, u32 flags) { \
    ORIG(dtor_addr, void(__fastcall *)(u8 *))(g); \
    if (flags & 1) op_delete(g); \
    return g; \
  }

/* ---- the keyed animated button (vtable 49b640): its keys from a
   language chunk (FRE_ / GER_ / ENG_) */
/* 00412e00 */
u8 *__thiscall GumpT003_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask, u32 form) {
  X_T002Ctor(g, f, f2, parent, id, mask);
  *(u32 *)g = 0x0049b640;
  if (!FindForm(f, form, 0)) return g;
  if (!((LANGUAGE == 2 && FindChunk(f, 0x5f455246, 0)) || (LANGUAGE == 1 && FindChunk(f, 0x5f524547, 0)) || FindChunk(f, 0x5f474e45, 0)))
    gc_fail(f, f2, (const char *)0x004a1994, 0x533);
  while (I32(f, 0x90) + I32(f, 0x94) + 8 > I32(f, 0x60)) Gump_AddKeyFilter(g, File_ReadLong(f), 0);
  iff_skip(f);
  IffFile_ExitForm(f);
  return g;
}
/* 00412f30 */
void __fastcall GumpT003_dtor(u8 *g) { *(u32 *)g = 0x0049b640; X_T002Dtor(g); }
/* 00412f10 */
DESTROY(GumpT003_Destroy, 0x00412f30)
/* 00412f40 */
void __thiscall GumpT003_OnButton1Down(u8 *g, u32 *ev) {
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev) || I32(g, 0x90)) return;
  click_sound(g, I32(g, 0x9c));
  I32(g, 0x90) = 1;
  Dispatcher_SetCapture(EVQ, g);
  CAPTURING = 1;
  I32(g, 0x20) = (I32(g, 0x20) & ~0x80) | 0x60;
  anim_frame(g, I32(g, 0x8c));
}
/* 00412fe0 */
void __thiscall GumpT003_OnButtonUp(u8 *g, u32 *ev) {
  if ((ev[3] & 0xffff) != 1) return;
  if (I32(g, 0x90) && Gump_ContainsPoint(g, ev)) fire(g);
  I32(g, 0x90) = 0;
  CAPTURING = 0;
  Dispatcher_ReleaseCapture(EVQ);
  I32(g, 0x20) = (I32(g, 0x20) & ~0x60) | 0x80;
  anim_frame(g, 0);
}
/* 004130b0: pressed by its key, fired when the key is let go */
void __thiscall GumpT003_OnKey(u8 *g, u32 *ev) {
  if (ev[1] == 1) {
    click_sound(g, I32(g, 0x9c));
    I32(g, 0x90) = 1;
    Dispatcher_SetCapture(EVQ, g);
    I32(g, 0x20) &= ~2;
    anim_frame(g, I32(g, 0x8c));
  } else if (ev[1] == 2 && g == CAPTURE) {
    fire(g);
    I32(g, 0x90) = 0;
    Dispatcher_ReleaseCapture(EVQ);
    I32(g, 0x20) |= 2;
    anim_frame(g, 0);
  }
}

/* ---- the hotspots: pressed at o, the pointer frame at o + 4, the hint
   at o + 8 (GumpT008 vtable 49b690: o = a8; GumpT009 vtable 49b6e8:
   o = ac) */
static void hot_forms(u8 *g, u8 *f, u8 *f2, s32 o, s32 l1, s32 l2) {
  if (FindForm(f, 0x52544e50, 0)) {
    if (FindChunk(f, 0x5f44495f, 0)) { I32(g, o + 4) = File_ReadLong(f); iff_skip(f); }
    else gc_fail(f, f2, (const char *)0x0049f37c, l1);
    I32(g, 0x20) |= 0x800;
    IffFile_ExitForm(f);
  }
  if (FindForm(f, 0x4c544954, 0)) {
    if (FindChunk(f, 0x5f44495f, 0)) { I32(g, o + 8) = File_ReadLong(f); iff_skip(f); }
    else gc_fail(f, f2, (const char *)0x0049f37c, l2);
    I32(g, 0x20) |= 0x800;
    IffFile_ExitForm(f);
  }
}
static void hot_down(u8 *g, u32 *ev, s32 o) {
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev) || I32(g, o)) return;
  I32(g, o) = 1;
  Dispatcher_SetCapture(EVQ, g);
  CAPTURING = 1;
  I32(g, 0x20) |= 0x60;
}
static void hot_move(u8 *g, u32 *ev, s32 o) {
  if (Gump_ContainsPoint(g, ev) && !I32(g, o)) { I32(g, o) = 1; return; }
  if (!Gump_ContainsPoint(g, ev) && I32(g, o)) I32(g, o) = 0;
}
static void hot_up(u8 *g, u32 *ev, s32 o) {
  if (I32(g, o) && Gump_ContainsPoint(g, ev) && (ev[3] & 0xffff) == 1) fire(g);
  I32(g, o) = 0;
  CAPTURING = 0;
  Dispatcher_ReleaseCapture(EVQ);
  I32(g, 0x20) &= ~0x60;
}
static void hot_hover(u8 *g, u32 *ev, s32 o) {
  if (!Gump_ContainsPoint(g, ev)) return;
  if (I32(POINTER, 0x18) != I32(g, 0xc)) {
    Pointer_SetFrame(POINTER, I32(g, o + 4));
    I32(POINTER, 0x18) = I32(g, 0xc);
    I32(POINTER, 0x1c) = I32(g, 0xc);
    Gump_SetHoverHint(I32(g, o + 8));
  } else I32(POINTER, 0x1c) = I32(g, 0xc);
}
/* 004131c0 */
u8 *__thiscall GumpT008_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_T004Ctor(g, f, f2, parent, id, mask, 0x4d494e41);
  I32(g, 0x4c) = 1;
  *(u32 *)g = 0x0049b690;
  I32(g, 0xa8) = 0;
  I32(g, 0xac) = 0;
  I32(g, 0xb0) = -1;
  hot_forms(g, f, f2, 0xa8, 0x5c6, 0x5dc);
  return g;
}
/* 00413330 */
void __fastcall GumpT008_dtor(u8 *g) { *(u32 *)g = 0x0049b690; X_T004Dtor(g); }
/* 00413310 */
DESTROY(GumpT008_Destroy, 0x00413330)
/* 00413340 */
void __thiscall GumpT008_OnButton1Down(u8 *g, u32 *ev) { hot_down(g, ev, 0xa8); }
/* 004133a0 */
void __thiscall GumpT008_OnPointerMove(u8 *g, u32 *ev) { hot_move(g, ev, 0xa8); }
/* 004133f0 */
void __thiscall GumpT008_OnButtonUp(u8 *g, u32 *ev) { hot_up(g, ev, 0xa8); }
/* 004134a0 */
void __thiscall GumpT008_OnHover(u8 *g, u32 *ev) { hot_hover(g, ev, 0xa8); }
/* 00413510 */
u8 *__thiscall GumpT009_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_T005Ctor(g, f, f2, parent, id, mask, 0x4d494e41);
  I32(g, 0x4c) = 1;
  *(u32 *)g = 0x0049b6e8;
  I32(g, 0xac) = 0;
  I32(g, 0xb0) = 0;
  I32(g, 0xb4) = -1;
  hot_forms(g, f, f2, 0xac, 0x656, 0x66c);
  return g;
}
/* 00413680 */
void __fastcall GumpT009_dtor(u8 *g) { *(u32 *)g = 0x0049b6e8; X_T005Dtor(g); }
/* 00413660 */
DESTROY(GumpT009_Destroy, 0x00413680)
/* 00413690 */
void __thiscall GumpT009_OnButton1Down(u8 *g, u32 *ev) { hot_down(g, ev, 0xac); }
/* 004136f0 */
void __thiscall GumpT009_OnPointerMove(u8 *g, u32 *ev) { hot_move(g, ev, 0xac); }
/* 00413740 */
void __thiscall GumpT009_OnButtonUp(u8 *g, u32 *ev) { hot_up(g, ev, 0xac); }
/* 004137f0 */
void __thiscall GumpT009_OnHover(u8 *g, u32 *ev) { hot_hover(g, ev, 0xac); }

static int pointer_inside(u8 *g) {
  s32 px = U16(POINTER, 0x14), py = U16(POINTER, 0x16);
  return I32(g, 0x24) <= px && px <= I32(g, 0x2c) && I32(g, 0x28) <= py && py <= I32(g, 0x30);
}

/* ---- the hover animation (vtable 49b740, on GumpT009): played forward
   under the pointer with sound +b8, back with sound +bc */
/* 00413860 */
u8 *__thiscall GumpT00A_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_T009Ctor(g, f, f2, parent, id, mask);
  *(u32 *)g = 0x0049b740;
  I32(g, 0xb8) = -1;
  I32(g, 0xbc) = -1;
  if (FindForm(f, 0x444e4f53, 0)) {
    if (FindChunk(f, 0x5f44495f, 0)) {
      I32(g, 0xb8) = File_ReadLong(f);
      I32(g, 0xbc) = File_ReadLong(f);
      iff_skip(f);
    } else gc_fail(f, f2, (const char *)0x0049f2c0, 0x6df);
    IffFile_ExitForm(f);
  }
  return g;
}
/* 00413950 */
void __fastcall GumpT00A_dtor(u8 *g) { *(u32 *)g = 0x0049b740; X_T009Dtor(g); }
/* 00413930 */
DESTROY(GumpT00A_Destroy, 0x00413950)
static void play_once(s32 id) { if (!Snd_IsPlaying(SND, id) && !SND_MUTED) Snd_Play(SND, id, 0x8000, SND_VOLUME, 0); }
/* 00413960 (vtable +0x50) */
void __thiscall GumpT00A_Step(u8 *g, s32 n) {
  s32 e, cur = I32(g, 0x74);
  if (pointer_inside(g)) {
    s32 last = I32(g, 0x8c);
    if (last <= cur) {
      if (Snd_IsPlaying(SND, I32(g, 0xb8))) Snd_Stop(SND, I32(g, 0xb8), -1);
      return;
    }
    e = n + cur;
    if (e > last) e = last;
    if (cur == 0) play_once(I32(g, 0xb8));
  } else {
    if (cur <= 0) {
      if (Snd_IsPlaying(SND, I32(g, 0xbc))) Snd_Stop(SND, I32(g, 0xbc), -1);
      return;
    }
    e = cur - n;
    if (e < 0) e = 0;
    if (I32(g, 0x8c) == cur) play_once(I32(g, 0xbc));
  }
  anim_frame(g, e);
}

/* ---- the hover animation with an idle (vtable 49b798, on GumpT009):
   RAND (+b8 the rest frame, +bc the chance in 10 of going back), ATTN
   (+c0 the frame the idle reaches, kept from the end), CYCL (+c4 / +c8:
   jump back at either end) */
/* 00413ac0 */
u8 *__thiscall GumpT00B_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask, u32 form) {
  X_T009Ctor(g, f, f2, parent, id, mask);
  *(u32 *)g = 0x0049b798;
  if (!FindForm(f, form, 0)) gc_fail(f, f2, (const char *)0x0049f2f0, 0x72f);
  if (FindChunk(f, 0x444e4152, 0)) {
    I32(g, 0xb8) = File_ReadLong(f);
    I32(g, 0xbc) = File_ReadLong(f);
    iff_skip(f);
  } else gc_fail(f, f2, (const char *)0x004a1acc, 0x73b);
  if (I32(g, 0xb8) < 0 || I32(g, 0x8c) < I32(g, 0xb8)) FatalError((const char *)0x004a1aa0, SRC_GC, 0x740);
  if (I32(g, 0xbc) < 0 || I32(g, 0xbc) > 10) FatalError((const char *)0x004a1a6c, SRC_GC, 0x745);
  if (FindChunk(f, 0x4e545441, 0)) { I32(g, 0xc0) = File_ReadLong(f); iff_skip(f); }
  else gc_fail(f, f2, (const char *)0x004a1a24, 0x750);
  I32(g, 0xc0) = I32(g, 0x8c) - I32(g, 0xc0);
  if (I32(g, 0xc0) < 0 || I32(g, 0x8c) < I32(g, 0xc0)) FatalError((const char *)0x004a19f4, SRC_GC, 0x758);
  if (FindChunk(f, 0x4c435943, 0)) {
    I32(g, 0xc4) = File_ReadLong(f);
    I32(g, 0xc8) = File_ReadLong(f);
    iff_skip(f);
  } else { I32(g, 0xc4) = 0; I32(g, 0xc8) = 0; }
  X_T005SetFrame(g, I32(g, 0xb8));
  IffFile_ExitForm(f);
  return g;
}
/* 00413cf0 */
void __fastcall GumpT00B_dtor(u8 *g) { *(u32 *)g = 0x0049b798; X_T009Dtor(g); }
/* 00413cd0 */
DESTROY(GumpT00B_Destroy, 0x00413cf0)
/* 00413d00 (vtable +0x50) */
void __thiscall GumpT00B_Step(u8 *g, s32 n) {
  s32 c = I32(g, 0x74);
  if (pointer_inside(g)) {
    s32 last = I32(g, 0x8c);
    if (last > c) { c += 2 * n; if (c > last) c = last; }
  } else {
    s32 top = I32(g, 0xc0), rest = I32(g, 0xb8);
    if (top < c) {
      c -= n;
      if (c < rest) c = rest;
      else if (I32(g, 0xc8) && c < top) c = top;
    } else if (c == rest && I32(g, 0xa8) == -1) {
      s32 d = crt_rand() % 10 + 1;
      c = I32(g, 0x74);
      if (d <= I32(g, 0xbc)) { c -= n; if (c < 0) c = 0; }
      else { c += n; if (c > I32(g, 0xc0)) c = I32(g, 0xc0); }
    } else if (c == 0) {
      if (I32(g, 0xc4)) c = rest;
      else { c += n; if (c > top) c = top; }
    } else if (top == c) {
      if (I32(g, 0xc8)) c = rest;
      else { c -= n; if (c < rest) c = rest; }
    } else if (c < rest) {
      c += I32(g, 0xa8) * n;
      if (c < 0) c = 0;
      else if (c > top) c = top;
    } else {
      c += I32(g, 0xa8) * n;
      if (c < rest) c = rest;
      else if (c > top) c = top;
    }
  }
  if (I32(g, 0x74) != c) anim_frame(g, c);
}

/* ---- played a number of times on a message (+a8 / +ac the times left,
   +ac / +b0 the command flag), then stopped at frame 0: GumpT006 (vtable
   49b7f0) on the timed animation, GumpT007 (vtable 49b848) on the
   back-and-forth one */
static void times_done(u8 *g, s32 o) {
  I32(g, 0x20) = (I32(g, 0x20) & ~0x400) | 0x300;
  if (I32(g, o) && I32(g, 0x44) != -1) Mission_Command45df30(I32(g, 0x44), -1);
  I32(g, o) = 0;
}
static void times_start(u8 *g, u32 *ev, s32 o) {
  if (ev[3] != 0xffffffffu) return;
  I32(g, o) = (s32)ev[1];
  I32(g, o + 4) = (s32)ev[2];
  *(s64 *)(g + 0x9c) = 0;
  I32(g, 0x20) = (I32(g, 0x20) & ~0x300) | 0x400;
}
/* 00413e70 */
u8 *__thiscall GumpT006_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_T004Ctor(g, f, f2, parent, id, mask, 0x4d494e41);
  *(u32 *)g = 0x0049b7f0;
  I32(g, 0xa8) = 0;
  I32(g, 0xac) = 0;
  I32(g, 0x20) &= ~0x400;
  return g;
}
/* 00413ee0 */
void __fastcall GumpT006_dtor(u8 *g) { *(u32 *)g = 0x0049b7f0; X_T004Dtor(g); }
/* 00413ec0 */
DESTROY(GumpT006_Destroy, 0x00413ee0)
/* 00413ef0 (vtable +0x50) */
void __thiscall GumpT006_Step(u8 *g, s32 n) {
  s32 e = I32(g, 0x74) + n, last = I32(g, 0x8c);
  if (last < e) {
    if (--I32(g, 0xa8) > 0) { e -= last; if (e > last) e = last; }
    else { e = 0; times_done(g, 0xac); }
  }
  anim_frame(g, e);
}
/* 00413f70 */
void __thiscall GumpT006_OnMessage(u8 *g, u32 *ev) { times_start(g, ev, 0xa8); }
/* 00413fc0 */
void __thiscall GumpT006_OnBroadcast(u8 *g, u32 *ev) { ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x24))(g, ev); }
/* 00413fd0 */
u8 *__thiscall GumpT007_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id, u32 mask) {
  X_T005Ctor(g, f, f2, parent, id, mask, 0x4d494e41);
  *(u32 *)g = 0x0049b848;
  I32(g, 0xac) = 0;
  I32(g, 0xb0) = 0;
  I32(g, 0x20) &= ~0x400;
  return g;
}
/* 00414040 */
void __fastcall GumpT007_dtor(u8 *g) { *(u32 *)g = 0x0049b848; X_T005Dtor(g); }
/* 00414020 */
DESTROY(GumpT007_Destroy, 0x00414040)
/* 00414050 (vtable +0x50) */
void __thiscall GumpT007_Step(u8 *g, s32 n) {
  s32 c = I32(g, 0x74);
  if (c != 0 && I32(g, 0x8c) != c) c += I32(g, 0xa8) * n;
  else if (--I32(g, 0xac) > 0) c = c == 0 ? c + n : c - n;
  else { c = 0; times_done(g, 0xb0); }
  if (c < 0) c = 0;
  else if (c > I32(g, 0x8c)) c = I32(g, 0x8c);
  anim_frame(g, c);
}
/* 004140f0 */
void __thiscall GumpT007_OnMessage(u8 *g, u32 *ev) { times_start(g, ev, 0xac); }
/* 00414140 */
void __thiscall GumpT007_OnBroadcast(u8 *g, u32 *ev) { ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x24))(g, ev); }

const Hook gumpctl_hooks[] = {
  {0x00412e00, (void *)GumpT003_ctor, "GumpT003_ctor"},
  {0x00412f10, (void *)GumpT003_Destroy, "GumpT003_Destroy"},
  {0x00412f30, (void *)GumpT003_dtor, "GumpT003_dtor"},
  {0x00412f40, (void *)GumpT003_OnButton1Down, "GumpT003_OnButton1Down"},
  {0x00412fe0, (void *)GumpT003_OnButtonUp, "GumpT003_OnButtonUp"},
  {0x004130b0, (void *)GumpT003_OnKey, "GumpT003_OnKey"},
  {0x004131c0, (void *)GumpT008_ctor, "GumpT008_ctor"},
  {0x00413310, (void *)GumpT008_Destroy, "GumpT008_Destroy"},
  {0x00413330, (void *)GumpT008_dtor, "GumpT008_dtor"},
  {0x00413340, (void *)GumpT008_OnButton1Down, "GumpT008_OnButton1Down"},
  {0x004133a0, (void *)GumpT008_OnPointerMove, "GumpT008_OnPointerMove"},
  {0x004133f0, (void *)GumpT008_OnButtonUp, "GumpT008_OnButtonUp"},
  {0x004134a0, (void *)GumpT008_OnHover, "GumpT008_OnHover"},
  {0x00413510, (void *)GumpT009_ctor, "GumpT009_ctor"},
  {0x00413660, (void *)GumpT009_Destroy, "GumpT009_Destroy"},
  {0x00413680, (void *)GumpT009_dtor, "GumpT009_dtor"},
  {0x00413690, (void *)GumpT009_OnButton1Down, "GumpT009_OnButton1Down"},
  {0x004136f0, (void *)GumpT009_OnPointerMove, "GumpT009_OnPointerMove"},
  {0x00413740, (void *)GumpT009_OnButtonUp, "GumpT009_OnButtonUp"},
  {0x004137f0, (void *)GumpT009_OnHover, "GumpT009_OnHover"},
  {0x00413860, (void *)GumpT00A_ctor, "GumpT00A_ctor"},
  {0x00413930, (void *)GumpT00A_Destroy, "GumpT00A_Destroy"},
  {0x00413950, (void *)GumpT00A_dtor, "GumpT00A_dtor"},
  {0x00413960, (void *)GumpT00A_Step, "GumpT00A_Step"},
  {0x00413ac0, (void *)GumpT00B_ctor, "GumpT00B_ctor"},
  {0x00413cd0, (void *)GumpT00B_Destroy, "GumpT00B_Destroy"},
  {0x00413cf0, (void *)GumpT00B_dtor, "GumpT00B_dtor"},
  {0x00413d00, (void *)GumpT00B_Step, "GumpT00B_Step"},
  {0x00413e70, (void *)GumpT006_ctor, "GumpT006_ctor"},
  {0x00413ec0, (void *)GumpT006_Destroy, "GumpT006_Destroy"},
  {0x00413ee0, (void *)GumpT006_dtor, "GumpT006_dtor"},
  {0x00413ef0, (void *)GumpT006_Step, "GumpT006_Step"},
  {0x00413f70, (void *)GumpT006_OnMessage, "GumpT006_OnMessage"},
  {0x00413fc0, (void *)GumpT006_OnBroadcast, "GumpT006_OnBroadcast"},
  {0x00413fd0, (void *)GumpT007_ctor, "GumpT007_ctor"},
  {0x00414020, (void *)GumpT007_Destroy, "GumpT007_Destroy"},
  {0x00414040, (void *)GumpT007_dtor, "GumpT007_dtor"},
  {0x00414050, (void *)GumpT007_Step, "GumpT007_Step"},
  {0x004140f0, (void *)GumpT007_OnMessage, "GumpT007_OnMessage"},
  {0x00414140, (void *)GumpT007_OnBroadcast, "GumpT007_OnBroadcast"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gc_seed, g_gc_fold, g_gc_ev[8], g_gc_vt[24];
static u8 g_gc_g[0xd0], g_gc_f[0xa0], g_gc_f2[0xa0], g_gc_ptr[0x20], g_gc_parent[4];
static u32 gc_rand(void) { g_gc_seed = g_gc_seed * 1103515245u + 12345u; return g_gc_seed >> 8; }
static s32 gc_r(s32 lo, s32 hi) { return lo + (s32)(gc_rand() % (u32)(hi - lo + 1)); }
static u32 gc_word(void) { return ((gc_rand() << 8) ^ gc_rand()) | 0x10000000u; }
static u32 gc_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gc_mix(u32 v) { g_gc_fold = g_gc_fold * 31 + v; }
static s32 gc_fold_n(u32 ecx, const u32 *a, int n) { u32 v = gc_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gc_canon(a[i]); gc_mix(v); return (s32)gc_word(); }
static s32 gc_f0(u32 ecx, const u32 *a) { return gc_fold_n(ecx, a, 0); }
static s32 gc_f1(u32 ecx, const u32 *a) { return gc_fold_n(ecx, a, 1); }
static s32 gc_f2(u32 ecx, const u32 *a) { return gc_fold_n(ecx, a, 2); }
static s32 gc_f4(u32 ecx, const u32 *a) { return gc_fold_n(ecx, a, 4); }
static s32 gc_this5(u32 ecx, const u32 *a) { gc_fold_n(ecx, a, 5); I32(ecx, 0x8c) = gc_r(0, 12); I32(ecx, 0x74) = gc_r(0, 12); return (s32)ecx; }
static s32 gc_this6(u32 ecx, const u32 *a) { gc_fold_n(ecx, a, 6); I32(ecx, 0x8c) = gc_r(0, 12); I32(ecx, 0x74) = gc_r(0, 12); return (s32)ecx; }
static s32 gc_bool(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * gc_canon(a[0])); return gc_rand() % 3 ? (s32)gc_word() : 0; }
static s32 gc_bool0(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx)); return gc_rand() % 3 ? (s32)gc_word() : 0; }
static s32 gc_byte(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[0]); return (s32)(gc_word() & ~0xffu) | (gc_rand() & 1); }
static s32 gc_find(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[0] + 5 * a[1]); return a[0] == 0x5f44495f || gc_rand() % 4 ? 1 : 0; }
static s32 gc_long(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 7 * (u32)I32(ecx, 0x60)); I32(ecx, 0x60) += 4; return gc_r(-2, 14); }
static s32 gc_fatal(u32 ecx, const u32 *a) { gc_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gc_set(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx)); for (int i = 0; i < 7; i++) { gc_mix(gc_canon(a[i])); ((u32 *)ecx)[i] = a[i]; } return (s32)ecx; }
static s32 gc_send(u32 ecx, const u32 *a) { gc_mix(gc_canon(ecx) + 3 * a[6]); return 0; }
static s32 gc_keyf(u32 ecx, const u32 *a) { gc_mix(gc_canon(a[0]) + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gc_rnd(u32 ecx, const u32 *a) { gc_mix(9); return gc_r(0, 0x7fff); }
static u32 gc_state(void) {
  u32 h = 0;
  for (int i = 0; i < 0xd0; i += 4) h = h * 31 + *(u32 *)(g_gc_g + i);
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_gc_f + i) + 3 * *(u32 *)(g_gc_f2 + i);
  for (int i = 0; i < 0x20; i += 4) h = h * 31 + *(u32 *)(g_gc_ptr + i);
  return (h * 31 + (u32)CAPTURING) * 31 + (u32)FOCUS_ID;
}
static int t_gumpctl(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gc_fatal}, {0x00490810, 1, 0, 1, 0, 0, gc_f1}, {0x00491050, 0, 0, 1, 0, 0, gc_rnd},
    {0x004835b0, 2, 1, 0, 0, 0, gc_find}, {0x00483830, 2, 1, 0, 0, 0, gc_find}, {0x00483e70, 0, 1, 0, 0, 0, gc_long},
    {0x00483b10, 0, 1, 0, 0, 0, gc_f0}, {0x00483950, 0, 1, 0, 0, 0, gc_f0}, {0x00481540, 3, 0, 1, 0, 0, gc_keyf},
    {0x004826a0, 0, 1, 0, 0, 0, gc_bool0}, {0x004813c0, 1, 1, 0, 0, 0, gc_bool}, {0x00482350, 1, 1, 0, 0, 0, gc_f1},
    {0x00482360, 0, 1, 0, 0, 0, gc_f0}, {0x00482650, 7, 1, 0, 0, 0, gc_set}, {0x00482690, 0, 1, 0, 0, 0, gc_f0},
    {0x00481ad0, 8, 1, 0, 0, 0, gc_send}, {0x0045df30, 2, 0, 1, 0, 0, gc_f2}, {0x00458d00, 1, 1, 0, 0, 0, gc_f1},
    {0x00415690, 1, 0, 1, 0, 0, gc_f1}, {0x00438f60, 4, 1, 0, 0, 0, gc_f4}, {0x004391b0, 1, 1, 0, 0, 0, gc_byte},
    {0x004390c0, 2, 1, 0, 0, 0, gc_f2}, {0x00402a40, 5, 1, 0, 0, 0, gc_this5}, {0x00402c30, 0, 1, 0, 0, 0, gc_f0},
    {0x00402ea0, 6, 1, 0, 0, 0, gc_this6}, {0x00402fd0, 0, 1, 0, 0, 0, gc_f0}, {0x00403340, 6, 1, 0, 0, 0, gc_this6},
    {0x004033b0, 0, 1, 0, 0, 0, gc_f0}, {0x004033c0, 1, 1, 0, 0, 0, gc_f1}, {0x00413510, 5, 1, 0, 0, 0, gc_this5},
    {0x00413680, 0, 1, 0, 0, 0, gc_f0}, {0x00412f30, 0, 1, 0, 0, 0, gc_f0}, {0x00413330, 0, 1, 0, 0, 0, gc_f0},
    {0x00413950, 0, 1, 0, 0, 0, gc_f0}, {0x00413cf0, 0, 1, 0, 0, 0, gc_f0}, {0x00413ee0, 0, 1, 0, 0, 0, gc_f0},
    {0x00414040, 0, 1, 0, 0, 0, gc_f0},
    {0, 1, 1, 0, 0, 0, gc_f1}, {0, 1, 1, 0, 0, 0, gc_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpctl_hooks / sizeof gumpctl_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_gc_vt[0x48 / 4] = (u32)g_trace_thunks[ND - 1];
  g_gc_vt[0x24 / 4] = (u32)g_trace_thunks[ND - 2];
  u32 keep[6] = {(u32)SND_MUTED, (u32)POINTER, (u32)CAPTURING, (u32)FOCUS_ID, (u32)CAPTURE, (u32)LANGUAGE};
  int bad = 0;
  for (int it = 0; it < 12000; it++) {
    const Hook *hk = &gumpctl_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gc_seed = seed; g_gc_fold = 0;
      for (int i = 0; i < 0xd0; i += 4) *(u32 *)(g_gc_g + i) = gc_rand() & 1 ? (u32)gc_r(-1, 9) : gc_word();
      *(u32 *P32 *)g_gc_g = g_gc_vt;
      for (int i = 0x24; i <= 0x30; i += 4) I32(g_gc_g, i) = gc_r(0, 300);
      I32(g_gc_g, 0x8c) = gc_r(0, 12); I32(g_gc_g, 0x74) = gc_r(0, 12); I32(g_gc_g, 0x88) = gc_r(0, 24);
      I32(g_gc_g, 0xb8) = gc_r(0, 6); I32(g_gc_g, 0xbc) = gc_r(0, 10); I32(g_gc_g, 0xc0) = gc_r(0, 12);
      I32(g_gc_g, 0xa8) = gc_rand() & 1 ? -1 : (gc_rand() & 1 ? 1 : gc_r(0, 4));
      if (gc_rand() & 1) I32(g_gc_g, 0x74) = gc_rand() & 1 ? I32(g_gc_g, 0xb8) : (gc_rand() & 1 ? I32(g_gc_g, 0xc0) : 0);
      for (int i = 0; i < 0xa0; i += 4) { *(u32 *)(g_gc_f + i) = gc_word(); *(u32 *)(g_gc_f2 + i) = gc_word(); }
      I32(g_gc_f, 0x90) = gc_r(0, 0x30); I32(g_gc_f, 0x94) = gc_r(0, 999);
      I32(g_gc_f, 0x60) = I32(g_gc_f, 0x90) + I32(g_gc_f, 0x94) + 8 - gc_r(-8, 24);
      for (int i = 0; i < 8; i++) g_gc_ev[i] = gc_rand() & 1 ? (u32)gc_r(-1, 3) : gc_word();
      if (gc_rand() & 1) g_gc_ev[3] = (gc_rand() & 1 ? gc_word() & 0xffff0000u : 0) | (u32)gc_r(0, 2);
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_gc_ptr + i) = gc_rand() & 1 ? (u32)gc_r(-1, 9) : gc_word();
      U16(g_gc_ptr, 0x14) = (u16)gc_r(0, 310); U16(g_gc_ptr, 0x16) = (u16)gc_r(0, 310);
      POINTER = g_gc_ptr; SND_MUTED = gc_rand() % 3 ? 0 : 1; CAPTURING = (s32)gc_word(); FOCUS_ID = (s32)gc_word();
      CAPTURE = gc_rand() & 1 ? g_gc_g : 0; LANGUAGE = gc_r(0, 3);
      s32 a0 = gc_r(-1, 9);
      u32 w1 = gc_word(), w2 = gc_word();
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00412e00: case 0x00413ac0: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))fn)(g_gc_g, g_gc_f, g_gc_f2, g_gc_parent, a0, w1, w2); break;
        case 0x004131c0: case 0x00413510: case 0x00413860: case 0x00413e70: case 0x00413fd0:
          r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))fn)(g_gc_g, g_gc_f, g_gc_f2, g_gc_parent, a0, w1); break;
        case 0x00412f10: case 0x00413310: case 0x00413660: case 0x00413930: case 0x00413cd0: case 0x00413ec0: case 0x00414020:
          r = ((u32(__thiscall *)(u8 *, u32))fn)(g_gc_g, (u32)gc_r(0, 3)); break;
        case 0x00412f30: case 0x00413330: case 0x00413680: case 0x00413950: case 0x00413cf0: case 0x00413ee0: case 0x00414040:
          ((void(__fastcall *)(u8 *))fn)(g_gc_g); break;
        case 0x00413960: case 0x00413d00: case 0x00413ef0: case 0x00414050: ((void(__thiscall *)(u8 *, s32))fn)(g_gc_g, gc_r(0, 5)); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gc_g, g_gc_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gc_state(); rv[s] = r; fo[s] = g_gc_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  SND_MUTED = (s32)keep[0]; POINTER = (u8 *)keep[1]; CAPTURING = (s32)keep[2]; FOCUS_ID = (s32)keep[3]; CAPTURE = (u8 *)keep[4]; LANGUAGE = (s32)keep[5];
  return bad;
}
const Test gumpctl_tests[] = {{"gump controls", t_gumpctl}, {0}};
#else
const Test gumpctl_tests[] = {{0}};
#endif
