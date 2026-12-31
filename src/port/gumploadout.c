/* The loadout screen. The controller (GumpT1FB, vtable 49d2c0, on the
   game gump) holds the ship shown (4b1870) and its hardpoint picked
   (4b1874), and its messages 0..8 step the ship, the hardpoint and the
   weapon, add, remove and clear. The ship view (LoadoutShipGump, vtable
   49d308, on the animation gump) draws the ship, the stores on each
   hardpoint and the picked one, with the ship's name and lines; the
   hardpoint view (LoadoutHardpointGump, vtable 49d358) the weapon on the
   picked hardpoint. Ships: [0] usable, [4] hardpoints, [8] their table
   (0x20 each: [0] weapon mask, [4] most, [8] weapon or -1, [c] count,
   [10]/[14] place, [1c] kind, 2 hidden), [c] its number, [14] lines,
   [18] name. Ported from the assembly (WC3W.EXE 460e30-46230a). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

#define SRC_LO ((const char *)0x004a51b8)
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define SHIP GLOBAL(0x004b1870, s32)
#define HP GLOBAL(0x004b1874, s32)
#define N_SHIPS GLOBAL(0x004a9ae0, s32)
#define N_ARMS GLOBAL(0x004a9adc, s32)
#define SHIP_DIRTY GLOBAL(0x004a5184, s32)
#define HP_DIRTY GLOBAL(0x004a5188, s32)
#define CHATTER GLOBAL(0x004ab8fc, s32)
#define WHITE ((u8 *)0x004aa650)
#define FMT_S ((const char *)0x004a05a4)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define Font_Height ORIG(0x00475218, s32(__cdecl *)(u8 *))
#define Shape_Blit ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Pak_SelectEntry ORIG(0x004846c0, s32(__thiscall *)(u8 *, s32))
#define Pak_ReadEntry ORIG(0x004844f0, s32(__thiscall *)(u8 *, s32, void *))
#define GameShips_Get ORIG(0x00407d20, u8 *(__cdecl *)(s32))
#define Armory_GetEntry ORIG(0x00407d50, u8 *(__cdecl *)(s32))
#define Hardpoint_AddCount ORIG(0x004609a0, void(__thiscall *)(u8 *, s32))
#define Hardpoint_RemoveCount ORIG(0x004609d0, void(__thiscall *)(u8 *, s32))
#define Hardpoint_Clear ORIG(0x004609f0, void(__fastcall *)(u8 *))
#define LoadoutShip_GetSubLine ORIG(0x00460c30, char *(__thiscall *)(u8 *, s32))
#define ArmoryItem_GetSubLine ORIG(0x00460e10, char *(__thiscall *)(u8 *, s32))
#define Gump_ScreenLeft ORIG(0x004812a0, s32(__fastcall *)(u8 *))
#define Gump_ScreenTop ORIG(0x004812c0, s32(__fastcall *)(u8 *))
#define GumpEvent_IsButton1Down ORIG(0x004826a0, s32(__fastcall *)(u32 *))
#define Gump_ContainsPoint ORIG(0x004813c0, s32(__thiscall *)(u8 *, u32 *))
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define GameGump_ctor ORIG(0x00401000, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define GameGump_dtor ORIG(0x00401120, void(__fastcall *)(u8 *))
#define X_AnimCtor2 ORIG(0x004026d0, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define X_AnimDtor ORIG(0x00402720, void(__fastcall *)(u8 *))
#define X_T1FBDtor ORIG(0x00460f40, void(__fastcall *)(u8 *))
#define X_ShipDtor ORIG(0x004617b0, void(__fastcall *)(u8 *))
#define X_HpDtor ORIG(0x00461e50, void(__fastcall *)(u8 *))

static void sound(u32 id) { if (!SND_MUTED) Snd_Play(SND, (s32)id, 0x8000, SND_VOLUME, 0); }
static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }
static u8 *hp_of(u8 *ship, s32 i) { return P(ship, 8) + i * 0x20; }
/* an empty hardpoint left behind forgets its weapon */
static void leave(u8 *hp) { if (!I32(hp, 0xc)) I32(hp, 8) = -1; }

