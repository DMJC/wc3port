/* The debug overlay (GumpT1F7, vtable 49b5b0, on the plain gump): pointer
   position, memory, mission and gameflow lines on the screen, with debug
   keys and two console tools (edit flags/variables, dump the stacks to a
   file). The global keys (GumpT1F8, vtable 49b5f8): Tab / Shift-Tab move
   the pointer between focusable gumps, Enter clicks, and the sound,
   music, gamma, pointer, joystick and quit keys. Ported from the assembly
   (WC3W.EXE 4113b0-412b8a; 41243d, which Ghidra splits off, is the Enter
   case of GumpT1F8_OnKey). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define MUSIC_VOLUME GLOBAL(0x0049f27c, s32)
#define MUSIC_ON GLOBAL(0x004a3a94, u8)
#define DETAIL GLOBAL(0x0049f744, u32)
#define OPT_DIRTY GLOBAL(0x004a11cc, s32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define STACK_TOP GLOBAL(0x004a7b4c, s32)
#define STACK ((u8 *P32 *)0x004b2000)
#define SCREEN_NO GLOBAL(0x004ab84c, s32)
#define DBG_FONT GLOBAL(0x004a1158, u32)
#define DBG_POS GLOBAL(0x004a115c, s32)
#define DBG_SCRIPT GLOBAL(0x004a1160, s32)
#define DBG_MISSION GLOBAL(0x004a1164, s32)
#define DBG_MEM GLOBAL(0x004a1168, s32)
#define FOCUS_LAST GLOBAL(0x004a116c, s32)
#define FILL GLOBAL(0x004a9f88, u8)
#define FLAGS ((s32 *)0x004aba08)
#define VARS ((s32 *)0x004ab840)
#define WHITE ((u8 *)0x004aa650)
#define END 0xface7fff

#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_getche ORIG(0x0049ab30, s32(__cdecl *)(void))
#define crt_tolower ORIG(0x004911c0, s32(__cdecl *)(s32))
#define crt_sscanf ORIG(0x004912b0, s32(__cdecl *)(const char *, const char *, ...))
#define crt_printf ORIG(0x00491000, s32(__cdecl *)(const char *, ...))
#define crt_fopen ORIG(0x004913e0, u8 *(__cdecl *)(const char *, const char *))
#define crt_fprintf ORIG(0x00491370, s32(__cdecl *)(u8 *, const char *, ...))
#define crt_fclose ORIG(0x00491300, s32(__cdecl *)(u8 *))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define Surface_FillRect ORIG(0x00421080, void(__cdecl *)(s32, s32, s32, s32, s32))
#define Mem_TotalFree ORIG(0x00480d4a, s32(__cdecl *)(void))
#define Mem_LargestFreeBlock ORIG(0x00480d7e, s32(__cdecl *)(void))
#define GameflowStack_Count ORIG(0x00408800, s32(__fastcall *)(u8 *))
#define GameflowStack_Top ORIG(0x004087d0, s32(__fastcall *)(u8 *))
#define GameflowStack_Pop ORIG(0x004087a0, s32(__fastcall *)(u8 *))
#define Video_Clear ORIG(0x004826d0, void(__cdecl *)(void))
#define Palette_ApplyFull ORIG(0x0046c6e0, void(__fastcall *)(u8 *))
#define Video_BuildGammaTable ORIG(0x0041db50, void(__cdecl *)(s32))
#define Pointer_Center ORIG(0x00458b50, void(__fastcall *)(u8 *))
#define Pointer_SetFrame ORIG(0x00458d00, void(__thiscall *)(u8 *, s32))
#define Gump_RegisterKey ORIG(0x00481540, void(__cdecl *)(u8 *, ...))
#define Gump_ScreenLeft ORIG(0x004812a0, s32(__fastcall *)(u8 *))
#define Gump_ScreenTop ORIG(0x004812c0, s32(__fastcall *)(u8 *))
#define Gump_FindNextById ORIG(0x00401200, void(__cdecl *)(u8 *P32 *, u8 *, s32, s32))
#define Gump_FindPrevById ORIG(0x004012b0, void(__cdecl *)(u8 *P32 *, u8 *, s32, s32))
#define Mouse_SetPos ORIG(0x00470930, void(__cdecl *)(s32, s32))
#define GumpEvent_Set ORIG(0x00482650, u8 *(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u32, u32))
#define GumpEvent_dtor ORIG(0x00482690, void(__fastcall *)(u8 *))
typedef struct { u32 w[8]; } GEv;
#define GumpEventQueue_Push ORIG(0x00481a00, void(__thiscall *)(u8 *, GEv))
#define Gameflow_RunInline ORIG(0x00436480, void(__cdecl *)(u32, ...))
#define Music_SetVolume ORIG(0x00439370, void(__thiscall *)(u8 *, s32))
#define WaveStream_StopAll ORIG(0x004393f0, void(__fastcall *)(u8 *))
#define Joystick_Calibrate ORIG(0x00407f90, void(__thiscall *)(u8 *, s32))
#define Keyboard_Poll ORIG(0x00482920, void(__cdecl *)(void))
#define App_WaitForMessage ORIG(0x00482f90, u8(__cdecl *)(void))
#define X_402fe0 ORIG(0x00402fe0, void(__cdecl *)(u8 *))
#define GumpPlain_ctor ORIG(0x00401360, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define GumpPlain_dtor ORIG(0x004013c0, void(__fastcall *)(u8 *))
#define X_ReadLine ORIG(0x004113b0, char *(__cdecl *)(char *))
#define X_EditVar ORIG(0x00411b00, void(__cdecl *)(void))
#define X_ShowStacks ORIG(0x00411e80, void(__cdecl *)(void))
#define X_T1F7Dtor ORIG(0x00411650, void(__fastcall *)(u8 *))
#define X_T1F8Dtor ORIG(0x004121b0, void(__fastcall *)(u8 *))

static u8 *top_gump(void) { return STACK_TOP == -1 ? 0 : STACK[STACK_TOP]; }
static void top_dirty(void) { I32(top_gump(), 0x40) = 1; }

/* 004113b0: a console line (0xe steps back), 0 when empty */
char *__cdecl DebugConsole_ReadLine(char *buf) {
  s32 n = 0;
  buf[0] = (char)crt_getche();
  if (buf[0] != 0xd) {
    do {
      char c = buf[n];
      if (c == 0x1a) break;
      if (c != 0xe) n++;
      else if (n > 0) n--;
      buf[n] = (char)crt_getche();
    } while (buf[n] != 0xd);
  }
  buf[n] = 0;
  return buf[0] ? buf : 0;
}

