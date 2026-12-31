/* The HUD message plaque: a PLAQ form of numbered 50-byte messages (in
   the game's language) and a set of plaque shapes of different widths;
   a message is shown on the narrowest plaque it fits, centred, for a
   time. Ported from the assembly.

   HudPlaque: +0 messages, +4 / +8 from the SVGA INFO (+8: font), +0xc
   font, +0x10 shapes, +0x14 shape count, +0x18 time left, +0x1c text
   (0x80), +0x9c text width, +0xa0 / +0xa4 plaque x / y, +0xa8 plaque
   frame, +0xac SVGA INFO (0x14 bytes), +0xc0..+0xc8 from it, +0xcc text
   y, +0xd0 shown, +0xd1 just hidden. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))

#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define File_Close ORIG(0x00483b10, void(__fastcall *)(u8 *))
#define File_dtor ORIG(0x00484090, void(__fastcall *)(u8 *))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))
#define Iff_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define IffFile_ExitForm ORIG(0x00483950, s32(__fastcall *)(u8 *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Font_GetGlyph ORIG(0x0047522b, s32(__cdecl *)(u8 *, s32))
#define Shape_FrameSize ORIG(0x00475c7e, u32(__cdecl *)(u8 *, s32))
#define Shape_FrameCount ORIG(0x00475dfe, s32(__cdecl *)(u8 *))

#define Font_Height ORIG(0x00475218, s32(__cdecl *)(u8 *))
#define Surface_Blit ORIG(0x00473687, s32(__cdecl *)(u8 *, s32, s32, u8 *, s32, s32, s32))
#define Raster_SetColourMap ORIG(0x0047fbd0, void(__cdecl *)(const u8 *))
#define Raster_FillTextured ORIG(0x0047fbf0, void(__cdecl *)(u8 *, s32, const s32 *, const u32 *, s32))
#define Font_DrawString ORIG(0x004753e1, s32(__cdecl *)(u8 *, s32, s32, u8 *, const char *, const u8 *))
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_Palette GLOBAL(0x004b369c, u8 *P32)
#define g_UseCdPath GLOBAL(0x0049f708, u8)
#define g_SubtitlesOn GLOBAL(0x004a4ba4, u8)
#define g_Fonts GLOBAL(0x004a95d0, u8 *P32 *P32)
#define g_Language GLOBAL(0x004a9720, s32)
#define g_FrameTicks GLOBAL(0x004ab280, s32)
#define TAG(a, b, c, d) ((u32)(a) | (u32)(b) << 8 | (u32)(c) << 16 | (u32)(d) << 24)
#define SKIP(f) (I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8)

/* 00459000 */
void __thiscall HudPlaque_LoadForm(u8 *p, u8 *f) {
  if (Iff_FindChunk(f, TAG('I', 'N', 'F', 'O'), 0)) {
    g_SubtitlesOn = Iff_ReadByte(f);
    SKIP(f);
  }
  if (!Iff_FindChunk(f, TAG('T', 'E', 'X', 'T'), 0)) FatalErrorF((const char *)0x004a4c1c);
  if (g_Language == 2) {
    if (!Iff_FindChunk(f, TAG('T', 'E', 'X', 'F'), 0)) Iff_FindChunk(f, TAG('T', 'E', 'X', 'T'), 0);
  } else if (g_Language == 1) {
    if (!Iff_FindChunk(f, TAG('T', 'E', 'X', 'G'), 0)) Iff_FindChunk(f, TAG('T', 'E', 'X', 'T'), 0);
  }
  u8 *m = Mem_Alloc(0x5aa);
  PTR(p, 0) = m;
  for (int i = 0; i < 0x5aa; i++) m[i] = 0;
  s32 n = (s32)((u32)I32(f, 0x90) / 0x33);
  if (n > 0) {
    u8 rec[0x34];
    rec[0x33] = 0;
    for (; n; n--) {
      File_Read(f, rec, 0x33);
      char *d = (char *)PTR(p, 0) + rec[0] * 0x32;
      const char *s = (const char *)rec + 1;
      do *d++ = *s; while (*s++);
    }
  }
  SKIP(f);
  if (!IffFile_FindForm(f, TAG('S', 'V', 'G', 'A'), 0)) FatalErrorF((const char *)0x004a4c00);
  if (!Iff_FindChunk(f, TAG('I', 'N', 'F', 'O'), 0)) FatalErrorF((const char *)0x004a4be0);
  File_Read(f, p + 0xac, 0x14);
  SKIP(f);
  if (!Iff_FindChunk(f, TAG('S', 'H', 'A', 'P'), 0)) FatalErrorF((const char *)0x004a4bc0);
  PTR(p, 0x10) = Mem_Alloc(I32(f, 0x90));
  File_Read(f, PTR(p, 0x10), I32(f, 0x90));
  SKIP(f);
  IffFile_ExitForm(f);
  I32(p, 4) = I32(p, 0xac);
  I32(p, 8) = I32(p, 0xb0);
}

