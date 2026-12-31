/* The briefing gump (vtable 49bac0, on the list gump): the mission lists
   of a SIM_ file (DEF_ +c0 names at +c4 / numbers at +c8; BLK_ +cc at
   +d0 / +d4, only the flagged ones kept; ALT_ +d8 at +dc / +e0) in rows
   of +ac = 21 bytes; list +a8 (+b0 rows, first shown +b8, selected +b4);
   +194 shows the selected mission's briefing text from the BRF_ form of
   the file held in memory (+f0 file, +e4 block). 4a11d0 is a mission
   number being shown, -1 none. Ported from the assembly (WC3W.EXE
   416b80-417ef6). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

#define SRC_GC ((const char *)0x004a19d0)
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define SHOWN GLOBAL(0x004a11d0, s32)
#define WHITE ((u8 *)0x004aa650)
#define GREY ((u8 *)0x004aa750)
#define FMT_S ((const char *)0x004a05a4)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define Font_Height ORIG(0x00475218, s32(__cdecl *)(u8 *))
#define IffFile_ctor ORIG(0x004834e0, u8 *(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_ReadString ORIG(0x004839a0, void(__thiscall *)(u8 *, char *))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, u32, u32, u32))
#define MemBlock_ctor ORIG(0x00484760, void(__fastcall *)(u8 *))
#define MemBlock_dtor ORIG(0x00484780, void(__fastcall *)(u8 *))
#define MemBlock_Alloc ORIG(0x004847c0, void(__thiscall *)(u8 *, u32))
#define MemBlock_484830 ORIG(0x00484830, void(__thiscall *)(u8 *, s32))
#define File_ReadMemBlock ORIG(0x004860a0, void(__thiscall *)(u8 *, u8 *, u32))
#define File_OpenMemBlock ORIG(0x00486020, void(__thiscall *)(u8 *, const char *, u8 *))
#define Int_ToTag4 ORIG(0x00436720, u32(__cdecl *)(s32))
#define GameFlags_Get ORIG(0x00407d00, s32(__cdecl *)(s32))
#define Gump_RegisterKey ORIG(0x00481540, void(__cdecl *)(u8 *, s32, s32))
#define Gump_ScreenLeft ORIG(0x004812a0, s32(__fastcall *)(u8 *))
#define Gump_ScreenTop ORIG(0x004812c0, s32(__fastcall *)(u8 *))
#define GumpEvent_IsButton1Down ORIG(0x004826a0, s32(__fastcall *)(u32 *))
#define Gump_ContainsPoint ORIG(0x004813c0, s32(__thiscall *)(u8 *, u32 *))
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define ListGump_ctor ORIG(0x00414ee0, u8 *(__thiscall *)(u8 *, u8 *, u8 *, s32, u32))
#define ListGump_dtor ORIG(0x00415060, void(__fastcall *)(u8 *))
#define X_BriefDtor ORIG(0x00417160, void(__fastcall *)(u8 *))

static void sound(u32 id) { if (!SND_MUTED) Snd_Play(SND, (s32)id, 0x8000, SND_VOLUME, 0); }
static void skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }
static void text(s32 x, s32 y, const char *s) { DrawText(SCREEN, x, y, I32(FONTS, 0x18), s, WHITE); }
static void fail(u8 *f, u32 msg, s32 line) { File_Close(f); FatalError((const char *)msg, SRC_GC, line); }
/* the number table of the list shown */
static s32 *numbers(u8 *g) {
  if (P(g, 0xc4) == P(g, 0xa8)) return (s32 *)P(g, 0xc8);
  return (s32 *)(P(g, 0xd0) == P(g, 0xa8) ? P(g, 0xd4) : P(g, 0xe0));
}

