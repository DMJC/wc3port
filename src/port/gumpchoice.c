/* The movie choice gump (vtable 49b8a0, on the plain gump 401360): the
   two answers of a branch point (TRUE / FALS forms: text by language, a
   sound id and DIGI sound data each), shown in the black bands above and
   below the movie, picked with the pointer, Up / Down and Enter. A random
   +58 swaps which answer is on top; the last answer per choice id (+5c)
   is kept in the table at 4a1170 and preselected. Ported from the
   assembly (WC3W.EXE 414150-414ed7). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(g, o) (*(void *P32 *P32 *)(g))[(o) / 4]

#define SRC_GC ((const char *)0x004a19d0)
#define FMT_S ((const char *)0x004a05a4)
#define SCREEN GLOBAL(0x0049f97c, u8 *P32)
#define DIB GLOBAL(0x0049f980, u8 *P32 *P32)
#define LANGUAGE GLOBAL(0x004a9720, s32)
#define SND ((u8 *)0x004a9580)
#define SND_MUTED GLOBAL(0x0049f280, s32)
#define SND_VOLUME GLOBAL(0x0049f278, s32)
#define FONTS GLOBAL(0x004a95d0, u8 *P32)
#define EVQ GLOBAL(0x004a7b48, u8 *P32)
#define POINTER GLOBAL(0x004b19a4, u8 *P32)
#define GUMP_MODE GLOBAL(0x004a7e40, s32)
#define LAST_ANSWER ((s8 *)0x004a1170)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))
#define FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, void(__thiscall *)(u8 *, u8 *, s32))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_ReadMemBlock ORIG(0x004860a0, void(__thiscall *)(u8 *, u8 *, s32))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Cache_ctor ORIG(0x00484760, void(__fastcall *)(u8 *))
#define Cache_dtor ORIG(0x00484780, void(__fastcall *)(u8 *))
#define Cache_Alloc ORIG(0x004847c0, void(__thiscall *)(u8 *, s32))
#define Cache_Lock ORIG(0x00484830, void(__thiscall *)(u8 *, s32))
#define Gump_AddKeyFilter ORIG(0x00481540, u8 *(__cdecl *)(u8 *, ...))
#define GumpPlain_ctor ORIG(0x00401360, u8 *(__thiscall *)(u8 *, u8 *, s32, u32))
#define GumpPlain_dtor ORIG(0x004013c0, void(__fastcall *)(u8 *))
#define Mouse_SetBounds ORIG(0x004709e0, void(__cdecl *)(s32, s32, s32, s32))
#define Mouse_SetPos ORIG(0x00470930, void(__cdecl *)(s32, s32))
#define Font_Height ORIG(0x00475218, s32(__cdecl *)(u8 *))
#define Font_GetGlyph ORIG(0x0047522b, s32(__cdecl *)(u8 *, s32))
#define DrawText ORIG(0x004753e1, void(__cdecl *)(u8 *, s32, s32, u32, const char *, u8 *))
#define Video_PresentRows ORIG(0x00405890, void(__cdecl *)(u8 *, s32, s32))
#define Pointer_SaveRelPos ORIG(0x00458bc0, void(__fastcall *)(u8 *))
#define Pointer_RestoreRelPos ORIG(0x00458c20, void(__fastcall *)(u8 *))
#define Movie_GetPalette ORIG(0x0041bfa0, u8 *(__cdecl *)(void))
#define Palette_FindBrightest ORIG(0x00411400, s32(__cdecl *)(u8 *))
#define Palette_FindClosestGray ORIG(0x004114a0, s32(__cdecl *)(u8 *, s32))
#define Snd_Play ORIG(0x00438e10, s32(__thiscall *)(u8 *, u8 *, u32, s32, s32))
#define Snd_Stop ORIG(0x004390c0, void(__thiscall *)(u8 *, s32, s32))
#define Snd_StopAll ORIG(0x00439120, void(__fastcall *)(u8 *))
#define GumpEvent_Set ORIG(0x00482650, u8 *(__thiscall *)(u8 *, u32, u32, u32, u32, u32, u32, u32))
#define GumpEvent_dtor ORIG(0x00482690, void(__fastcall *)(u8 *))
typedef struct { u32 w[8]; } GEv;
#define GumpEvent_Send ORIG(0x00481ad0, void(__thiscall *)(u8 *, GEv))
#define X_ChoiceDtor ORIG(0x004149c0, void(__fastcall *)(u8 *))
#define PTR_SETPOS(x, y) ((void(__thiscall *)(u8 *, u32, u32, u32, u32))VT(POINTER, 0x14))(POINTER, 0, 0, (x), (y))

static void iff_skip(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }
/* the bands above and below the movie cleared and shown */
static void clear_bands(void) {
  u32 *d = (u32 *)(*DIB + 0x3f480);
  for (int i = 0; i < 0x2ee0; i++) d[i] = 0;
  d = (u32 *)*DIB;
  for (int i = 0; i < 0x2ee0; i++) d[i] = 0;
}
static void show_bands(void) {
  Video_PresentRows(*DIB, 0, 0x4b);
  Video_PresentRows(*DIB, 0x195, 0x4b);
}
/* one answer form: text (+t), sound id (+id), sound data (+sz, its
   cache +c), the "played" word (+pl); lines for the four messages */
