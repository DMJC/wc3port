/* The callsign gump (vtable 49bb18, on the animation gump): a CORD box
   where the player types a callsign (+a0, cursor '_', length +b4 up to
   14) through a scan-code table at +b8; Enter stores it. The figure
   (GumpT204, vtable 49bb68, on the idle animation GumpT00B, FIGR): its
   frame moves toward the last while the pointer is over it and back
   otherwise, with a sound gump told when it enters or leaves the
   [+b8, +c0] frames. The title line (GumpT205, vtable 49bbc0, on the
   animation gump): one of three texts by _ID_ (+90), centred. Ported
   from the assembly (WC3W.EXE 417f10-4189f4). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

#define SRC_GC ((const char *)0x004a19d0)
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)
#define STACK_TOP GLOBAL(0x004a7b4c, s32)
#define STACK ((u8 *P32 *)0x004b2000)
#define WHITE ((u8 *)0x004aa650)
#define END 0xface7fff

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define Font_Height ORIG(0x00475218, s32(__cdecl *)(u8 *))
#define Font_GetGlyph ORIG(0x0047522b, s32(__cdecl *)(u8 *, s32))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Gump_RegisterKey ORIG(0x00481540, void(__cdecl *)(u8 *, s32, s32))
#define Gump_ScreenLeft ORIG(0x004812a0, s32(__fastcall *)(u8 *))
#define Gump_ScreenTop ORIG(0x004812c0, s32(__fastcall *)(u8 *))
#define Gump_FindById ORIG(0x00481680, u8 *(__thiscall *)(u8 *, s32))
#define Dispatcher_SetCapture ORIG(0x00482350, void(__thiscall *)(u8 *, u8 *))
#define Dispatcher_ReleaseCapture ORIG(0x00482360, void(__fastcall *)(u8 *))
#define GumpEvent_Set ORIG(0x00482650, u8 *(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u32, u32))
#define GumpEvent_dtor ORIG(0x00482690, void(__fastcall *)(u8 *))
typedef struct { u32 w[8]; } GEv;
#define GumpEventQueue_Push ORIG(0x00481a00, void(__thiscall *)(u8 *, GEv))
#define Callsign_Store ORIG(0x00407c60, void(__cdecl *)(char *))
#define Gameflow_RunInline ORIG(0x00436480, void(__cdecl *)(u32, ...))
#define Snd_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, s32, u32, s32, s32))
#define Snd_IsPlaying ORIG(0x004391b0, u8(__thiscall *)(u8 *, s32))
#define X_AnimCtor2 ORIG(0x004026d0, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define X_AnimDtor ORIG(0x00402720, void(__fastcall *)(u8 *))
#define GumpT00B_ctor ORIG(0x00413ac0, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32, u32, u32))
#define GumpT00B_dtor ORIG(0x00413cf0, void(__fastcall *)(u8 *))
#define X_CallsignDtor ORIG(0x004181b0, void(__fastcall *)(u8 *))
#define X_T204Dtor ORIG(0x00418460, void(__fastcall *)(u8 *))
#define X_T205Dtor ORIG(0x00418890, void(__fastcall *)(u8 *))

static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }

/* 00417f10 */
u8 *__thiscall CallsignGump_ctor(u8 *g, u8 *f, u8 *parent, s32 id, u32 mask) {
  X_AnimCtor2(g, parent, id, mask);
  *(u32 *)g = 0x0049bb18;
  if (!FindForm(f, 0x4e524353, 0)) { File_Close(f); FatalError((const char *)0x004a1c30, SRC_GC, 0x1301); }
  if (FindChunk(f, 0x44524f43, 0)) {
    I32(g, 0x90) = File_ReadLong(f);
    I32(g, 0x94) = File_ReadLong(f);
    I32(g, 0x98) = File_ReadLong(f);
    I32(g, 0x9c) = File_ReadLong(f);
    iff_skip(f);
  } else { File_Close(f); FatalError((const char *)0x0049f33c, SRC_GC, 0x130e); }
  IffFile_ExitForm(f);
  I32(g, 0x24) = I32(g, 0x90);
  I32(g, 0x28) = I32(g, 0x94);
  I32(g, 0x2c) = I32(g, 0x98);
  I32(g, 0x30) = I32(g, 0x9c);
  g[0xa0] = '_';
  g[0xa1] = 0;
  I32(g, 0xb4) = 0;
  Gump_RegisterKey(g, -1, 0);
  for (int i = 0; i < 0x3a; i++) g[0xb8 + i] = 0;
  /* scan code -> character, US layout */
  static const char *const rows[4] = {"1234567890-+", "qwertyuiop[]", "asdfghjkl;'", "zxcvbnm,./"};
  static const u8 first[4] = {0x02, 0x10, 0x1e, 0x2c};
  for (int r = 0; r < 4; r++)
    for (int i = 0; rows[r][i]; i++) g[0xb8 + first[r] + i] = (u8)rows[r][i];
  g[0xb8 + 0x39] = ' ';
  return g;
}
/* 004181b0 */
void __fastcall CallsignGump_dtor(u8 *g) { *(u32 *)g = 0x0049bb18; X_AnimDtor(g); }
/* 00418190 */
u8 *__thiscall CallsignGump_Destroy(u8 *g, u32 flags) {
  X_CallsignDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 004181c0 */
void __thiscall CallsignGump_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  crt_sprintf(buf, (const char *)0x004a05a4, g + 0xa0);
  u32 font = I32(FONTS, 0x18);
  s32 y = Gump_ScreenTop(g);
  s32 x = Gump_ScreenLeft(g);
  DrawText(SCREEN, x, y, font, buf, WHITE);
  I32(g, 0x40) = 0;
}
/* 00418220: Esc clears, Backspace, Enter stores, else a character
   (upper case with shift) */