/* 00460e30 */
u8 *__thiscall GumpT1FB_ctor(u8 *g, u8 *parent, s32 id, u32 mask) {
  GameGump_ctor(g, parent, id, mask);
  *(u32 *)g = 0x0049d2c0;
  s32 i = 0;
  for (s32 n = N_SHIPS; i < n && !*(s32 *)GameShips_Get(i); i++) {}
  if (i == N_SHIPS) FatalError((const char *)0x004a518c, SRC_LO, 0x1f8);
  else SHIP = i;
  u8 *ship = GameShips_Get(SHIP);
  s32 cnt = I32(ship, 4), j = 0;
  if (cnt > 0)
    for (u8 *p = P(ship, 8) + 0x1c; *(s32 *)p > 1 && ++j < cnt; p += 0x20) {}
  if (j == cnt) FatalError((const char *)0x004a4d30, SHIP, SRC_LO, 0x20a);
  else HP = j;
  leave(hp_of(ship, HP));
  I32(g, 0x40) = 0;
  return g;
}
/* 00460f40 */
void __fastcall GumpT1FB_dtor(u8 *g) {
  *(u32 *)g = 0x0049d2c0;
  GLOBAL(0x004ab898, s32) = SHIP;
  GLOBAL(0x004ab8a0, s32) = SHIP;
  GameGump_dtor(g);
}
/* 00460f20 */
u8 *__thiscall GumpT1FB_Destroy(u8 *g, u32 flags) {
  X_T1FBDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* the ship picked: the hardpoint kept if it is shown, else the last one
   shown */
static void ship_picked(u8 *hp, s32 s) {
  if (SHIP != s) leave(hp);
  SHIP = s;
  u8 *ship = GameShips_Get(s);
  s32 last = I32(ship, 4) - 1;
  if (HP > last || I32(P(ship, 8), HP * 0x20 + 0x1c) > 1) {
    HP = last;
    s32 off = last * 0x20;
    if (I32(P(ship, 8), off + 0x1c) > 1) {
      while (off >= 0) {
        off -= 0x20;
        HP--;
        if (I32(P(ship, 8), off + 0x1c) <= 1) break;
      }
    }
  }
  HP_DIRTY = 1;
  SHIP_DIRTY = 1;
  sound(0xeaea0014);
}
/* the hardpoint picked (sometimes a remark on a weapon 7) */
static void hp_picked(u8 *ship, u8 *hp, s32 i) {
  if (HP != i) leave(hp);
  HP = i;
  if (CHATTER == 1 && I32(P(ship, 8), i * 0x20 + 8) == 7 && !SND_MUTED && crt_rand() % 10 < 2)
    Snd_Play(SND, (s32)0xeaea0013, 0x8000, SND_VOLUME, 0);
  HP_DIRTY = 1;
  SHIP_DIRTY = 1;
}
/* the weapon picked (sometimes its name said) */
static void arm_picked(u8 *hp, s32 w) {
  I32(hp, 8) = w;
  if (CHATTER == 1 && !SND_MUTED && crt_rand() % 10 < 1) Snd_Play(SND, I32(hp, 8) - 0x1515fff4, 0x8000, SND_VOLUME, 0);
  HP_DIRTY = 1;
  SHIP_DIRTY = 1;
}
static int fits(u8 *hp, s32 w) { return (*(u32 *)hp & *(u32 *)Armory_GetEntry(w)) && I32(Armory_GetEntry(w), 4) != 0; }
/* 1 when the hardpoint takes no change (a buzz, unless the sound is off,
   when the change goes ahead) */
static int refuse(int no) {
  if (!no || SND_MUTED) return 0;
  Snd_Play(SND, (s32)0xeaea001b, 0x8000, SND_VOLUME, 0);
  return 1;
}
/* 00460f60 */
void __thiscall GumpT1FB_OnMessage(u8 *g, u32 *ev) {
  u8 *ship = GameShips_Get(SHIP);
  u8 *hp = hp_of(ship, HP);
  if (ev[3] != 0xffffffffu || ev[1] > 8) return;
  s32 s, i, w;
  switch (ev[1]) {
    case 0:   /* next usable ship */
      s = SHIP;
      do s = N_SHIPS - s == 1 ? 0 : s + 1;
      while (!*(s32 *)GameShips_Get(s) && SHIP != s);
      ship_picked(hp, s);
      break;
    case 1:   /* previous */
      s = SHIP;
      do { if (!s) s = N_SHIPS; s--; }
      while (!*(s32 *)GameShips_Get(s) && SHIP != s);
      ship_picked(hp, s);
      break;
    case 2:   /* next shown hardpoint */
      i = HP;
      do i = I32(ship, 4) - i == 1 ? 0 : i + 1;
      while (I32(P(ship, 8), i * 0x20 + 0x1c) > 1 && HP != i);
      hp_picked(ship, hp, i);
      break;
    case 3:   /* previous */
      i = HP;
      do { if (!i) i = I32(ship, 4); i--; }
      while (I32(P(ship, 8), i * 0x20 + 0x1c) > 1 && HP != i);
      hp_picked(ship, hp, i);
      break;
    case 4:   /* next weapon that fits */
      if (refuse(I32(hp, 0x1c) == 1)) return;
      w = I32(hp, 8);
      for (;;) {
        if (N_ARMS - w == 1) {
          if (I32(hp, 8) == -1) break;
          w = 0;
        } else w++;
        if (fits(hp, w) || I32(hp, 8) == w) break;
      }
      arm_picked(hp, w);
      break;
    case 5:   /* previous */
      if (refuse(I32(hp, 0x1c) == 1)) return;
      w = I32(hp, 8);
      if (w == -1) w = N_ARMS;
      for (;;) {
        if (!w) {
          if (I32(hp, 8) == -1) break;
          w = N_ARMS;
        }
        w--;
        if (fits(hp, w) || I32(hp, 8) == w) break;
      }
      arm_picked(hp, w);
      break;
    case 6:   /* one more */
      if (refuse(I32(hp, 0x1c) == 1) || refuse(I32(hp, 8) == -1) || refuse(I32(hp, 4) == I32(hp, 0xc))) return;
      Hardpoint_AddCount(hp, 1);
      HP_DIRTY = 1;
      SHIP_DIRTY = 1;
      break;
    case 7:   /* one fewer */
      if (refuse(I32(hp, 0x1c) == 1) || refuse(I32(hp, 0xc) <= 0)) return;
      Hardpoint_RemoveCount(hp, 1);
      HP_DIRTY = 1;
      SHIP_DIRTY = 1;
      break;
    case 8:
      Hardpoint_Clear(hp);
      HP_DIRTY = 1;
      break;
  }
}
/* 004615c0 */
void __thiscall GumpT1FB_OnBroadcast(u8 *g, u32 *ev) { ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x24))(g, ev); }