typedef struct { s32 t, id, sz, c, pl, none; s32 l_text, l_lang, l_id, l_digi; } AnswerSlots;
static void read_answer(u8 *g, u8 *f, const AnswerSlots *a) {
  if (!FindForm(f, 0x54584554, 0)) { File_Close(f); FatalError((const char *)0x004a1c04, SRC_GC, a->l_text); }
  if (!((LANGUAGE == 2 && FindChunk(f, 0x5f455246, 0)) || (LANGUAGE == 1 && FindChunk(f, 0x5f524547, 0)) || FindChunk(f, 0x5f474e45, 0))) {
    File_Close(f);
    FatalError((const char *)0x004a1bc8, SRC_GC, a->l_lang);
  }
  u8 *buf = Mem_Alloc(I32(f, 0x90));
  P(g, a->t) = buf;
  I32(f, 0x60) = I32(f, 0x94) + 8;
  File_Read(f, buf, I32(f, 0x90));
  iff_skip(f);
  IffFile_ExitForm(f);
  if (!SND_MUTED && FindForm(f, 0x444e4f53, 0)) {
    if (FindChunk(f, 0x5f44495f, 0)) { I32(g, a->id) = File_ReadLong(f); iff_skip(f); }
    else { File_Close(f); FatalError((const char *)0x004a1b98, SRC_GC, a->l_id); }
    if (FindChunk(f, 0x49474944, 0)) {
      I32(g, a->sz) = I32(f, 0x90);
      Cache_Alloc(g + a->c, I32(f, 0x90));
      File_ReadMemBlock(f, g + a->c, I32(g, a->sz));
      Cache_Lock(g + a->c, 1);
      iff_skip(f);
    } else { File_Close(f); FatalError((const char *)0x004a1b60, SRC_GC, a->l_digi); }
    I32(g, a->pl) = 0;
    IffFile_ExitForm(f);
  } else I32(g, a->none) = 0;
  IffFile_ExitForm(f);
}
/* (an answer with no sound clears the TRUE id +288 / the FALS id +2a8,
   wherever the answer went) */
