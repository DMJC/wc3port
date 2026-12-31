/* The in-flight options screen: a modal loop over a list of checkboxes laid
   out from sfoptSd.DAT on a background (sfoptSs/sfoptSi shapes), with its
   own pointer (sfopt_sc). The boxes' states are kept in sfosaved.DAT (the
   defaults in sfodfalt.DAT) and copied to and from the flight globals.
   Item (0x38): +0 vtable (49c908 item, 49c920 checkbox), +4 next, +8 prev,
   +c list, +10 shape, +14 frame, +18 group (-1 none), +1c..+28 box,
   +2c kind, +30 state (byte), +34 callback. Cursor (at options+10): +0
   owner, +4 shape, +8 the shape shown, +c buttons, +11 last buttons, +14 x,
   +18 y, +1c frame, +20/+24 size, +28/+2c limits. Options: +0/+4 screen
   size, +8 background, +c box shapes, +40 the list (head, tail, count),
   +4c keyboard pick, +58 the item pressed. Ported from the assembly
   (WC3W.EXE 4375c0-438980). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)

#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define SND ((u8 *)0x004a9580)
#define KBD_MODE B(0x004b095c)     /* (only ever set to 0) */
#define DONE B(0x004b0960)
#define CURRENT GLOBAL(0x004b0958, u8 *P32)
#define KEY(sc) B(0x004b2180 + (sc))
#define SCREENS_DIR ((const char *)0x004aa508)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Shape_Blit ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define Shape_FrameSize ORIG(0x00475c7e, u32(__cdecl *)(u8 *, s32))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_WriteLong ORIG(0x00484010, void(__thiscall *)(u8 *, u32))
#define File_Exists ORIG(0x00485190, s32(__cdecl *)(const char *))
#define Input_PollDevices ORIG(0x004083f0, void(__cdecl *)(void))
#define Mouse_SetBounds ORIG(0x004709e0, void(__cdecl *)(s32, s32, s32, s32))
#define Mouse_SetPosImpl ORIG(0x00483350, void(__cdecl *)(s32, s32))
#define Music_UpdateFlightTune ORIG(0x00439520, void(__fastcall *)(u8 *))
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define ObjectList_Next ORIG(0x00486a40, s32(__thiscall *)(u8 *, u8 *P32 *))
#define Pilot_ApplySkill ORIG(0x004339d0, void(__fastcall *)(u8 *))
#define Joystick_Calibrate ORIG(0x00407f90, void(__thiscall *)(u8 *, s32))
#define Palette_ApplyToScreen ORIG(0x00488c60, void(__fastcall *)(u8 *))
#define X_ItemCtor ORIG(0x004375c0, u8 *(__thiscall *)(u8 *, s32, s32, s32, s32, u8 *, s32, s32))
#define X_ItemDtor ORIG(0x00437640, void(__fastcall *)(u8 *))
#define X_BoxCtor ORIG(0x00437650, u8 *(__thiscall *)(u8 *, s32, s32, s32, s32, u8 *, s32, s32))
#define X_ClearGroup ORIG(0x004377c0, void(__thiscall *)(u8 *, u8 *))
#define X_ListCtor ORIG(0x00437710, u8 *(__fastcall *)(u8 *))
#define X_ListAdd ORIG(0x00437720, void(__thiscall *)(u8 *, u8 *))
#define X_ListHit ORIG(0x00437760, u8 *(__thiscall *)(u8 *, s32, s32))
#define X_ListDraw ORIG(0x004377a0, void(__fastcall *)(u8 *))
#define X_ListDtor ORIG(0x004377f0, void(__fastcall *)(u8 *))
#define X_CurInit ORIG(0x00437820, u8 *(__fastcall *)(u8 *))
#define X_CurUpdate ORIG(0x00437890, void(__fastcall *)(u8 *))
#define X_CurLoad ORIG(0x00437b50, void(__fastcall *)(u8 *))
#define X_CurFree ORIG(0x00437bf0, void(__fastcall *)(u8 *))
#define X_LoadBg ORIG(0x00437e30, void(__fastcall *)(u8 *))
#define X_LoadLayout ORIG(0x00438010, void(__thiscall *)(u8 *, s32))
#define X_LoadStates ORIG(0x00438210, s32(__thiscall *)(u8 *, s32))
#define X_SaveStates ORIG(0x004382f0, void(__fastcall *)(u8 *))
#define X_ToGlobals ORIG(0x00438390, void(__fastcall *)(u8 *))
#define X_FromGlobals ORIG(0x004386e0, void(__fastcall *)(u8 *))

typedef void(__cdecl *Blit5)(u8 *, s32, s32, s32, s32);
static void vcall(u8 *e, int o) { ((void(__fastcall *)(u8 *))(*(void *P32 *P32 *)e)[o / 4])(e); }
/* the file object's fields the inline constructor clears */
static void file_init(u8 *f) { I32(f, 0x78) = 0; I32(f, 0x7c) = 0; I32(f, 0x6c) = 0; f[0x4f] = 0; f[0] = 0; f[0x74] = 0; }
/* a whole shape file read into memory */
static u8 *read_all(u8 *f, const char *path) {
  File_Open(f, path, 1, 1, 0);
  u8 *b = Mem_Alloc(I32(f, 0x64));
  File_Read(f, b, I32(f, 0x64));
  File_Close(f);
  return b;
}

