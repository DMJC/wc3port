/* The list gump (vtable 49b8e8, on the animation gump 402600): a CORD
   rectangle (+90..+9c) of text rows in the small font (+a0, its height
   +a4), the rows' data (+a8, +ac bytes each, +b0 of them), the top row
   (+b8), the selected row (+b4) and the rows that fit (+bc). Ported from
   the assembly (WC3W.EXE 414ee0-415365); the kill board (4158b0-415f5c). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

#define SRC_GC ((const char *)0x004a19d0)
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Font_Height ORIG(0x00475218, s32(__cdecl *)(u8 *))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define Gump_ScreenLeft ORIG(0x004812a0, s32(__fastcall *)(u8 *))
#define Gump_ScreenTop ORIG(0x004812c0, s32(__fastcall *)(u8 *))
#define GumpEvent_IsButton1Down ORIG(0x004826a0, s32(__fastcall *)(u32 *))
#define Gump_ContainsPoint ORIG(0x004813c0, s32(__thiscall *)(u8 *, u32 *))
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define X_AnimCtor2 ORIG(0x004026d0, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define X_AnimDtor ORIG(0x00402720, void(__fastcall *)(u8 *))
#define X_ListDtor ORIG(0x00415060, void(__fastcall *)(u8 *))

static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }

/* 00414ee0 */
u8 *__thiscall ListGump_ctor(u8 *g, u8 *f, u8 *parent, s32 id, u32 mask) {
  X_AnimCtor2(g, parent, id, mask);
  *(u32 *)g = 0x0049b8e8;
  if (!FindForm(f, 0x4e524353, 0)) { File_Close(f); FatalError((const char *)0x004a1c30, SRC_GC, 0xadf); }
  if (FindChunk(f, 0x44524f43, 0)) {
    I32(g, 0x90) = File_ReadLong(f);
    I32(g, 0x94) = File_ReadLong(f);
    I32(g, 0x98) = File_ReadLong(f);
    I32(g, 0x9c) = File_ReadLong(f);
    iff_skip(f);
  } else { File_Close(f); FatalError((const char *)0x0049f33c, SRC_GC, 0xaec); }
  IffFile_ExitForm(f);
  I32(g, 0x24) = I32(g, 0x90);
  I32(g, 0x28) = I32(g, 0x94);
  I32(g, 0x2c) = I32(g, 0x98);
  I32(g, 0x30) = I32(g, 0x9c);
  u8 *font = P(FONTS, 0x1c);
  P(g, 0xa0) = font;
  I32(g, 0xa4) = Font_Height(font);
  I32(g, 0xa8) = 0;
  I32(g, 0xac) = 0;
  I32(g, 0xb0) = 0;
  I32(g, 0xb8) = 0;
  I32(g, 0xb4) = 0;
  I32(g, 0xbc) = (I32(g, 0x9c) - I32(g, 0x94) - 1) / I32(g, 0xa4);
  return g;
}
/* 00415060 */
void __fastcall ListGump_dtor(u8 *g) {
  *(u32 *)g = 0x0049b8e8;
  if (P(g, 0xa8)) { Mem_Free(P(g, 0xa8)); P(g, 0xa8) = 0; }
  X_AnimDtor(g);
}
/* 00415040 */
u8 *__thiscall ListGump_Destroy(u8 *g, u32 flags) {
  X_ListDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00415090: the rows that fit, the selected one highlighted */
void __thiscall ListGump_Draw(u8 *g, s32 x_, s32 y_) {
  s32 y = Gump_ScreenTop(g) + 2, x = Gump_ScreenLeft(g) + 2;
  if (!I32(g, 0xbc) || !I32(g, 0xb0)) return;
  char *buf = (char *)op_new(I32(g, 0xac));
  s32 end = I32(g, 0xb0) <= I32(g, 0xbc) ? I32(g, 0xb8) + I32(g, 0xb0) : I32(g, 0xbc) + I32(g, 0xb8);
  for (s32 i = I32(g, 0xb8); i < end; i++) {
    crt_sprintf(buf, (const char *)0x004a05a4, P(g, 0xa8) + I32(g, 0xac) * i);
    DrawText(SCREEN, x, y, I32(g, 0xa0), buf, (u8 *)(I32(g, 0xb4) == i ? 0x004aa650 : 0x004aa750));
    y += I32(g, 0xa4) + 1;
  }
  op_delete(buf);
  if (!I32(g, 0x78)) I32(g, 0x40) = 0;
}
/* 00415190: scroll up (9) / down (10) by ev[2] rows; other messages to
   the command slot */
void __thiscall ListGump_OnMessage(u8 *g, u32 *ev) {
  if (ev[3] != 0xffffffffu) return;
  s32 t = (s32)ev[1];
  if (t == 9) {
    s32 fit = I32(g, 0xbc), d = (s32)ev[2];
    if (!fit || d < 0) return;
    if (!I32(g, 0xb8)) {
      I32(g, 0xb4) -= d;
      if (I32(g, 0xb4) < 0) I32(g, 0xb4) = 0;
    } else {
      I32(g, 0xb8) -= d;
      if (I32(g, 0xb8) < 0) I32(g, 0xb8) = 0;
      s32 lim = I32(g, 0xb8) + fit - 1;
      if (I32(g, 0xb4) > lim) I32(g, 0xb4) = lim;
    }
    I32(g, 0x40) = 1;
  } else if (t == 10) {
    s32 fit = I32(g, 0xbc), d = (s32)ev[2];
    if (!fit || d < 0) return;
    s32 n = I32(g, 0xb0), top = I32(g, 0xb8), maxtop = n - fit;
    if (maxtop == top || (top == 0 && n < fit)) {
      I32(g, 0xb4) += d;
      if (n - 1 < I32(g, 0xb4)) I32(g, 0xb4) = n - 1;
    } else {
      top += d;
      I32(g, 0xb8) = top;
      if (top + fit - 1 > n - 1) I32(g, 0xb8) = maxtop;
      if (I32(g, 0xb4) < I32(g, 0xb8)) I32(g, 0xb4) = I32(g, 0xb8);
    }
    I32(g, 0x40) = 1;
  } else ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x50))(g, ev);
}
/* 004152d0 */
void __thiscall ListGump_OnBroadcast(u8 *g, u32 *ev) { ((void(__thiscall *)(u8 *, u32 *))VT(g, 0x24))(g, ev); }
/* 004152e0: the row under the pointer selected */
void __thiscall ListGump_OnButton1Down(u8 *g, u32 *ev) {
  if (!GumpEvent_IsButton1Down(ev) || !Gump_ContainsPoint(g, ev)) return;
  if (!SND_MUTED) Snd_Play(SND, (s32)0xeaea001d, 0x8000, SND_VOLUME, 0);
  s32 top = I32(g, 0xb8);
  I32(g, 0xb4) = top + ((s32)ev[2] - I32(g, 0x94)) / (I32(g, 0xa4) + 1);
  s32 lim = I32(g, 0xbc) + top - 1;
  if (lim < I32(g, 0xb4)) I32(g, 0xb4) = lim;
  I32(g, 0x40) = 1;
}