static const AnswerSlots A_TRUE_TOP = {0x280, 0x288, 0x284, 0x28c, 0x298, 0x288, 0x909, 0x916, 0x936, 0x955};
static const AnswerSlots A_TRUE_BOTTOM = {0x2a0, 0x2a8, 0x2a4, 0x2ac, 0x298, 0x288, 0x909, 0x916, 0x936, 0x955};
static const AnswerSlots A_FALS_TOP = {0x280, 0x288, 0x284, 0x28c, 0x2b8, 0x2a8, 0x970, 0x97d, 0x99d, 0x9bd};
static const AnswerSlots A_FALS_BOTTOM = {0x2a0, 0x2a8, 0x2a4, 0x2ac, 0x2b8, 0x2a8, 0x970, 0x97d, 0x99d, 0x9bd};
static s32 str_len(const char *s) { s32 n = 0; while (s[n]) n++; return n; }
static s32 text_width(u8 *g, const char *s) {
  s32 w = 0;
  for (s32 i = 0; i < str_len(s) + 1; i++) w += Font_GetGlyph(P(g, 0x6c), s[i]);
  return w;
}
/* 00414150 */
u8 *__thiscall ChoiceGump_ctor(u8 *g, u8 *f) {
  GumpPlain_ctor(g, 0, -5, 0x22);
  Cache_ctor(g + 0x28c);
  Cache_ctor(g + 0x2ac);
  *(u32 *)g = 0x0049b8a0;
  I32(g, 0x54) = GUMP_MODE;
  GUMP_MODE = 2;
  I32(g, 0x58) = crt_rand() % 2;
  FindForm(f, 0x45555254, 0);
  FindForm(f, 0x444e4f53, 0);
  FindChunk(f, 0x5f44495f, 0);
  I32(g, 0x5c) = File_ReadLong(f);
  I32(g, 0x5c) += 0x1515fec6;
  iff_skip(f);
  IffFile_ExitForm(f);
  IffFile_ExitForm(f);
  s32 c = LAST_ANSWER[I32(g, 0x5c)];
  I32(g, 0x64) = c;
  if (c != -1) {
    I32(g, 0x60) = 1;
    if (I32(g, 0x58)) I32(g, 0x64) = c == 0;
  } else I32(g, 0x60) = 0;
  Gump_AddKeyFilter(g, 0x1c, 0x48, 0x50, 0);
  /* TRUE on top unless swapped; FALS the other */
  if (FindForm(f, 0x45555254, 0)) read_answer(g, f, I32(g, 0x58) ? &A_TRUE_BOTTOM : &A_TRUE_TOP); else { File_Close(f); FatalError((const char *)0x004a1b38, SRC_GC, 0x967); }
  if (FindForm(f, 0x534c4146, 0)) read_answer(g, f, I32(g, 0x58) ? &A_FALS_TOP : &A_FALS_BOTTOM);
  else { File_Close(f); FatalError((const char *)0x004a1b10, SRC_GC, 0x9cf); }
  u8 *bm = *(u8 *P32 *)SCREEN;
  I32(g, 0x24) = 0;
  I32(g, 0x28) = 0;
  I32(g, 0x2c) = I32(bm, 4);
  I32(g, 0x30) = I32(bm, 8);
  Mouse_SetBounds(0, 0, 0x27f, 0x1df);
  u8 *font = P(FONTS, 0x10);
  P(g, 0x6c) = font;
  s32 h = Font_Height(font);
  I32(g, 0x274) = 10;
  I32(g, 0x27c) = 0x1d7 - h;
  clear_bands();
  show_bands();
  I32(g, 0x270) = 0;
  I32(g, 0x278) = 0;
  I32(g, 0x270) += text_width(g, (const char *)P(g, 0x280));
  I32(g, 0x278) += text_width(g, (const char *)P(g, 0x2a0));
  I32(g, 0x270) = (0x280 - I32(g, 0x270)) / 2;
  I32(g, 0x278) = (0x280 - I32(g, 0x278)) / 2;
  Pointer_SaveRelPos(POINTER);
  bm = *(u8 *P32 *)SCREEN;
  s32 x = I32(bm, 4) / 2, y = I32(bm, 8) / 2;
  U16(POINTER, 0x14) = (u16)x;
  U16(POINTER, 0x16) = (u16)y;
  Mouse_SetPos(x, y);
  I32(g, 0x68) = U16(POINTER, 0x16);
  Pointer_SaveRelPos(POINTER);
  U16(POINTER, 0x16) = 0xf0;
  PTR_SETPOS(0, 0xf0);
  Palette_FindBrightest(Movie_GetPalette());
  Palette_FindClosestGray(Movie_GetPalette(), 0xf);
  for (int i = 0; i < 0xff; i++) { g[0x70 + i] = 0; g[0x170 + i] = 0; }
  g[0x16f] = GLOBAL(0x004aa74e, u8);
  g[0x26f] = GLOBAL(0x004aa84e, u8);
  return g;
}
/* 004149c0: the answer kept, the screen and the pointer back */
void __fastcall ChoiceGump_dtor(u8 *g) {
  *(u32 *)g = 0x0049b8a0;
  if (P(g, 0x280)) { Mem_Free(P(g, 0x280)); P(g, 0x280) = 0; }
  if (P(g, 0x2a0)) { Mem_Free(P(g, 0x2a0)); P(g, 0x2a0) = 0; }
  Snd_StopAll(SND);
  clear_bands();
  show_bands();
  Pointer_RestoreRelPos(POINTER);
  if (I32(g, 0x58)) I32(g, 0x64) = I32(g, 0x64) == 0;
  LAST_ANSWER[I32(g, 0x5c)] = (s8)I32(g, 0x64);
  u8 *bm = *(u8 *P32 *)SCREEN;
  I32(g, 0x24) = 0;
  I32(g, 0x28) = 0;
  I32(g, 0x2c) = I32(bm, 4);
  I32(g, 0x30) = I32(bm, 8);
  bm = *(u8 *P32 *)SCREEN;
  Mouse_SetBounds(0, 0, I32(bm, 4), I32(bm, 8));
  GUMP_MODE = I32(g, 0x54);
  Cache_dtor(g + 0x2ac);
  Cache_dtor(g + 0x28c);
  GumpPlain_dtor(g);
}
/* 004149a0 */
u8 *__thiscall ChoiceGump_Destroy(u8 *g, u32 flags) {
  X_ChoiceDtor(g);
  if (flags & 1) op_delete(g);
  return g;
}
/* 00414af0: both answers, the selected one over in its own colours with
   its sound */