void __thiscall CallsignGump_OnKey(u8 *g, u32 *ev) {
  if (ev[1] != 1) return;
  u32 key = ev[3] & 0xff, shift = ev[3] & 0x200;
  char *s = (char *)g + 0xa0;
  s32 n = I32(g, 0xb4);
  if (key == 1) {
    s[0] = '_';
    I32(g, 0xb4) = 0;
    s[1] = 0;
  } else if (key == 0xe) {
    if (n > 0) {
      s[n] = 0;
      I32(g, 0xb4) = n - 1;
      s[n - 1] = '_';
    }
  } else if (key == 0x1c) {
    if (n || s[0] != '_' || s[1]) {
      s[n] = 0;
      Callsign_Store(s);
      s[0] = '_';
      I32(g, 0xb4) = 0;
      s[1] = 0;
      Dispatcher_ReleaseCapture(EVQ);
      GLOBAL(0x004ab900, s32) = 1;
      Gameflow_RunInline(0xface0037, 4, END);
      Gameflow_RunInline(0xface0038, 1, END);
    }
  } else if (key < 0x3a && n < 0xe && g[0xb8 + key]) {
    s[n] = (char)g[0xb8 + key];
    s[I32(g, 0xb4) + 1] = '_';
    s[I32(g, 0xb4) + 2] = 0;
    if (shift) {
      char *c = s + I32(g, 0xb4);
      if (*c >= 'a' && *c <= 'z') *c -= 0x20;
    }
    I32(g, 0xb4)++;
  }
  if (!SND_MUTED) Snd_Play(SND, (s32)0xeaea001d, 0x8000, SND_VOLUME, 0);
  I32(g, 0x40) = 1;
}
/* 004183e0: takes the keys */
void __thiscall CallsignGump_OnFocus(u8 *g, u32 a) {
  Dispatcher_SetCapture(EVQ, g);
  I32(g, 0x20) &= ~0x400;
}