/* 00411570 */
u8 *__thiscall GumpT1F7_ctor(u8 *g, u8 *parent, s32 id) {
  GumpPlain_ctor(g, parent, id, 0);
  *(u32 *)g = 0x0049b5b0;
  DBG_FONT = I32(FONTS, 8);
  Gump_RegisterKey(g, 0x820, 0x816, 0x823, 0x82e, 0x82f, 0x831, 0x812, 0x818, 0x830, 0x821, 0x813,
                   0x83b, 0x83c, 0x83d, 0x83e, 0x83f, 0x840, 0x841, 0);
  if (DBG_POS) I32(g, 0x20) |= 0x400;
  else I32(g, 0x20) &= ~0x400;
  return g;
}
/* 00411650 */
void __fastcall GumpT1F7_dtor(u8 *g) { *(u32 *)g = 0x0049b5b0; GumpPlain_dtor(g); }
/* 00411630 */
u8 *__thiscall GumpT1F7_Destroy(u8 *g, u32 flags) {
  X_T1F7Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
static void dbg_text(s32 x, s32 y, const char *s) { DrawText(SCREEN, x, y, DBG_FONT, s, WHITE); }
/* 00411660 */
void __thiscall GumpT1F7_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  if (DBG_POS) {
    s32 b = I32(SCREEN, 0x10);
    Surface_FillRect(2, b - 0x15, 0x84, b - 2, FILL);
    crt_sprintf(buf, (const char *)0x004a1214, U16(POINTER, 0x14), U16(POINTER, 0x16));
    dbg_text(4, I32(SCREEN, 0x10) - 0xf, buf);
  }
  if (DBG_SCRIPT) {
    s32 b = I32(SCREEN, 0x10);
    Surface_FillRect(0x201, b - 0x15, 0x27d, b - 2, FILL);
    crt_sprintf(buf, (const char *)0x004a1204, GLOBAL(0x004a9570, s32), GLOBAL(0x004a96a0, s32), 0x004a9698);
    dbg_text(0x203, I32(SCREEN, 0x10) - 0xf, buf);
  }
  if (DBG_MISSION) {
    s32 t = I32(SCREEN, 8);
    Surface_FillRect(0x21a, t + 2, 0x27d, t + 0x15, FILL);
    crt_sprintf(buf, (const char *)0x004a11f8, GLOBAL(0x004a3584, s32));
    dbg_text(0x21c, I32(SCREEN, 8) + 8, buf);
  }
  if (DBG_MEM) {
    Surface_FillRect(2, 2, 0x98, 0x15, FILL);
    if (DBG_MEM == 1) crt_sprintf(buf, (const char *)0x004a11e4, Mem_TotalFree());
    else crt_sprintf(buf, (const char *)0x004a11d4, Mem_LargestFreeBlock());
    dbg_text(4, 8, buf);
  }
  I32(g, 0x40) = 0;
}
/* 00411880 */
void __thiscall GumpT1F7_OnTick(u8 *g, u32 *ev) { I32(g, 0x40) = 1; }
/* 00411890 */
void __thiscall GumpT1F7_OnKey(u8 *g, u32 *ev) {
  if (ev[1] != 1) return;
  u32 k = ev[3];
  switch (k) {
    case 0x812: X_EditVar(); top_dirty(); break;
    case 0x813: GLOBAL(0x004a4044, s32) = GLOBAL(0x004a4044, s32) == 0; break;
    case 0x816:
      DBG_POS = DBG_POS == 0;
      top_dirty();
      if (DBG_POS) I32(g, 0x20) |= 0x400;
      else I32(g, 0x20) &= ~0x400;
      break;
    case 0x818: X_ShowStacks(); break;
    case 0x820:
      if (SCREEN_NO == 8) break;
      GLOBAL(0x0049f270, s32) = GLOBAL(0x0049f270, s32) == 0;
      top_dirty();
      break;
    case 0x821: GLOBAL(0x0049f288, s32) = GLOBAL(0x0049f288, s32) == 0; break;
    case 0x823: Pointer_Center(POINTER); break;
    case 0x82e: DBG_MEM = DBG_MEM < 2 ? DBG_MEM + 1 : 0; top_dirty(); break;
    case 0x82f: DBG_SCRIPT = DBG_SCRIPT == 0; top_dirty(); break;
    case 0x830: top_dirty(); break;
    case 0x831: DBG_MISSION = DBG_MISSION == 0; top_dirty(); break;
    default:
      if (k - 0x83b <= 6) SCREEN_NO = (s32)(k - 0x83b);
      break;
  }
}
static int ask_yes(char *buf) {
  crt_printf((const char *)0x004a13d4);
  X_ReadLine(buf);
  return crt_tolower((s8)buf[0]) == 'y';
}
/* a flag or variable: show it, then set it */
static void edit(char *buf, u32 ask, s32 n_max, s32 *tab, u32 show, u32 enter) {
  s32 n, v;
  crt_printf((const char *)ask);
  X_ReadLine(buf);
  crt_sscanf(buf, (const char *)0x004a1428, &n);
  if (n < 0 || n >= n_max) return;
  crt_printf((const char *)show, n, tab[n]);
  if (!ask_yes(buf)) return;
  crt_printf((const char *)enter, n);
  X_ReadLine(buf);
  crt_sscanf(buf, (const char *)0x004a1428, &v);
  tab[n] = v;
}
/* 00411b00: the console editor (f flags, r variables, s stacks) */
void __cdecl DebugConsole_EditVar(void) {
  char buf[0x50];
  int more = 1;
  Video_Clear();
  crt_printf((const char *)0x004a146c);
  do {
    crt_printf((const char *)0x004a1440);
    X_ReadLine(buf);
    s32 c = crt_tolower((s8)buf[0]);
    if (c == 'f') edit(buf, 0x004a142c, 0x100, FLAGS, 0x004a1400, 0x004a13b8);
    else if (c == 'r') edit(buf, 0x004a13a0, 0x60, VARS, 0x004a1374, 0x004a1354);
    else if (c == 's') {
      u8 *a = (u8 *)0x004b0910, *b = (u8 *)0x004ab9c0;
      if (GameflowStack_Count(a)) { s32 t = GameflowStack_Top(a); crt_printf((const char *)0x004a1310, GameflowStack_Count(a), t); }
      else crt_printf((const char *)0x004a12e4);
      if (GameflowStack_Count(b)) { s32 t = GameflowStack_Top(b); crt_printf((const char *)0x004a12a0, GameflowStack_Count(b), t); }
      else crt_printf((const char *)0x004a1274);
      crt_printf((const char *)0x004a123c);
      X_ReadLine(buf);
      s32 d = crt_tolower((s8)buf[0]);
      if (d == 'a') { if (GameflowStack_Count(a)) GameflowStack_Pop(a); }
      else if (d == 'r') { if (GameflowStack_Count(b)) GameflowStack_Pop(b); }
    }
    crt_printf((const char *)0x004a122c);
    X_ReadLine(buf);
    if (crt_tolower((s8)buf[0]) == 'n') more = 0;
  } while (more);
  Video_Clear();
  Palette_ApplyFull((u8 *)0x004b0608);
  Pointer_Center(POINTER);
  top_dirty();
}
/* 00411e80: the gameflow state, flags, variables and stacks to a file */
void __cdecl DebugConsole_ShowStacks(void) {
  u8 *P32 f = crt_fopen((const char *)0x004a193c, (const char *)0x004a194c);
  crt_fprintf(f, (const char *)0x004a18e8);
  crt_fprintf(f, (const char *)0x004a1894);
  crt_fprintf(f, (const char *)0x004a1840);
  crt_fprintf(f, (const char *)0x004a182c, GLOBAL(0x004a3580, s32));
  crt_fprintf(f, (const char *)0x004a1818, GLOBAL(0x004a3584, s32));
  crt_fprintf(f, (const char *)0x004a1804, GLOBAL(0x004a3588, s32));
  crt_fprintf(f, (const char *)0x004a17b0);
  crt_fprintf(f, (const char *)0x004a175c);
  crt_fprintf(f, (const char *)0x004a173c, GLOBAL(0x004a3590, s32));
  crt_fprintf(f, (const char *)0x004a171c, GLOBAL(0x004a3594, s32));
  crt_fprintf(f, (const char *)0x004a17b0);
  crt_fprintf(f, (const char *)0x004a16c8);
  crt_fprintf(f, (const char *)0x004a16a8, GLOBAL(0x004a358c, s32));
  for (s32 i = 0; i < 0x1200; i++) crt_fprintf(f, (const char *)0x004a1694, i, ((s32 *)0x004abe08)[i]);
  crt_fprintf(f, (const char *)0x004a17b0);
  crt_fprintf(f, (const char *)0x004a1640);
  for (s32 i = 0; i < 0x100; i++) crt_fprintf(f, (const char *)0x004a1628, i, FLAGS[i]);
  crt_fprintf(f, (const char *)0x004a17b0);
  crt_fprintf(f, (const char *)0x004a15d4);
  for (s32 i = 0; i < 0x60; i++) crt_fprintf(f, (const char *)0x004a15c0, i, VARS[i]);
  crt_fprintf(f, (const char *)0x004a17b0);
  crt_fprintf(f, (const char *)0x004a156c);
  u8 *a = (u8 *)0x004b0910, *b = (u8 *)0x004ab9c0;
  if (GameflowStack_Count(a)) { s32 t = GameflowStack_Top(a); crt_fprintf(f, (const char *)0x004a1528, GameflowStack_Count(a), t); }
  else crt_fprintf(f, (const char *)0x004a14fc);
  if (GameflowStack_Count(b)) { s32 t = GameflowStack_Top(b); crt_fprintf(f, (const char *)0x004a14b8, GameflowStack_Count(b), t); }
  else crt_fprintf(f, (const char *)0x004a148c);
  crt_fprintf(f, (const char *)0x004a17b0);
  crt_fprintf(f, (const char *)0x004a1894);
  crt_fclose(f);
}