void __thiscall ChoiceGump_Draw(u8 *g, s32 x_, s32 y_) {
  char buf[0x50];
  crt_sprintf(buf, FMT_S, P(g, 0x2a0));
  DrawText(SCREEN, I32(g, 0x278), I32(g, 0x27c), I32(g, 0x6c), buf, g + 0x170);
  crt_sprintf(buf, FMT_S, P(g, 0x280));
  DrawText(SCREEN, I32(g, 0x270), I32(g, 0x274), I32(g, 0x6c), buf, g + 0x170);
  s32 c = I32(g, 0x64);
  if (c == 1) {
    if (!SND_MUTED && I32(g, 0x288)) {
      Snd_Stop(SND, I32(g, 0x2bc), -1);
      Snd_Play(SND, g + 0x284, 0x8000, SND_VOLUME, 0);
      I32(g, 0x29c) = I32(g, 0x288);
    }
    crt_sprintf(buf, FMT_S, P(g, 0x280));
    DrawText(SCREEN, I32(g, 0x270), I32(g, 0x274), I32(g, 0x6c), buf, g + 0x70);
  } else if (c == 0) {
    if (!SND_MUTED && I32(g, 0x2a8)) {
      Snd_Stop(SND, I32(g, 0x29c), -1);
      Snd_Play(SND, g + 0x2a4, 0x8000, SND_VOLUME, 0);
      I32(g, 0x2bc) = I32(g, 0x2a8);
    }
    crt_sprintf(buf, FMT_S, P(g, 0x2a0));
    DrawText(SCREEN, I32(g, 0x278), I32(g, 0x27c), I32(g, 0x6c), buf, g + 0x70);
  }
  I32(g, 0x40) = 0;
  show_bands();
}
/* the answer (as TRUE 1 / FALS 0) sent to the parent */
static void answer(u8 *g) {
  s32 c = I32(g, 0x64);
  if (c != 1 && c != 0) return;
  if (I32(g, 0x58)) c = c == 0;
  u8 e[0x20];
  GumpEvent_Send(EVQ, *(GEv *)GumpEvent_Set(e, 0x100, 0, 0, (u32)c, (u32)g, (u32)P(g, 0x10), 0));
  GumpEvent_dtor(e);
}
/* 00414cf0: Enter answers; Up / Down move (unless the answer is kept) */
void __thiscall ChoiceGump_OnKey(u8 *g, u32 *ev) {
  if (ev[1] != 1) return;
  u32 k = ev[3];
  if (k == 0x1c) answer(g);
  else if (k == 0x48) {
    if (I32(g, 0x64) == 1 || I32(g, 0x60)) return;
    I32(g, 0x64) = 1;
    U16(POINTER, 0x16) = 0;
    PTR_SETPOS(0, 0);
    I32(g, 0x40) = 1;
  } else if (k == 0x50) {
    if (I32(g, 0x64) == 0 || I32(g, 0x60)) return;
    I32(g, 0x64) = 0;
    U16(POINTER, 0x16) = 0x1df;
    PTR_SETPOS(0, 0x1df);
    I32(g, 0x40) = 1;
  }
}
/* 00414e20 */
void __thiscall ChoiceGump_OnButton1Down(u8 *g, u32 *ev) { I32(g, 0x20) |= 0x40; }
/* 00414e30: the pointer in the top or bottom band selects */
void __thiscall ChoiceGump_OnPointerMove(u8 *g, u32 *ev) {
  s32 old = I32(g, 0x64);
  if (!I32(g, 0x60)) {
    if ((s32)ev[2] > 0x17c) I32(g, 0x64) = 0;
    if ((s32)ev[2] < 0x64) I32(g, 0x64) = 1;
  }
  I32(g, 0x40) = I32(g, 0x64) != old;
}
/* 00414e70 */
void __thiscall ChoiceGump_OnButtonUp(u8 *g, u32 *ev) {
  answer(g);
  I32(g, 0x20) &= ~0x40;
}