/* 00416b80 */
u8 *__thiscall BriefingGump_ctor(u8 *g, u8 *f0, u8 *parent, s32 id) {
  u8 f[0xa4], f2[0x80];
  char path[0x50], path2[0x50];
  ListGump_ctor(g, f0, parent, id, 0x302);
  MemBlock_ctor(g + 0xe4);
  IffFile_ctor(g + 0xf0);
  *(u32 *)g = 0x0049bac0;
  Gump_RegisterKey(g, 0x39, 0);
  IffFile_ctor(f);
  I32(f2, 0x78) = 0; I32(f2, 0x7c) = 0; I32(f2, 0x6c) = 0;
  f2[0x4f] = 0; f2[0] = 0; f2[0x74] = 0;
  I32(g, 0xac) = 0x15;
  for (int o = 0xc0; o <= 0xe0; o += 4) I32(g, o) = 0;
  if (LANGUAGE == 0) Path_Build(path, 0x004aa4c0, 0x004a1fcc, 0x0049fb18);
  else if (LANGUAGE == 2) Path_Build(path, 0x004aa4c0, 0x004a1fc0, 0x0049fb18);
  else if (LANGUAGE == 1) Path_Build(path, 0x004aa4c0, 0x004a1fb4, 0x0049fb18);
  File_Open(f, path, 1, 1, 0);
  if (!FindForm(f, 0x5f4d4953, 0)) fail(f, 0x004a1f7c, 0xff9);
  if (!FindChunk(f, 0x5f464544, 0)) fail(f, 0x004a1f3c, 0xfff);
  I32(g, 0xc0) = File_ReadLong(f);
  if (I32(g, 0xc0) > 0) {
    P(g, 0xc4) = Mem_Alloc(I32(g, 0xc0) * 21);
    P(g, 0xc8) = op_new(I32(g, 0xc0) * 4);
    for (s32 i = 0; i < I32(g, 0xc0); i++) {
      File_Read(f, P(g, 0xc4) + 21 * i, 0x15);
      ((s32 *)P(g, 0xc8))[i] = File_ReadLong(f);
    }
  }
  skip(f);
  if (!FindChunk(f, 0x5f4b4c42, 0)) fail(f, 0x004a1efc, 0x1019);
  I32(g, 0xcc) = File_ReadLong(f);
  if (I32(g, 0xcc) > 0) {
    P(g, 0xd0) = Mem_Alloc(I32(g, 0xcc) * 21);
    P(g, 0xd4) = op_new(I32(g, 0xcc) * 4);
    s32 n = 0;
    for (s32 i = 0; i < I32(g, 0xcc); i++) {
      if (GameFlags_Get(i)) {
        File_Read(f, P(g, 0xd0) + 21 * n, 0x15);
        ((s32 *)P(g, 0xd4))[n++] = File_ReadLong(f);
      } else I32(f, 0x60) += 0x19;
    }
    I32(g, 0xcc) = n;
    if (!n) {
      Mem_Free(P(g, 0xd0));
      P(g, 0xd0) = 0;
      op_delete(P(g, 0xd4));
      P(g, 0xd4) = 0;
    }
  }
  skip(f);
  if (!FindChunk(f, 0x5f544c41, 0)) fail(f, 0x004a1ebc, 0x104b);
  I32(g, 0xd8) = File_ReadLong(f);
  if (I32(g, 0xd8) > 0) {
    P(g, 0xdc) = Mem_Alloc(I32(g, 0xd8) * 21);
    P(g, 0xe0) = op_new(I32(g, 0xd8) * 4);
    for (s32 i = 0; i < I32(g, 0xcc); i++) {   /* (counts the BLK_ list) */
      File_Read(f, P(g, 0xdc) + 21 * i, 0x15);
      ((s32 *)P(g, 0xe0))[i] = File_ReadLong(f);
    }
  }
  skip(f);
  IffFile_ExitForm(f);
  File_Close(f);
  P(g, 0xa8) = P(g, 0xc4);
  I32(g, 0xb0) = I32(g, 0xc0);
  Path_Build(path2, 0x004aa4c0, LANGUAGE == 2 ? 0x004a1eb0 : LANGUAGE == 1 ? 0x004a1ea4 : 0x004a1e9c, 0x0049fb18);
  File_Open(f2, path2, 1, 1, 0);
  MemBlock_Alloc(g + 0xe4, I32(f2, 0x64));
  File_ReadMemBlock(f2, g + 0xe4, I32(f2, 0x64));
  MemBlock_484830(g + 0xe4, 1);
  File_Close(f2);
  File_OpenMemBlock(g + 0xf0, path2, g + 0xe4);
  if (!FindForm(g + 0xf0, 0x5f465242, 0)) fail(g + 0xf0, 0x004a1e74, 0x1086);
  File_Close(f2);
  I32(g, 0x194) = 0;
  File_dtor(f2);
  File_dtor(f);
  return g;
}
/* 00417160 */
void __fastcall BriefingGump_dtor(u8 *g) {
  *(u32 *)g = 0x0049bac0;
  for (int o = 0xc4; o <= 0xdc; o += 0xc) {
    if (P(g, o)) { Mem_Free(P(g, o)); P(g, o) = 0; }
    if (P(g, o + 4)) { op_delete(P(g, o + 4)); P(g, o + 4) = 0; }
  }
  P(g, 0xa8) = 0;
  File_Close(g + 0xf0);
  SHOWN = -1;
  File_dtor(g + 0xf0);
  MemBlock_dtor(g + 0xe4);
  ListGump_dtor(g);
}
/* 00417140 */
u8 *__thiscall BriefingGump_Destroy(u8 *g, u32 flags) {
  X_BriefDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00417260: the mission number shown, the briefing, or the list */
void __thiscall BriefingGump_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  s32 y = Gump_ScreenTop(g) + 2;
  s32 x = Gump_ScreenLeft(g) + 2;
  if (SHOWN != -1) {
    if (LANGUAGE == 0) { crt_sprintf(buf, (const char *)0x004a2060, SHOWN); text(0x70, 0xf5, buf); }
    else if (LANGUAGE == 2) { crt_sprintf(buf, (const char *)0x004a2054, SHOWN); text(0xa2, 0xf5, buf); }
    else if (LANGUAGE == 1) { crt_sprintf(buf, (const char *)0x004a2044, SHOWN); text(0xa2, 0xf5, buf); }
    return;
  }
  if (I32(g, 0x194)) {
    crt_sprintf(buf, FMT_S, P(g, 0xa8) + I32(g, 0xac) * I32(g, 0xb4));
    text(x, y, buf);
    y = Font_Height(P(FONTS, 0x18)) + y + 0xf;
    u8 *bf = g + 0xf0;
    if (!FindChunk(bf, Int_ToTag4(numbers(g)[I32(g, 0xb4)]), 0)) {
      if (LANGUAGE == 0) {
        crt_sprintf(buf, (const char *)0x004a2038); text(0x98, 0xda, buf);
        crt_sprintf(buf, (const char *)0x004a202c); text(0x9d, 0xf8, buf);
      } else if (LANGUAGE == 2) {
        crt_sprintf(buf, (const char *)0x004a2024); text(0xd2, 0xda, buf);
        crt_sprintf(buf, (const char *)0x004a2018); text(0xca, 0xf8, buf);
      } else if (LANGUAGE == 1) {
        crt_sprintf(buf, (const char *)0x004a2010); text(0xcb, 0xda, buf);
        crt_sprintf(buf, (const char *)0x004a2004); text(0x9d, 0xf8, buf);
        crt_sprintf(buf, (const char *)0x004a1ff8); text(0xa3, 0x116, buf);
      }
      return;
    }
    s32 n = File_ReadLong(bf);
    for (; n > 0; n--) {
      File_ReadString(bf, buf);
      DrawText(SCREEN, x, y, I32(g, 0xa0), buf, WHITE);
      y += I32(g, 0xa4) + 1;
    }
    skip(bf);
    return;
  }
  if (!I32(g, 0xbc)) return;
  char *b = (char *)op_new(I32(g, 0xac));
  if (P(g, 0xa8)) {
    s32 first = I32(g, 0xb8);
    s32 end = I32(g, 0xb0) <= I32(g, 0xbc) ? first + I32(g, 0xb0) : I32(g, 0xbc) + first;
    for (s32 i = first; i < end; i++) {
      crt_sprintf(b, FMT_S, P(g, 0xa8) + I32(g, 0xac) * i);
      DrawText(SCREEN, x, y, I32(g, 0xa0), b, I32(g, 0xb4) != i ? GREY : WHITE);
      y += I32(g, 0xa4) + 1;
    }
  } else {
    sound(0xeaea001b);
    if (LANGUAGE == 0) {
      crt_sprintf(b, (const char *)0x004a1fec); text(0x98, 0xda, b);
      crt_sprintf(b, (const char *)0x004a202c); text(0x9f, 0xf8, b);
    } else if (LANGUAGE == 2) {
      crt_sprintf(b, (const char *)0x004a2024); text(0xbc, 0xda, b);
      crt_sprintf(b, (const char *)0x004a1fe4); text(0xbb, 0xf8, b);
    } else if (LANGUAGE == 1) {
      crt_sprintf(b, (const char *)0x004a1fd4); text(0x98, 0xda, b);
      crt_sprintf(b, (const char *)0x004a1ff8); text(0xae, 0xf8, b);
    }
  }
  op_delete(b);
  if (!I32(g, 0x78)) I32(g, 0x40) = 0;
}
/* the shown number cleared, or the briefing toggled; 1 when toggled */
static int toggle(u8 *g) {
  if (SHOWN != -1) {
    SHOWN = -1;
    sound(0xeaea001d);
    I32(g, 0x40) = 1;
    return 0;
  }
  if (!P(g, 0xa8)) { sound(0xeaea001b); return 0; }
  I32(g, 0x194) = I32(g, 0x194) == 0;
  sound(0xeaea001d);
  return 1;
}
/* 00417920: a click picks the row under the pointer */
void __thiscall BriefingGump_OnButton1Down(u8 *g, u32 *ev) {
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev)) return;
  if (!toggle(g)) return;
  if (I32(g, 0x194)) {
    s32 sel = I32(g, 0xb8) + ((s32)ev[2] - I32(g, 0x94)) / (I32(g, 0xa4) + 1);
    I32(g, 0xb4) = sel;
    if (I32(g, 0xb0) < I32(g, 0xbc) && I32(g, 0xb0) - 1 < sel) I32(g, 0xb4) = I32(g, 0xb0) - 1;
    else if (I32(g, 0xbc) + I32(g, 0xb8) - 1 < sel) I32(g, 0xb4) = I32(g, 0xbc) + I32(g, 0xb8) - 1;
  }
  I32(g, 0x40) = 1;
}
/* 00417a60: space */
void __thiscall BriefingGump_OnKey(u8 *g, u32 *ev) {
  if (ev[1] != 1 || ev[3] != 0x39) return;
  if (toggle(g)) I32(g, 0x40) = 1;
}
/* 00417b40: scroll up 9 / down 10 by ev[2] */
void __thiscall BriefingGump_OnMessage(u8 *g, u32 *ev) {
  if (ev[3] != 0xffffffffu) return;
  if (ev[1] != 9 && ev[1] != 10) { ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x50))(g, ev); return; }
  if (SHOWN != -1) { SHOWN = -1; I32(g, 0x40) = 1; return; }
  s32 rows = I32(g, 0xbc), d = (s32)ev[2];
  if (!rows || d < 0) return;
  if (ev[1] == 9) {
    if (!I32(g, 0xb8)) {
      I32(g, 0xb4) -= d;
      if (I32(g, 0xb4) < 0) I32(g, 0xb4) = 0;
    } else {
      I32(g, 0xb8) -= d;
      if (I32(g, 0xb8) < 0) I32(g, 0xb8) = 0;
      if (I32(g, 0xb4) > I32(g, 0xb8) + rows - 1) I32(g, 0xb4) = I32(g, 0xb8) + rows - 1;
    }
  } else {
    s32 n = I32(g, 0xb0), first = I32(g, 0xb8);
    if (n - first == rows || (!first && n < rows)) {
      I32(g, 0xb4) += d;
      if (n - 1 < I32(g, 0xb4)) I32(g, 0xb4) = n - 1;
    } else {
      I32(g, 0xb8) = first + d;
      if (first + d + rows - 1 > n - 1) I32(g, 0xb8) = n - rows;
      if (I32(g, 0xb4) < I32(g, 0xb8)) I32(g, 0xb4) = I32(g, 0xb8);
    }
  }
  I32(g, 0x40) = 1;
}
/* 00417cc0: 22..24 pick a list, 25 runs the selected mission */
void __thiscall BriefingGump_OnCommand(u8 *g, u32 *ev) {
  if (ev[3] != 0xffffffffu || ev[1] - 0x22 > 3) return;
  if (ev[1] != 0x25) {
    int o = ev[1] == 0x22 ? 0xc4 : ev[1] == 0x23 ? 0xd0 : 0xdc;
    if (!SND_MUTED && P(g, 0xa8) != P(g, o) && P(g, o)) Snd_Play(SND, (s32)0xeaea0014, 0x8000, SND_VOLUME, 0);
    SHOWN = -1;
    P(g, 0xa8) = P(g, o);
    I32(g, 0xb0) = I32(g, o - 4);
    I32(g, 0x40) = 1;
    I32(g, 0xb8) = 0;
    I32(g, 0x194) = 0;
    return;
  }
  if (SHOWN != -1) { SHOWN = -1; I32(g, 0x40) = 1; return; }
  if (!P(g, 0xa8)) { sound(0xeaea001b); return; }
  GLOBAL(0x004ab8dc, s32) = numbers(g)[I32(g, 0xb4)];
  GLOBAL(0x004ab8d8, s32) = GLOBAL(0x004a3584, s32);
  GLOBAL(0x004a3590, s32) = 4;
  GLOBAL(0x004a3580, s32) = 3;
  GLOBAL(0x004a3594, s32) = 1;
}