/* 00418400 */
u8 *__thiscall GumpT204_ctor(u8 *g, u8 *f, u8 *f2, u8 *parent, s32 id) {
  GumpT00B_ctor(g, f, f2, parent, id, 0x402, 0x52474946);
  *(u32 *)g = 0x0049bb68;
  return g;
}
/* 00418460 */
void __fastcall GumpT204_dtor(u8 *g) { *(u32 *)g = 0x0049bb68; GumpT00B_dtor(g); }
/* 00418440 */
u8 *__thiscall GumpT204_Destroy(u8 *g, u32 flags) {
  X_T204Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
static s32 add(s32 a, s32 b) { return (s32)((u32)a + (u32)b); }
/* tells the sound gump (1393 in screen 6, else 1390) */
static void tell(u32 a, u32 b) {
  u8 *top = STACK_TOP == -1 ? 0 : STACK[STACK_TOP];
  u8 *c = Gump_FindById(top, GLOBAL(0x004ab84c, s32) == 6 ? 0x1393 : 0x1390);
  if (!c) return;
  u8 e[0x20];
  GumpEventQueue_Push(EVQ, *(GEv *)GumpEvent_Set(e, 0x100, a, 0, b, 0, (u32)c, 0));
  GumpEvent_dtor(e);
}
/* 00418470 */
void __thiscall GumpT204_Step(u8 *g, s32 n) {
  u8 *p = POINTER;
  s32 px = U16(p, 0x14), py = U16(p, 0x16);
  s32 cur = I32(g, 0x74), v = cur;
  s32 lo = I32(g, 0xb8), hi = I32(g, 0xc0);
  if (I32(g, 0x24) <= px && I32(g, 0x2c) >= px && I32(g, 0x28) <= py && I32(g, 0x30) >= py) {
    s32 last = I32(g, 0x8c);
    if (last > cur) {
      v = add(cur, 2 * n);
      if (v > last) v = last;
    }
  } else if (hi < cur) {
    v = add(cur, -n);
    if (v < lo) v = lo;
    else if (I32(g, 0xc8) && v < hi) v = hi;
  } else if (cur == lo && I32(g, 0xa8) == -1) {
    s32 r = crt_rand() % 10 + 1;
    v = I32(g, 0x74);
    if (r <= I32(g, 0xbc)) {
      v = add(v, -n);
      if (v < 0) v = 0;
    } else {
      v = add(v, n);
      if (v > I32(g, 0xc0)) v = I32(g, 0xc0);
    }
  } else if (cur == 0) {
    if (I32(g, 0xc4)) v = lo;
    else {
      v = add(cur, n);
      if (v > hi) v = hi;
    }
  } else if (hi == cur) {
    if (I32(g, 0xc8)) v = lo;
    else {
      v = add(cur, -n);
      if (v < lo) v = lo;
    }
  } else if (cur < lo) {
    v = add(cur, (s32)((u32)I32(g, 0xa8) * (u32)n));
    if (v < 0) v = 0;
    else if (v > hi) v = hi;
  } else {
    v = add(cur, (s32)((u32)I32(g, 0xa8) * (u32)n));
    if (v < lo) v = lo;
    else if (v > hi) v = hi;
  }
  if (I32(g, 0x74) == v) return;
  if (I32(g, 0xb8) <= v && I32(g, 0xc0) >= v) {
    if (!Snd_IsPlaying(SND, (s32)0xeaea001f)) tell(0xffffffffu, 1);
  } else if (Snd_IsPlaying(SND, (s32)0xeaea001f)) tell(0, 2);
  ((void(__thiscall *)(u8 *, s32))VT(g, 0x48))(g, v);
}

/* 00418750 */
u8 *__thiscall GumpT205_ctor(u8 *g, u8 *f, u8 *parent, s32 id, u32 mask) {
  X_AnimCtor2(g, parent, id, mask);
  I32(g, 0x90) = -1;
  *(u32 *)g = 0x0049bbc0;
  if (!FindForm(f, 0x4e524353, 0)) { File_Close(f); FatalError((const char *)0x004a1c30, SRC_GC, 0x149e); }
  if (!FindForm(f, 0x4c544954, 0)) { File_Close(f); FatalError((const char *)0x004a1c94, SRC_GC, 0x14a4); }
  if (FindChunk(f, 0x5f44495f, 0)) { I32(g, 0x90) = File_ReadLong(f); iff_skip(f); }
  else { File_Close(f); FatalError((const char *)0x0049f37c, SRC_GC, 0x14ae); }
  IffFile_ExitForm(f);
  IffFile_ExitForm(f);
  s32 h = Font_Height(*(u8 *P32 *)(FONTS + 0x1c)) + 10;
  I32(g, 0x24) = 0;
  I32(g, 0x30) = h;
  I32(g, 0x28) = 0xa;
  I32(g, 0x2c) = 0x27f;
  return g;
}
/* 00418890 */
void __fastcall GumpT205_dtor(u8 *g) { *(u32 *)g = 0x0049bbc0; X_AnimDtor(g); }
/* 00418870 */
u8 *__thiscall GumpT205_Destroy(u8 *g, u32 flags) {
  X_T205Dtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
static s32 cs_len(const char *s) { s32 n = 0; while (s[n]) n++; return n; }
/* 004188a0 */
void __thiscall GumpT205_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  static const u32 txt[3][3] = {{0x004a21d4, 0x004a2180, 0x004a21ac}, {0x004a2158, 0x004a2104, 0x004a2130}, {0x004a20d8, 0x004a2070, 0x004a20a4}};
  u32 k = (u32)I32(g, 0x90);
  if (k > 2) crt_sprintf(buf, (const char *)0x004a0848);
  else if ((u32)LANGUAGE <= 2) crt_sprintf(buf, (const char *)txt[k][LANGUAGE]);
  s32 w = 0;
  for (s32 i = 0; i < cs_len(buf); i++) w += Font_GetGlyph(*(u8 *P32 *)(FONTS + 0x1c), (s8)buf[i]);
  if (GLOBAL(0x004a0fdc, s32)) DrawText(SCREEN, (0x280 - w) / 2 - 1, 0xa, I32(FONTS, 0x1c), buf, WHITE);
  I32(g, 0x40) = 0;
}

const Hook gumpcall_hooks[] = {
  {0x00417f10, (void *)CallsignGump_ctor, "CallsignGump_ctor"},
  {0x00418190, (void *)CallsignGump_Destroy, "CallsignGump_Destroy"},
  {0x004181b0, (void *)CallsignGump_dtor, "CallsignGump_dtor"},
  {0x004181c0, (void *)CallsignGump_Draw, "CallsignGump_Draw"},
  {0x00418220, (void *)CallsignGump_OnKey, "CallsignGump_OnKey"},
  {0x004183e0, (void *)CallsignGump_OnFocus, "CallsignGump_OnFocus"},
  {0x00418400, (void *)GumpT204_ctor, "GumpT204_ctor"},
  {0x00418440, (void *)GumpT204_Destroy, "GumpT204_Destroy"},
  {0x00418460, (void *)GumpT204_dtor, "GumpT204_dtor"},
  {0x00418470, (void *)GumpT204_Step, "GumpT204_Step"},
  {0x00418750, (void *)GumpT205_ctor, "GumpT205_ctor"},
  {0x00418870, (void *)GumpT205_Destroy, "GumpT205_Destroy"},
  {0x00418890, (void *)GumpT205_dtor, "GumpT205_dtor"},
  {0x004188a0, (void *)GumpT205_Draw, "GumpT205_Draw"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gk_seed, g_gk_fold, g_gk_ev[8], g_gk_vt[24];
static u8 g_gk_g[0x100], g_gk_f[0xa0], g_gk_f2[0xa0], g_gk_fonts[0x20], g_gk_ptr[0x20], g_gk_top[0x40], g_gk_parent[4];
static u32 gk_rand(void) { g_gk_seed = g_gk_seed * 1103515245u + 12345u; return g_gk_seed >> 8; }
static s32 gk_r(s32 lo, s32 hi) { return lo + (s32)(gk_rand() % (u32)(hi - lo + 1)); }
static u32 gk_word(void) { return ((gk_rand() << 8) ^ gk_rand()) | 0x10000000u; }
static u32 gk_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gk_mix(u32 v) { g_gk_fold = g_gk_fold * 31 + v; }
static s32 gk_fold_n(u32 ecx, const u32 *a, int n) { u32 v = gk_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + gk_canon(a[i]); gk_mix(v); return (s32)gk_word(); }
static s32 gk_f0(u32 ecx, const u32 *a) { return gk_fold_n(ecx, a, 0); }
static s32 gk_f1(u32 ecx, const u32 *a) { return gk_fold_n(ecx, a, 1); }
static s32 gk_f3(u32 ecx, const u32 *a) { return gk_fold_n(ecx, a, 3); }
static s32 gk_f4(u32 ecx, const u32 *a) { return gk_fold_n(ecx, a, 4); }
static s32 gk_this3(u32 ecx, const u32 *a) { gk_fold_n(ecx, a, 3); return (s32)ecx; }
static s32 gk_this6(u32 ecx, const u32 *a) { gk_fold_n(ecx, a, 6); return (s32)ecx; }
static s32 gk_find(u32 ecx, const u32 *a) { gk_mix(gk_canon(ecx) + 3 * a[0] + 5 * a[1]); return gk_rand() % 5 ? 1 : 0; }
static s32 gk_long(u32 ecx, const u32 *a) { gk_mix(gk_canon(ecx) + 7 * (u32)I32(ecx, 0x60)); I32(ecx, 0x60) += 4; return gk_r(-2, 400); }
static s32 gk_fatal(u32 ecx, const u32 *a) { gk_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gk_height(u32 ecx, const u32 *a) { gk_mix(a[0]); return gk_r(4, 20); }
static s32 gk_glyph(u32 ecx, const u32 *a) { gk_mix(a[0] + 3 * a[1]); return gk_r(0, 12); }
static s32 gk_small(u32 ecx, const u32 *a) { gk_mix(gk_canon(ecx)); return gk_r(0, 300); }
static s32 gk_rnd(u32 ecx, const u32 *a) { gk_mix(9); return gk_r(0, 0x7fff); }
static s32 gk_byte(u32 ecx, const u32 *a) { gk_mix(gk_canon(ecx) + 3 * a[0]); return (s32)(gk_word() & ~0xffu) | (gk_rand() & 1); }
static u8 g_gk_child[4];
static s32 gk_findid(u32 ecx, const u32 *a) { gk_mix(gk_canon(ecx) + 3 * a[0]); return gk_rand() & 1 ? (s32)g_gk_child : 0; }
static s32 gk_set(u32 ecx, const u32 *a) { gk_mix(gk_canon(ecx)); for (int i = 0; i < 7; i++) { gk_mix(gk_canon(a[i])); ((u32 *)ecx)[i] = a[i]; } ((u32 *)ecx)[7] = 0x7777; return (s32)ecx; }   /* (the stub fills the whole event) */
static s32 gk_push(u32 ecx, const u32 *a) { gk_mix(gk_canon(ecx)); for (int i = 0; i < 8; i++) gk_mix(gk_canon(a[i])); return 0; }
static s32 gk_store(u32 ecx, const u32 *a) { gk_mix(gk_canon(a[0])); for (const u8 *s = (const u8 *)a[0]; *s; s++) gk_mix(*s); return 0; }
static s32 gk_run(u32 ecx, const u32 *a) { for (int i = 0; i < 8; i++) { gk_mix(a[i]); if (a[i] == END) break; } return 0; }
/* writes a word, so the widths can be measured */
static s32 gk_sprintf(u32 ecx, const u32 *a) {
  gk_mix(gk_canon(a[0]) + 3 * a[1]);
  if (a[1] == 0x004a05a4) gk_mix(gk_canon(a[2]));
  char *d = (char *)a[0];
  int n = gk_r(0, 8);
  for (int i = 0; i < n; i++) d[i] = (char)(gk_rand() & 1 ? 'a' + gk_r(0, 25) : (int)(gk_rand() | 0x80));
  d[n] = 0;
  return n;
}
static s32 gk_text(u32 ecx, const u32 *a) { gk_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * gk_canon(a[4]) + 13 * a[5]); return 0; }
static u32 gk_state(void) {
  u32 h = GLOBAL(0x004ab900, u32);
  for (int i = 0; i < 0x100; i += 4) h = h * 31 + *(u32 *)(g_gk_g + i);
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_gk_f + i);
  return h;
}
static int t_gumpcall(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gk_fatal}, {0x00490810, 1, 0, 1, 0, 0, gk_f1}, {0x00491050, 0, 0, 1, 0, 0, gk_rnd},
    {0x00490820, 2, 0, 1, 0, 0, gk_sprintf}, {0x004753e1, 6, 0, 1, 0, 0, gk_text}, {0x00475218, 1, 0, 1, 0, 0, gk_height},
    {0x0047522b, 2, 0, 1, 0, 0, gk_glyph}, {0x004835b0, 2, 1, 0, 0, 0, gk_find}, {0x00483830, 2, 1, 0, 0, 0, gk_find},
    {0x00483e70, 0, 1, 0, 0, 0, gk_long}, {0x00483b10, 0, 1, 0, 0, 0, gk_f0}, {0x00483950, 0, 1, 0, 0, 0, gk_f0},
    {0x00481540, 3, 0, 1, 0, 0, gk_f3}, {0x004812a0, 0, 1, 0, 0, 0, gk_small}, {0x004812c0, 0, 1, 0, 0, 0, gk_small},
    {0x00481680, 1, 1, 0, 0, 0, gk_findid}, {0x00482350, 1, 1, 0, 0, 0, gk_f1}, {0x00482360, 0, 1, 0, 0, 0, gk_f0},
    {0x00482650, 7, 1, 0, 0, 0, gk_set}, {0x00482690, 0, 1, 0, 0, 0, gk_f0}, {0x00481a00, 8, 1, 0, 0, 0, gk_push},
    {0x00407c60, 1, 0, 1, 0, 0, gk_store}, {0x00436480, 0, 0, 1, 0, 0, gk_run}, {0x00438f60, 4, 1, 0, 0, 0, gk_f4},
    {0x004391b0, 1, 1, 0, 0, 0, gk_byte}, {0x004026d0, 3, 1, 0, 0, 0, gk_this3}, {0x00402720, 0, 1, 0, 0, 0, gk_f0},
    {0x00413ac0, 6, 1, 0, 0, 0, gk_this6}, {0x00413cf0, 0, 1, 0, 0, 0, gk_f0}, {0x004181b0, 0, 1, 0, 0, 0, gk_f0},
    {0x00418460, 0, 1, 0, 0, 0, gk_f0}, {0x00418890, 0, 1, 0, 0, 0, gk_f0},
    {0, 1, 1, 0, 0, 0, gk_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpcall_hooks / sizeof gumpcall_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_gk_vt[0x48 / 4] = (u32)g_trace_thunks[ND - 1];
  static const u32 gl[] = {0x004a9720, 0x004a95d0, 0x0049f280, 0x0049f278, 0x004b19a4, 0x004a7b4c, 0x004ab84c, 0x004ab900, 0x004a0fdc,
                           0x004b2000, 0x004b2004, 0x004b2008, 0x004b200c};
  enum { NG = sizeof gl / sizeof gl[0] };
  u32 keep[NG];
  for (int i = 0; i < NG; i++) keep[i] = *(u32 *)gl[i];
  int bad = 0;
  for (int it = 0; it < 9800; it++) {
    const Hook *hk = &gumpcall_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_gk_seed = seed; g_gk_fold = 0;
      for (int i = 0; i < 0x100; i += 4) *(u32 *)(g_gk_g + i) = gk_rand() & 1 ? (u32)gk_r(-1, 9) : gk_word();
      *(u32 *P32 *)g_gk_g = g_gk_vt;
      for (int o = 0x24; o <= 0x30; o += 4) I32(g_gk_g, o) = gk_r(0, 300);
      for (int o = 0x74; o <= 0x8c; o += 0x18) I32(g_gk_g, o) = gk_r(0, 20);
      for (int o = 0xb8; o <= 0xc0; o += 4) I32(g_gk_g, o) = gk_r(0, 20);
      I32(g_gk_g, 0xa8) = gk_r(-2, 2);
      if (gk_rand() & 1) I32(g_gk_g, 0x74) = I32(g_gk_g, gk_rand() & 1 ? 0xb8 : 0xc0);
      if (x < 0x00418400) {   /* (the callsign: its text, length and key table) */
        I32(g_gk_g, 0xb4) = gk_r(0, 15);
        for (int i = 0; i < 0x14; i++) g_gk_g[0xa0 + i] = gk_rand() & 1 ? (u8)('a' + gk_r(0, 25)) : (u8)gk_r(0, 0xff);
        if (gk_rand() & 1) { g_gk_g[0xa0] = '_'; g_gk_g[0xa1] = gk_rand() & 1 ? 0 : 'x'; }
        g_gk_g[0xa0 + 0x14] = 0;
        for (int i = 0; i < 0x3a; i++) g_gk_g[0xb8 + i] = gk_rand() % 3 ? (u8)('a' + gk_r(0, 25)) : (u8)(gk_rand() & 1 ? 0 : gk_r(0, 0xff));
      }
      for (int i = 0; i < 0xa0; i += 4) { *(u32 *)(g_gk_f + i) = gk_word(); *(u32 *)(g_gk_f2 + i) = gk_word(); }
      I32(g_gk_f, 0x90) = gk_r(0, 0x30); I32(g_gk_f, 0x94) = gk_r(0, 999);
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_gk_fonts + i) = gk_word();
      for (int i = 0; i < 0x20; i += 4) *(u32 *)(g_gk_ptr + i) = gk_word();
      U16(g_gk_ptr, 0x14) = (u16)gk_r(0, 310); U16(g_gk_ptr, 0x16) = (u16)gk_r(0, 310);
      FONTS = g_gk_fonts; POINTER = g_gk_ptr; SND_MUTED = gk_rand() % 3 ? 0 : 1; SND_VOLUME = gk_r(1, 10);
      LANGUAGE = gk_r(0, 3);
      if (LANGUAGE == 3 && (u32)I32(g_gk_g, 0x90) <= 2) I32(g_gk_g, 0x90) = -1;   /* (the original then measures a buffer never written) */
      STACK_TOP = gk_rand() & 3 ? gk_r(0, 3) : -1;
      if (STACK_TOP >= 0) STACK[STACK_TOP] = g_gk_top;
      GLOBAL(0x004ab84c, s32) = gk_r(5, 7); GLOBAL(0x004ab900, s32) = (s32)gk_word(); GLOBAL(0x004a0fdc, s32) = gk_rand() & 1 ? 0 : (s32)gk_word();
      for (int i = 0; i < 8; i++) g_gk_ev[i] = gk_rand() & 1 ? (u32)gk_r(-1, 3) : gk_word();
      if (gk_rand() & 1) g_gk_ev[1] = 1;
      if (gk_rand() & 1) {
        static const u8 keys[] = {1, 0xe, 0x1c, 0x39, 0x3a, 0x10, 0x02};
        g_gk_ev[3] = (gk_word() & ~0x2ffu & 0xfffff000u) | (gk_rand() & 1 ? 0x200 : 0) | (gk_rand() & 1 ? keys[gk_r(0, 6)] : (u32)gk_r(0, 0xff));
      }
      if (x == 0x00418220 && gk_rand() % 3) {   /* typing at the length limit */
        g_gk_ev[1] = 1; g_gk_ev[3] = (u32)gk_r(0x10, 0x32); I32(g_gk_g, 0xb4) = gk_r(0xc, 0xf); g_gk_g[0xb8 + (g_gk_ev[3] & 0xff)] = 'q';
      }
      if (x == 0x00418470 && gk_rand() % 3) {   /* at the low end, with the random step near its odds */
        I32(g_gk_g, 0x74) = I32(g_gk_g, 0xb8); I32(g_gk_g, 0xc0) = I32(g_gk_g, 0xb8) + gk_r(0, 5); I32(g_gk_g, 0xa8) = -1; I32(g_gk_g, 0xbc) = gk_r(0, 11);
        U16(g_gk_ptr, 0x14) = 0xffff;   /* (off the gump) */
      }
      s32 a0 = gk_r(-1, 9);
      u32 w1 = gk_word();
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00417f10: case 0x00418750: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, s32, u32))fn)(g_gk_g, g_gk_f, g_gk_parent, a0, w1); break;
        case 0x00418400: r = ((u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, s32))fn)(g_gk_g, g_gk_f, g_gk_f2, g_gk_parent, a0); break;
        case 0x00418190: case 0x00418440: case 0x00418870: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_gk_g, (u32)gk_r(0, 3)); break;
        case 0x004181b0: case 0x00418460: case 0x00418890: ((void(__fastcall *)(u8 *))fn)(g_gk_g); break;
        case 0x004181c0: case 0x004188a0: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_gk_g, gk_r(0, 300), gk_r(0, 200)); break;
        case 0x00418470: ((void(__thiscall *)(u8 *, s32))fn)(g_gk_g, gk_r(-2, 6)); break;
        case 0x004183e0: ((void(__thiscall *)(u8 *, u32))fn)(g_gk_g, gk_word()); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_gk_g, g_gk_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gk_state(); rv[s] = r; fo[s] = g_gk_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < NG; i++) *(u32 *)gl[i] = keep[i];
  return bad;
}
const Test gumpcall_tests[] = {{"callsign gump", t_gumpcall}, {0}};
#else
const Test gumpcall_tests[] = {{0}};
#endif