/* 004375c0 */
u8 *__thiscall OptionItem_ctor(u8 *e, s32 x, s32 y, s32 w, s32 h, u8 *shape, s32 frame, s32 group) {
  *(u32 *)e = 0x0049c908;
  I32(e, 0x1c) = x;
  I32(e, 0x20) = y;
  I32(e, 0x24) = x + w;
  P(e, 0x10) = shape;
  I32(e, 0x28) = h + y;
  I32(e, 0x14) = frame;
  I32(e, 0x18) = group;
  I32(e, 4) = 0;
  I32(e, 8) = 0;
  I32(e, 0x2c) = 0;
  return e;
}
/* 00437610 */
u8 __thiscall OptionItem_HitTest(u8 *e, s32 x, s32 y) {
  return I32(e, 0x1c) <= x && I32(e, 0x24) >= x && I32(e, 0x20) <= y && I32(e, 0x28) >= y;
}
/* 00437640 */
void __fastcall OptionItem_dtor(u8 *e) { *(u32 *)e = 0x0049c908; }
/* 00437650 */
u8 *__thiscall OptionCheckbox_ctor(u8 *e, s32 x, s32 y, s32 w, s32 h, u8 *shape, s32 frame, s32 group) {
  X_ItemCtor(e, x, y, w, h, shape, frame, group);
  *(u32 *)e = 0x0049c920;
  e[0x30] = 0;
  I32(e, 0x34) = 0;
  I32(e, 0x2c) = 1;
  return e;
}
/* 004376a0 */
void __fastcall OptionCheckbox_Draw(u8 *e) {
  if (e[0x30]) Shape_Blit(SCREEN, P(e, 0x10), I32(e, 0x14), I32(e, 0x1c), I32(e, 0x20));
}
/* 004376d0 */
void __fastcall OptionCheckbox_Notify(u8 *e) {
  if (I32(e, 0x34)) ((void(__fastcall *)(u8 *))P(e, 0x34))(e);
}
/* 004376e0: a box in a group turns the others of it off */
void __fastcall OptionCheckbox_Click(u8 *e) {
  if (I32(e, 0x18) != -1) {
    X_ClearGroup(P(e, 0xc), e);
    e[0x30] = 1;
  } else e[0x30] ^= 1;
}
/* 00437700: a button (with a callback) springs back */
void __fastcall OptionCheckbox_Toggle(u8 *e) {
  if (I32(e, 0x34)) e[0x30] ^= 1;
}
/* 00437710 */
u8 *__fastcall OptionList_ctor(u8 *l) {
  I32(l, 0) = 0;
  I32(l, 4) = 0;
  I32(l, 8) = 0;
  return l;
}
/* 00437720 */
void __thiscall OptionList_Add(u8 *l, u8 *e) {
  if (!P(l, 0)) {
    P(l, 0) = e;
    I32(e, 8) = 0;
  } else P(P(l, 4), 4) = e;
  I32(e, 4) = 0;
  P(e, 8) = P(l, 4);
  P(e, 0xc) = l;
  P(l, 4) = e;
  I32(l, 8)++;
}
/* 00437760 */
u8 *__thiscall OptionList_HitTest(u8 *l, s32 x, s32 y) {
  for (u8 *e = P(l, 0); e; e = P(e, 4))
    if (((u8(__thiscall *)(u8 *, s32, s32))(*(void *P32 *P32 *)e)[0])(e, x, y)) return e;
  return 0;
}
/* 004377a0 */
void __fastcall OptionList_DrawAll(u8 *l) {
  for (u8 *e = P(l, 0); e; e = P(e, 4)) vcall(e, 4);
}
/* 004377c0 */
void __thiscall OptionList_ClearGroup(u8 *l, u8 *e) {
  s32 g = I32(e, 0x18);
  for (u8 *o = P(l, 0); o; o = P(o, 4))
    if (I32(o, 0x18) == g && e != o && o[0x30]) o[0x30] = 0;
}
/* 004377f0 */
void __fastcall OptionList_dtor(u8 *l) {
  u8 *e = P(l, 0);
  while (e) {
    u8 *n = P(e, 4);
    X_ItemDtor(e);
    op_delete(e);
    e = n;
  }
}

/* 00437820 */
u8 *__fastcall FlightOptionsCursor_Init(u8 *c) {
  X_CurLoad(c);
  P(c, 8) = P(c, 4);
  c[0xc] = 0; c[0xd] = 0; c[0xe] = 0; c[0x10] = 0; c[0x11] = 0;
  I32(c, 0x14) = GLOBAL(0x004a9b92, u16);
  I32(c, 0x18) = GLOBAL(0x004a9b94, u16);
  I32(c, 0x1c) = 0;
  I32(c, 0x20) = (s32)Shape_FrameSize(P(c, 4), 0) >> 16;
  I32(c, 0x24) = Shape_FrameSize(P(c, 4), I32(c, 0x1c)) & 0xffff;
  return c;
}
/* a key's step: 1, 2 with a shift held, 8 times that with the mouse */
static s32 step(void) {
  s32 s = KEY(0x2a) || KEY(0x36) ? 2 : 1;
  return KBD_MODE ? s : s << 3;
}
static int ctrl(void) { return KEY(0x1d) || KEY(0x55); }
/* 00437890 */
void __fastcall FlightOptionsCursor_Update(u8 *c) {
  Input_PollDevices();
  c[0x11] = c[0xc];
  c[0xc] = 0;
  if (GLOBAL(0x004a7e54, s32) && !KBD_MODE) {
    I32(c, 0x14) = GLOBAL(0x004a9b92, u16);
    I32(c, 0x18) = GLOBAL(0x004a9b94, u16);
  }
  u8 b = B(0x004a9b90);
  c[0xc] = b;
  I32(c, 0x14) += GLOBAL(0x004b24d0, s32);
  I32(c, 0x18) += GLOBAL(0x004b2330, s32);
  u8 j = B(0x004b2334);
  c[0xc] = (((u8)((s8)j >> 1) | j) & 1) | b;
  u8 *o = P(c, 0);
  if (KEY(0x48)) {
    if (KBD_MODE && ctrl()) {
      if (--I32(o, 0x4c) < 0) I32(o, 0x4c) = 0;
      /* (the step here is a local the original never sets; the keyboard
         mode is never on) */
    } else I32(c, 0x18) -= step();
  }
  if (KEY(0x50)) {
    if (KBD_MODE && ctrl()) {
      if (++I32(o, 0x4c) >= I32(o, 0x48)) I32(o, 0x4c) = I32(o, 0x48) - 1;
    } else I32(c, 0x18) += step();
  }
  if (KEY(0x4b)) I32(c, 0x14) -= step();
  if (KEY(0x4d)) I32(c, 0x14) += step();
  switch (GLOBAL(0x004a9b80, s32)) {
    case 1: case 0x12: if (!KBD_MODE) DONE = 1; break;   /* Esc, E */
    case 0x1c: c[0xc] = 1; break;                        /* Enter */
    case 0x25: if (ctrl()) c[0xd] = 0; break;
  }
  if (I32(c, 0x14) < 0) I32(c, 0x14) = 0;
  if (I32(c, 0x14) > I32(c, 0x28)) I32(c, 0x14) = I32(c, 0x28);
  if (I32(c, 0x18) < 0) I32(c, 0x18) = 0;
  if (I32(c, 0x18) > I32(c, 0x2c)) I32(c, 0x18) = I32(c, 0x2c);
  if (GLOBAL(0x004a7e54, s32) && !KBD_MODE) Mouse_SetPosImpl(I32(c, 0x14), I32(c, 0x18));
}
/* 00437b50 */
void __fastcall FlightOptionsCursor_LoadShape(u8 *c) {
  u8 f[0x88];
  char path[0x50];
  file_init(f);
  Path_Build(path, SCREENS_DIR, (const char *)0x004a3978, (const char *)0x004a2218);
  P(c, 4) = read_all(f, path);
  File_dtor(f);
}
/* 00437bf0 */
void __fastcall FlightOptionsCursor_Free(u8 *c) {
  Mem_Free(P(c, 4));
  P(c, 4) = 0;
}