const Hook gumpbrief_hooks[] = {
  {0x00416b80, (void *)BriefingGump_ctor, "BriefingGump_ctor"},
  {0x00417140, (void *)BriefingGump_Destroy, "BriefingGump_Destroy"},
  {0x00417160, (void *)BriefingGump_dtor, "BriefingGump_dtor"},
  {0x00417260, (void *)BriefingGump_Draw, "BriefingGump_Draw"},
  {0x00417920, (void *)BriefingGump_OnButton1Down, "BriefingGump_OnButton1Down"},
  {0x00417a60, (void *)BriefingGump_OnKey, "BriefingGump_OnKey"},
  {0x00417b40, (void *)BriefingGump_OnMessage, "BriefingGump_OnMessage"},
  {0x00417cc0, (void *)BriefingGump_OnCommand, "BriefingGump_OnCommand"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gb_seed, g_gb_fold, g_gb_ev[8], g_gb_vt[24];
static u8 g_gb_g[0x1a0], g_gb_f[0xa0], g_gb_pool[8][0x100], g_gb_fonts[0x20], g_gb_parent[4];
static int g_gb_na;
static u32 gb_rand(void) { g_gb_seed = g_gb_seed * 1103515245u + 12345u; return g_gb_seed >> 8; }
static s32 gb_r(s32 lo, s32 hi) { return lo + (s32)(gb_rand() % (u32)(hi - lo + 1)); }
static u32 gb_word(void) { return ((gb_rand() << 8) ^ gb_rand()) | 0x10000000u; }
static u32 gb_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gb_mix(u32 v) { g_gb_fold = g_gb_fold * 31 + v; }
static s32 gb_fold_n(u32 ecx, const u32 *a, int n) { u32 v = gb_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gb_canon(a[i]); gb_mix(v); return (s32)gb_word(); }
static s32 gb_f0(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 0); }
static s32 gb_f1(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 1); }
static s32 gb_f2(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 2); }
static s32 gb_f3(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 3); }
static s32 gb_f4(u32 ecx, const u32 *a) { return gb_fold_n(ecx, a, 4); }
static s32 gb_this0(u32 ecx, const u32 *a) { gb_fold_n(ecx, a, 0); return (s32)ecx; }
static s32 gb_this4(u32 ecx, const u32 *a) { gb_fold_n(ecx, a, 4); return (s32)ecx; }
static s32 gb_bool(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * gb_canon(a[0])); return gb_rand() % 3 ? (s32)gb_word() : 0; }
static s32 gb_bool0(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx)); return gb_rand() % 3 ? (s32)gb_word() : 0; }
static s32 gb_find(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * a[0] + 5 * a[1]); return gb_rand() % 5 ? 1 : 0; }
static s32 gb_small(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx)); return gb_r(0, 300); }
static s32 gb_open(u32 ecx, const u32 *a) {
  gb_mix(gb_canon(ecx) + 3 * gb_canon(a[0]) + 5 * a[1] + 7 * a[2] + 11 * a[3]);
  I32(ecx, 0x60) = gb_r(0, 99); I32(ecx, 0x64) = gb_r(0, 999); I32(ecx, 0x90) = gb_r(0, 0x30); I32(ecx, 0x94) = gb_r(0, 999);
  return 1;
}
/* reads show where the file is */
static s32 gb_long(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 7 * (u32)I32(ecx, 0x60)); I32(ecx, 0x60) += 4; return gb_r(-1, 6); }   /* (counts index 0x100-byte buffers) */
static s32 gb_read(u32 ecx, const u32 *a) {
  gb_mix(gb_canon(ecx) + 7 * (u32)I32(ecx, 0x60) + 3 * gb_canon(a[0]) + 5 * a[1]);
  I32(ecx, 0x60) += (s32)a[1];
  for (u32 i = 0; i < a[1]; i++) ((u8 *)a[0])[i] = (u8)gb_rand();
  return (s32)a[1];
}
static s32 gb_rstr(u32 ecx, const u32 *a) { gb_mix(gb_canon(ecx) + 3 * gb_canon(a[0])); ((u8 *)a[0])[0] = (u8)gb_rand(); ((u8 *)a[0])[1] = 0; return 0; }
static s32 gb_alloc(u32 ecx, const u32 *a) { gb_mix(a[0]); return (s32)g_gb_pool[g_gb_na++ & 7]; }
static s32 gb_fatal(u32 ecx, const u32 *a) { gb_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gb_height(u32 ecx, const u32 *a) { gb_mix(a[0]); return gb_r(4, 20); }
static s32 gb_sprintf(u32 ecx, const u32 *a) {
  gb_mix(gb_canon(a[0]) + 3 * a[1]);
  if (a[1] == (u32)FMT_S || a[1] == 0x004a2060 || a[1] == 0x004a2054 || a[1] == 0x004a2044) gb_mix(a[2]);   /* (formats with an argument) */
  return 0;
}
static s32 gb_text(u32 ecx, const u32 *a) { gb_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * gb_canon(a[4]) + 13 * a[5]); return 0; }
static u32 gb_state(void) {
  u32 h = ((u32)SHOWN * 31 + (u32)g_gb_na) * 31;
  static const u32 gl[] = {0x004ab8dc, 0x004ab8d8, 0x004a3590, 0x004a3580, 0x004a3594};
  for (int i = 0; i < 5; i++) h = h * 31 + *(u32 *)gl[i];
  for (int i = 0; i < 0x1a0; i += 4) h = h * 31 + *(u32 *)(g_gb_g + i);
  for (int k = 0; k < 8; k++) for (int i = 0; i < 0x100; i += 4) h = h * 31 + *(u32 *)(g_gb_pool[k] + i);
  return h;
}
static int t_gumpbrief(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gb_fatal}, {0x00491080, 1, 0, 1, 0, 0, gb_alloc}, {0x00490810, 1, 0, 1, 0, 0, gb_f1},
    {0x00480b0b, 1, 0, 1, 0, 0, gb_alloc}, {0x00480c92, 1, 0, 1, 0, 0, gb_f1}, {0x00490820, 2, 0, 1, 0, 0, gb_sprintf},
    {0x004753e1, 6, 0, 1, 0, 0, gb_text}, {0x00475218, 1, 0, 1, 0, 0, gb_height}, {0x004834e0, 0, 1, 0, 0, 0, gb_this0},
    {0x00484090, 0, 1, 0, 0, 0, gb_f0}, {0x00483a00, 4, 1, 0, 0, 0, gb_open}, {0x00483b10, 0, 1, 0, 0, 0, gb_f0},
    {0x00483c50, 2, 1, 0, 0, 0, gb_read}, {0x00483e70, 0, 1, 0, 0, 0, gb_long}, {0x004839a0, 1, 1, 0, 0, 0, gb_rstr},
    {0x004835b0, 2, 1, 0, 0, 0, gb_find}, {0x00483830, 2, 1, 0, 0, 0, gb_find}, {0x00483950, 0, 1, 0, 0, 0, gb_f0},
    {0x00489980, 3, 1, 0, 0, 0, gb_f3}, {0x00484760, 0, 1, 0, 0, 0, gb_f0}, {0x00484780, 0, 1, 0, 0, 0, gb_f0},
    {0x004847c0, 1, 1, 0, 0, 0, gb_f1}, {0x00484830, 1, 1, 0, 0, 0, gb_f1}, {0x004860a0, 2, 1, 0, 0, 0, gb_f2},
    {0x00486020, 2, 1, 0, 0, 0, gb_f2}, {0x00436720, 1, 0, 1, 0, 0, gb_f1}, {0x00407d00, 1, 0, 1, 0, 0, gb_bool},
    {0x00481540, 3, 0, 1, 0, 0, gb_f3}, {0x004812a0, 0, 1, 0, 0, 0, gb_small}, {0x004812c0, 0, 1, 0, 0, 0, gb_small},
    {0x004826a0, 0, 1, 0, 0, 0, gb_bool0}, {0x004813c0, 1, 1, 0, 0, 0, gb_bool}, {0x00438f60, 4, 1, 0, 0, 0, gb_f4},
    {0x00414ee0, 4, 1, 0, 0, 0, gb_this4}, {0x00415060, 0, 1, 0, 0, 0, gb_f0}, {0x00417160, 0, 1, 0, 0, 0, gb_f0},
    {0, 1, 1, 0, 0, 0, gb_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpbrief_hooks / sizeof gumpbrief_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_gb_vt[0x50 / 4] = (u32)g_trace_thunks[ND - 1];
  static const u32 gl[] = {0x004ab8dc, 0x004ab8d8, 0x004a3590, 0x004a3580, 0x004a3594, 0x004a11d0, 0x004a9720, 0x004a95d0, 0x0049f280, 0x0049f278};
  u32 keep[10];
  for (int i = 0; i < 10; i++) keep[i] = *(u32 *)gl[i];
  int bad = 0;
  for (int it = 0; it < 8000; it++) {
    const Hook *hk = &gumpbrief_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gb_seed = seed; g_gb_fold = 0; g_gb_na = 0;
      for (int i = 0; i < 0x1a0; i += 4) *(u32 *)(g_gb_g + i) = gb_rand() & 1 ? (u32)gb_r(-1, 9) : gb_word();
      *(u32 *P32 *)g_gb_g = g_gb_vt;
      for (int k = 0; k < 8; k++) for (int i = 0; i < 0x100; i += 4) *(u32 *)(g_gb_pool[k] + i) = gb_word();
      for (int o = 0xc4; o <= 0xe0; o += 4) P(g_gb_g, o) = g_gb_pool[(o - 0xc4) / 4];
      for (int o = 0xc4; o <= 0xdc; o += 0xc) if (gb_rand() % 4 == 0) P(g_gb_g, o) = 0;
      if (x == 0x00417160) for (int o = 0xc8; o <= 0xe0; o += 0xc) if (gb_rand() & 1) P(g_gb_g, o) = 0;
      int pick = gb_r(0, 4);
      P(g_gb_g, 0xa8) = pick < 3 ? P(g_gb_g, 0xc4 + 0xc * pick) : pick == 3 ? 0 : g_gb_pool[7];
      for (int o = 0xc0; o <= 0xd8; o += 0xc) I32(g_gb_g, o) = gb_r(0, 6);
      I32(g_gb_g, 0xac) = gb_r(1, 21); I32(g_gb_g, 0xa4) = gb_r(0, 12); I32(g_gb_g, 0xb4) = gb_r(0, 5);
      I32(g_gb_g, 0xb0) = gb_r(0, 8); I32(g_gb_g, 0xb8) = gb_r(0, 8); I32(g_gb_g, 0xbc) = gb_rand() & 3 ? gb_r(0, 8) : 0;
      I32(g_gb_g, 0x194) = gb_rand() & 1 ? 0 : (s32)gb_word();
      I32(g_gb_g, 0x150) = gb_r(0, 99); I32(g_gb_g, 0x180) = gb_r(0, 0x30); I32(g_gb_g, 0x184) = gb_r(0, 999);
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_gb_fonts + i) = gb_word();
      FONTS = g_gb_fonts; LANGUAGE = gb_r(0, 3); SND_MUTED = gb_rand() % 3 ? 0 : 1; SND_VOLUME = gb_r(1, 10);
      SHOWN = gb_rand() & 1 ? -1 : gb_r(0, 99);
      for (int i = 0; i < 5; i++) *(u32 *)gl[i] = gb_word();
      for (int i = 0; i < 8; i++) g_gb_ev[i] = gb_rand() & 1 ? (u32)gb_r(-1, 3) : gb_word();
      if (gb_rand() & 1) g_gb_ev[3] = gb_rand() & 1 ? 0xffffffffu : 0x39;
      if (gb_rand() & 1) g_gb_ev[1] = (u32)gb_r(0, 0x27);
      if (x == 0x00417b40 && gb_rand() % 3) {   /* scrolling, with the pick near the window's edges */
        g_gb_ev[3] = 0xffffffffu; g_gb_ev[1] = (u32)gb_r(9, 10); g_gb_ev[2] = (u32)gb_r(0, 3); SHOWN = -1;
        I32(g_gb_g, 0xb4) = gb_r(0, 12); I32(g_gb_g, 0xbc) = gb_r(1, 6);
      }
      if (gb_rand() & 1) g_gb_ev[2] = (u32)gb_r(-2, 200);
      s32 a0 = gb_r(-1, 9);
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00416b80: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, s32))fn)(g_gb_g, g_gb_f, g_gb_parent, a0); break;
        case 0x00417140: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_gb_g, (u32)gb_r(0, 3)); break;
        case 0x00417160: ((void(__fastcall *)(u8 *))fn)(g_gb_g); break;
        case 0x00417260: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_gb_g, gb_r(0, 300), gb_r(0, 200)); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gb_g, g_gb_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gb_state(); rv[s] = r; fo[s] = g_gb_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < 10; i++) *(u32 *)gl[i] = keep[i];
  return bad;
}
const Test gumpbrief_tests[] = {{"briefing gump", t_gumpbrief}, {0}};
#else
const Test gumpbrief_tests[] = {{0}};
#endif