/* the CORD box and a shape from the pak */
static void read_cord(u8 *g, u8 *f, int o, s32 l1, s32 l2) {
  if (!FindForm(f, 0x4e524353, 0)) { File_Close(f); FatalError((const char *)0x004a1c30, SRC_LO, l1); }
  if (FindChunk(f, 0x44524f43, 0)) {
    for (int k = 0; k < 4; k++) I32(g, o + 4 * k) = File_ReadLong(f);
    iff_skip(f);
  } else { File_Close(f); FatalError((const char *)0x0049f33c, SRC_LO, l2); }
  IffFile_ExitForm(f);
}
static u8 *read_shape(u8 *pak, s32 n) {
  Pak_SelectEntry(pak, n);
  u8 *b = Mem_Alloc(I32(pak, 0x9c));
  Pak_ReadEntry(pak, n, b);
  return b;
}
/* 004615d0 */
u8 *__thiscall LoadoutShipGump_ctor(u8 *g, u8 *f, u8 *pak, u8 *parent, s32 id, u32 mask) {
  X_AnimCtor2(g, parent, id, mask);
  I32(g, 0x90) = 0;
  I32(g, 0x94) = 0;
  *(u32 *)g = 0x0049d308;
  read_cord(g, f, 0xa8, 0x3ea, 0x3f7);
  P(g, 0x90) = read_shape(pak, 0xb7);
  P(g, 0x94) = read_shape(pak, 0xb9);
  for (int k = 0; k < 4; k++) I32(g, 0x24 + 4 * k) = I32(g, 0xa8 + 4 * k);
  P(g, 0x98) = P(FONTS, 0x18);
  P(g, 0xa0) = P(FONTS, 0x20);
  I32(g, 0x9c) = Font_Height(P(g, 0x98));
  I32(g, 0xa4) = Font_Height(P(g, 0xa0));
  return g;
}
/* 004617b0 */
void __fastcall LoadoutShipGump_dtor(u8 *g) {
  *(u32 *)g = 0x0049d308;
  if (P(g, 0x90)) { Mem_Free(P(g, 0x90)); P(g, 0x90) = 0; }
  if (P(g, 0x94)) { Mem_Free(P(g, 0x94)); P(g, 0x94) = 0; }
  X_AnimDtor(g);
}
/* 00461790 */
u8 *__thiscall LoadoutShipGump_Destroy(u8 *g, u32 flags) {
  X_ShipDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00461800 */
void __thiscall LoadoutShipGump_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  s32 t = Gump_ScreenTop(g);
  s32 l = Gump_ScreenLeft(g);
  Shape_Blit(SCREEN, P(g, 0x90), SHIP, l, t);
  u8 *ship = GameShips_Get(SHIP);
  for (s32 i = 0; i < I32(ship, 4); i++) {
    u8 *hp = hp_of(ship, i);
    if (I32(hp, 0x1c) == 2) continue;
    s32 c = I32(hp, 0xc);
    if (c == -1 || c == 0) {
      if (HP == i) Shape_Blit(SCREEN, P(g, 0x94), 7, I32(hp, 0x10), I32(hp, 0x14));
      continue;
    }
    if (I32(hp, 8) != 7 && I32(hp, 8) != 8 && c > 0)
      for (s32 k = 0; k < I32(hp, 0xc); k++) Shape_Blit(SCREEN, P(g, 0x94), I32(hp, 8), I32(hp, 0x10) + 0x11 * k + 2, I32(hp, 0x14) + 3);
    if (HP != i) continue;
    s32 x = (I32(hp, 0xc) - 1) * 17 + I32(hp, 0x10);
    s32 fr = I32(hp, 0x1c) != 1 ? 7 : I32(hp, 8) == 7 ? 9 : 8;
    Shape_Blit(SCREEN, P(g, 0x94), fr, x, I32(hp, 0x14));
  }
  s32 x = Gump_ScreenLeft(g) + 2;
  s32 y = Gump_ScreenTop(g) + 2;
  crt_sprintf(buf, FMT_S, P(ship, 0x18));
  DrawText(SCREEN, x, y, I32(g, 0x98), buf, WHITE);
  if (GLOBAL(0x004a5180, s32)) {
    y += I32(g, 0x9c) + 2;
    for (s32 k = 0; k < I32(ship, 0x14); k++) {
      char *s = LoadoutShip_GetSubLine(ship, k);
      if (!s) continue;
      crt_sprintf(buf, FMT_S, s);
      DrawText(SCREEN, x, y, I32(g, 0xa0), buf, WHITE);
      y += I32(g, 0xa4) + 1;
    }
  }
  static const struct { u32 fmt; s32 dx; } num[3] = {{0x004a51f4, 0x41}, {0x004a51d8, 0x55}, {0x004a51e8, 0x46}};
  if ((u32)LANGUAGE <= 2) {
    crt_sprintf(buf, (const char *)num[LANGUAGE].fmt, I32(ship, 0xc));
    DrawText(SCREEN, I32(g, 0xb0) - num[LANGUAGE].dx, I32(g, 0xb4) - I32(g, 0xa4) - 1, I32(g, 0xa0), buf, WHITE);
  }
  if (!I32(g, 0x78)) I32(g, 0x40) = 0;
}
/* 00461b70: a click on a hardpoint picks it */
void __thiscall LoadoutShipGump_OnButton1Down(u8 *g, u32 *ev) {
  u8 *ship = GameShips_Get(SHIP);
  s32 found = -1;
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev)) return;
  for (s32 i = 0, n = I32(ship, 4); i < n; i++) {
    u8 *hp = hp_of(ship, i);
    s32 x0 = I32(hp, 0x10), y0 = I32(hp, 0x14);
    s32 x1 = I32(hp, 8) == 7 ? x0 + 0x22 : I32(hp, 4) * 17 + x0;
    if (x0 <= (s32)ev[1] && x1 >= (s32)ev[1] && y0 <= (s32)ev[2] && y0 + 0x34 >= (s32)ev[2]) found = i;
  }
  if (found == -1 || found == HP) return;
  sound(0xeaea000a);
  leave(hp_of(ship, HP));
  HP = found;
  HP_DIRTY = 1;
  SHIP_DIRTY = 1;
}
/* 00461c90 */
void __thiscall LoadoutShipGump_OnTick(u8 *g, u32 *ev) {
  if (!SHIP_DIRTY) return;
  I32(g, 0x40) = 1;
  SHIP_DIRTY = 0;
}