/* ---- the kill board (vtable 49b9d8, on the animation gump): a CORD
   rectangle (+98..+a4), font +90 (height +94); the wingmen's and the
   player's kills, by language */
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define crt_strncat ORIG(0x00491400, char *(__cdecl *)(char *, const char *, u32))
#define Pilot_GetLevel ORIG(0x004078e0, s32(__cdecl *)(s32))
#define Pilot_GetKills ORIG(0x00407b70, s32(__cdecl *)(s32))
#define Pilot_GetAceKills ORIG(0x00407ba0, s32(__cdecl *)(s32))
#define Player_GetKills ORIG(0x00407c40, s32(__cdecl *)(void))
#define Player_GetAceKills ORIG(0x00407c50, s32(__cdecl *)(void))
#define Player_GetCallsign ORIG(0x00407cd0, char *(__cdecl *)(void))
#define X_KillBoardDtor ORIG(0x004159f0, void(__fastcall *)(u8 *))
#define WHITE ((u8 *)0x004aa650)
/* 004158b0 */
u8 *__thiscall KillBoardGump_ctor(u8 *g, u8 *f, u8 *parent, s32 id, u32 mask) {
  X_AnimCtor2(g, parent, id, mask);
  *(u32 *)g = 0x0049b9d8;
  if (!FindForm(f, 0x4e524353, 0)) { File_Close(f); FatalError((const char *)0x004a1c30, SRC_GC, 0xcf8); }
  if (FindChunk(f, 0x44524f43, 0)) {
    I32(g, 0x98) = File_ReadLong(f);
    I32(g, 0x9c) = File_ReadLong(f);
    I32(g, 0xa0) = File_ReadLong(f);
    I32(g, 0xa4) = File_ReadLong(f);
    iff_skip(f);
  } else { File_Close(f); FatalError((const char *)0x0049f33c, SRC_GC, 0xd05); }
  IffFile_ExitForm(f);
  I32(g, 0x24) = I32(g, 0x98);
  I32(g, 0x28) = I32(g, 0x9c);
  I32(g, 0x2c) = I32(g, 0xa0);
  I32(g, 0x30) = I32(g, 0xa4);
  u8 *font = P(FONTS, 0x1c);
  P(g, 0x90) = font;
  I32(g, 0x94) = Font_Height(font);
  return g;
}
/* 004159f0 */
void __fastcall KillBoardGump_dtor(u8 *g) { *(u32 *)g = 0x0049b9d8; X_AnimDtor(g); }
/* 004159d0 */
u8 *__thiscall KillBoardGump_Destroy(u8 *g, u32 flags) {
  X_KillBoardDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00415a00: name, ace kills, kills per pilot, then the player and the
   total */
void __thiscall KillBoardGump_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  s32 total = 0, x0 = I32(g, 0x98) + 3, y = I32(g, 0x9c) + 3;
  s32 x1 = I32(g, 0xa0) - 0xe3, x2 = I32(g, 0xa0) - 0x6d;
  u32 font = I32(g, 0x90);
  static const u32 head[3][3] = {{0x004a1e68, 0x004a1e60, 0x004a1e58}, {0x004a1e2c, 0x004a1e24, 0x004a1e18}, {0x004a1e4c, 0x004a1e40, 0x004a1e38}};
  if (LANGUAGE >= 0 && LANGUAGE <= 2) {
    const u32 *hd = head[LANGUAGE];
    crt_sprintf(buf, (const char *)hd[0]);
    DrawText(SCREEN, x0, y, font, buf, WHITE);
    crt_sprintf(buf, (const char *)hd[1]);
    DrawText(SCREEN, x1, y, I32(g, 0x90), buf, WHITE);
    crt_sprintf(buf, (const char *)hd[2]);
    DrawText(SCREEN, x2, y, I32(g, 0x90), buf, WHITE);
  }
  y += I32(g, 0x94) + 3;
  static const u32 names[9] = {0x004a1e10, 0x004a1e04, 0, 0x004a1dfc, 0, 0x004a1df4, 0x004a1dec, 0x004a1de4, 0x004a1ddc};
  for (s32 p = 0; p < 12; p++) {
    if (Pilot_GetKills(p) == -1) continue;
    if (p == 6 && GLOBAL(0x004abc7c, s32) == 1) continue;
    if (p == 4 && (GLOBAL(0x004a3584, s32) < 0xd || GLOBAL(0x004abc78, s32) == 1)) continue;
    if ((u32)(p - 1) <= 8 && names[p - 1]) crt_sprintf(buf, (const char *)names[p - 1]);   /* (others keep the last text) */
    if (Pilot_GetLevel(p) == -1) {
      if (LANGUAGE == 0) crt_strncat(buf, (const char *)0x004a1dd0, 0xb);
      else if (LANGUAGE == 2) crt_strncat(buf, (const char *)0x004a1dc4, 7);
      else if (LANGUAGE == 1) crt_strncat(buf, (const char *)0x004a1db8, 0xb);
    }
    DrawText(SCREEN, x0, y, I32(g, 0x90), buf, WHITE);
    crt_sprintf(buf, (const char *)0x004a1428, Pilot_GetAceKills(p));
    DrawText(SCREEN, x1, y, I32(g, 0x90), buf, WHITE);
    crt_sprintf(buf, (const char *)0x004a1428, Pilot_GetKills(p));
    DrawText(SCREEN, x2, y, I32(g, 0x90), buf, WHITE);
    s32 a = Pilot_GetAceKills(p);
    a += Pilot_GetKills(p);
    total += a;
    y += I32(g, 0x94) + 3;
  }
  char *cs = Player_GetCallsign();
  if (!cs[0]) {
    if (LANGUAGE == 0) crt_sprintf(buf, (const char *)0x004a1da8);
    else if (LANGUAGE == 2) crt_sprintf(buf, (const char *)0x004a1d9c);
    else if (LANGUAGE == 1) crt_sprintf(buf, (const char *)0x004a1d88);
  } else crt_sprintf(buf, (const char *)0x004a05a4, cs);
  DrawText(SCREEN, x0, y, I32(g, 0x90), buf, WHITE);
  if (cs[0]) {
    crt_sprintf(buf, (const char *)0x004a1428, Player_GetAceKills());
    DrawText(SCREEN, x1, y, I32(g, 0x90), buf, WHITE);
    crt_sprintf(buf, (const char *)0x004a1428, Player_GetKills());
    DrawText(SCREEN, x2, y, I32(g, 0x90), buf, WHITE);
  }
  s32 pk = Player_GetAceKills();
  pk += Player_GetKills();
  total += pk;
  y += I32(g, 0x94) + 0x14;
  u32 fmt = LANGUAGE == 0 ? 0x004a1d6c : LANGUAGE == 2 ? 0x004a1d54 : LANGUAGE == 1 ? 0x004a1d38 : 0;
  if (fmt) {
    crt_sprintf(buf, (const char *)fmt, total);
    DrawText(SCREEN, x0, y, I32(g, 0x90), buf, WHITE);
  }
  I32(g, 0x40) = 0;
}