/* 00458f30 */
void __thiscall HudPlaque_Load(u8 *p, const char *name) {
  u8 file[0xa4];
  char path[0x50];
  I32(p, 0x18) = 0;
  if (g_UseCdPath) Path_Build(path, (const char *)0x004a9e20, name, (const char *)0x0049fb18);
  else Path_Build(path, (const char *)0x004a0df8, name, (const char *)0x004a3020);
  IffFile_ctor(file);
  File_Open(file, path, 1, 1, 0);
  if (!IffFile_FindForm(file, TAG('P', 'L', 'A', 'Q'), 0)) FatalErrorF((const char *)0x004a4ba8);
  HudPlaque_LoadForm(p, file);
  File_Close(file);
  U8(p, 0xd1) = 0;
  File_dtor(file);
}

/* 00459220 */
void __fastcall HudPlaque_Free(u8 *p) {
  Mem_Free(PTR(p, 0x10));
  PTR(p, 0x10) = 0;
  Mem_Free(PTR(p, 0));
  PTR(p, 0) = 0;
}

/* 00459250 */
u8 *__fastcall FontRef_Get(u8 *p) { return g_Fonts[I32(p, 8)]; }

/* 004592c0: the plaque frame for a text width: the narrowest at least as
   wide, else the widest */
s32 __thiscall HudPlaque_PickFrame(u8 *p, s32 w) {
  s32 need = w + I32(p, 0xc4) * 2, best = 0, bi = 0;
  if (I32(p, 0x14) <= 1) return 0;
  for (s32 i = 0; I32(p, 0x14) > i; i++) {
    s32 fw = (s32)Shape_FrameSize(PTR(p, 0x10), i) >> 16;
    if (need > best) { if (fw <= best) continue; }
    else if (need == best || fw >= best || need > fw) continue;
    best = fw;
    bi = i;
  }
  return bi;
}

/* 00459330 */
void __thiscall HudMessage_SetText(u8 *p, const char *s) {
  if (!PTR(p, 0xc)) return;
  s32 i = 0;
  I32(p, 0x9c) = 0;
  for (s32 c = (s8)s[0]; c && i < 0x7f; c = (s8)s[i]) {
    U8(p, 0x1c + i) = (u8)c;
    i++;
    I32(p, 0x9c) += Font_GetGlyph(PTR(p, 0xc), c);
  }
  U8(p, 0x1c + i) = 0;
  s32 fr = HudPlaque_PickFrame(p, I32(p, 0x9c));
  I32(p, 0xa8) = fr;
  u32 fs = Shape_FrameSize(PTR(p, 0x10), fr);
  I32(p, 0xa0) = (I32(g_Screen, 0xc) - ((s32)fs >> 16)) >> 1;
  I32(p, 0xa4) = I32(p, 0xc0);
  s32 m = I32(p, 0xc8);
  I32(p, 0xcc) = (((s32)(fs & 0xffff) - I32(PTR(p, 0xc), 8) - m * 2) >> 1) + m;
}