/* 00461cb0 */
u8 *__thiscall LoadoutHardpointGump_ctor(u8 *g, u8 *f, u8 *pak, u8 *parent, s32 id, u32 mask) {
  X_AnimCtor2(g, parent, id, mask);
  I32(g, 0x90) = 0;
  *(u32 *)g = 0x0049d358;
  read_cord(g, f, 0xa4, 0x4fe, 0x50b);
  P(g, 0x90) = read_shape(pak, 0xb8);
  for (int k = 0; k < 4; k++) I32(g, 0x24 + 4 * k) = I32(g, 0xa4 + 4 * k);
  P(g, 0x94) = P(FONTS, 0x20);
  P(g, 0x9c) = P(FONTS, 0x20);
  I32(g, 0x98) = Font_Height(P(g, 0x94));
  I32(g, 0xa0) = Font_Height(P(g, 0x9c));
  return g;
}
/* 00461e50 */
void __fastcall LoadoutHardpointGump_dtor(u8 *g) {
  *(u32 *)g = 0x0049d358;
  if (P(g, 0x90)) { Mem_Free(P(g, 0x90)); P(g, 0x90) = 0; }
  X_AnimDtor(g);
}
/* 00461e30 */
u8 *__thiscall LoadoutHardpointGump_Destroy(u8 *g, u32 flags) {
  X_HpDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
static void hp_text(u8 *g, s32 x, s32 y, u32 font, const char *s) { DrawText(SCREEN, x, y, font, s, WHITE); }
/* 00461e80 */
void __thiscall LoadoutHardpointGump_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  u8 *ship = GameShips_Get(SHIP);
  u8 *hp = hp_of(ship, HP);
  u8 *a = I32(hp, 8) == -1 ? 0 : Armory_GetEntry(I32(hp, 8));
  s32 x = Gump_ScreenLeft(g) + 2;
  s32 y = Gump_ScreenTop(g) + 2;
  u32 lang = (u32)LANGUAGE;
  static const u32 f_hp[3] = {0x004a529c, 0x004a5280, 0x004a5290};
  if (lang <= 2) { crt_sprintf(buf, (const char *)f_hp[lang], HP + 1); hp_text(g, x, y, I32(g, 0x94), buf); }
  y += I32(g, 0x98) + 1;
  if (!a) {
    static const u32 f_empty[3] = {0x004a5270, 0x004a5254, 0x004a5264};
    static const u32 f_none[3] = {0x004a2758, 0x004a2010, 0x004a524c};
    if (lang <= 2) { crt_sprintf(buf, (const char *)f_empty[lang], I32(hp, 4)); hp_text(g, x, y, I32(g, 0x94), buf); }
    x += 0x23;
    y += I32(g, 0x98) + 0x64;
    if (lang <= 2) { crt_sprintf(buf, (const char *)f_none[lang]); hp_text(g, x, y, I32(g, 0x94), buf); }
    I32(g, 0x40) = 0;
    return;
  }
  static const u32 f_count[3] = {0x004a523c, 0x004a521c, 0x004a522c};
  if (lang <= 2) { crt_sprintf(buf, (const char *)f_count[lang], I32(hp, 0xc), I32(hp, 4)); hp_text(g, x, y, I32(g, 0x94), buf); }
  s32 t = Gump_ScreenTop(g) + 0x39;
  s32 l = Gump_ScreenLeft(g);
  Shape_Blit(SCREEN, P(g, 0x90), I32(hp, 8), l, t);
  if (I32(hp, 0x1c) == 1 && lang <= 2) {
    static const struct { u32 fmt; s32 dx; } fixed[3] = {{0x004a5214, 0x21}, {0x004a5200, 0x1b}, {0x004a5208, 0x17}};
    crt_sprintf(buf, (const char *)fixed[lang].fmt);
    u32 font = I32(g, 0x94);
    s32 ty = Gump_ScreenTop(g) + 0x78;
    s32 tx = Gump_ScreenLeft(g) + fixed[lang].dx;
    DrawText(SCREEN, tx, ty, font, buf, WHITE);
  }
  y += I32(g, 0x98) + 0xa5;
  crt_sprintf(buf, FMT_S, P(a, 0x10));
  hp_text(g, x, y, I32(g, 0x94), buf);
  y += I32(g, 0x98) + 2;
  for (s32 k = 0; k < I32(a, 0xc); k++) {
    char *s = ArmoryItem_GetSubLine(a, k);
    if (!s) continue;
    crt_sprintf(buf, FMT_S, s);
    hp_text(g, x, y, I32(g, 0x9c), buf);
    y += I32(g, 0xa0) + 1;
  }
  I32(g, 0x40) = 0;
}
/* 004622f0 */
void __thiscall LoadoutHardpointGump_OnTick(u8 *g, u32 *ev) {
  if (!HP_DIRTY) return;
  I32(g, 0x40) = 1;
  HP_DIRTY = 0;
}