const Hook gumplist_hooks[] = {
  {0x00414ee0, (void *)ListGump_ctor, "ListGump_ctor"},
  {0x00415040, (void *)ListGump_Destroy, "ListGump_Destroy"},
  {0x00415060, (void *)ListGump_dtor, "ListGump_dtor"},
  {0x00415090, (void *)ListGump_Draw, "ListGump_Draw"},
  {0x00415190, (void *)ListGump_OnMessage, "ListGump_OnMessage"},
  {0x004152d0, (void *)ListGump_OnBroadcast, "ListGump_OnBroadcast"},
  {0x004152e0, (void *)ListGump_OnButton1Down, "ListGump_OnButton1Down"},
  {0x004158b0, (void *)KillBoardGump_ctor, "KillBoardGump_ctor"},
  {0x004159d0, (void *)KillBoardGump_Destroy, "KillBoardGump_Destroy"},
  {0x004159f0, (void *)KillBoardGump_dtor, "KillBoardGump_dtor"},
  {0x00415a00, (void *)KillBoardGump_Draw, "KillBoardGump_Draw"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gl2_seed, g_gl2_fold, g_gl2_ev[8], g_gl2_vt[24];
static u8 g_gl2_g[0xc8], g_gl2_f[0xa0], g_gl2_fonts[0x20], g_gl2_obj[0x40], g_gl2_parent[4];
static u32 gl2_rand(void) { g_gl2_seed = g_gl2_seed * 1103515245u + 12345u; return g_gl2_seed >> 8; }
static s32 gl2_r(s32 lo, s32 hi) { return lo + (s32)(gl2_rand() % (u32)(hi - lo + 1)); }
static u32 gl2_word(void) { return ((gl2_rand() << 8) ^ gl2_rand()) | 0x10000000u; }
static u32 gl2_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gl2_mix(u32 v) { g_gl2_fold = g_gl2_fold * 31 + v; }
static s32 gl2_fold_n(u32 ecx, const u32 *a, int n) { u32 v = gl2_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gl2_canon(a[i]); gl2_mix(v); return (s32)gl2_word(); }
static s32 gl2_f0(u32 ecx, const u32 *a) { return gl2_fold_n(ecx, a, 0); }
static s32 gl2_f1(u32 ecx, const u32 *a) { return gl2_fold_n(ecx, a, 1); }
static s32 gl2_f4(u32 ecx, const u32 *a) { return gl2_fold_n(ecx, a, 4); }
static s32 gl2_f6(u32 ecx, const u32 *a) { return gl2_fold_n(ecx, a, 6); }
static s32 gl2_this3(u32 ecx, const u32 *a) { gl2_fold_n(ecx, a, 3); return (s32)ecx; }
static s32 gl2_bool(u32 ecx, const u32 *a) { gl2_mix(gl2_canon(ecx) + 3 * gl2_canon(a[0])); return gl2_rand() % 3 ? (s32)gl2_word() : 0; }
static s32 gl2_bool0(u32 ecx, const u32 *a) { gl2_mix(gl2_canon(ecx)); return gl2_rand() % 3 ? (s32)gl2_word() : 0; }
static s32 gl2_find(u32 ecx, const u32 *a) { gl2_mix(gl2_canon(ecx) + 3 * a[0] + 5 * a[1]); return gl2_rand() % 5 ? 1 : 0; }
static s32 gl2_long(u32 ecx, const u32 *a) { gl2_mix(gl2_canon(ecx)); I32(ecx, 0x90) = gl2_r(0, 0x30); I32(ecx, 0x94) = gl2_r(0, 999); return gl2_r(-5, 200); }
static s32 gl2_fatal(u32 ecx, const u32 *a) { gl2_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gl2_height(u32 ecx, const u32 *a) { gl2_mix(a[0]); return gl2_rand() & 7 ? gl2_r(1, 12) : -gl2_r(1, 3); }
static s32 gl2_new(u32 ecx, const u32 *a) { gl2_mix(a[0]); return (s32)g_gl2_obj; }
static s32 gl2_kills(u32 ecx, const u32 *a) { gl2_mix(a[0] * 3 + 1); return gl2_rand() % 5 ? gl2_r(0, 99) : -1; }
static s32 gl2_v0(u32 ecx, const u32 *a) { gl2_mix(5); return gl2_r(0, 99); }
static char g_gl2_cs[8];
static s32 gl2_cs(u32 ecx, const u32 *a) { gl2_mix(6); g_gl2_cs[0] = gl2_rand() & 1 ? 'B' : 0; g_gl2_cs[1] = 0; return (s32)g_gl2_cs; }
static s32 gl2_cat(u32 ecx, const u32 *a) { gl2_mix(gl2_canon(a[0]) + 3 * a[1] + 5 * a[2]); return (s32)a[0]; }
static s32 gl2_sprintf2(u32 ecx, const u32 *a) {
  gl2_mix(gl2_canon(a[0]) + 3 * a[1]);
  if (a[1] == 0x004a05a4 || a[1] == 0x004a1428 || a[1] == 0x004a1d6c || a[1] == 0x004a1d54 || a[1] == 0x004a1d38) gl2_mix(a[2]);   /* (formats with an argument) */
  return 0;
}
static s32 gl2_edge(u32 ecx, const u32 *a) { gl2_mix(gl2_canon(ecx)); return gl2_r(-5, 300); }
static u32 gl2_state(void) {
  u32 h = 0;
  for (int i = 0; i < 0xc8; i += 4) h = h * 31 + *(u32 *)(g_gl2_g + i);
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_gl2_f + i);
  return h;
}
static int t_gumplist(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gl2_fatal}, {0x00490810, 1, 0, 1, 0, 0, gl2_f1}, {0x00491080, 1, 0, 1, 0, 0, gl2_new},
    {0x00480c92, 1, 0, 1, 0, 0, gl2_f1}, {0x00490820, 2, 0, 1, 0, 0, gl2_sprintf2}, {0x004835b0, 2, 1, 0, 0, 0, gl2_find},
    {0x00483830, 2, 1, 0, 0, 0, gl2_find}, {0x00483e70, 0, 1, 0, 0, 0, gl2_long}, {0x00483b10, 0, 1, 0, 0, 0, gl2_f0},
    {0x00483950, 0, 1, 0, 0, 0, gl2_f0}, {0x00475218, 1, 0, 1, 0, 0, gl2_height}, {0x004753e1, 6, 0, 1, 0, 0, gl2_f6},
    {0x004812a0, 0, 1, 0, 0, 0, gl2_edge}, {0x004812c0, 0, 1, 0, 0, 0, gl2_edge}, {0x004826a0, 0, 1, 0, 0, 0, gl2_bool0},
    {0x004813c0, 1, 1, 0, 0, 0, gl2_bool}, {0x00438f60, 4, 1, 0, 0, 0, gl2_f4}, {0x004026d0, 3, 1, 0, 0, 0, gl2_this3},
    {0x00402720, 0, 1, 0, 0, 0, gl2_f0}, {0x00415060, 0, 1, 0, 0, 0, gl2_f0}, {0x004159f0, 0, 1, 0, 0, 0, gl2_f0},
    {0x00491400, 3, 0, 1, 0, 0, gl2_cat}, {0x004078e0, 1, 0, 1, 0, 0, gl2_kills}, {0x00407b70, 1, 0, 1, 0, 0, gl2_kills},
    {0x00407ba0, 1, 0, 1, 0, 0, gl2_kills}, {0x00407c40, 0, 0, 1, 0, 0, gl2_v0}, {0x00407c50, 0, 0, 1, 0, 0, gl2_v0},
    {0x00407cd0, 0, 0, 1, 0, 0, gl2_cs},
    {0, 1, 1, 0, 0, 0, gl2_f1}, {0, 1, 1, 0, 0, 0, gl2_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumplist_hooks / sizeof gumplist_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_gl2_vt[0x50 / 4] = (u32)g_trace_thunks[ND - 1];
  g_gl2_vt[0x24 / 4] = (u32)g_trace_thunks[ND - 2];
  u32 keep[6] = {(u32)SND_MUTED, (u32)FONTS, (u32)LANGUAGE, GLOBAL(0x004abc7c, u32), GLOBAL(0x004a3584, u32), GLOBAL(0x004abc78, u32)};
  int bad = 0;
  for (int it = 0; it < 8800; it++) {
    const Hook *hk = &gumplist_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gl2_seed = seed; g_gl2_fold = 0;
      for (int i = 0; i < 0xc8; i += 4) *(u32 *)(g_gl2_g + i) = gl2_rand() & 1 ? (u32)gl2_r(-1, 9) : gl2_word();
      *(u32 *P32 *)g_gl2_g = g_gl2_vt;
      I32(g_gl2_g, 0x94) = gl2_r(0, 100); I32(g_gl2_g, 0xa4) = gl2_r(1, 12);
      I32(g_gl2_g, 0xb0) = gl2_r(0, 30); I32(g_gl2_g, 0xbc) = gl2_rand() & 7 ? gl2_r(1, 12) : 0;
      I32(g_gl2_g, 0xb8) = gl2_r(0, 20); I32(g_gl2_g, 0xb4) = gl2_r(0, 30); I32(g_gl2_g, 0xac) = gl2_r(1, 30);
      if (gl2_rand() & 1) I32(g_gl2_g, 0xb8) = I32(g_gl2_g, 0xb0) - I32(g_gl2_g, 0xbc);
      if (!(gl2_rand() & 3)) I32(g_gl2_g, 0xb8) = 0;
      P(g_gl2_g, 0xa8) = gl2_rand() & 3 ? (u8 *)gl2_word() : 0;
      for (int i = 0; i < 0xa0; i += 4) *(u32 *)(g_gl2_f + i) = gl2_word();
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_gl2_fonts + i) = gl2_word();
      FONTS = g_gl2_fonts;
      for (int i = 0; i < 8; i++) g_gl2_ev[i] = gl2_rand() & 1 ? (u32)gl2_r(-1, 11) : gl2_word();
      if (gl2_rand() & 1) { g_gl2_ev[3] = 0xffffffffu; g_gl2_ev[1] = (u32)gl2_r(8, 11); g_gl2_ev[2] = (u32)gl2_r(-2, 12); }
      if (x == 0x004152e0) g_gl2_ev[2] = (u32)gl2_r(-10, 300);
      SND_MUTED = gl2_rand() % 3 ? 0 : 1; LANGUAGE = gl2_r(0, 3);
      GLOBAL(0x004abc7c, s32) = gl2_r(0, 2); GLOBAL(0x004a3584, s32) = gl2_r(10, 15); GLOBAL(0x004abc78, s32) = gl2_r(0, 2);
      s32 a0 = gl2_r(-1, 9);
      u32 w1 = gl2_word();
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x004158b0: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, s32, u32))fn)(g_gl2_g, g_gl2_f, g_gl2_parent, a0, w1); break;
        case 0x004159d0: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_gl2_g, (u32)gl2_r(0, 3)); break;
        case 0x004159f0: ((void(__fastcall *)(u8 *))fn)(g_gl2_g); break;
        case 0x00415a00: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_gl2_g, gl2_r(0, 300), gl2_r(0, 200)); break;
        case 0x00414ee0: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, s32, u32))fn)(g_gl2_g, g_gl2_f, g_gl2_parent, a0, w1); break;
        case 0x00415040: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_gl2_g, (u32)gl2_r(0, 3)); break;
        case 0x00415060: ((void(__fastcall *)(u8 *))fn)(g_gl2_g); break;
        case 0x00415090: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_gl2_g, gl2_r(0, 300), gl2_r(0, 200)); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gl2_g, g_gl2_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gl2_state(); rv[s] = r; fo[s] = g_gl2_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  SND_MUTED = (s32)keep[0]; FONTS = (u8 *)keep[1]; LANGUAGE = (s32)keep[2]; GLOBAL(0x004abc7c, u32) = keep[3]; GLOBAL(0x004a3584, u32) = keep[4]; GLOBAL(0x004abc78, u32) = keep[5];
  return bad;
}
const Test gumplist_tests[] = {{"list gump", t_gumplist}, {0}};
#else
const Test gumplist_tests[] = {{0}};
#endif