/* 004120e0 */
u8 *__thiscall GumpT1F8_ctor(u8 *g, u8 *parent, s32 id) {
  GumpPlain_ctor(g, parent, id, 4);
  *(u32 *)g = 0x0049b5f8;
  Gump_RegisterKey(g, 0x432, 0x832, 0x448, 0x450, 0x848, 0x850, 0x82d, 0x803, 0x805, 0x44b, 0x44d,
                   0x81f, 0x819, 0x825, 0xf, 0x20f, 0x1c, 0x824, 0);
  u8 *bm = *(u8 *P32 *)SCREEN;
  I32(g, 0x2c) = I32(bm, 4);
  I32(g, 0x24) = 0;
  I32(g, 0x28) = 0;
  I32(g, 0x30) = I32(bm, 8);
  return g;
}
/* 004121b0 */
void __fastcall GumpT1F8_dtor(u8 *g) { *(u32 *)g = 0x0049b5f8; GumpPlain_dtor(g); }
/* 00412190 */
u8 *__thiscall GumpT1F8_Destroy(u8 *g, u32 flags) {
  X_T1F8Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
static int in_screen3(s32 id) { return id == 0x11 || id == 7 || id == 3 || id == 5; }
/* the pointer to the middle of the gump focused (or a set place) */
static void focus_to(u8 *P32 f) {
  s32 x = (I32(f, 0x2c) - I32(f, 0x24) + 1) / 2;
  x += Gump_ScreenLeft(f);
  s32 hy = (I32(f, 0x30) - I32(f, 0x28) + 1) / 2;
  s32 y = hy + Gump_ScreenTop(f);
  s32 id = I32(f, 0xc);
  if (SCREEN_NO == 3) { if (id == 8) { x = 0xd2; y = 0xed; } }
  else if (SCREEN_NO == 5) { if (id == 0xc) { x = 0x16c; y = 0x14c; } }
  else if (SCREEN_NO == 6) { if (id == 3) { x = 0x23e; y = 0xc6; } }
  FOCUS_LAST = I32(f, 0xc);
  Mouse_SetPos(x, y);
}
static void tab_next(void) {
  if (STACK_TOP == -1 || !STACK[STACK_TOP]) return;
  u8 *P32 f = 0;
  Gump_FindNextById(&f, top_gump(), FOCUS_LAST, -1);
  if (f) {
    if (SCREEN_NO == 3 && in_screen3(I32(f, 0xc))) {
      FOCUS_LAST = I32(f, 0xc);
      Gump_FindNextById(&f, top_gump(), FOCUS_LAST, -1);
    }
    if (f && !(SCREEN_NO == 8 && I32(f, 0xc) == 0x31)) goto found;
  }
  Gump_FindNextById(&f, top_gump(), -1, -1);
found:
  if (!f || (SCREEN_NO == 8 && I32(f, 0xc) == 0x31)) return;
  focus_to(f);
}
static void tab_prev(void) {
  if (STACK_TOP == -1 || !STACK[STACK_TOP]) return;
  u8 *P32 f = 0;
  Gump_FindPrevById(&f, top_gump(), FOCUS_LAST, -1);
  if (f) {
    if (SCREEN_NO == 3 && in_screen3(I32(f, 0xc))) {
      FOCUS_LAST = I32(f, 0xc);
      Gump_FindPrevById(&f, top_gump(), FOCUS_LAST, -1);
    }
    if (f) goto found;
  }
  Gump_FindPrevById(&f, top_gump(), 0x7fffffff, -1);
  if (SCREEN_NO == 8 && I32(f, 0xc) == 0x31) Gump_FindPrevById(&f, top_gump(), 0x31, -1);
  if (!f) return;
found:
  if (SCREEN_NO == 8 && I32(f, 0xc) == 0x31) return;
  focus_to(f);
}
static void push_click(u32 type) {
  u8 e[0x20];
  GumpEventQueue_Push(EVQ, *(GEv *)GumpEvent_Set(e, type, GLOBAL(0x004a7b74, u32), GLOBAL(0x004a7b78, u32), 1, 0, 0, 0));
  GumpEvent_dtor(e);
}
static void gamma(void) {
  Video_BuildGammaTable((s32)DETAIL);
  Palette_ApplyFull((u8 *)0x004b0608);
  OPT_DIRTY = 1;
}
static void music_volume(void) {
  GLOBAL(0x004ab7b0, s32) = MUSIC_VOLUME;
  Music_SetVolume(SND, MUSIC_VOLUME);
  OPT_DIRTY = 1;
}
/* "quit? (y/n)": yes ends the game, no redraws */
static void ask_quit(void) {
  char buf[0x50];
  if (!GLOBAL(0x004a3578, u8)) return;
  if (LANGUAGE == 0) {
    Surface_FillRect(0x9b, 0xe4, 0x1d8, 0x100, FILL);
    crt_sprintf(buf, (const char *)0x004a1980);
    DrawText(SCREEN, 0xa0, 0xe6, I32(FONTS, 0x18), buf, WHITE);
  } else if (LANGUAGE == 2) {
    Surface_FillRect(0x96, 0xe4, 0x1e5, 0x100, FILL);
    crt_sprintf(buf, (const char *)0x004a1968);
    DrawText(SCREEN, 0x9b, 0xe6, I32(FONTS, 0x18), buf, WHITE);
  } else if (LANGUAGE == 1) {
    Surface_FillRect(0x96, 0xe4, 0x1e2, 0x100, FILL);
    crt_sprintf(buf, (const char *)0x004a1950);
    DrawText(SCREEN, 0x9b, 0xe6, I32(FONTS, 0x18), buf, WHITE);
  }
  u8 *o = GLOBAL(0x004a7dfc, u8 *P32);
  ((void(__fastcall *)(u8 *))(*(void *P32 *P32 *)o)[1])(o);
  u8 c = App_WaitForMessage();
  if ((LANGUAGE == 0 && (c == 'Y' || c == 'y')) || (LANGUAGE == 2 && (c == 'O' || c == 'o')) || (LANGUAGE == 1 && (c == 'J' || c == 'j'))) {
    GLOBAL(0x004a3580, s32) = 0;
    GLOBAL(0x004a3594, s32) = 1;
    return;
  }
  if (STACK_TOP != -1 && STACK[STACK_TOP]) X_402fe0(top_gump());
  top_dirty();
}
/* 004121c0 */
void __thiscall GumpT1F8_OnKey(u8 *g, u32 *ev) {
  if (ev[1] != 1) return;
  switch (ev[3]) {
    case 0x1c: push_click(2); push_click(0x40); break;
    case 0xf: tab_next(); break;
    case 0x20f: tab_prev(); break;
    case 0x432:
      if (SND_MUTED) { Gameflow_RunInline(0xface0035, -1, END); SND_MUTED = 0; }
      else { Gameflow_RunInline(0xface0034, -1, END); SND_MUTED = 1; }
      OPT_DIRTY = 1;
      break;
    case 0x448:
      if (SND_VOLUME < 10) { SND_VOLUME++; Gameflow_RunInline(0xface0036, -1, 0, END); }
      OPT_DIRTY = 1;
      break;
    case 0x450:
      if (SND_VOLUME > 1) { SND_VOLUME--; Gameflow_RunInline(0xface0036, -1, 0, END); }
      OPT_DIRTY = 1;
      break;
    case 0x44b:
      DETAIL -= 5;
      if ((s32)DETAIL < 0x1e) DETAIL = 0x1e;
      gamma();
      break;
    case 0x44d:
      DETAIL += 5;
      if (DETAIL > 0x8c) DETAIL = 0x8c;
      gamma();
      break;
    case 0x803: case 0x805: OPT_DIRTY = 1; break;
    case 0x819:
      I32(POINTER, 0x20) = I32(POINTER, 0x20) == 0;
      Pointer_SetFrame(POINTER, -1);
      break;
    case 0x81f:
      GLOBAL(0x004a5180, s32) = GLOBAL(0x004a5180, s32) == 0;
      GLOBAL(0x004a5184, s32) = 1;
      break;
    case 0x824:
      Video_Clear();
      Joystick_Calibrate((u8 *)0x004a957c, -1);
      Pointer_Center(POINTER);
      Keyboard_Poll();
      GLOBAL(0x004a4048, u8) = 1;
      top_dirty();
      break;
    case 0x825: GLOBAL(0x004ab860, s32) = GLOBAL(0x004ab860, s32) == 0; OPT_DIRTY = 1; break;
    case 0x82d: ask_quit(); break;
    case 0x832:
      MUSIC_ON = MUSIC_ON == 0;
      if (!MUSIC_ON) WaveStream_StopAll(SND);
      OPT_DIRTY = 1;
      break;
    case 0x848: if (MUSIC_VOLUME < 10) MUSIC_VOLUME++; music_volume(); break;
    case 0x850: if (MUSIC_VOLUME > 1) MUSIC_VOLUME--; music_volume(); break;
  }
}

#define GumpEvent_IsButton1Down ORIG(0x004826a0, s32(__fastcall *)(u32 *))
/* 00412c10: the right button moves on like Tab */
void __thiscall GumpT1F8_OnButton2Down(u8 *g, u32 *ev) {
  if (GumpEvent_IsButton1Down(ev)) tab_next();
}

const Hook gumpdebug_hooks[] = {
  {0x004113b0, (void *)DebugConsole_ReadLine, "DebugConsole_ReadLine"},
  {0x00411570, (void *)GumpT1F7_ctor, "GumpT1F7_ctor"},
  {0x00411630, (void *)GumpT1F7_Destroy, "GumpT1F7_Destroy"},
  {0x00411650, (void *)GumpT1F7_dtor, "GumpT1F7_dtor"},
  {0x00411660, (void *)GumpT1F7_Draw, "GumpT1F7_Draw"},
  {0x00411880, (void *)GumpT1F7_OnTick, "GumpT1F7_OnTick"},
  {0x00411890, (void *)GumpT1F7_OnKey, "GumpT1F7_OnKey"},
  {0x00411b00, (void *)DebugConsole_EditVar, "DebugConsole_EditVar"},
  {0x00411e80, (void *)DebugConsole_ShowStacks, "DebugConsole_ShowStacks"},
  {0x004120e0, (void *)GumpT1F8_ctor, "GumpT1F8_ctor"},
  {0x00412190, (void *)GumpT1F8_Destroy, "GumpT1F8_Destroy"},
  {0x004121b0, (void *)GumpT1F8_dtor, "GumpT1F8_dtor"},
  {0x004121c0, (void *)GumpT1F8_OnKey, "GumpT1F8_OnKey"},
  {0x00412c10, (void *)GumpT1F8_OnButton2Down, "GumpT1F8_OnButton2Down"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gd_seed, g_gd_fold, g_gd_ev[8];
static u8 g_gd_g[0x60], g_gd_fonts[0x20], g_gd_ptr[0x40], g_gd_top[0x60], g_gd_view[0x20], g_gd_bm[0x10], g_gd_obj[8], g_gd_parent[4];
static u8 g_gd_found[3][0x40];
static u32 g_gd_ovt[4];
static char g_gd_buf[0x100];
static int g_gd_ncalls;
static u32 gd_rand(void) { g_gd_seed = g_gd_seed * 1103515245u + 12345u; return g_gd_seed >> 8; }
static s32 gd_r(s32 lo, s32 hi) { return lo + (s32)(gd_rand() % (u32)(hi - lo + 1)); }
static u32 gd_word(void) { return ((gd_rand() << 8) ^ gd_rand()) | 0x10000000u; }
static u32 gd_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gd_mix(u32 v) { g_gd_fold = g_gd_fold * 31 + v; }
static s32 gd_fold_n(u32 ecx, const u32 *a, int n) { u32 v = gd_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gd_canon(a[i]); gd_mix(v); return (s32)gd_word(); }
static s32 gd_f0(u32 ecx, const u32 *a) { return gd_fold_n(ecx, a, 0); }
static s32 gd_f1(u32 ecx, const u32 *a) { return gd_fold_n(ecx, a, 1); }
static s32 gd_f2(u32 ecx, const u32 *a) { return gd_fold_n(ecx, a, 2); }
static s32 gd_f5(u32 ecx, const u32 *a) { return gd_fold_n(ecx, a, 5); }
static s32 gd_this3(u32 ecx, const u32 *a) { gd_fold_n(ecx, a, 3); return (s32)ecx; }
static s32 gd_small(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx)); return gd_r(0, 300); }
static s32 gd_bool0(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx)); return gd_rand() % 3 ? (s32)gd_word() : 0; }
static s32 gd_count(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx) + 5); return gd_rand() & 1 ? gd_r(1, 5) : 0; }
/* characters, ending the line soon */
static s32 gd_getche(u32 ecx, const u32 *a) {
  gd_mix(7);
  if (++g_gd_ncalls > 60) return 0xd;
  u32 k = gd_rand() % 8;
  return k == 0 ? 0xd : k == 1 ? 0xe : k == 2 ? (gd_rand() % 4 ? 'a' : 0x1a) : (s32)(gd_word() & ~0xffu) | (s32)('a' + gd_r(0, 25));
}
/* answers, with "n" often enough to end the editor */
static s32 gd_tolower(u32 ecx, const u32 *a) {
  gd_mix(a[0]);
  if (++g_gd_ncalls > 40) return 'n';
  static const char ans[] = "frsaynnx";
  return ans[gd_r(0, 7)];
}
static s32 gd_readline(u32 ecx, const u32 *a) { gd_mix(gd_canon(a[0])); ((u8 *)a[0])[0] = (u8)gd_rand(); ((u8 *)a[0])[1] = 0; return (s32)a[0]; }
static s32 gd_sscanf(u32 ecx, const u32 *a) {   /* (often at the tables' ends) */
  static const s32 edge[] = {0x5f, 0x60, 0x61, 0xff, 0x100, 0x101};
  gd_mix(gd_canon(a[0]) + 3 * a[1] + 5 * gd_canon(a[2]));
  *(s32 *)a[2] = gd_rand() % 3 == 0 ? edge[gd_r(0, 5)] : gd_rand() % 4 ? gd_r(-2, 0x101) : (s32)gd_word();
  return 1;
}
/* how many arguments each format takes */
static int gd_nfmt(u32 f) {
  static const u32 one[] = {0x004a13b8, 0x004a1354, 0x004a182c, 0x004a1818, 0x004a1804, 0x004a173c, 0x004a171c, 0x004a16a8, 0x004a11f8, 0x004a11e4, 0x004a11d4};
  static const u32 two[] = {0x004a1400, 0x004a1374, 0x004a1310, 0x004a12a0, 0x004a1694, 0x004a1628, 0x004a15c0, 0x004a1528, 0x004a14b8, 0x004a1214};
  for (unsigned i = 0; i < sizeof one / 4; i++) if (one[i] == f) return 1;
  for (unsigned i = 0; i < sizeof two / 4; i++) if (two[i] == f) return 2;
  return f == 0x004a1204 ? 3 : 0;
}
static s32 gd_printf(u32 ecx, const u32 *a) { int n = gd_nfmt(a[0]); gd_mix(a[0]); for (int i = 0; i < n; i++) gd_mix(a[1 + i]); return 0; }
static s32 gd_fprintf(u32 ecx, const u32 *a) { int n = gd_nfmt(a[1]); gd_mix(a[0] * 3 + a[1]); for (int i = 0; i < n; i++) gd_mix(a[2 + i]); return 0; }
static s32 gd_sprintf(u32 ecx, const u32 *a) { int n = gd_nfmt(a[1]); gd_mix(gd_canon(a[0]) * 3 + a[1]); for (int i = 0; i < n; i++) gd_mix(a[2 + i]); return 0; }
static s32 gd_fopen(u32 ecx, const u32 *a) { gd_mix(a[0] + 3 * a[1]); return 0x00ab0000 + gd_r(0, 99); }
static s32 gd_text(u32 ecx, const u32 *a) { gd_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * gd_canon(a[4]) + 13 * a[5]); return 0; }
static s32 gd_run(u32 ecx, const u32 *a) { for (int i = 0; i < 8; i++) { gd_mix(a[i]); if (a[i] == END) break; } return 0; }
static s32 gd_regkey(u32 ecx, const u32 *a) { gd_mix(gd_canon(a[0])); for (int i = 1; i < 24; i++) { gd_mix(a[i]); if (!a[i]) break; } return 0; }
static s32 gd_set(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx)); for (int i = 0; i < 7; i++) { gd_mix(gd_canon(a[i])); ((u32 *)ecx)[i] = a[i]; } ((u32 *)ecx)[7] = 0x7777; return (s32)ecx; }   /* (the stub fills the whole event) */
static s32 gd_push(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx)); for (int i = 0; i < 8; i++) gd_mix(gd_canon(a[i])); return 0; }
static s32 gd_key(u32 ecx, const u32 *a) { gd_mix(3); static const char k[] = "YyOoJjnx"; return (s32)(gd_word() & ~0xffu) | (u8)k[gd_r(0, 7)]; }
/* a gump found, or none (never none after the 7fffffff search, which the
   original reads unchecked) */