/* 00437c10: with quiet set only the saved states are put in the globals */
u8 *__thiscall FlightOptions_ctor(u8 *o, u8 quiet) {
  u8 *c = o + 0x10;
  X_CurInit(c);
  X_ListCtor(o + 0x40);
  I32(o, 0) = 0x27f;
  I32(o, 8) = 0;
  I32(o, 0xc) = 0;
  I32(o, 4) = 0x1df;
  if (!quiet) X_LoadBg(o);
  P(c, 0) = o;
  I32(o, 0x4c) = 0;
  I32(o, 0x54) = 0;
  I32(o, 0x38) = I32(o, 0) - I32(o, 0x30);
  I32(o, 0x3c) = I32(o, 4) - I32(o, 0x34);
  KBD_MODE = 0;
  DONE = 0;
  CURRENT = o;
  if (quiet) {
    X_LoadLayout(o, 1);
    X_LoadStates(o, 0);
    X_ToGlobals(o);
  }
  return o;
}
/* 00437ca0 */
void __fastcall FlightOptions_Run(u8 *o) {
  s32 bx = GLOBAL(0x004a5aec, s32), by = GLOBAL(0x004a5af0, s32);
  int pending = 0;
  B(0x004a26e0) = 0;
  Mouse_SetBounds(I32(SCREEN, 4), I32(SCREEN, 8), I32(SCREEN, 0xc), I32(SCREEN, 0x10));
  X_LoadLayout(o, 0);
  while (!DONE) {
    Music_UpdateFlightTune(SND);
    Shape_Blit(SCREEN, P(o, 8), 0, 0, 0);
    X_CurUpdate(o + 0x10);
    u8 b = o[0x1c];
    if (b && o[0x21] != b && !KBD_MODE) {   /* pressed: the item under it */
      P(o, 0x58) = X_ListHit(o + 0x40, I32(o, 0x24), I32(o, 0x28));
      if (P(o, 0x58)) {
        Snd_Play(SND, (s32)0xdeaf0001, 0x8000, GLOBAL(0x004a3a84, s32), 0);
        vcall(P(o, 0x58), 0xc);
      }
    } else if (o[0x21] != b && !KBD_MODE && P(o, 0x58)) {   /* let go */
      vcall(P(o, 0x58), 0x10);
      pending = 1;
    }
    X_ListDraw(o + 0x40);
    Shape_Blit(SCREEN, P(o, 0x14), I32(o, 0x2c), I32(o, 0x24), I32(o, 0x28));
    NAT(GLOBAL(0x0049f9bc, Blit5 P32))(SCREEN, 0, 0, I32(o, 0), I32(o, 4));
    if (pending) {
      vcall(P(o, 0x58), 8);
      pending = 0;
    }
    X_ToGlobals(o);
  }
  X_ToGlobals(o);
  Mouse_SetBounds(bx, by, 0x280, 0x1e0);
}
static const char *by_language(u32 e, u32 f, u32 g) {
  if (LANGUAGE == 0) return (const char *)e;
  if (LANGUAGE == 2) return (const char *)f;
  if (LANGUAGE == 1) return (const char *)g;
  FatalError((const char *)0x004a3984);
  return 0;
}
/* 00437e30 */
void __fastcall FlightOptions_LoadBackground(u8 *o) {
  u8 f[0x88];
  char path[0x50];
  file_init(f);
  const char *n = by_language(0x004a3a24, 0x004a3a18, 0x004a3a0c);
  if (n) Path_Build(path, SCREENS_DIR, n, (const char *)0x004a2218);
  P(o, 8) = read_all(f, path);
  Shape_Blit(SCREEN, P(o, 8), 0, 0, 0);
  n = by_language(0x004a3a00, 0x004a39f4, 0x004a39e8);
  if (n) Path_Build(path, SCREENS_DIR, n, (const char *)0x004a2218);
  P(o, 0xc) = read_all(f, path);
  File_dtor(f);
}
/* 00438010: the boxes; the last four are the buttons */
void __thiscall FlightOptions_LoadLayout(u8 *o, u8 quiet) {
  u8 f[0x88];
  char path[0x50];
  file_init(f);
  const char *n = by_language(0x004a39d4, 0x004a39c8, 0x004a39bc);
  if (n) Path_Build(path, SCREENS_DIR, n, (const char *)0x004a39e0);
  File_Open(f, path, 1, 1, 0);
  s32 cnt = File_ReadLong(f);
  u8 *e;
  if (cnt > 0) {
    do {
      s32 frame = File_ReadLong(f);
      s32 group = File_ReadLong(f);
      s32 x = File_ReadLong(f);
      s32 y = File_ReadLong(f);
      e = op_new(0x38);
      if (e) {
        if (quiet) e = X_BoxCtor(e, x, y, 0, 0, P(o, 0xc), frame, group);   /* (the item added is what the constructor returns) */
        else {
          s32 h = Shape_FrameSize(P(o, 0xc), frame) & 0xffff;
          s32 w = (s32)Shape_FrameSize(P(o, 0xc), frame) >> 16;
          e = X_BoxCtor(e, x, y, w, h, P(o, 0xc), frame, group);
        }
      }
      X_ListAdd(o + 0x40, e);
    } while (--cnt);
  } else e = P(f, 0);
  File_Close(f);
  static const u32 cb[4] = {0x00438940, 0x00438920, 0x00438910, 0x00438900};
  for (int k = 0; k < 4; k++) {
    I32(e, 0x2c) = 2;
    I32(e, 0x34) = (s32)cb[k];
    if (k < 3) e = P(e, 8);
  }
  X_FromGlobals(o);
  File_dtor(f);
}
/* 00438210: the saved states, or the defaults (with box 12 on) */
u8 __thiscall FlightOptions_LoadStates(u8 *o, u8 def) {
  u8 f[0x88];
  char path[0x50];
  file_init(f);
  if (def) Path_Build(path, SCREENS_DIR, (const char *)0x004a3a3c, (const char *)0x004a39e0);
  else Path_Build(path, 0, (const char *)0x004a3a30, (const char *)0x004a39e0);
  if (!def && !File_Exists(path)) {
    File_dtor(f);
    return 0;
  }
  File_Open(f, path, 1, 1, 0);
  s32 i = 0;
  for (u8 *e = P(o, 0x40); e; e = P(e, 4), i++) {
    e[0x30] = (u8)File_ReadLong(f);
    if (i == 0xc && def) e[0x30] = 1;
  }
  File_Close(f);
  File_dtor(f);
  return 1;
}
/* 004382f0 */
void __fastcall FlightOptions_SaveStates(u8 *o) {
  u8 f[0x88];
  char path[0x50];
  file_init(f);
  Path_Build(path, 0, (const char *)0x004a3a30, (const char *)0x004a39e0);
  File_Open(f, path, 0, 1, 0);
  for (u8 *e = P(o, 0x40); e; e = P(e, 4)) File_WriteLong(f, e[0x30]);
  File_Close(f);
  File_dtor(f);
}
/* the four control schemes' input flags (boxes 5-7) */
static void scheme(u8 b, u8 g1, u8 g2) {
  static const u32 base[4] = {0x004a8008, 0x004a80a4, 0x004a3cd0, 0x004a2fa0};
  for (int k = 0; k < 4; k++) {
    B(base[k] + 8) = 0;
    B(base[k]) = 1;
    B(base[k] + 4) = b;
  }
  B(0x004a3970) = g1;
  B(0x004a3974) = g2;
}
/* the boxes 11-25 that are plain flags */
static const u32 g_fo_flags[15] = {0x0049f71c, 0x004a2700, 0x004a2e00, 0x004a4c40, 0x004a4c44, 0x004a57e4, 0,
                                   0x004a57dc, 0x004a4c48, 0x004a57e0, 0x004a3a94, 0x004a3338, 0x004a3334, 0x004a3a90, 0x004a2dfc};