/* 00459260 */
void __thiscall HudPlaque_Init(u8 *p, s32 unused) {
  (void)unused;
  PTR(p, 0xc) = FontRef_Get(p);
  I32(p, 0x14) = Shape_FrameCount(PTR(p, 0x10));
  I32(p, 0xc4) = I32(p, 0xb8);
  I32(p, 0xc0) = I32(p, 0xb4);
  I32(p, 0xc8) = I32(p, 0xbc);
  if (U8(p, 0xd0)) HudMessage_SetText(p, (const char *)p + 0x1c);
}

static void hm_hide(u8 *p) {
  U8(p, 0xd0) = 0;
  U8(p, 0xd1) = 1;
  I32(p, 0x18) = 0;
}

/* 004593f0 */
void __thiscall Subtitle_Show(u8 *p, const char *s, s32 t) {
  if (!g_SubtitlesOn) return;
  if (U8(p, 0xd0)) hm_hide(p);
  HudMessage_SetText(p, s);
  U8(p, 0xd0) = 1;
  I32(p, 0x18) = t;
}

/* 00459450 */
void __thiscall HudMessage_Show(u8 *p, u32 id, s32 t) {
  if (U8(p, 0xd0)) hm_hide(p);
  HudMessage_SetText(p, (const char *)PTR(p, 0) + (u8)id * 0x32);
  U8(p, 0xd0) = 1;
  I32(p, 0x18) = t;
}

/* 004594b0 */
void __fastcall HudMessage_Update(u8 *p) {
  if (!PTR(p, 0xc)) HudPlaque_Init(p, 0);
  if (!U8(p, 0xd0)) return;
  I32(p, 0x18) -= g_FrameTicks;
  if (I32(p, 0x18) <= 0) hm_hide(p);
}

/* 00459500: the shown plaque's text box, darkened: the screen under it
   (2 * +0xc4 + text width by font height + 2 * +0xc8, centred, at y
   +0xc0 + +0xc8) copied to a buffer and drawn back through the colour
   map at palette +0x2a00 within the screen clip set to the box; then the
   text. Clears "just hidden" (+0xd1); does nothing on the frame a message
   was hidden. (The vertices' colour and w words are left unset.) */
void __fastcall HudMessage_Draw(u8 *p) {
  if (U8(p, 0xd0) && !U8(p, 0xd1) && PTR(p, 0xc)) {
    u8 *c = g_Screen;
    s32 x = (I32(c, 0xc) - I32(p, 0x9c)) >> 1;
    s32 y = I32(p, 0xc0) + I32(p, 0xc8);
    s32 h = Font_Height(PTR(p, 0xc)) + 2 * I32(p, 0xc8);
    s32 w = 2 * I32(p, 0xc4) + I32(p, 0x9c);
    u8 *buf = Mem_Alloc((u32)(w * h));
    u32 sf[5] = {(u32)buf, (u32)(w - 1), (u32)(h - 1), 0, 0};
    u32 lc[5] = {(u32)sf, 0, 0, (u32)(w - 1), (u32)(h - 1)};
    s32 old[4] = {I32(c, 4), I32(c, 8), I32(c, 0xc), I32(c, 0x10)};
    I32(c, 4) = x - I32(p, 0xc4);
    I32(c, 8) = y - I32(p, 0xc8);
    I32(c, 0xc) = I32(p, 0xc4) + w + x - 1;
    I32(c, 0x10) = y + h - 1;
    s32 v[24];
    v[0] = 0; v[1] = 0; v[3] = 0; v[4] = 0;
    v[6] = w; v[7] = 0; v[9] = (w - 1) << 16; v[10] = 0;
    v[12] = w; v[13] = h; v[15] = (w - 1) << 16; v[16] = (h - 1) << 16;
    v[18] = 0; v[19] = h; v[21] = 0; v[22] = (h - 1) << 16;
    Surface_Blit(c, 0, 0, (u8 *)lc, 0, 0, -1);
    Raster_SetColourMap(g_Palette + 0x2a00);
    Raster_FillTextured(c, 4, v, sf, 1);
    Mem_Free(buf);
    I32(c, 4) = old[0]; I32(c, 8) = old[1]; I32(c, 0xc) = old[2]; I32(c, 0x10) = old[3];
    Font_DrawString(c, x, y, PTR(p, 0xc), (const char *)p + 0x1c, (const u8 *)0x004aa1a8);
  }
  U8(p, 0xd1) = 0;
}