const Hook gumpchoice_hooks[] = {
  {0x00414150, (void *)ChoiceGump_ctor, "ChoiceGump_ctor"},
  {0x004149a0, (void *)ChoiceGump_Destroy, "ChoiceGump_Destroy"},
  {0x004149c0, (void *)ChoiceGump_dtor, "ChoiceGump_dtor"},
  {0x00414af0, (void *)ChoiceGump_Draw, "ChoiceGump_Draw"},
  {0x00414cf0, (void *)ChoiceGump_OnKey, "ChoiceGump_OnKey"},
  {0x00414e20, (void *)ChoiceGump_OnButton1Down, "ChoiceGump_OnButton1Down"},
  {0x00414e30, (void *)ChoiceGump_OnPointerMove, "ChoiceGump_OnPointerMove"},
  {0x00414e70, (void *)ChoiceGump_OnButtonUp, "ChoiceGump_OnButtonUp"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_ch_seed, g_ch_fold, g_ch_ev[8], g_ch_vt[24];
static u8 g_ch_g[0x2d0], g_ch_f[0xa0], g_ch_ptr[0x20], g_ch_bm[0x10], *g_ch_scr, g_ch_fonts[0x20], g_ch_txt[4][0x20];
static u8 g_ch_dib[0x4b000], *g_ch_dibp;
static s8 g_ch_keep_ans[16];
static int g_ch_na;
static u32 ch_rand(void) { g_ch_seed = g_ch_seed * 1103515245u + 12345u; return g_ch_seed >> 8; }
static s32 ch_r(s32 lo, s32 hi) { return lo + (s32)(ch_rand() % (u32)(hi - lo + 1)); }
static u32 ch_word(void) { return ((ch_rand() << 8) ^ ch_rand()) | 0x10000000u; }
static u32 ch_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void ch_mix(u32 v) { g_ch_fold = g_ch_fold * 31 + v; }
static s32 ch_fold_n(u32 ecx, const u32 *a, int n) { u32 v = ch_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + ch_canon(a[i]); ch_mix(v); return (s32)ch_word(); }
static s32 ch_f0(u32 ecx, const u32 *a) { return ch_fold_n(ecx, a, 0); }
static s32 ch_f1(u32 ecx, const u32 *a) { return ch_fold_n(ecx, a, 1); }
static s32 ch_f2(u32 ecx, const u32 *a) { return ch_fold_n(ecx, a, 2); }
static s32 ch_f3(u32 ecx, const u32 *a) { return ch_fold_n(ecx, a, 3); }
static s32 ch_f4(u32 ecx, const u32 *a) { return ch_fold_n(ecx, a, 4); }
static s32 ch_this3(u32 ecx, const u32 *a) { ch_fold_n(ecx, a, 3); return (s32)ecx; }
static s32 ch_find(u32 ecx, const u32 *a) { ch_mix(ch_canon(ecx) + 3 * a[0] + 5 * a[1]); return ch_rand() % 5 ? 1 : 0; }
static s32 ch_long(u32 ecx, const u32 *a) { ch_mix(ch_canon(ecx)); I32(ecx, 0x90) = ch_r(0, 0x30); I32(ecx, 0x94) = ch_r(0, 999); return ch_r(0, 15) - 0x1515fec6; }
static s32 ch_fatal(u32 ecx, const u32 *a) { ch_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 ch_alloc(u32 ecx, const u32 *a) {
  ch_mix(a[0]);
  u8 *t = g_ch_txt[g_ch_na++ & 3];
  int n = ch_r(0, 20);
  for (int i = 0; i < n; i++) t[i] = (u8)('a' + ch_r(0, 25));
  t[n] = 0;
  return (s32)t;
}
static s32 ch_read(u32 ecx, const u32 *a) { ch_mix(ch_canon(ecx) + 3 * ch_canon(a[0]) + 5 * a[1]); return 0; }
static s32 ch_height(u32 ecx, const u32 *a) { ch_mix(a[0]); return ch_r(4, 20); }
static s32 ch_glyph(u32 ecx, const u32 *a) { ch_mix(a[0] + 3 * a[1]); return ch_r(0, 12); }
static s32 ch_rnd(u32 ecx, const u32 *a) { ch_mix(9); return ch_rand() & 1 ? ch_r(0, 0x7fff) : -ch_r(1, 0x7fff); }
static s32 ch_set(u32 ecx, const u32 *a) { ch_mix(ch_canon(ecx)); for (int i = 0; i < 7; i++) { ch_mix(ch_canon(a[i])); ((u32 *)ecx)[i] = a[i]; } return (s32)ecx; }
static s32 ch_send(u32 ecx, const u32 *a) { ch_mix(ch_canon(ecx) + 3 * a[6]); return 0; }
static s32 ch_sprintf(u32 ecx, const u32 *a) { ch_mix(ch_canon(a[0]) + 3 * a[1] + 5 * a[2]); return 0; }
static s32 ch_text(u32 ecx, const u32 *a) { ch_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * ch_canon(a[4]) + 13 * a[5]); return 0; }
static s32 ch_keyf(u32 ecx, const u32 *a) { ch_mix(ch_canon(a[0]) + 3 * a[1] + 5 * a[2] + 7 * a[3]); ch_mix(a[4]); return 0; }
static s32 ch_pal(u32 ecx, const u32 *a) { ch_mix(7); return (s32)g_ch_bm; }
static u32 ch_state(void) {
  u32 h = (u32)GUMP_MODE;
  for (int i = 0; i < 0x2d0; i += 4) h = h * 31 + *(u32 *)(g_ch_g + i);
  for (int i = 0; i < 0xa0; i += 4) h = h * 31 + *(u32 *)(g_ch_f + i);
  for (int i = 0; i < 0x20; i += 4) h = h * 31 + *(u32 *)(g_ch_ptr + i);
  for (int i = 0; i < 16; i++) h = h * 31 + (u8)LAST_ANSWER[i];
  for (u32 i = 0; i < sizeof g_ch_dib; i += 0x100) h = h * 31 + *(u32 *)(g_ch_dib + i);
  for (int k = 0; k < 4; k++) for (int i = 0; i < 0x20; i += 4) h = h * 31 + *(u32 *)(g_ch_txt[k] + i);
  return h;
}
static int t_gumpchoice(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, ch_fatal}, {0x00490810, 1, 0, 1, 0, 0, ch_f1}, {0x00480b0b, 1, 0, 1, 0, 0, ch_alloc},
    {0x00480c92, 1, 0, 1, 0, 0, ch_f1}, {0x00491050, 0, 0, 1, 0, 0, ch_rnd}, {0x00490820, 3, 0, 1, 0, 0, ch_sprintf},
    {0x004835b0, 2, 1, 0, 0, 0, ch_find}, {0x00483830, 2, 1, 0, 0, 0, ch_find}, {0x00483e70, 0, 1, 0, 0, 0, ch_long},
    {0x00483c50, 2, 1, 0, 0, 0, ch_read}, {0x00483b10, 0, 1, 0, 0, 0, ch_f0}, {0x004860a0, 2, 1, 0, 0, 0, ch_read},
    {0x00483950, 0, 1, 0, 0, 0, ch_f0}, {0x00484760, 0, 1, 0, 0, 0, ch_f0}, {0x00484780, 0, 1, 0, 0, 0, ch_f0},
    {0x004847c0, 1, 1, 0, 0, 0, ch_f1}, {0x00484830, 1, 1, 0, 0, 0, ch_f1}, {0x00481540, 5, 0, 1, 0, 0, ch_keyf},
    {0x00401360, 3, 1, 0, 0, 0, ch_this3}, {0x004013c0, 0, 1, 0, 0, 0, ch_f0}, {0x004709e0, 4, 0, 1, 0, 0, ch_f4},
    {0x00470930, 2, 0, 1, 0, 0, ch_f2}, {0x00475218, 1, 0, 1, 0, 0, ch_height}, {0x0047522b, 2, 0, 1, 0, 0, ch_glyph},
    {0x004753e1, 6, 0, 1, 0, 0, ch_text}, {0x00405890, 3, 0, 1, 0, 0, ch_f3}, {0x00458bc0, 0, 1, 0, 0, 0, ch_f0},
    {0x00458c20, 0, 1, 0, 0, 0, ch_f0}, {0x0041bfa0, 0, 0, 1, 0, 0, ch_pal}, {0x00411400, 1, 0, 1, 0, 0, ch_f1},
    {0x004114a0, 2, 0, 1, 0, 0, ch_f2}, {0x00438e10, 4, 1, 0, 0, 0, ch_f4}, {0x004390c0, 2, 1, 0, 0, 0, ch_f2},
    {0x00439120, 0, 1, 0, 0, 0, ch_f0}, {0x00482650, 7, 1, 0, 0, 0, ch_set}, {0x00482690, 0, 1, 0, 0, 0, ch_f0},
    {0x00481ad0, 8, 1, 0, 0, 0, ch_send}, {0x004149c0, 0, 1, 0, 0, 0, ch_f0},
    {0, 4, 1, 0, 0, 0, ch_f4},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gumpchoice_hooks / sizeof gumpchoice_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_ch_vt[0x14 / 4] = (u32)g_trace_thunks[ND - 1];
  u32 keep[7] = {(u32)SND_MUTED, (u32)POINTER, (u32)SCREEN, (u32)DIB, (u32)FONTS, (u32)GUMP_MODE, (u32)LANGUAGE};
  for (int i = 0; i < 16; i++) g_ch_keep_ans[i] = LAST_ANSWER[i];
  int bad = 0;
  for (int it = 0; it < 4000; it++) {
    const Hook *hk = &gumpchoice_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_ch_seed = seed; g_ch_fold = 0; g_ch_na = 0;
      for (int i = 0; i < 0x2d0; i += 4) *(u32 *)(g_ch_g + i) = ch_rand() & 1 ? (u32)ch_r(-1, 9) : ch_word();
      I32(g_ch_g, 0x5c) = ch_r(0, 15); I32(g_ch_g, 0x58) = ch_rand() & 1; I32(g_ch_g, 0x60) = ch_rand() & 1;
      I32(g_ch_g, 0x64) = ch_r(-1, 2);
      for (int k = 0; k < 4; k++) { int n = ch_r(0, 30); for (int i = 0; i < 0x20; i++) g_ch_txt[k][i] = i < n ? (u8)('A' + ch_r(0, 25)) : 0; }
      P(g_ch_g, 0x280) = g_ch_txt[0]; P(g_ch_g, 0x2a0) = g_ch_txt[1];
      if (x == 0x004149c0 && (ch_rand() & 1)) { P(g_ch_g, 0x280) = 0; }
      for (int i = 0; i < 0xa0; i += 4) *(u32 *)(g_ch_f + i) = ch_word();
      for (int i = 0; i < 0x20; i += 4) { *(u32 *)(g_ch_ptr + i) = ch_word(); *(u32 *)(g_ch_fonts + i) = ch_word(); }
      *(u32 *P32 *)g_ch_ptr = g_ch_vt;
      I32(g_ch_bm, 4) = ch_r(300, 660); I32(g_ch_bm, 8) = ch_r(190, 500);
      g_ch_scr = g_ch_bm; SCREEN = (u8 *)&g_ch_scr;
      { u32 v = ch_word(); for (u32 i = 0; i < sizeof g_ch_dib; i += 0x100) *(u32 *)(g_ch_dib + i) = v; }
      g_ch_dibp = g_ch_dib; DIB = &g_ch_dibp;
      POINTER = g_ch_ptr; FONTS = g_ch_fonts; SND_MUTED = ch_rand() % 3 ? 0 : 1; GUMP_MODE = (s32)ch_word(); LANGUAGE = ch_r(0, 3);
      for (int i = 0; i < 16; i++) LAST_ANSWER[i] = (s8)ch_r(-1, 1);
      for (int i = 0; i < 8; i++) g_ch_ev[i] = ch_rand() & 1 ? (u32)ch_r(-1, 3) : ch_word();
      if (ch_rand() & 1) { g_ch_ev[1] = 1; static const u32 ks[] = {0x1c, 0x48, 0x50, 0x1d}; g_ch_ev[3] = ks[ch_rand() & 3]; }
      if (x == 0x00414e30) g_ch_ev[2] = (u32)ch_r(0, 480);
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00414150: r = ((u32(__thiscall *)(u8 *, u8 *))fn)(g_ch_g, g_ch_f) - (u32)g_ch_g; break;
        case 0x004149a0: r = ((u32(__thiscall *)(u8 *, u32))fn)(g_ch_g, (u32)ch_r(0, 3)) - (u32)g_ch_g; break;
        case 0x004149c0: ((void(__fastcall *)(u8 *))fn)(g_ch_g); break;
        case 0x00414af0: ((void(__thiscall *)(u8 *, s32, s32))fn)(g_ch_g, ch_r(0, 300), ch_r(0, 200)); break;
        default: ((void(__thiscall *)(u8 *, u32 *))fn)(g_ch_g, g_ch_ev); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = ch_state(); rv[s] = r; fo[s] = g_ch_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  SND_MUTED = (s32)keep[0]; POINTER = (u8 *)keep[1]; SCREEN = (u8 *)keep[2]; DIB = (u8 *P32 *)keep[3]; FONTS = (u8 *)keep[4]; GUMP_MODE = (s32)keep[5]; LANGUAGE = (s32)keep[6];
  for (int i = 0; i < 16; i++) LAST_ANSWER[i] = g_ch_keep_ans[i];
  return bad;
}
const Test gumpchoice_tests[] = {{"choice gump", t_gumpchoice}, {0}};
#else
const Test gumpchoice_tests[] = {{0}};
#endif