static u8 *player_flag(void) { return P(GLOBAL(0x004ab3c0, u8 *P32), 0x94) + 0x658; }
/* 00438390 */
void __fastcall FlightOptions_SaveToGlobals(u8 *o) {
  u8 *e[32];
  e[0] = P(o, 0x40);
  for (int k = 1; k < 32; k++) e[k] = P(e[k - 1], 4);
  B(0x004a2df0) = e[0][0x30];
  B(0x004a2dec) = e[1][0x30];
  B(0x004a2de8) = e[2][0x30];
  e[2][0x30] |= e[4][0x30] | e[3][0x30];
  B(0x004a2de8) |= e[3][0x30];
  e[3][0x30] = 0;
  B(0x004a2de8) |= e[4][0x30];
  e[4][0x30] = 0;
  if (e[5][0x30]) scheme(0, 1, 0);
  if (e[6][0x30]) scheme(0, 0, 1);
  if (e[7][0x30]) scheme(1, 0, 0);
  if (e[8][0x30]) B(0x0049f6f8) = 1;
  if (e[9][0x30]) B(0x0049f6f8) = 0;
  B(0x004a57d8) = e[10][0x30] == 0;
  for (int k = 0; k < 15; k++) {
    if (g_fo_flags[k]) B(g_fo_flags[k]) = e[11 + k][0x30];
    else *player_flag() = e[11 + k][0x30];
  }
  for (int k = 0; k < 6; k++)
    if (e[26 + k][0x30]) B(0x004a2ca0) = (u8)k;
  /* the skill of every pilot in flight */
  u8 *P32 cur = 0;
  for (;;) {
    if (cur && P(cur, 0x10)) cur = P(cur, 0x10);
    else if (!ObjectList_Next((u8 *)0x004b2540, &cur)) break;
    if (!((s32(__fastcall *)(u8 *))(*(void *P32 *P32 *)cur)[0xc / 4])(cur)) continue;
    if (((s32(__fastcall *)(u8 *))(*(void *P32 *P32 *)cur)[0x1c / 4])(cur) != 0x28) continue;
    if (I32(cur, 0x70) != -1) continue;
    Pilot_ApplySkill(P(cur, 0x94) + 0xc);
  }
}
/* 004386e0 */
void __fastcall FlightOptions_LoadFromGlobals(u8 *o) {
  u8 *e = P(o, 0x40);
#define SET(v) do { e[0x30] = (v); e = P(e, 4); } while (0)
  SET(B(0x004a2df0));
  SET(B(0x004a2dec));
  SET(B(0x004a2de8));
  SET(0);
  SET(0);
  SET(B(0x004a3970));
  SET(B(0x004a3974));
  e[0x30] = !B(0x004a3970) && !B(0x004a3974);
  u8 m = B(0x0049f6f8);
  e = P(e, 4);
  SET(m ? 1 : 0);
  SET(m ? 0 : 1);
  SET(B(0x004a57d8) == 0);
  for (int k = 0; k < 15; k++) SET(g_fo_flags[k] ? B(g_fo_flags[k]) : *player_flag());
  for (int k = 0; k < 6; k++) {
    e[0x30] = 0;
    if (B(0x004a2ca0) == k) e[0x30] = 1;
    if (k < 5) e = P(e, 4);
  }
#undef SET
}
/* 004388c0 */
void __fastcall FlightOptions_dtor(u8 *o) {
  Mem_Free(P(o, 8));
  P(o, 8) = 0;
  Mem_Free(P(o, 0xc));
  P(o, 0xc) = 0;
  X_ListDtor(o + 0x40);
  X_CurFree(o + 0x10);
}
/* 00438900: the buttons */
void __fastcall FlightOptions_OnSave(u8 *e) { X_SaveStates(CURRENT); }
/* 00438910 */
void __fastcall FlightOptions_OnDefaults(u8 *e) { X_LoadStates(CURRENT, 1); }
/* 00438920 */
void __fastcall FlightOptions_OnDone(u8 *e) {
  if (!KBD_MODE) DONE = 1;
}
/* 00438940 */
void __fastcall FlightOptions_OnCalibrate(u8 *e) {
  Joystick_Calibrate((u8 *)0x004a957c, -1);
  Mouse_SetBounds(I32(SCREEN, 4), I32(SCREEN, 8), I32(SCREEN, 0xc), I32(SCREEN, 0x10));
  Input_PollDevices();
  Palette_ApplyToScreen((u8 *)0x004b3648);
}