const Hook gumploadout_hooks[] = {
  {0x00460e30, (void *)GumpT1FB_ctor, "GumpT1FB_ctor"},
  {0x00460f20, (void *)GumpT1FB_Destroy, "GumpT1FB_Destroy"},
  {0x00460f40, (void *)GumpT1FB_dtor, "GumpT1FB_dtor"},
  {0x00460f60, (void *)GumpT1FB_OnMessage, "GumpT1FB_OnMessage"},
  {0x004615c0, (void *)GumpT1FB_OnBroadcast, "GumpT1FB_OnBroadcast"},
  {0x004615d0, (void *)LoadoutShipGump_ctor, "LoadoutShipGump_ctor"},
  {0x00461790, (void *)LoadoutShipGump_Destroy, "LoadoutShipGump_Destroy"},
  {0x004617b0, (void *)LoadoutShipGump_dtor, "LoadoutShipGump_dtor"},
  {0x00461800, (void *)LoadoutShipGump_Draw, "LoadoutShipGump_Draw"},
  {0x00461b70, (void *)LoadoutShipGump_OnButton1Down, "LoadoutShipGump_OnButton1Down"},
  {0x00461c90, (void *)LoadoutShipGump_OnTick, "LoadoutShipGump_OnTick"},
  {0x00461cb0, (void *)LoadoutHardpointGump_ctor, "LoadoutHardpointGump_ctor"},
  {0x00461e30, (void *)LoadoutHardpointGump_Destroy, "LoadoutHardpointGump_Destroy"},
  {0x00461e50, (void *)LoadoutHardpointGump_dtor, "LoadoutHardpointGump_dtor"},
  {0x00461e80, (void *)LoadoutHardpointGump_Draw, "LoadoutHardpointGump_Draw"},
  {0x004622f0, (void *)LoadoutHardpointGump_OnTick, "LoadoutHardpointGump_OnTick"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gl_seed, g_gl_fold, g_gl_ev[8], g_gl_vt[24];
static u8 g_gl_g[0xc0], g_gl_f[0xa0], g_gl_pak[0xa0], g_gl_fonts[0x24], g_gl_parent[4];
static u8 g_gl_ship[4][0x20], g_gl_hps[4][0x40 + 6 * 0x20 + 0x20], g_gl_arm[8][0x14], g_gl_pool[4][0x40];
static int g_gl_na;
static char g_gl_line[8] = "line";
static u32 gl_rand(void) { g_gl_seed = g_gl_seed * 1103515245u + 12345u; return g_gl_seed >> 8; }
static s32 gl_r(s32 lo, s32 hi) { return lo + (s32)(gl_rand() % (u32)(hi - lo + 1)); }
static u32 gl_word(void) { return ((gl_rand() << 8) ^ gl_rand()) | 0x10000000u; }
static u32 gl_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gl_mix(u32 v) { g_gl_fold = g_gl_fold * 31 + v; }
static s32 gl_fold_n(u32 ecx, const u32 *a, int n) { u32 v = gl_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gl_canon(a[i]); gl_mix(v); return (s32)gl_word(); }
static s32 gl_f0(u32 ecx, const u32 *a) { return gl_fold_n(ecx, a, 0); }
static s32 gl_f1(u32 ecx, const u32 *a) { return gl_fold_n(ecx, a, 1); }
static s32 gl_f2(u32 ecx, const u32 *a) { return gl_fold_n(ecx, a, 2); }
static s32 gl_f4(u32 ecx, const u32 *a) { return gl_fold_n(ecx, a, 4); }
static s32 gl_f5(u32 ecx, const u32 *a) { return gl_fold_n(ecx, a, 5); }
static s32 gl_this3(u32 ecx, const u32 *a) { gl_fold_n(ecx, a, 3); return (s32)ecx; }
static s32 gl_bool(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * gl_canon(a[0])); return gl_rand() % 4 ? (s32)gl_word() : 0; }
static s32 gl_bool0(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx)); return gl_rand() % 4 ? (s32)gl_word() : 0; }
static s32 gl_find(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * a[0] + 5 * a[1]); return gl_rand() % 5 ? 1 : 0; }
static s32 gl_long(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 7 * (u32)I32(ecx, 0x60)); I32(ecx, 0x60) += 4; return gl_r(-2, 400); }
static s32 gl_fatal(u32 ecx, const u32 *a) { gl_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gl_small(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx)); return gl_r(0, 300); }
static s32 gl_height(u32 ecx, const u32 *a) { gl_mix(a[0]); return gl_r(4, 20); }
static s32 gl_rnd(u32 ecx, const u32 *a) { gl_mix(9); return gl_r(0, 0x7fff); }
static s32 gl_alloc(u32 ecx, const u32 *a) { gl_mix(a[0]); return (s32)g_gl_pool[g_gl_na++ & 3]; }
static s32 gl_select(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * a[0]); I32(ecx, 0x9c) = gl_r(0, 999); return 1; }
static s32 gl_ship(u32 ecx, const u32 *a) { gl_mix(a[0] * 5 + 1); return (s32)g_gl_ship[a[0] & 3]; }
static s32 gl_armory(u32 ecx, const u32 *a) { gl_mix(a[0] * 5 + 2); return (s32)g_gl_arm[a[0] & 7]; }
static s32 gl_subline(u32 ecx, const u32 *a) { gl_mix(gl_canon(ecx) + 3 * a[0]); return gl_rand() % 3 ? (s32)g_gl_line : 0; }
static int gl_nfmt(u32 f) {
  static const u32 one[] = {0x004a05a4, 0x004a51f4, 0x004a51e8, 0x004a51d8, 0x004a529c, 0x004a5290, 0x004a5280, 0x004a5270, 0x004a5264, 0x004a5254};
  for (unsigned i = 0; i < sizeof one / 4; i++) if (one[i] == f) return 1;
  return f == 0x004a523c || f == 0x004a522c || f == 0x004a521c ? 2 : 0;
}
static s32 gl_sprintf(u32 ecx, const u32 *a) { int n = gl_nfmt(a[1]); gl_mix(gl_canon(a[0]) * 3 + a[1]); for (int i = 0; i < n; i++) gl_mix(gl_canon(a[2 + i])); return 0; }
static s32 gl_text(u32 ecx, const u32 *a) { gl_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * gl_canon(a[4]) + 13 * a[5]); return 0; }
static u32 gl_state(void) {
  static const u32 gl[] = {0x004b1870, 0x004b1874, 0x004a5184, 0x004a5188, 0x004ab898, 0x004ab8a0};
  u32 h = (u32)g_gl_na;
  for (int i = 0; i < 6; i++) h = h * 31 + *(u32 *)gl[i];
  for (int i = 0; i < 0xc0; i += 4) h = h * 31 + *(u32 *)(g_gl_g + i);
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_gl_f + i) + 3 * *(u32 *)(g_gl_pak + i);
  for (int k = 0; k < 4; k++) for (unsigned i = 0; i < sizeof g_gl_hps[0]; i += 4) h = h * 31 + *(u32 *)(g_gl_hps[k] + i);
  return h;
}
static int t_gumploadout(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gl_fatal}, {0x00490810, 1, 0, 1, 0, 0, gl_f1}, {0x00491050, 0, 0, 1, 0, 0, gl_rnd},
    {0x00480b0b, 1, 0, 1, 0, 0, gl_alloc}, {0x00480c92, 1, 0, 1, 0, 0, gl_f1}, {0x00490820, 2, 0, 1, 0, 0, gl_sprintf},
    {0x004753e1, 6, 0, 1, 0, 0, gl_text}, {0x00475218, 1, 0, 1, 0, 0, gl_height}, {0x00471714, 5, 0, 1, 0, 0, gl_f5},
    {0x004835b0, 2, 1, 0, 0, 0, gl_find}, {0x00483830, 2, 1, 0, 0, 0, gl_find}, {0x00483e70, 0, 1, 0, 0, 0, gl_long},
    {0x00483b10, 0, 1, 0, 0, 0, gl_f0}, {0x00483950, 0, 1, 0, 0, 0, gl_f0}, {0x004846c0, 1, 1, 0, 0, 0, gl_select},
    {0x004844f0, 2, 1, 0, 0, 0, gl_f2}, {0x00407d20, 1, 0, 1, 0, 0, gl_ship}, {0x00407d50, 1, 0, 1, 0, 0, gl_armory},
    {0x004609a0, 1, 1, 0, 0, 0, gl_f1}, {0x004609d0, 1, 1, 0, 0, 0, gl_f1}, {0x004609f0, 0, 1, 0, 0, 0, gl_f0},
    {0x00460c30, 1, 1, 0, 0, 0, gl_subline}, {0x00460e10, 1, 1, 0, 0, 0, gl_subline}, {0x004812a0, 0, 1, 0, 0, 0, gl_small},
    {0x004812c0, 0, 1, 0, 0, 0, gl_small}, {0x004826a0, 0, 1, 0, 0, 0, gl_bool0}, {0x004813c0, 1, 1, 0, 0, 0, gl_bool},
    {0x00438f60, 4, 1, 0, 0, 0, gl_f4}, {0x00401000, 3, 1, 0, 0, 0, gl_this3}, {0x00401120, 0, 1, 0, 0, 0, gl_f0},
    {0x004026d0, 3, 1, 0, 0, 0, gl_this3}, {0x00402720, 0, 1, 0, 0, 0, gl_f0}, {0x00460f40, 0, 1, 0, 0, 0, gl_f0},
    {0x004617b0, 0, 1, 0, 0, 0, gl_f0}, {0x00461e50, 0, 1, 0, 0, 0, gl_f0},
    {0, 1, 1, 0, 0, 0, gl_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumploadout_hooks / sizeof gumploadout_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_gl_vt[0x24 / 4] = (u32)g_trace_thunks[ND - 1];
  static const u32 gl[] = {0x004b1870, 0x004b1874, 0x004a9ae0, 0x004a9adc, 0x004a5184, 0x004a5188, 0x004ab8fc, 0x004ab898, 0x004ab8a0,
                           0x004a5180, 0x004a9720, 0x004a95d0, 0x0049f280, 0x0049f278};
  enum { NG = sizeof gl / sizeof gl[0] };
  u32 keep[NG];
  for (int i = 0; i < NG; i++) keep[i] = *(u32 *)gl[i];
  int bad = 0;
  for (int it = 0; it < 9600; it++) {
    const Hook *hk = &gumploadout_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gl_seed = seed; g_gl_fold = 0; g_gl_na = 0;
      for (int i = 0; i < 0xc0; i += 4) *(u32 *)(g_gl_g + i) = gl_rand() & 1 ? (u32)gl_r(-1, 9) : gl_word();
      *(u32 *P32 *)g_gl_g = g_gl_vt;
      for (int i = 0; i < 0xa0; i += 4) { *(u32 *)(g_gl_f + i) = gl_word(); *(u32 *)(g_gl_pak + i) = gl_word(); }
      I32(g_gl_f, 0x90) = gl_r(0, 0x30); I32(g_gl_f, 0x94) = gl_r(0, 999);
      for (int i = 0; i < 0x24; i += 4) *(u32 *)(g_gl_fonts + i) = gl_word();
      s32 ns = gl_r(1, 4), na = gl_r(1, 6);
      for (int k = 0; k < 4; k++) {
        u8 *sh = g_gl_ship[k];
        for (int i = 0; i < 0x20; i += 4) *(u32 *)(sh + i) = gl_word();
        I32(sh, 0) = gl_rand() % 3 ? 1 : 0;
        I32(sh, 4) = gl_r(1, 6);
        P(sh, 8) = g_gl_hps[k] + 0x40;
        I32(sh, 0x14) = gl_r(0, 3);
        for (unsigned i = 0; i < sizeof g_gl_hps[0]; i += 4) *(u32 *)(g_gl_hps[k] + i) = (u32)gl_r(-1, 6);
        for (int j = -2; j < 7; j++) {
          u8 *hp = g_gl_hps[k] + 0x40 + j * 0x20;
          *(u32 *)hp = gl_word();
          I32(hp, 4) = gl_r(0, 4); I32(hp, 8) = gl_r(-1, na - 1); I32(hp, 0xc) = gl_rand() & 3 ? gl_r(0, 4) : -1;
          I32(hp, 0x10) = gl_r(0, 300); I32(hp, 0x14) = gl_r(0, 200); I32(hp, 0x1c) = gl_r(0, 3);
          if (I32(hp, 8) >= na) I32(hp, 8) = na - 1;
          if (gl_rand() & 1) I32(hp, 8) = gl_rand() & 1 ? 7 : 8;
          if (gl_rand() % 8 == 0) I32(hp, 0xc) = gl_r(-3, -2);
          if (I32(hp, 8) < na && gl_rand() % 6 == 0) *(u32 *)hp = 0;   /* nothing fits */
        }
      }
      for (int k = 0; k < 8; k++) { for (int i = 0; i < 0x14; i += 4) *(u32 *)(g_gl_arm[k] + i) = gl_word(); I32(g_gl_arm[k], 4) = gl_rand() & 1; I32(g_gl_arm[k], 0xc) = gl_r(0, 3); }
      N_SHIPS = ns; N_ARMS = na; SHIP = gl_r(0, ns - 1); HP = gl_r(0, I32(g_gl_ship[SHIP & 3], 4) - 1);
      SHIP_DIRTY = gl_rand() & 1 ? 0 : (s32)gl_word(); HP_DIRTY = gl_rand() & 1 ? 0 : (s32)gl_word();
      CHATTER = gl_r(0, 2); GLOBAL(0x004a5180, s32) = gl_rand() & 1 ? 0 : (s32)gl_word();
      LANGUAGE = gl_r(0, 3); FONTS = g_gl_fonts; SND_MUTED = gl_rand() % 3 ? 0 : 1; SND_VOLUME = gl_r(1, 10);
      for (int i = 0; i < 8; i++) g_gl_ev[i] = gl_rand() & 1 ? (u32)gl_r(-1, 9) : gl_word();
      if (gl_rand() & 3) g_gl_ev[3] = 0xffffffffu;
      if (gl_rand() & 1) { g_gl_ev[1] = (u32)gl_r(0, 300); g_gl_ev[2] = (u32)gl_r(0, 250); }
      if (x == 0x00461b70 && gl_rand() % 4) {   /* on a hardpoint's edge */
        u8 *sh = g_gl_ship[SHIP & 3], *hp = P(sh, 8) + gl_r(0, I32(sh, 4) - 1) * 0x20;
        s32 x0 = I32(hp, 0x10), y0 = I32(hp, 0x14);
        g_gl_ev[1] = (u32)(gl_rand() & 1 ? x0 + gl_r(-1, 1) : (I32(hp, 8) == 7 ? x0 + 0x22 : I32(hp, 4) * 17 + x0) + gl_r(-1, 1));
        g_gl_ev[2] = (u32)(gl_rand() & 1 ? y0 + gl_r(-1, 1) : y0 + 0x34 + gl_r(-1, 1));
      }
      if (x == 0x00460f60 && gl_rand() % 4) { g_gl_ev[3] = 0xffffffffu; g_gl_ev[1] = (u32)gl_r(0, 8); if (gl_rand() & 1) CHATTER = 1; }
      s32 a0 = gl_r(-1, 9);
      u32 w1 = gl_word();
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00460e30: r = ((u32(__thiscall *)(u8 *, u8 *, s32, u32))fn)(g_gl_g, g_gl_parent, a0, w1); break;
        case 0x004615d0: case 0x00461cb0: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32))fn)(g_gl_g, g_gl_f, g_gl_pak, g_gl_parent, a0, w1); break;
        case 0x00460f20: case 0x00461790: case 0x00461e30: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_gl_g, (u32)gl_r(0, 3)); break;
        case 0x00460f40: case 0x004617b0: case 0x00461e50: ((void(__fastcall *)(u8 *))fn)(g_gl_g); break;
        case 0x00461800: case 0x00461e80: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_gl_g, gl_r(0, 300), gl_r(0, 200)); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gl_g, g_gl_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gl_state(); rv[s] = r; fo[s] = g_gl_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < NG; i++) *(u32 *)gl[i] = keep[i];
  return bad;
}
const Test gumploadout_tests[] = {{"loadout gumps", t_gumploadout}, {0}};
#else
const Test gumploadout_tests[] = {{0}};
#endif