const Hook hudmsg_hooks[] = {
  {0x00458f30, (void *)HudPlaque_Load, "Plaque_Load"}, {0x00459000, (void *)HudPlaque_LoadForm, "Plaque_LoadForm"},
  {0x00459220, (void *)HudPlaque_Free, "HudPlaque_Free"}, {0x00459250, (void *)FontRef_Get, "FontRef_Get"},
  {0x00459260, (void *)HudPlaque_Init, "HudPlaque_Init"}, {0x004592c0, (void *)HudPlaque_PickFrame, "HudPlaque_PickFrame"},
  {0x00459330, (void *)HudMessage_SetText, "HudMessage_SetText"}, {0x004593f0, (void *)Subtitle_Show, "Subtitle_Show"},
  {0x00459450, (void *)HudMessage_Show, "HudMessage_Show"}, {0x004594b0, (void *)HudMessage_Update, "HudMessage_Update"},
  {0x00459500, (void *)HudMessage_Draw, "HudMessage_Draw"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a plaque, its message table, fonts and shapes in an arena;
   the IFF calls served by stubs that size the chunks and fill records */
static u8 g_hm_ar[0x1400];
enum { H_P = 0, H_MSG = 0x100 /* 0x5b0 */, H_FONT = 0x6c0, H_FT = 0x6e0, H_SCR = 0x700, H_TXT = 0x720, H_HEAP = 0x800 /* 3 x 0x300 */, H_FILE = 0x1100 };
static u32 g_hm_k, g_hm_n, g_hm_heap;
static u32 hmh(u32 k) { u32 x = g_hm_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 hms(s32 lo, s32 hi) { return lo + (s32)(hmh(g_hm_n++) % (u32)(hi - lo + 1)); }
static s32 hmr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 hm_ctor(u32 ecx, const u32 *a) { for (int i = 0; i < 0xa4; i++) ((u8 *)ecx)[i] = 0; return 0; }
static s32 hm_find(u32 ecx, const u32 *a) {
  s32 ok = hms(0, 5) != 0;
  if (ok) { I32(ecx, 0x90) = hms(0, 3) ? hms(0, 0x33 * 6) : hms(0, 0x200); I32(ecx, 0x94) = hms(0, 0x40); }
  return ok;
}
static s32 hm_byte(u32 ecx, const u32 *a) { return hms(0, 1); }
static s32 hm_read(u32 ecx, const u32 *a) {
  u8 *d = (u8 *)a[0];
  s32 n = (s32)a[1];
  if (n > 0x300) n = 0x300;
  for (s32 i = 0; i < n; i++) d[i] = (u8)hms(0x20, 0x7e);
  if (a[1] == 0x33) { d[0] = (u8)hms(0, 28); d[hms(2, 0x32)] = 0; }
  return (s32)a[1];
}
static s32 hm_alloc(u32 ecx, const u32 *a) { return (s32)(g_hm_ar + H_HEAP + 0x300 * (g_hm_heap++ % 3)); }
static s32 hm_alloc_msg(u32 ecx, const u32 *a) { return a[0] == 0x5aa ? (s32)(g_hm_ar + H_MSG) : hm_alloc(ecx, a); }
static s32 hm_glyph(u32 ecx, const u32 *a) { return (s32)((a[1] * 7 + (a[0] >> 4)) & 0xf); }
static s32 hm_fsize(u32 ecx, const u32 *a) { return (s32)(hmh(100 + (a[1] & 0xff)) & 0x01ff00ff); }
static s32 hm_fcount(u32 ecx, const u32 *a) { return hms(-1, 6); }
static u32 g_hm_sp;
static s32 hm_fold(u32 v) { return (s32)(v - (g_hm_sp - 0x10000) < 0x20000 ? 0x57ac0000 : v); }
static s32 hm_fheight(u32 ecx, const u32 *a) { return hms(0, 3) ? hms(4, 14) : hms(0, 0x40); }
static s32 hm_blit(u32 ecx, const u32 *a) {   /* (src, sx, sy, dst clip, dx, dy, colour): the clip and its surface */
  const u32 *lc = (const u32 *)a[3], *sf = (const u32 *)lc[0];
  s32 r = 0;
  for (int i = 1; i < 5; i++) r = r * 31 + (s32)lc[i];
  for (int i = 0; i < 5; i++) r = r * 31 + hm_fold(sf[i]);
  const u8 *c = (const u8 *)a[0];
  for (int i = 4; i < 0x14; i += 4) r = r * 31 + I32(c, i);
  return r;
}
static s32 hm_fill(u32 ecx, const u32 *a) {   /* (clip, n, verts: x y . u v, surface, mode) */
  const s32 *v = (const s32 *)a[2];
  const u32 *sf = (const u32 *)a[3];
  s32 r = 0;
  for (int k = 0; k < 4; k++) { r = r * 31 + v[6 * k]; r = r * 31 + v[6 * k + 1]; r = r * 31 + v[6 * k + 3]; r = r * 31 + v[6 * k + 4]; }
  for (int i = 0; i < 5; i++) r = r * 31 + hm_fold(sf[i]);
  const u8 *c = (const u8 *)a[0];
  for (int i = 4; i < 0x14; i += 4) r = r * 31 + I32(c, i);
  return r;
}
static int t_hudmsg(void) {
  static TraceDef defs[] = {
    {0x489980, 3, 1, 0}, {0x4834e0, 0, 1, 0, 0, 0, hm_ctor}, {0x483a00, 4, 1, 0}, {0x4835b0, 2, 1, 0, 0, 0, hm_find},
    {0x4702b0, 1, 0, 1}, {0x483b10, 0, 1, 0}, {0x484090, 0, 1, 0}, {0x483830, 2, 1, 0, 0, 0, hm_find},
    {0x483e30, 0, 1, 0, 0, 0, hm_byte}, {0x483c50, 2, 1, 0, 0, 0, hm_read}, {0x483950, 0, 1, 0}, {0x480b0b, 1, 0, 1, 0, 0, hm_alloc_msg},
    {0x480c92, 1, 0, 1}, {0x47522b, 2, 0, 1, 0, 0, hm_glyph}, {0x475c7e, 2, 0, 1, 0, 0, hm_fsize}, {0x475dfe, 1, 0, 1, 0, 0, hm_fcount},
    {0x475218, 1, 0, 1, 0, 0, hm_fheight}, {0x473687, 7, 0, 1, 0, 0, hm_blit}, {0x47fbd0, 1, 0, 1}, {0x47fbf0, 5, 0, 1, 0, 0, hm_fill},
    {0x4753e1, 6, 0, 1},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x49f97c, 4}, {0x49f708, 1}, {0x4a4ba4, 1}, {0x4a95d0, 4}, {0x4a9720, 4}, {0x4ab280, 4}, {0x4b369c, 4}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 22 };
  static u8 save[sizeof g_hm_ar], mout[2][sizeof g_hm_ar], gsave[NG], gin[NG], gout[2][NG];
  #define HG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *g = (u8 *)rg[r][0] + i; body; } }
  #define HB(o) (g_hm_ar + (o))
  #define HS(a, v) HG(if ((u32)g == (a)) { *(u32 *)(gin + o) = (u32)(v); })
  #define HS8(a, v) HG(if ((u32)g == (a)) { gin[o] = (u8)(v); })
  HG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof hudmsg_hooks / sizeof hudmsg_hooks[0] - 1 };
  for (int it = 0; it < 12000; it++) {
    const Hook *hk = &hudmsg_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_hm_ar, sizeof g_hm_ar);
    u8 *p = HB(H_P);
    PTR(p, 0) = HB(H_MSG); PTR(p, 0xc) = hmr(0, 4) ? HB(H_FONT) : 0; PTR(p, 0x10) = (u8 *)0x00ab0000;
    I32(p, 8) = hmr(0, 3); I32(p, 0x14) = hmr(-1, 6); I32(p, 0x18) = hmr(-0x20, 0x40); U8(p, 0xd0) = (u8)hmr(0, 1);
    U8(p, 0x1c + hmr(0, 0x7f)) = 0;
    U8(p, 0xd1) = (u8)(hmr(0, 3) == 0);
    for (int i = 0; i < 0xc; i++) I32(p, 0xac + 4 * i) = hmr(-8, 0x40);
    for (int i = 0; i < 29; i++) U8(HB(H_MSG), i * 0x32 + hmr(0, 0x31)) = 0;
    for (int i = 0; i < 4; i++) PTR(HB(H_FT), 4 * i) = HB(H_FONT);
    I32(HB(H_FONT), 8) = hmr(0, 0x20); I32(HB(H_SCR), 0xc) = hmr(0, 640);
    U8(HB(H_TXT), hmr(0, 0x9f)) = 0;
    HG((void)g; gin[o] = (u8)rng_next());
    HS(0x49f97c, HB(H_SCR)); HS8(0x49f708, hmr(0, 1)); HS8(0x4a4ba4, hmr(0, 2) != 0); HS(0x4a95d0, HB(H_FT)); HS(0x4a9720, hmr(0, 3));
    HS(0x4ab280, hmr(0, 0x20)); HS(0x4b369c, 0x00ab0000 + hmr(0, 0x100));
    I32(HB(H_SCR), 4) = hmr(-0x100, 0x300); I32(HB(H_SCR), 8) = hmr(-0x100, 0x300); I32(HB(H_SCR), 0x10) = hmr(-0x100, 0x300);
    u32 seed = rng_next(), a1 = rng_next(), a2 = rng_next();
    for (u32 i = 0; i < sizeof g_hm_ar; i++) save[i] = g_hm_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_hm_ar; i++) g_hm_ar[i] = save[i];
      HG(*g = gin[o]);
      g_hm_k = seed; g_hm_n = 0; g_hm_heap = 0; g_hm_sp = (u32)&s;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x00458f30: ((void(__thiscall *)(u8 *, const char *))fn)(p, (const char *)0x00ab1000); break;
        case 0x00459000: hm_ctor((u32)HB(H_FILE), 0); ((void(__thiscall *)(u8 *, u8 *))fn)(p, HB(H_FILE)); break;
        case 0x00459250: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(p); break;
        case 0x00459260: ((void(__thiscall *)(u8 *, s32))fn)(p, (s32)a1); break;
        case 0x004592c0: ret[s] = (u32)((s32(__thiscall *)(u8 *, s32))fn)(p, (s32)(a1 % 0x400) - 0x40); break;
        case 0x00459330: ((void(__thiscall *)(u8 *, const char *))fn)(p, (const char *)HB(H_TXT)); break;
        case 0x004593f0: ((void(__thiscall *)(u8 *, const char *, s32))fn)(p, (const char *)HB(H_TXT), (s32)a2); break;
        case 0x00459450: ((void(__thiscall *)(u8 *, u32, s32))fn)(p, (a1 & 0xffffff00u) | (a1 % 29), (s32)a2); break;
        default: ((void(__fastcall *)(u8 *))fn)(p); break;
      }
      trace_end();
      h[s] = trace_hash();
      HG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_hm_ar; i++) mout[s][i] = g_hm_ar[i];
    }
    int dd = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    HG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_hm_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= gd || md;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += dd;
  }
  HG(*g = gsave[o]);
  return bad;
}
const Test hudmsg_tests[] = {{"hud messages", t_hudmsg}, {0}};
#else
const Test hudmsg_tests[] = {{0}};
#endif