const Hook flightopt_hooks[] = {
  {0x004375c0, (void *)OptionItem_ctor, "OptionItem_ctor"},
  {0x00437610, (void *)OptionItem_HitTest, "OptionItem_HitTest"},
  {0x00437640, (void *)OptionItem_dtor, "OptionItem_dtor"},
  {0x00437650, (void *)OptionCheckbox_ctor, "OptionCheckbox_ctor"},
  {0x004376a0, (void *)OptionCheckbox_Draw, "OptionCheckbox_Draw"},
  {0x004376d0, (void *)OptionCheckbox_Notify, "OptionCheckbox_Notify"},
  {0x004376e0, (void *)OptionCheckbox_Click, "OptionCheckbox_Click"},
  {0x00437700, (void *)OptionCheckbox_Toggle, "OptionCheckbox_Toggle"},
  {0x00437710, (void *)OptionList_ctor, "OptionList_ctor"},
  {0x00437720, (void *)OptionList_Add, "OptionList_Add"},
  {0x00437760, (void *)OptionList_HitTest, "OptionList_HitTest"},
  {0x004377a0, (void *)OptionList_DrawAll, "OptionList_DrawAll"},
  {0x004377c0, (void *)OptionList_ClearGroup, "OptionList_ClearGroup"},
  {0x004377f0, (void *)OptionList_dtor, "OptionList_dtor"},
  {0x00437820, (void *)FlightOptionsCursor_Init, "FlightOptionsCursor_Init"},
  {0x00437890, (void *)FlightOptionsCursor_Update, "FlightOptionsCursor_Update"},
  {0x00437b50, (void *)FlightOptionsCursor_LoadShape, "FlightOptionsCursor_LoadShape"},
  {0x00437bf0, (void *)FlightOptionsCursor_Free, "FlightOptionsCursor_Free"},
  {0x00437c10, (void *)FlightOptions_ctor, "FlightOptions_ctor"},
  {0x00437ca0, (void *)FlightOptions_Run, "FlightOptions_Run"},
  {0x00437e30, (void *)FlightOptions_LoadBackground, "FlightOptions_LoadBackground"},
  {0x00438010, (void *)FlightOptions_LoadLayout, "FlightOptions_LoadLayout"},
  {0x00438210, (void *)FlightOptions_LoadStates, "FlightOptions_LoadStates"},
  {0x004382f0, (void *)FlightOptions_SaveStates, "FlightOptions_SaveStates"},
  {0x00438390, (void *)FlightOptions_SaveToGlobals, "FlightOptions_SaveToGlobals"},
  {0x004386e0, (void *)FlightOptions_LoadFromGlobals, "FlightOptions_LoadFromGlobals"},
  {0x004388c0, (void *)FlightOptions_dtor, "FlightOptions_dtor"},
  {0x00438900, (void *)FlightOptions_OnSave, "FlightOptions_OnSave"},
  {0x00438910, (void *)FlightOptions_OnDefaults, "FlightOptions_OnDefaults"},
  {0x00438920, (void *)FlightOptions_OnDone, "FlightOptions_OnDone"},
  {0x00438940, (void *)FlightOptions_OnCalibrate, "FlightOptions_OnCalibrate"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
enum { FO_POOL = 44, FO_OBJS = 4 };
static u32 g_fo_seed, g_fo_fold, g_fo_vt[8], g_fo_ovt[8], g_fo_left, g_fo_loops, g_fo_next;
static u8 g_fo_o[0x60], g_fo_items[FO_POOL][0x38], g_fo_objs[FO_OBJS][0xa0], g_fo_pil[FO_OBJS][0x20];
static u8 g_fo_screen[0x20], g_fo_player[0x98], g_fo_pdata[0x700], g_fo_mem[4][0x10];
static int g_fo_na, g_fo_ni;
static u32 fo_rand(void) { g_fo_seed = g_fo_seed * 1103515245u + 12345u; return g_fo_seed >> 8; }
static s32 fo_r(s32 lo, s32 hi) { return lo + (s32)(fo_rand() % (u32)(hi - lo + 1)); }
static u32 fo_word(void) { return ((fo_rand() << 8) ^ fo_rand()) | 0x10000000u; }
static u32 fo_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void fo_mix(u32 v) { g_fo_fold = g_fo_fold * 31 + v; }
static s32 fo_fold_n(u32 ecx, const u32 *a, int n) { u32 v = fo_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + fo_canon(a[i]); fo_mix(v); return (s32)fo_word(); }
static s32 fo_f0(u32 ecx, const u32 *a) { return fo_fold_n(ecx, a, 0); }
static s32 fo_f1(u32 ecx, const u32 *a) { return fo_fold_n(ecx, a, 1); }
static s32 fo_f2(u32 ecx, const u32 *a) { return fo_fold_n(ecx, a, 2); }
static s32 fo_f4(u32 ecx, const u32 *a) { return fo_fold_n(ecx, a, 4); }
static s32 fo_f5(u32 ecx, const u32 *a) { return fo_fold_n(ecx, a, 5); }
static s32 fo_f7(u32 ecx, const u32 *a) { fo_fold_n(ecx, a, 7); return fo_rand() % 4 ? (s32)ecx : (s32)g_fo_items[fo_r(3, FO_POOL - 1)]; }
static s32 fo_bool(u32 ecx, const u32 *a) { fo_fold_n(ecx, a, 2); return fo_rand() % 3 ? 0 : 1; }
static s32 fo_bool0(u32 ecx, const u32 *a) { fo_fold_n(ecx, a, 0); return fo_rand() % 4 ? 1 : 0; }
static s32 fo_type(u32 ecx, const u32 *a) { fo_fold_n(ecx, a, 0); return fo_rand() % 3 ? 0x28 : fo_r(0, 0x40); }
static s32 fo_size(u32 ecx, const u32 *a) { fo_fold_n(ecx, a, 2); return (s32)(fo_rand() ^ (fo_rand() << 16)); }
static s32 fo_path(u32 ecx, const u32 *a) { fo_mix(fo_canon(ecx) * 3 + a[0] * 5 + a[1] * 7 + a[2]); ((char *)ecx)[0] = 'p'; ((char *)ecx)[1] = 0; return 0; }
static s32 fo_open(u32 ecx, const u32 *a) {
  fo_fold_n(ecx, a, 4);
  I32(ecx, 0x64) = fo_r(0, 0x4000);
  P(ecx, 0) = g_fo_items[fo_r(3, FO_POOL - 1)];
  return 1;
}
static s32 fo_exists(u32 ecx, const u32 *a) { fo_mix(fo_canon(a[0])); return fo_rand() % 3 ? 1 : 0; }
static s32 fo_long(u32 ecx, const u32 *a) { fo_mix(fo_canon(ecx) + 11); return g_fo_ni++ == 0 && g_fo_left ? (s32)g_fo_left : fo_r(-3, 300); }
static s32 fo_alloc(u32 ecx, const u32 *a) { fo_mix(a[0]); return (s32)g_fo_mem[g_fo_na++ & 3]; }
static s32 fo_new(u32 ecx, const u32 *a) {
  fo_mix(a[0] + 0x100);
  if (g_fo_left > 1 && fo_rand() % 8 == 0) { g_fo_left--; return 0; }
  if (g_fo_left) g_fo_left--;
  return (s32)g_fo_items[fo_r(32, FO_POOL - 1)];
}
static s32 fo_hit(u32 ecx, const u32 *a) { fo_fold_n(ecx, a, 2); return fo_rand() % 3 ? (s32)g_fo_items[fo_r(0, FO_POOL - 1)] : 0; }
static s32 fo_update(u32 ecx, const u32 *a) {
  u8 *c = (u8 *)ecx;
  fo_mix(fo_canon(ecx) + 13);
  c[0x11] = c[0xc];
  c[0xc] = fo_rand() % 3 ? 0 : (u8)fo_r(1, 3);
  I32(c, 0x14) = fo_r(0, 640); I32(c, 0x18) = fo_r(0, 480);
  return 0;
}
static s32 fo_toglobals(u32 ecx, const u32 *a) { fo_mix(fo_canon(ecx) + 17); if (++g_fo_loops >= 3 || fo_rand() % 3 == 0) DONE = 1; return 0; }
static s32 fo_objnext(u32 ecx, const u32 *a) {
  fo_mix(ecx + 19 + fo_canon(a[0]));
  if (g_fo_next >= FO_OBJS) return 0;
  *(u8 *P32 *)a[0] = g_fo_objs[g_fo_next++];
  return 1;
}
static const u32 g_fo_b[] = {0x004b095c, 0x004b0960, 0x004a26e0, 0x004a2df0, 0x004a2dec, 0x004a2de8, 0x004a8008, 0x004a800c, 0x004a8010, 0x004a80a4,
                             0x004a80a8, 0x004a80ac, 0x004a3cd0, 0x004a3cd4, 0x004a3cd8, 0x004a2fa0, 0x004a2fa4, 0x004a2fa8, 0x004a3970, 0x004a3974,
                             0x0049f6f8, 0x004a57d8, 0x0049f71c, 0x004a2700, 0x004a2e00, 0x004a4c40, 0x004a4c44, 0x004a57e4, 0x004a57dc, 0x004a4c48,
                             0x004a57e0, 0x004a3a94, 0x004a3338, 0x004a3334, 0x004a3a90, 0x004a2dfc, 0x004a2ca0, 0x004b2334,
                             0x004b21c8, 0x004b21d0, 0x004b21cb, 0x004b21cd, 0x004b21aa, 0x004b21b6, 0x004b219d, 0x004b21d5};
static const u32 g_fo_w[] = {0x004b0958, 0x004a9720, 0x004a5aec, 0x004a5af0, 0x004a7e54, 0x004b24d0, 0x004b2330, 0x004a9b80, 0x004a3a84,
                             0x0049f9bc, 0x004ab3c0, 0x0049f97c, 0x004a9b90, 0x004a9b94};
enum { FO_NB = sizeof g_fo_b / 4, FO_NW = sizeof g_fo_w / 4 };
static u32 fo_state(void) {
  u32 h = (u32)g_fo_na;
  for (int i = 0; i < FO_NB; i++) h = h * 31 + B(g_fo_b[i]);
  for (int i = 0; i < FO_NW; i++) h = h * 31 + *(u32 *)g_fo_w[i];
  for (int i = 0; i < 0x60; i += 4) h = h * 31 + *(u32 *)(g_fo_o + i);
  for (int k = 0; k < FO_POOL; k++) for (int i = 0; i < 0x38; i += 4) h = h * 31 + *(u32 *)(g_fo_items[k] + i);
  for (int i = 0; i < 0x700; i += 4) h = h * 31 + *(u32 *)(g_fo_pdata + i);
  return h;
}
/* a fastcall with the stack below cleared (the keyboard mode's Ctrl step is
   a local the original never sets: 0 then, as in the port) */
static u32 fo_call_cleared(void *fn, u8 *arg) {
  u32 r;
  __asm__ volatile("leal -4(%%esp), %%edx\n\tleal -0x1000(%%esp), %%ecx\n1:\n\tmovl $0, (%%edx)\n\tsubl $4, %%edx\n\tcmpl %%ecx, %%edx\n\tjae 1b\n\t"
                   "movl %%esi, %%ecx\n\tcalll *%%ebx" : "=a"(r) : "b"(fn), "S"(arg) : "ecx", "edx", "memory", "cc");
  return r;
}
static int t_flightopt(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 1, 0, 1, 0, 0, fo_f1}, {0x00491080, 1, 0, 1, 0, 0, fo_new}, {0x00490810, 1, 0, 1, 0, 0, fo_f1},
    {0x00480b0b, 1, 0, 1, 0, 0, fo_alloc}, {0x00480c92, 1, 0, 1, 0, 0, fo_f1}, {0x00471714, 5, 0, 1, 0, 0, fo_f5},
    {0x00475c7e, 2, 0, 1, 0, 0, fo_size}, {0x00489980, 3, 1, 0, 0, 0, fo_path}, {0x00483a00, 4, 1, 0, 0, 0, fo_open},
    {0x00483c50, 2, 1, 0, 0, 0, fo_f2}, {0x00483b10, 0, 1, 0, 0, 0, fo_f0}, {0x00484090, 0, 1, 0, 0, 0, fo_f0},
    {0x00483e70, 0, 1, 0, 0, 0, fo_long}, {0x00484010, 1, 1, 0, 0, 0, fo_f1}, {0x00485190, 1, 0, 1, 0, 0, fo_exists},
    {0x004083f0, 0, 0, 1, 0, 0, fo_f0}, {0x004709e0, 4, 0, 1, 0, 0, fo_f4}, {0x00483350, 2, 0, 1, 0, 0, fo_f2},
    {0x00439520, 0, 1, 0, 0, 0, fo_f0}, {0x00438f60, 4, 1, 0, 0, 0, fo_f4}, {0x00486a40, 1, 1, 0, 0, 0, fo_objnext},
    {0x004339d0, 0, 1, 0, 0, 0, fo_f0}, {0x00407f90, 1, 1, 0, 0, 0, fo_f1}, {0x00488c60, 0, 1, 0, 0, 0, fo_f0},
    {0x004375c0, 7, 1, 0, 0, 0, fo_f7}, {0x00437640, 0, 1, 0, 0, 0, fo_f0}, {0x00437650, 7, 1, 0, 0, 0, fo_f7},
    {0x004377c0, 1, 1, 0, 0, 0, fo_f1}, {0x00437710, 0, 1, 0, 0, 0, fo_f0}, {0x00437720, 1, 1, 0, 0, 0, fo_f1},
    {0x00437760, 2, 1, 0, 0, 0, fo_hit}, {0x004377a0, 0, 1, 0, 0, 0, fo_f0}, {0x004377f0, 0, 1, 0, 0, 0, fo_f0},
    {0x00437820, 0, 1, 0, 0, 0, fo_f0}, {0x00437890, 0, 1, 0, 0, 0, fo_update}, {0x00437b50, 0, 1, 0, 0, 0, fo_f0},
    {0x00437bf0, 0, 1, 0, 0, 0, fo_f0}, {0x00437e30, 0, 1, 0, 0, 0, fo_f0}, {0x00438010, 1, 1, 0, 0, 0, fo_f1},
    {0x00438210, 1, 1, 0, 0, 0, fo_f1}, {0x004382f0, 0, 1, 0, 0, 0, fo_f0}, {0x00438390, 0, 1, 0, 0, 0, fo_toglobals},
    {0x004386e0, 0, 1, 0, 0, 0, fo_f0},
    /* thunks: the item's methods, the callback, the screen update, the objects' methods */
    {0, 2, 1, 0, 0, 0, fo_bool}, {0, 0, 1, 0, 0, 0, fo_f0}, {0, 0, 1, 0, 0, 0, fo_f0}, {0, 0, 1, 0, 0, 0, fo_f0},
    {0, 0, 1, 0, 0, 0, fo_f0}, {0, 0, 1, 0, 0, 0, fo_f0}, {0, 5, 0, 1, 0, 0, fo_f5}, {0, 0, 1, 0, 0, 0, fo_bool0},
    {0, 0, 1, 0, 0, 0, fo_type},
  };
  enum { ND = sizeof defs / sizeof defs[0], T0 = ND - 9, NH = sizeof flightopt_hooks / sizeof flightopt_hooks[0] - 1 };
  static TraceDef wd[ND];
  for (int k = 0; k < 5; k++) g_fo_vt[k] = (u32)g_trace_thunks[T0 + k];
  g_fo_ovt[0xc / 4] = (u32)g_trace_thunks[T0 + 7];
  g_fo_ovt[0x1c / 4] = (u32)g_trace_thunks[T0 + 8];
  u8 keepb[FO_NB];
  u32 keepw[FO_NW];
  for (int i = 0; i < FO_NB; i++) keepb[i] = B(g_fo_b[i]);
  for (int i = 0; i < FO_NW; i++) keepw[i] = *(u32 *)g_fo_w[i];
  int bad = 0;
  for (int it = 0; it < 9300; it++) {
    const Hook *hk = &flightopt_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_fo_seed = seed; g_fo_fold = 0; g_fo_na = 0; g_fo_ni = 0; g_fo_loops = 0; g_fo_next = 0;
      s32 n = fo_r(32, 36);
      for (int k = 0; k < FO_POOL; k++) {
        u8 *e = g_fo_items[k];
        for (int i = 0; i < 0x38; i += 4) *(u32 *)(e + i) = fo_rand() & 1 ? (u32)fo_r(-1, 600) : fo_word();
        *(u32 *P32 *)e = g_fo_vt;
        P(e, 4) = k + 1 < n ? g_fo_items[k + 1] : 0;
        P(e, 8) = k ? g_fo_items[k - 1] : 0;
        P(e, 0xc) = g_fo_o + 0x40;
        I32(e, 0x18) = fo_rand() % 8 ? fo_r(-1, 3) : fo_r(-3, -2);
        e[0x30] = fo_rand() & 1 ? (u8)fo_r(0, 1) : (u8)fo_rand();
        I32(e, 0x34) = fo_rand() & 1 ? 0 : (s32)g_trace_thunks[T0 + 5];
      }
      for (int i = 0; i < 0x60; i += 4) *(u32 *)(g_fo_o + i) = fo_rand() & 1 ? (u32)fo_r(-2, 700) : fo_word();
      P(g_fo_o, 0x10) = g_fo_o;
      int walks = x == 0x00437720 || x == 0x00437760 || x == 0x004377a0 || x == 0x004377c0 || x == 0x004377f0 || x == 0x00438210 || x == 0x004382f0;
      P(g_fo_o, 0x40) = fo_rand() % 6 || !walks ? g_fo_items[0] : 0;   /* (the globals' copies take 32 boxes) */
      P(g_fo_o, 0x44) = g_fo_items[n - 1];
      I32(g_fo_o, 0x48) = fo_rand() % 6 ? n : fo_r(0, 40);
      I32(g_fo_o, 0x4c) = fo_r(-1, 40);
      P(g_fo_o, 0x58) = fo_rand() % 3 ? g_fo_items[fo_r(0, FO_POOL - 1)] : 0;
      for (int k = 0; k < FO_OBJS; k++) {
        u8 *ob = g_fo_objs[k];
        for (int i = 0; i < 0xa0; i += 4) *(u32 *)(ob + i) = fo_word();
        *(u32 *P32 *)ob = g_fo_ovt;
        P(ob, 0x10) = k + 1 < FO_OBJS && fo_rand() & 1 ? g_fo_objs[k + 1] : 0;
        I32(ob, 0x70) = fo_rand() & 1 ? -1 : fo_r(0, 5);
        P(ob, 0x94) = g_fo_pil[k];
      }
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_fo_screen + i) = (u32)fo_r(0, 640);
      for (int i = 0; i < 0x700; i += 4) *(u32 *)(g_fo_pdata + i) = fo_word();
      P(g_fo_player, 0x94) = g_fo_pdata;
      for (int i = 0; i < FO_NB; i++) B(g_fo_b[i]) = fo_rand() & 1 ? 0 : (u8)(fo_rand() & 1 ? 1 : fo_rand());
      for (int i = 0; i < FO_NW; i++) *(u32 *)g_fo_w[i] = fo_rand() & 1 ? (u32)fo_r(-9, 0x40) : fo_word();
      LANGUAGE = fo_rand() % 10 ? fo_r(0, 2) : 3;
      GLOBAL(0x004a9b80, s32) = fo_rand() & 1 ? fo_r(0, 0x30) : fo_r(0, 0x40) * 3;
      GLOBAL(0x0049f9bc, u32) = (u32)g_trace_thunks[T0 + 6];
      GLOBAL(0x004ab3c0, u8 *P32) = g_fo_player;
      SCREEN = g_fo_screen;
      if (KBD_MODE && x != 0x00437890) { KEY(0x1d) = KEY(0x55) = 0; }   /* (that step is an unset local: cleared below) */
      if (fo_rand() & 1) DONE = 0;
      g_fo_left = x == 0x00438010 ? (u32)(fo_rand() % 5 ? fo_r(4, 9) : 0) : 0;
      u8 *it8 = g_fo_items[fo_r(0, FO_POOL - 1)];
      s32 a1 = fo_r(-5, 640), a2 = fo_r(-5, 480);
      if (x == 0x00437610 && fo_rand() % 4) {   /* on the box's edges */
        a1 = (fo_rand() & 1 ? I32(it8, 0x1c) : I32(it8, 0x24)) + fo_r(-1, 1);
        a2 = (fo_rand() & 1 ? I32(it8, 0x20) : I32(it8, 0x28)) + fo_r(-1, 1);
      }
      if (x == 0x00437890 && fo_rand() & 1) { I32(g_fo_o, 0x4c) = I32(g_fo_o, 0x48) - fo_r(0, 2); }
      u8 *shape = (u8 *)fo_word();
      s32 a5 = fo_r(0, 9), a6 = fo_r(-1, 3), a7 = fo_r(0, 40), a8 = fo_r(0, 40);
      u32 bsel = fo_rand() & 1;
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x004375c0: case 0x00437650:
          r = ((u32(__thiscall *)(u8 *, s32, s32, s32, s32, u8 *, s32, s32))fn)(it8, a1, a2, a7, a8, shape, a5, a6); break;
        case 0x00437610: r = ((u8(__thiscall *)(u8 *, s32, s32))fn)(it8, a1, a2); break;
        case 0x00437640: case 0x004376a0: case 0x004376d0: case 0x004376e0: case 0x00437700:
          ((void(__fastcall *)(u8 *))fn)(it8); break;
        case 0x00437710: case 0x004377a0: case 0x004377f0: r = ((u32(__fastcall *)(u8 *))fn)(g_fo_o + 0x40); if (x != 0x00437710) r = 0; break;
        case 0x00437720: case 0x004377c0: ((void(__thiscall *)(u8 *, u8 *))fn)(g_fo_o + 0x40, it8); break;
        case 0x00437760: r = ((u32(__thiscall *)(u8 *, s32, s32))fn)(g_fo_o + 0x40, a1, a2); break;
        case 0x00437820: r = ((u32(__fastcall *)(u8 *))fn)(g_fo_o + 0x10); break;
        case 0x00437890: fo_call_cleared(fn, g_fo_o + 0x10); break;
        case 0x00437b50: case 0x00437bf0: ((void(__fastcall *)(u8 *))fn)(g_fo_o + 0x10); break;
        case 0x00437c10: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_fo_o, bsel); break;
        case 0x00438010: ((void(__thiscall *)(u8 *, u32))fn)(g_fo_o, bsel); break;
        case 0x00438210: r = ((u8(__thiscall *)(u8 *, u32))fn)(g_fo_o, bsel); break;
        default: ((void(__fastcall *)(u8 *))fn)(g_fo_o); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = fo_state(); rv[s] = r; fo[s] = g_fo_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = FO_NW - 1; i >= 0; i--) *(u32 *)g_fo_w[i] = keepw[i];
  for (int i = 0; i < FO_NB; i++) B(g_fo_b[i]) = keepb[i];
  return bad;
}
const Test flightopt_tests[] = {{"flight options", t_flightopt}, {0}};
#else
const Test flightopt_tests[] = {{0}};
#endif