static s32 gd_find(u32 ecx, const u32 *a) {
  gd_mix(gd_canon(a[0]) + 3 * a[1] + 5 * a[2] + 7 * a[3]);
  int k = gd_r(0, 3);
  *(u8 *P32 *)a[0] = k == 3 && a[2] != 0x7fffffff ? 0 : g_gd_found[k % 3];
  return 0;
}
static const u32 g_gd_globs[] = {
  0x0049f97c, 0x004a9720, 0x004a95d0, 0x0049f280, 0x0049f278, 0x0049f27c, 0x004a3a94, 0x0049f744, 0x004a11cc, 0x004b19a4,
  0x004a7b4c, 0x004ab84c, 0x004a1158, 0x004a115c, 0x004a1160, 0x004a1164, 0x004a1168, 0x004a116c, 0x004a9f88, 0x004a4044,
  0x0049f270, 0x0049f288, 0x004a3580, 0x004a3594, 0x004a3578, 0x004a7dfc, 0x004a5180, 0x004a5184, 0x004a4048, 0x004ab860,
  0x004ab7b0, 0x004a7b74, 0x004a7b78, 0x004b2000, 0x004b2004, 0x004b2008, 0x004b200c,
  0x004aba08, 0x004aba0c, 0x004aba10, 0x004ab840, 0x004ab844, 0x004ab848,
};
enum { NGD = sizeof g_gd_globs / sizeof g_gd_globs[0] };
static u32 gd_state(void) {
  u32 h = 0;
  for (int i = 0; i < NGD; i++) h = h * 31 + *(u32 *)g_gd_globs[i];
  for (int i = 0; i < 0x100; i++) h = h * 31 + ((s32 *)0x004aba08)[i];
  for (int i = 0; i < 0x60; i++) h = h * 31 + ((s32 *)0x004ab840)[i];
  for (int i = 0; i < 0x60; i += 4) h = h * 31 + *(u32 *)(g_gd_g + i) + 3 * *(u32 *)(g_gd_top + i);
  for (int i = 0; i < 0x40; i += 4) h = h * 31 + *(u32 *)(g_gd_ptr + i);
  for (int i = 0; i < 0x100; i++) h = h * 31 + (u8)g_gd_buf[i];
  return h;
}
static int t_gumpdebug(void) {
  static const TraceDef defs[] = {
    {0x00490810, 1, 0, 1, 0, 0, gd_f1}, {0x0049ab30, 0, 0, 1, 0, 0, gd_getche}, {0x004911c0, 1, 0, 1, 0, 0, gd_tolower},
    {0x004912b0, 3, 0, 1, 0, 0, gd_sscanf}, {0x00491000, 1, 0, 1, 0, 0, gd_printf}, {0x004913e0, 2, 0, 1, 0, 0, gd_fopen},
    {0x00491370, 2, 0, 1, 0, 0, gd_fprintf}, {0x00491300, 1, 0, 1, 0, 0, gd_f1}, {0x00490820, 2, 0, 1, 0, 0, gd_sprintf},
    {0x004753e1, 6, 0, 1, 0, 0, gd_text}, {0x00421080, 5, 0, 1, 0, 0, gd_f5}, {0x00480d4a, 0, 0, 1, 0, 0, gd_small},
    {0x00480d7e, 0, 0, 1, 0, 0, gd_small}, {0x00408800, 0, 1, 0, 0, 0, gd_count}, {0x004087d0, 0, 1, 0, 0, 0, gd_small},
    {0x004087a0, 0, 1, 0, 0, 0, gd_f0}, {0x004826d0, 0, 0, 1, 0, 0, gd_f0}, {0x0046c6e0, 0, 1, 0, 0, 0, gd_f0},
    {0x0041db50, 1, 0, 1, 0, 0, gd_f1}, {0x00458b50, 0, 1, 0, 0, 0, gd_f0}, {0x00458d00, 1, 1, 0, 0, 0, gd_f1},
    {0x00481540, 1, 0, 1, 0, 0, gd_regkey}, {0x004812a0, 0, 1, 0, 0, 0, gd_small}, {0x004812c0, 0, 1, 0, 0, 0, gd_small},
    {0x00401200, 4, 0, 1, 0, 0, gd_find}, {0x004012b0, 4, 0, 1, 0, 0, gd_find}, {0x00470930, 2, 0, 1, 0, 0, gd_f2},
    {0x00482650, 7, 1, 0, 0, 0, gd_set}, {0x00482690, 0, 1, 0, 0, 0, gd_f0}, {0x00481a00, 8, 1, 0, 0, 0, gd_push},
    {0x00436480, 0, 0, 1, 0, 0, gd_run}, {0x00439370, 1, 1, 0, 0, 0, gd_f1}, {0x004393f0, 0, 1, 0, 0, 0, gd_f0},
    {0x00407f90, 1, 1, 0, 0, 0, gd_f1}, {0x00482920, 0, 0, 1, 0, 0, gd_f0}, {0x00482f90, 0, 0, 1, 0, 0, gd_key},
    {0x00402fe0, 1, 0, 1, 0, 0, gd_f1}, {0x00401360, 3, 1, 0, 0, 0, gd_this3}, {0x004013c0, 0, 1, 0, 0, 0, gd_f0},
    {0x004113b0, 1, 0, 1, 0, 0, gd_readline}, {0x00411b00, 0, 0, 1, 0, 0, gd_f0}, {0x00411e80, 0, 0, 1, 0, 0, gd_f0},
    {0x00411650, 0, 1, 0, 0, 0, gd_f0}, {0x004121b0, 0, 1, 0, 0, 0, gd_f0}, {0x004826a0, 0, 1, 0, 0, 0, gd_bool0},
    {0, 0, 1, 0, 0, 0, gd_f0},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpdebug_hooks / sizeof gumpdebug_hooks[0] - 1 };
  static TraceDef wd[ND];
  static u32 keep[NGD], keep_tab[0x100 + 0x60];
  for (int i = 0; i < NGD; i++) keep[i] = *(u32 *)g_gd_globs[i];
  for (int i = 0; i < 0x100; i++) keep_tab[i] = ((u32 *)0x004aba08)[i];
  for (int i = 0; i < 0x60; i++) keep_tab[0x100 + i] = ((u32 *)0x004ab840)[i];
  g_gd_ovt[1] = (u32)g_trace_thunks[ND - 1];
  *(u32 *P32 *)g_gd_obj = g_gd_ovt;
  int bad = 0;
  for (int it = 0; it < 7000; it++) {
    const Hook *hk = &gumpdebug_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gd_seed = seed; g_gd_fold = 0; g_gd_ncalls = 0;
      for (int i = 0; i < 0x60; i += 4) { *(u32 *)(g_gd_g + i) = gd_rand() & 1 ? (u32)gd_r(-1, 9) : gd_word(); *(u32 *)(g_gd_top + i) = gd_word(); }
      for (int i = 0; i < 0x20; i += 4) { *(u32 *)(g_gd_fonts + i) = gd_word(); *(u32 *)(g_gd_view + i) = (u32)gd_r(0, 480); }
      for (int i = 0; i < 0x40; i += 4) *(u32 *)(g_gd_ptr + i) = gd_rand() & 1 ? (u32)gd_r(0, 1) : gd_word();
      for (int k = 0; k < 3; k++) for (int i = 0; i < 0x40; i += 4) *(u32 *)(g_gd_found[k] + i) = (u32)gd_r(0, 0x40);
      for (int k = 0; k < 3; k++) if (gd_rand() & 1) { static const u8 ids[] = {0x11, 7, 3, 5, 8, 0xc, 0x31}; I32(g_gd_found[k], 0xc) = ids[gd_r(0, 6)]; }
      for (int i = 0; i < 0x100; i++) g_gd_buf[i] = (char)gd_rand();
      I32(g_gd_bm, 4) = gd_r(300, 640); I32(g_gd_bm, 8) = gd_r(200, 480);
      *(u8 *P32 *)g_gd_view = g_gd_bm;
      for (int i = 0; i < NGD; i++) *(u32 *)g_gd_globs[i] = gd_rand() & 1 ? (u32)gd_r(-1, 11) : gd_word();
      for (int i = 0; i < 0x100; i++) ((u32 *)0x004aba08)[i] = gd_word();
      for (int i = 0; i < 0x60; i++) ((u32 *)0x004ab840)[i] = gd_word();
      SCREEN = g_gd_view; FONTS = g_gd_fonts; POINTER = g_gd_ptr; GLOBAL(0x004a7dfc, u8 *P32) = g_gd_obj;
      LANGUAGE = gd_r(0, 3); SCREEN_NO = gd_r(2, 9); DETAIL = gd_rand() & 1 ? (u32)gd_r(0x10, 0x95) : gd_word();
      GLOBAL(0x004a3a94, u32) = gd_rand() & 1 ? 0 : 1; GLOBAL(0x004a3578, u32) = gd_rand() & 1 ? 0 : 1;
      STACK_TOP = gd_r(0, 3); STACK[STACK_TOP] = gd_rand() % 8 ? g_gd_top : 0;
      if (!STACK[STACK_TOP] && (x == 0x00411890 || x == 0x00411b00)) STACK[STACK_TOP] = g_gd_top;   /* (writes through it unchecked) */
      for (int i = 0; i < 8; i++) g_gd_ev[i] = gd_rand() & 1 ? (u32)gd_r(-1, 3) : gd_word();
      if (gd_rand() & 3) g_gd_ev[1] = 1;
      if (gd_rand() & 3) {
        static const u16 keys[] = {0x812, 0x813, 0x816, 0x818, 0x820, 0x821, 0x823, 0x82e, 0x82f, 0x830, 0x831, 0x83b, 0x841, 0x842,
                                   0x1c, 0xf, 0x20f, 0x432, 0x448, 0x450, 0x44b, 0x44d, 0x803, 0x805, 0x819, 0x81f, 0x824, 0x825, 0x82d, 0x832, 0x848, 0x850, 0x851};
        g_gd_ev[3] = keys[gd_r(0, sizeof keys / 2 - 1)];
      }
      if (x == 0x004121c0 && gd_rand() % 3 == 0) {   /* quit asked, the memory display stepped, the focus searches on screen 8 */
        static const u16 k2[] = {0x82d, 0x82e, 0x0f, 0x20f};
        g_gd_ev[1] = 1; g_gd_ev[3] = k2[gd_r(0, 3)]; DBG_MEM = gd_r(0, 3); LANGUAGE = gd_r(0, 2);
        if (gd_rand() & 1) { SCREEN_NO = 8; for (int k = 0; k < 3; k++) if (gd_rand() & 1) I32(g_gd_found[k], 0xc) = 0x31; }
      }
      if (x == 0x00411890 && gd_rand() % 3 == 0) { g_gd_ev[1] = 1; g_gd_ev[3] = 0x82e; DBG_MEM = gd_r(0, 3); }   /* (the memory display's three states) */
      /* (the quit key on an empty top writes through it unchecked) */
      if (x == 0x004121c0 && g_gd_ev[3] == 0x82d && !STACK[STACK_TOP]) STACK[STACK_TOP] = g_gd_top;
      if (x == 0x004121c0 && g_gd_ev[3] == 0x824 && !STACK[STACK_TOP]) STACK[STACK_TOP] = g_gd_top;
      if (x == 0x00411890 && !STACK[STACK_TOP]) STACK[STACK_TOP] = g_gd_top;
      s32 a0 = gd_r(-1, 9);
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x004113b0: r = ((u32(__cdecl *)(char *))fn)(g_gd_buf); r = r ? r - (u32)g_gd_buf + 1 : 0; break;
        case 0x00411570: case 0x004120e0: r = ((u32(__thiscall *)(u8 *, u8 *, s32))fn)(g_gd_g, g_gd_parent, a0); break;
        case 0x00411630: case 0x00412190: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_gd_g, (u32)gd_r(0, 3)); break;
        case 0x00411650: case 0x004121b0: ((void(__fastcall *)(u8 *))fn)(g_gd_g); break;
        case 0x00411660: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_gd_g, gd_r(0, 300), gd_r(0, 200)); break;
        case 0x00411b00: case 0x00411e80: ((void(__cdecl *)(void))fn)(); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gd_g, g_gd_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gd_state(); rv[s] = r; fo[s] = g_gd_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < NGD; i++) *(u32 *)g_gd_globs[i] = keep[i];
  for (int i = 0; i < 0x100; i++) ((u32 *)0x004aba08)[i] = keep_tab[i];
  for (int i = 0; i < 0x60; i++) ((u32 *)0x004ab840)[i] = keep_tab[0x100 + i];
  return bad;
}
const Test gumpdebug_tests[] = {{"debug gumps", t_gumpdebug}, {0}};
#else
const Test gumpdebug_tests[] = {{0}};
#endif
