/* Palettes (WC3W.EXE 0x488bc0-0x4899ff and the helpers around them): the
   world's PALT palette and its fades, depth haze and shade tables, the
   1-second screen fades, gamma, and two colour searches. Compiled C in the
   original; Ghidra's output was checked against the machine code for
   calling conventions, 16-bit truncations and signed shifts. The hardware
   side (Video_SetPaletteRange and the gamma table builder) stays original.

   Shade tables: FADE holds shade_table_count 256-byte maps; ShadeTable(n)
   returns map n-1 for n > 0 (darkening, capped at shade_levels) and map
   shade_levels+|n|-1 for n < 0. Depth haze: D_HZ holds haze_levels rows of
   haze_steps ascending depths; DepthFadeLevel binary-searches the selected
   row for a depth (>> 8) and returns a 0..fade_one haze amount, caching the
   last bracket in three globals. */
#include "../gfx.h"
#include "../api.h"

#define Mem_Alloc ORIG(0x00480b0b, void *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define operator_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define operator_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define crt_splitpath ORIG(0x00492430, void(__cdecl *)(const char *, char *, char *, char *, char *))
#define crt_toupper ORIG(0x00490cc0, int(__cdecl *)(int))
#define Timer_QueryPerfCounter ORIG(0x0041f520, s64(__cdecl *)(void))
#define ll_div ORIG(0x00490890, s64(__stdcall *)(s64, s64))
#define Video_SetPaletteRange ORIG(0x00405760, void(__cdecl *)(const u8 *, u32, s32))
#define Video_Clear_4826d0 ORIG(0x004826d0, void(__cdecl *)(void))
#define g_Palette (&GLOBAL(0x004b3648, Palette))
#define g_FaceSortDepth GLOBAL(0x004a7f9c, s32)
#define g_FadeCacheDepth GLOBAL(0x004a7fa0, s32)   /* bracket low end, -1 = none */
#define g_FadeCacheHigh GLOBAL(0x004a7fa4, s32)
#define g_FadeCacheLevel GLOBAL(0x004a7fa8, s32)
#define g_PerfFrequency GLOBAL(0x004a9768, s64)
#define g_PaletteFading GLOBAL(0x0049f9a0, u8)
#define g_GammaTable ((const u8 *)0x004aabf8)
#define g_BrightestMap ((u8 *)0x004aa650)        /* 255 bytes, all = FindBrightest's result */
#define g_GrayMap ((u8 *)0x004aa750)

static void copy(void *d, const void *s, u32 n) { u8 *a = d; const u8 *b = s; while (n--) *a++ = *b++; }
static void zero(void *d, u32 n) { u8 *a = d; while (n--) *a++ = 0; }

/* ---- gamma and hardware palette helpers */
void __cdecl Palette_ApplyGamma(u8 *rgb, s32 n) {        /* 004607a9: 6-bit entries through the 8-bit gamma table */
  for (s32 i = 0; i < n * 3; i++) {
    u8 b = (u8)(rgb[i] << 2 | rgb[i] >> 6);
    b = g_GammaTable[b];
    rgb[i] = (u8)(b >> 2 | b << 6);
  }
}
void __fastcall Palette_ApplyToScreen(Palette *p) {      /* 00488c60 */
  u8 tmp[0x300];
  copy(tmp, p->rgb, 0x300);
  Palette_ApplyGamma(tmp, 0x100);
  Video_SetPaletteRange(tmp, (u16)p->first, p->count);
}
void __fastcall Palette_ApplyFull(void *scene) {         /* 0046c6e0: 256 colours at scene+4 */
  u8 tmp[0x300];
  copy(tmp, (u8 *)scene + 4, 0x300);
  Palette_ApplyGamma(tmp, 0x100);
  Video_SetPaletteRange(tmp, 0, 0x100);
}
void __cdecl Palette_Blackout(void) {                    /* 0044beb0 */
  u8 tmp[0x300];
  Video_Clear_4826d0();
  zero(tmp, 0x300);
  Video_SetPaletteRange(tmp, 0, 0x100);
}

/* 0041140 / 004114a0: index of the brightest colour, or of the colour
   nearest the grey level g (sum of channel distances, first under 189); the
   index is also written over a 255-byte map. */
static void fill_map(u8 *m, u8 v) { for (int i = 0; i < 255; i++) m[i] = v; }
s32 __cdecl Palette_FindBrightest(const u8 *pal) {
  u32 best = 0; s32 idx = 0;
  for (s32 i = 0; i < 255; i++) {           /* stops one short: colour 255 is never considered */
    u32 s = (pal[i * 3] & 0x3f) + (pal[i * 3 + 1] & 0x3f) + (pal[i * 3 + 2] & 0x3f);
    if (best < s) { idx = i; best = s; }
  }
  fill_map(g_BrightestMap, (u8)idx);
  return idx;
}
s32 __cdecl Palette_FindClosestGray(const u8 *pal, s32 g) {
  s32 best = 0xbd, idx = 0;
  for (s32 i = 0; i < 255; i++) {           /* likewise */
    s32 r = g - (pal[i * 3] & 0x3f), gg = g - (pal[i * 3 + 1] & 0x3f), b = g - (pal[i * 3 + 2] & 0x3f);
    s32 d = (r < 0 ? -r : r) + (gg < 0 ? -gg : gg) + (b < 0 ? -b : b);
    if (d < best) { best = d; idx = i; }
  }
  fill_map(g_GrayMap, (u8)idx);
  return idx;
}

/* 00405a50 / 00405c00: fade the hardware palette out to black or in from
   black over 32 steps of 1/32 s (the performance counter), each step c*k/32
   of every 6-bit channel. */
static void fade_screen(const u8 *pal, int in) {
  u8 *src = Mem_Alloc(0x300), *out = Mem_Alloc(0x300);
  s32 lvl[64];
  for (int i = 0; i < 0x300; i++) { src[i] = pal[i] & 0x3f; out[i] = in ? 0 : src[i]; }
  for (int c = 0; c < 64; c++) lvl[c] = in ? 0 : c * 32;
  s64 t0 = Timer_QueryPerfCounter(), step = ll_div(g_PerfFrequency, 32);
  g_PaletteFading = 1;
  int k = 0;
  do {
    s64 now = Timer_QueryPerfCounter();
    if (now - t0 >= step) {
      t0 += step;
      for (int c = 0; c < 64; c++) lvl[c] += in ? c : -c;
      for (int i = 0; i < 0x300; i++) { s32 v = lvl[src[i]]; out[i] = (u8)((v + (v >> 31 & 31)) >> 5); }
      k++;
      Video_SetPaletteRange(out, 0, 0x100);
    }
  } while (k < 32);
  g_PaletteFading = 0;
  if (in) Video_SetPaletteRange(pal, 0, 0x100);
  else { zero(src, 0x300); Video_SetPaletteRange(src, 0, 0x100); }
  Mem_Free(src); Mem_Free(out);
}
void __cdecl Palette_FadeOut(const u8 *pal) { fade_screen(pal, 0); }
void __cdecl Palette_FadeIn(const u8 *pal) { fade_screen(pal, 1); }

/* ---- shade tables and depth haze */
u8 *__thiscall Palette_ShadeTable(Palette *p, s32 n) {   /* 00488e70 */
  if (!n) return 0;
  if (n > 0) { if (n > p->shade_levels) n = p->shade_levels; return p->shade_tables + n * 0x100 - 0x100; }
  n = -n;
  if (n > p->shade_levels) n = p->shade_levels;
  return p->shade_tables + n * 0x100 + p->shade_half - 0x100;
}
void __thiscall Palette_SelectFadeLevel(Palette *p, s32 depth) {   /* 00488f10 */
  s32 row = depth < p->level_limit ? depth >> (p->level_shift & 31) : p->haze_levels - 1;
  p->haze_row = p->haze_tables + (row << (p->haze_bits & 31));
  p->haze_near = p->haze_row[0];
  p->haze_far = p->haze_row[p->haze_steps - 1];
  g_FadeCacheDepth = -1;
}
s32 __thiscall Palette_DepthFadeLevel(Palette *p, s32 depth) {     /* 00488f60 */
  s32 d = depth >> 8;
  if (g_FadeCacheDepth != -1 && d >= g_FadeCacheDepth && (p->haze_far <= g_FadeCacheDepth || d < g_FadeCacheHigh))
    return g_FadeCacheLevel;
  if (d < p->haze_near) { g_FadeCacheDepth = 0; g_FadeCacheHigh = p->haze_near; g_FadeCacheLevel = 0; return 0; }
  if (d >= p->haze_far) { g_FadeCacheDepth = p->haze_far; g_FadeCacheHigh = p->haze_far; return g_FadeCacheLevel = p->fade_one; }
  s32 sh = p->haze_bits - 1, i = (p->haze_steps >> 1) - 1;
  for (;;) {
    sh--;
    s32 lo = p->haze_row[i], hi = p->haze_row[i + 1];
    if (d >= lo && d < hi) { g_FadeCacheDepth = lo; g_FadeCacheHigh = hi; break; }
    if (d == hi) { i++; g_FadeCacheDepth = hi; g_FadeCacheHigh = p->haze_row[i + 1]; break; }
    i += (d < lo ? -1 : 1) << (sh & 31);
  }
  return g_FadeCacheLevel = (i + 1) << ((p->fade_shift - p->haze_bits) & 31);
}
/* 00488d80: shade map for a light level (0-256) at a depth; returns the
   ShadeTable pointer (Ghidra typed it void) */
u8 *__thiscall Palette_ShadeByLight(Palette *p, s32 light, s32 depth) {
  s16 s = (s16)((s16)((((p->shade_levels + 1) * (s16)light) + 0x80) >> 8) - 1);
  s32 f = Palette_DepthFadeLevel(p, depth);
  if (s < 0) s = 0;
  s32 v;
  if (!f) v = s - p->shade_levels;
  else v = (((p->shade_levels * 2 - s) * f + p->fade_half) >> (p->fade_shift & 31)) - p->shade_levels + s;
  return Palette_ShadeTable(p, v);
}
/* 00488df0: colour index in range `idx` for a light level at a depth */
s32 __thiscall Palette_ShadeColour(Palette *p, s32 idx, s32 light, s32 depth, s32 level) {
  if (idx < 0 || p->range_count <= idx) return 0;
  PaletteRange *r = p->ranges + idx;
  if (!level) level = r->level;
  s32 f = Palette_DepthFadeLevel(p, depth);
  s16 c = (s16)(((s16)light * level + 0x80) >> 8);
  if (!f) return c + r->first;
  Palette *q = r->palette;
  return r->first - ((c * f + q->fade_half) >> (q->fade_shift & 31)) + c;
}
s32 __thiscall Palette_FindRange(Palette *p, s32 colour) {         /* 00488ec0: first range holding colour, or -1 */
  for (s32 i = 0; i < p->range_count; i++)
    if (p->ranges[i].first <= colour && p->ranges[i].length + p->ranges[i].first >= colour) return i;
  return -1;
}
/* 00488bc0: a colour shaded by the world palette's haze at g_FaceSortDepth
   (stdcall; the upper bytes of EAX keep the table address) */
u32 __stdcall Palette_DepthShade(u32 colour) {
  s32 f = Palette_DepthFadeLevel(g_Palette, g_FaceSortDepth);
  u8 *t = Palette_ShadeTable(g_Palette, (f * g_Palette->shade_levels + g_Palette->fade_half) >> (g_Palette->fade_shift & 31));
  if (!t) return (u8)colour;
  return ((u32)t & 0xffffff00) | t[(u8)colour];
}

/* ---- fades of the world palette. fade_delta holds target - base per byte
   and fade_max_delta the largest |delta|; each call takes *amount (capped
   at 256) and sets rgb = target - delta reduced towards 0 by
   max_delta*amount/256 (at least 1). */
static u8 fade_byte(u8 delta, s8 c) {
  s8 d = (s8)delta;
  if (d > 0) return c >= d ? 0 : (u8)(d - c);
  if (d < 0) return -(s32)d <= c ? 0 : (u8)(d + c);
  return 0;
}
static void note_delta(Palette *p, u8 d) {
  s32 a = (s8)d; a = a < 0 ? -a : a;
  s16 v = (s8)a;
  if (p->fade_max_delta < v) p->fade_max_delta = v;
}
static s8 fade_amount(Palette *p, s32 amount) {
  s32 k = p->fade_max_delta * amount;
  if (k <= 0) return 0;
  s8 c = (s8)(k >> 8);
  return c ? c : 1;
}
void __thiscall Palette_FadeToTable(Palette *p, s32 *amount, const u8 *target) {   /* 00489070 */
  if (*amount > 0x100) *amount = 0x100;
  const u8 *base = p->palt + 4, *tg = target + 4;
  u8 *out = p->rgb, *delta = p->fade_delta;
  if (!p->fade_delta_valid) {
    p->fade_max_delta = 0;
    for (s32 i = 0; i < p->palt_size - 4; i++) { delta[i] = (u8)(tg[i] - base[i]); note_delta(p, delta[i]); }
    p->fade_delta_valid = 1;
  }
  if (*amount <= 0) return;
  s8 c = fade_amount(p, *amount);
  for (s32 i = 0; i < p->palt_size - 4; i++) out[i] = (u8)(tg[i] - fade_byte(delta[i], c));
  Palette_ApplyToScreen(p);
}
/* 004891a0: fade the current colours towards (r,g,b). The fade restarts
   only when all three components differ from the last target, and a stored
   component (0-255) is compared with the sign-extended argument (sic). */
void __thiscall Palette_FadeToColour(Palette *p, s32 *amount, s32 r, s32 g, s32 b) {
  if (*amount > 0x100) *amount = 0x100;
  if (p->fade_mode != 2 || (p->fade_r != (s8)r && p->fade_g != (s8)g && p->fade_b != (s8)b)) {
    p->fade_g = (u8)g; p->fade_b = (u8)b; p->fade_mode = 2; p->fade_delta_valid = 0; p->fade_r = (u8)r;
  }
  u8 *delta = p->fade_delta, *out = p->rgb;
  const u8 *col = &p->fade_r;
  if (!p->fade_delta_valid) {
    p->fade_max_delta = 0;
    for (int i = 0; i < 0x300; i++) { delta[i] = (u8)(col[i % 3] - out[i]); note_delta(p, delta[i]); }
    p->fade_delta_valid = 1;
  }
  if (*amount <= 0) return;
  s8 c = fade_amount(p, *amount);
  for (int i = 0; i < 0x300; i++) out[i] = (u8)(col[i % 3] - fade_byte(delta[i], c));
  Palette_ApplyToScreen(p);
}
void __thiscall Palette_FadeToBase(Palette *p, s32 *amount) {       /* 00489320 */
  if (p->fade_mode != 0) { p->fade_mode = 0; p->fade_delta_valid = 0; }
  Palette_FadeToTable(p, amount, p->palt);
}
void __thiscall Palette_FadeToBLWH(Palette *p, s32 *amount) {       /* 00489350 */
  if (p->fade_mode != 1) { p->fade_mode = 1; p->fade_delta_valid = 0; }
  Palette_FadeToTable(p, amount, p->blwh);
}

/* ---- loading */
void __thiscall Name8_Read(char *out, FileBase *f);
void __fastcall Name8_Normalize(char *s);
void __thiscall Path_Build(char *out, const char *a, const char *b, const char *c);

void __thiscall Palette_SetRGB(Palette *p, const u8 *palt) {        /* 00488cb0 */
  p->first = *(const s16 *)palt;
  p->count = *(const s16 *)(palt + 2);
  u32 n = (u32)(p->count * 3);
  p->rgb = Mem_Alloc(n);
  copy(p->rgb, palt + 4, n);
}
void __fastcall PaletteRange_Free(Palette *p) {                     /* 00488d00 (frees rgb) */
  if (p->rgb) { Mem_Free(p->rgb); p->rgb = 0; }
}
PaletteRange *__thiscall PaletteRange_Init(PaletteRange *r, const s16 *src, Palette *p) {   /* 00488d20 */
  const u8 *b = (const u8 *)src;
  r->first = src[0]; r->level = src[1]; r->length = src[2];
  r->colour[0] = b[6]; r->colour[1] = b[7]; r->colour[2] = b[8];
  r->unk_04[0] = b[9]; r->unk_04[1] = b[10]; r->unk_04[2] = b[11]; r->unk_04[3] = b[12];
  r->palette = p;
  return r;
}
void __fastcall Palette_InitFields(Palette *p) {                    /* 00489380 */
  p->palt = 0; p->fade_delta = 0; p->blwh = 0; p->shade_tables = 0;
  p->haze_tables = 0; p->ranges = 0; p->rgb = 0; p->dir[0] = 0;
}
void __fastcall Palette_Free(Palette *p) {                          /* 00489490 */
  PaletteRange_Free(p);
  if (p->palt) { Mem_Free(p->palt); p->palt = 0; }
  if (p->fade_delta) { Mem_Free(p->fade_delta); p->fade_delta = 0; }
  if (p->blwh) { Mem_Free(p->blwh); p->blwh = 0; }
  if (p->shade_tables) { Mem_Free(p->shade_tables); p->shade_tables = 0; }
  operator_delete(p->haze_tables); p->haze_tables = 0;
  operator_delete(p->ranges); p->ranges = 0;
}
void __thiscall Palette_ReadPALT(Palette *p, IffFile *f) {          /* 004897b0 */
  u32 n = (u32)f->chunk_len;
  p->palt = Mem_Alloc(n);
  File_Read(&f->file, p->palt, n);
  Palette_SetRGB(p, p->palt);
  p->palt_size = (s32)n;
  p->fade_delta_valid = 0; p->fade_b = 0; p->fade_g = 0; p->fade_mode = -1; p->fade_r = 0;
  p->fade_delta = Mem_Alloc(n);
}
void __thiscall Palette_ReadBLWH(Palette *p, IffFile *f) {          /* 00489810 */
  u32 n = (u32)f->chunk_len;
  p->blwh = Mem_Alloc(n);
  File_Read(&f->file, p->blwh, n);
}
void __thiscall Palette_ReadRanges(Palette *p, FileBase *f) {       /* 00489630: RANG, 13 bytes a range */
  u32 n = File_ReadShort(f);
  p->range_count = (s32)n;
  p->ranges = operator_new(n * 0x18);       /* PaletteRange_ctor does nothing */
  for (s32 i = 0; i < p->range_count; i++) {
    s16 raw[8]; PaletteRange r;
    File_Read(f, raw, 0xd);
    PaletteRange_Init(&r, raw, p);
    p->ranges[i] = r;
  }
}
void __thiscall Palette_ReadChunks(Palette *p, IffFile *f) {        /* 00489520 */
  if (IffFile_FindChunk(f, 0x4f464e49, 0)) {                           /* INFO */
    File_ReadLong(&f->file);
    p->fade_shift = File_ReadShort(&f->file);
    p->shade_levels = File_ReadShort(&f->file);
    p->haze_bits = File_ReadShort(&f->file);
    p->haze_levels = File_ReadShort(&f->file);
    u32 ls = File_ReadShort(&f->file);
    p->unk_40 = 0;
    p->level_shift = (s32)ls;
    p->fade_one = 1 << (p->fade_shift & 31);
    p->fade_half = p->fade_one >> 1;
    p->shade_levels2 = p->shade_levels;
    p->shade_half = p->shade_levels << 8;
    p->haze_steps = 1 << (p->haze_bits & 31);
    p->level_limit = p->haze_levels << (p->level_shift & 31);
  }
  if (IffFile_FindChunk(f, 0x544c4150, 0)) Palette_ReadPALT(p, f);    /* PALT */
  if (IffFile_FindChunk(f, 0x48574c42, 0)) Palette_ReadBLWH(p, f);    /* BLWH */
  if (IffFile_FindChunk(f, 0x474e4152, 0)) { Palette_ReadRanges(p, &f->file); return; }   /* RANG */
  p->range_count = 0;
}
void __thiscall DepthHaze_Load(Palette *p, IffFile *f) {            /* 00489840: D_HZ */
  if ((p->haze_levels << (p->haze_bits & 31)) * 4 != f->chunk_len) FatalError((const char *)0x004a7fec);
  p->haze_tables = operator_new((u32)f->chunk_len);
  if (!p->haze_tables) FatalError((const char *)0x004a7fcc);
  s32 *t = p->haze_tables; u32 n = (u32)f->chunk_len;
  f->file.pos = f->chunk_start + 8;
  File_Read(&f->file, t, n);
}
void __thiscall Palette_LoadShadeTables(Palette *p, IffFile *f) {   /* 004898b0: FADE */
  u32 n = (u32)f->chunk_len;
  p->shade_table_count = (s32)n;
  p->shade_tables = Mem_Alloc(n);
  u8 *t = p->shade_tables;
  p->shade_table_count = (u32)p->shade_table_count >> 8;
  n = (u32)f->chunk_len;
  f->file.pos = f->chunk_start + 8;
  File_Read(&f->file, t, n);
}
void __thiscall Palette_LoadFadeTable(Palette *p, const char *name) {   /* 004896f0: <dir><name>.iff, FTBL */
  IffFile iff; char path[80];
  IffFile_ctor(&iff);
  Path_Build(path, p->dir, name, (const char *)0x004a3020);   /* ".iff" */
  File_Open(&iff.file, path, 1, 1, 0);
  if (!IffFile_FindForm(&iff, 0x4c425446, 0)) FatalError((const char *)0x004a7fbc);
  else {
    if (IffFile_FindChunk(&iff, 0x5a485f44, 0)) DepthHaze_Load(p, &iff);
    if (IffFile_FindChunk(&iff, 0x45444146, 0)) Palette_LoadShadeTables(p, &iff);
  }
  File_Close(&iff.file);
}
void __thiscall Palette_Parse(Palette *p, IffFile *f) {             /* 00489430 */
  char name[12] = {0};
  Palette_ReadChunks(p, f);
  if (IffFile_FindChunk(f, 0x4c424154, 0)) {                           /* TABL: fade table name */
    Name8_Read(name, &f->file);
    Palette_LoadFadeTable(p, name);
  }
  Palette_SelectFadeLevel(p, 0);
}
void __thiscall Palette_Load(Palette *p, const char *path) {        /* 004893a0 */
  char drive[4], fname[256], ext[256]; IffFile iff;
  crt_splitpath(path, drive, p->dir, fname, ext);
  IffFile_ctor(&iff);
  File_Open(&iff.file, path, 1, 1, 0);
  if (!IffFile_FindForm(&iff, 0x544c4150, 0)) FatalError((const char *)0x004a7fac);
  else Palette_Parse(p, &iff);
  File_Close(&iff.file);
}

/* ---- names and paths */
void __fastcall Name8_Normalize(char *s) {                          /* 00489930: upper-case, zero to 9 bytes */
  s32 i = 0;
  while (s[i]) { i++; s[i - 1] = (char)crt_toupper(s[i - 1]); if (i >= 8) break; }
  if (i < 9) zero(s + i, 9 - i);
}
void __thiscall Name8_Read(char *out, FileBase *f) {                /* 00489900 */
  zero(out, 9);
  File_Read(f, out, 8);
  Name8_Normalize(out);
}
static void cat(char *d, const char *s) { while (*d) d++; while ((*d++ = *s++)); }
void __thiscall Path_Build(char *out, const char *a, const char *b, const char *c) {   /* 00489980 */
  *out = 0;
  if (a) cat(out, a);
  if (b) cat(out, b);
  if (c) cat(out, c);
}

const Hook palette_hooks[] = {
  {0x004607a9, (void *)Palette_ApplyGamma, "Palette_ApplyGamma"},
  {0x00488c60, (void *)Palette_ApplyToScreen, "Palette_ApplyToScreen"},
  {0x0046c6e0, (void *)Palette_ApplyFull, "Palette_ApplyFull"},
  {0x0044beb0, (void *)Palette_Blackout, "Palette_Blackout"},
  {0x00411400, (void *)Palette_FindBrightest, "Palette_FindBrightest"},
  {0x004114a0, (void *)Palette_FindClosestGray, "Palette_FindClosestGray"},
  {0x00405a50, (void *)Palette_FadeOut, "Palette_FadeOut"},
  {0x00405c00, (void *)Palette_FadeIn, "Palette_FadeIn"},
  {0x00488e70, (void *)Palette_ShadeTable, "Palette_ShadeTable"},
  {0x00488f10, (void *)Palette_SelectFadeLevel, "Palette_SelectFadeLevel"},
  {0x00488f60, (void *)Palette_DepthFadeLevel, "Palette_DepthFadeLevel"},
  {0x00488d80, (void *)Palette_ShadeByLight, "Palette_ShadeByLight"},
  {0x00488df0, (void *)Palette_ShadeColour, "Palette_ShadeColour"},
  {0x00488ec0, (void *)Palette_FindRange, "Palette_FindRange"},
  {0x00488bc0, (void *)Palette_DepthShade, "Palette_DepthShade"},
  {0x00489070, (void *)Palette_FadeToTable, "Palette_FadeToTable"},
  {0x004891a0, (void *)Palette_FadeToColour, "Palette_FadeToColour"},
  {0x00489320, (void *)Palette_FadeToBase, "Palette_FadeToBase"},
  {0x00489350, (void *)Palette_FadeToBLWH, "Palette_FadeToBLWH"},
  {0x00488cb0, (void *)Palette_SetRGB, "Palette_SetRGB"},
  {0x00488d00, (void *)PaletteRange_Free, "PaletteRange_Free"},
  {0x00488d20, (void *)PaletteRange_Init, "PaletteRange_Init"},
  {0x00489380, (void *)Palette_InitFields, "Palette_InitFields"},
  {0x00489490, (void *)Palette_Free, "Palette_Free"},
  {0x004897b0, (void *)Palette_ReadPALT, "Palette_ReadPALT"},
  {0x00489810, (void *)Palette_ReadBLWH, "Palette_ReadBLWH"},
  {0x00489630, (void *)Palette_ReadRanges, "Palette_ReadRanges"},
  {0x00489520, (void *)Palette_ReadChunks, "Palette_ReadChunks"},
  {0x00489840, (void *)DepthHaze_Load, "DepthHaze_Load"},
  {0x004898b0, (void *)Palette_LoadShadeTables, "Palette_LoadShadeTables"},
  {0x004896f0, (void *)Palette_LoadFadeTable, "Palette_LoadFadeTable"},
  {0x00489430, (void *)Palette_Parse, "Palette_Parse"},
  {0x004893a0, (void *)Palette_Load, "Palette_Load"},
  {0x00489930, (void *)Name8_Normalize, "Name8_Normalize"},
  {0x00489900, (void *)Name8_Read, "Name8_Read"},
  {0x00489980, (void *)Path_Build, "Path_Build"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: original vs port on the game's four PALT palettes (each
   loaded by both, compared deeply), then random shade, haze, colour-search
   and fade calls on the two loaded copies. Video_SetPaletteRange is pointed
   at a recorder for the duration, so the fades, ApplyToScreen/ApplyFull
   and the 1-second screen fades are compared by the palettes they send. */
#define TreeFile_ctor_orig ORIG(0x00484910, TreeFile *(__fastcall *)(TreeFile *))
#define MemBlock_dtor_orig ORIG(0x00484780, void(__fastcall *)(MemBlock *))
#define g_TreeFiles ((TreeFile *P32 *)0x004b2518)
static u32 g_rec[4096], g_recn;
static u32 fnv(const void *p, u32 n) { const u8 *b = p; u32 h = 2166136261u; while (n--) h = (h ^ *b++) * 16777619u; return h; }
static void __cdecl rec_setpal(const u8 *rgb, u32 first, s32 count) {
  if (g_recn + 3 > 4096) return;
  g_rec[g_recn++] = fnv(rgb, 0x300); g_rec[g_recn++] = first & 0xff; g_rec[g_recn++] = (u32)count;
}
static s32 rr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static int bytes_eq(const void *a, const void *b, u32 n) { const u8 *x = a, *y = b; while (n--) if (*x++ != *y++) return 0; return 1; }

static int pal_same(const Palette *a, const Palette *b, const char **what) {
#define F(f) if (a->f != b->f) { *what = #f; return 0; }
#define B(f, n) if (!a->f != !b->f || (a->f && !bytes_eq(a->f, b->f, (n)))) { *what = #f; return 0; }
  F(count) F(first) F(palt_size) F(fade_max_delta) F(fade_delta_valid) F(fade_mode) F(fade_r) F(fade_g) F(fade_b)
  F(haze_levels) F(haze_steps) F(haze_bits) F(shade_half) F(shade_levels) F(unk_40) F(shade_levels2) F(range_count)
  F(shade_table_count) F(fade_shift) F(fade_one) F(fade_half) F(haze_near) F(haze_far) F(level_shift) F(level_limit)
  B(rgb, (u32)a->count * 3) B(palt, (u32)a->palt_size) B(blwh, (u32)a->palt_size)
  if (a->fade_delta_valid) B(fade_delta, a->fade_mode == 2 ? 0x300u : (u32)a->palt_size - 4)   /* garbage until first computed */
  B(haze_tables, (u32)(a->haze_levels << a->haze_bits) * 4) B(shade_tables, (u32)a->shade_table_count * 256)
  if ((a->haze_row - a->haze_tables) != (b->haze_row - b->haze_tables)) { *what = "haze_row"; return 0; }
  if (!bytes_eq(a->dir, b->dir, 256)) { *what = "dir"; return 0; }
  for (s32 i = 0; i < a->range_count; i++) {
    PaletteRange x = a->ranges[i], y = b->ranges[i];
    if (x.palette != a || y.palette != b) { *what = "range.palette"; return 0; }
    x.palette = y.palette = 0; x.pad0f = y.pad0f = 0;         /* pad copied from the stack */
    if (!bytes_eq(&x, &y, sizeof x)) {
      const u32 *u = (const u32 *)&x, *v = (const u32 *)&y;
      log_fmt("  range %d: %x %x %x %x %x / %x %x %x %x %x\n", i, u[1], u[2], u[3], u[4], u[5], v[1], v[2], v[3], v[4], v[5]);
      *what = "ranges"; return 0;
    }
  }
  return 1;
#undef F
#undef B
}

typedef struct { s32 lo, hi, lvl; } Cache;
static Cache cache_get(void) { return (Cache){g_FadeCacheDepth, g_FadeCacheHigh, g_FadeCacheLevel}; }
static void cache_set(Cache c) { g_FadeCacheDepth = c.lo; g_FadeCacheHigh = c.hi; g_FadeCacheLevel = c.lvl; }

static int t_palette(void) {
  static const char *files[] = {"..\\..\\DATA\\PALETTE\\PALETTE.IFF", "..\\..\\DATA\\PALETTE\\NEBPAL.IFF",
                                "..\\..\\DATA\\PALETTE\\TERRPAL.IFF", "..\\..\\DATA\\PALETTE\\BQ122D.IFF"};
  static const char *names[] = {"load", "ShadeTable", "ShadeByLight", "ShadeColour", "FindRange", "DepthFadeLevel",
                                "SelectFadeLevel", "DepthShade", "fades", "ApplyGamma", "FindBrightest/ClosestGray",
                                "names/paths", "ApplyToScreen/ApplyFull", "screen fade out/in"};
  u32 count[14] = {0}, fails[14] = {0};
  int bad = 0;
  static TreeFile tre;
  static Palette A, B, saved_g;
  static u8 gamma_saved[256], save[5];
  port_set_hooks(palette_hooks, 0);         /* runs after install: originals back for the test */
  TreeFile_ctor_orig(&tre);
  if (TreeFile_Open(&tre, "OBJECTS.TRE") != 1) { log_str("  OBJECTS.TRE: open failed\n"); port_set_hooks(palette_hooks, 1); return 1; }
  copy(gamma_saved, g_GammaTable, 256);
  for (int i = 0; i < 256; i++) ((u8 *)g_GammaTable)[i] = (u8)rng_next();
  copy(&saved_g, g_Palette, sizeof saved_g);
  Cache c0 = cache_get();
  s32 depth0 = g_FaceSortDepth;
  port_redirect(0x405760, (void *)rec_setpal, save);
#define FAIL(k, ...) do { if (fails[k]++ < 3) log_fmt(__VA_ARGS__); bad++; } while (0)
  for (int fi = 0; fi < 4; fi++) {
    const char *what = "";
    zero(&A, sizeof A); zero(&B, sizeof B);
    ORIG(0x489380, void(__fastcall *)(Palette *))(&A); Palette_InitFields(&B);
    ORIG(0x4893a0, void(__thiscall *)(Palette *, const char *))(&A, files[fi]);
    Palette_Load(&B, files[fi]);
    count[0]++;
    if (!pal_same(&A, &B, &what)) FAIL(0, "  load %s: %s differs\n", files[fi] + 19, what);
    for (int it = 0; it < 6000; it++) {
      int op = rr(1, 13);
      s32 r0 = 0, r1 = 0; Cache ca, cb, cs = {rr(0, 3) ? -1 : rr(0, 4000), rr(0, 6000), rr(0, 70000)};
      if (rr(0, 1)) cs.lo = -1;
      s32 depth = rr(0, 3) ? rr(0, 0x400000) : rr(-0x1000, 0x8000000);
      if (rr(0, 2) == 0 && A.haze_row) depth = (A.haze_row[rr(0, A.haze_steps - 1)] << 8) + rr(0, 1) * rr(0, 255);   /* on a table entry */
      cache_set(cs);
      switch (op) {
      case 1: { s32 n = rr(-40, 40);
        r0 = (s32)(ORIG(0x488e70, u8 *(__thiscall *)(Palette *, s32))(&A, n)) - (s32)A.shade_tables;
        r1 = (s32)Palette_ShadeTable(&B, n) - (s32)B.shade_tables; if (!n) r0 = r1 = 0; break; }
      case 2: { s32 l = rr(-300, 600);
        u8 *t0 = ORIG(0x488d80, u8 *(__thiscall *)(Palette *, s32, s32))(&A, l, depth); ca = cache_get(); cache_set(cs);
        u8 *t1 = Palette_ShadeByLight(&B, l, depth);
        r0 = t0 ? (s32)(t0 - A.shade_tables) : -99999; r1 = t1 ? (s32)(t1 - B.shade_tables) : -99999; break; }
      case 3: { s32 i = rr(-2, A.range_count + 1), l = rr(-300, 600), lv = rr(0, 2) ? 0 : rr(-500, 500);
        r0 = ORIG(0x488df0, s32(__thiscall *)(Palette *, s32, s32, s32, s32))(&A, i, l, depth, lv); ca = cache_get(); cache_set(cs);
        r1 = Palette_ShadeColour(&B, i, l, depth, lv); break; }
      case 4: { s32 c = rr(-5, 260);
        r0 = ORIG(0x488ec0, s32(__thiscall *)(Palette *, s32))(&A, c); r1 = Palette_FindRange(&B, c); break; }
      case 5: r0 = ORIG(0x488f60, s32(__thiscall *)(Palette *, s32))(&A, depth); ca = cache_get(); cache_set(cs);
        r1 = Palette_DepthFadeLevel(&B, depth); break;
      case 6: { s32 d = rr(0, 1) ? rr(0, A.level_limit + 50) : rr(0, 100000);   /* < 0 reads before the table */
        ORIG(0x488f10, void(__thiscall *)(Palette *, s32))(&A, d); Palette_SelectFadeLevel(&B, d); break; }
      case 7: { u32 col = rng_next();
        copy(g_Palette, &A, sizeof A); g_FaceSortDepth = depth;
        u32 v0 = ORIG(0x488bc0, u32(__stdcall *)(u32))(col); ca = cache_get(); cache_set(cs);
        u32 v1 = Palette_DepthShade(col);
        r0 = (s32)v0; r1 = (s32)v1;                  /* both read g_Palette: whole EAX must match */
        copy(g_Palette, &saved_g, sizeof saved_g); break; }
      case 8: { s32 amt0 = rr(-20, 300), amt1 = amt0; int k = rr(0, 3); u32 n0, n1;
        g_recn = 0;
        if (k == 0) ORIG(0x489320, void(__thiscall *)(Palette *, s32 *))(&A, &amt0);
        else if (k == 1) ORIG(0x489350, void(__thiscall *)(Palette *, s32 *))(&A, &amt0);
        else { s32 r = rr(0, 2) ? rr(0, 63) : rr(-128, 255), g = rr(0, 63), b = rr(0, 63);
          if (rr(0, 2) == 0) { r = A.fade_r; }
          ORIG(0x4891a0, void(__thiscall *)(Palette *, s32 *, s32, s32, s32))(&A, &amt0, r, g, b);
          n0 = g_recn; u32 h0 = g_recn ? g_rec[0] : 0; g_recn = 0;
          Palette_FadeToColour(&B, &amt1, r, g, b);
          n1 = g_recn; r0 = (s32)(n0 * 7 + h0) ^ amt0; r1 = (s32)(n1 * 7 + (g_recn ? g_rec[0] : 0)) ^ amt1; break; }
        n0 = g_recn; u32 h0 = g_recn ? g_rec[0] : 0; g_recn = 0;
        if (k == 0) Palette_FadeToBase(&B, &amt1); else Palette_FadeToBLWH(&B, &amt1);
        n1 = g_recn; r0 = (s32)(n0 * 7 + h0) ^ amt0; r1 = (s32)(n1 * 7 + (g_recn ? g_rec[0] : 0)) ^ amt1; break; }
      case 9: { u8 x[0x300], y[0x300]; s32 n = rr(-2, 256);
        for (int i = 0; i < 0x300; i++) x[i] = y[i] = (u8)rng_next();
        ORIG(0x4607a9, void(__cdecl *)(u8 *, s32))(x, n); Palette_ApplyGamma(y, n);
        r0 = (s32)fnv(x, 0x300); r1 = (s32)fnv(y, 0x300); break; }
      case 10: { u8 x[0x300], m0[2][256]; s32 g = rr(-10, 80);
        for (int i = 0; i < 0x300; i++) x[i] = (u8)(rr(0, 3) ? rng_next() : rr(0, 63));
        r0 = ORIG(0x411400, s32(__cdecl *)(const u8 *))(x) * 1000 + ORIG(0x4114a0, s32(__cdecl *)(const u8 *, s32))(x, g);
        copy(m0[0], g_BrightestMap, 256); copy(m0[1], g_GrayMap, 256);
        r1 = Palette_FindBrightest(x) * 1000 + Palette_FindClosestGray(x, g);
        if (!bytes_eq(m0[0], g_BrightestMap, 256) || !bytes_eq(m0[1], g_GrayMap, 256)) r1 = -1; break; }
      case 11: { char a[12], b[12], s0[300], s1[300], p0[96], p1[96];
        for (int i = 0; i < 12; i++) a[i] = b[i] = (char)(rr(0, 9) ? rr(32, 126) : rr(0, 1) ? 0 : (s32)rng_next());
        ORIG(0x489930, void(__fastcall *)(char *))(a); Name8_Normalize(b);
        int ln[3]; for (int j = 0; j < 3; j++) ln[j] = rr(-1, 20);
        for (int j = 0; j < 3; j++) { for (int i = 0; i < 20; i++) s0[j * 100 + i] = (char)rr(33, 126); if (ln[j] >= 0) s0[j * 100 + ln[j]] = 0; s0[j * 100 + 20] = 0; }
        const char *q[3]; for (int j = 0; j < 3; j++) q[j] = ln[j] < 0 ? 0 : s0 + j * 100;
        zero(p0, 96); zero(p1, 96); (void)s1;
        ORIG(0x489980, void(__thiscall *)(char *, const char *, const char *, const char *))(p0, q[0], q[1], q[2]);
        Path_Build(p1, q[0], q[1], q[2]);
        r0 = (s32)(fnv(a, 12) ^ fnv(p0, 96)); r1 = (s32)(fnv(b, 12) ^ fnv(p1, 96)); break; }
      case 12: { u8 scene[0x310];
        for (int i = 0; i < 0x310; i++) scene[i] = (u8)rng_next();
        g_recn = 0; ORIG(0x488c60, void(__fastcall *)(Palette *))(&A); ORIG(0x46c6e0, void(__fastcall *)(void *))(scene);
        u32 h0 = fnv(g_rec, g_recn * 4), n0 = g_recn; g_recn = 0;
        Palette_ApplyToScreen(&B); Palette_ApplyFull(scene);
        r0 = (s32)(h0 + n0); r1 = (s32)(fnv(g_rec, g_recn * 4) + g_recn); break; }
      default: continue;
      }
      if (op == 2 || op == 3 || op == 5 || op == 7) { cb = cache_get(); if (ca.lo != cb.lo || ca.hi != cb.hi || ca.lvl != cb.lvl) r1 = r0 + 1; }
      count[op]++;
      if (r0 != r1 || !pal_same(&A, &B, &what)) {
        FAIL(op, "  %s %s (step %d): %x/%x %s\n", names[op], files[fi] + 19, it, r0, r1, r0 != r1 ? "" : what);
        if (!pal_same(&A, &B, &what)) break;
      }
    }
    ORIG(0x489490, void(__fastcall *)(Palette *))(&A); Palette_Free(&B);
  }
  /* the 1-second screen fades */
  {
    u8 pal[0x300]; u32 h[2][2], n[2][2];
    for (int i = 0; i < 0x300; i++) pal[i] = (u8)rng_next();
    for (int side = 0; side < 2; side++)
      for (int in = 0; in < 2; in++) {
        g_recn = 0;
        if (side == 0) ORIG(in ? 0x405c00 : 0x405a50, void(__cdecl *)(const u8 *))(pal);
        else (in ? Palette_FadeIn : Palette_FadeOut)(pal);
        h[side][in] = fnv(g_rec, g_recn * 4); n[side][in] = g_recn;
      }
    count[13] += 2;
    if (h[0][0] != h[1][0] || n[0][0] != n[1][0] || n[0][0] != 99) FAIL(13, "  fade out: %d/%d palettes differ\n", n[0][0] / 3, n[1][0] / 3);
    if (h[0][1] != h[1][1] || n[0][1] != n[1][1] || n[0][1] != 99) FAIL(13, "  fade in: %d/%d palettes differ\n", n[0][1] / 3, n[1][1] / 3);
  }
  port_redirect(0x405760, 0, save);
  copy((u8 *)g_GammaTable, gamma_saved, 256);
  copy(g_Palette, &saved_g, sizeof saved_g);
  cache_set(c0); g_FaceSortDepth = depth0;
  File_Close(&tre.file);
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&tre.children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == &tre) g_TreeFiles[k] = 0;
  port_set_hooks(palette_hooks, 1);
  for (int i = 0; i < 14; i++) log_fmt("  %s: %u calls%s\n", names[i], count[i], fails[i] ? " DIFFER" : "");
  return bad;
#undef FAIL
}
/* For other late tests: load a palette file (OBJECTS.TRE path) into p
   with the ported loader; 0 on failure. Free with Palette_Free. */
int palette_test_load(Palette *p, const char *file) {
  static TreeFile tre;
  TreeFile_ctor_orig(&tre);
  if (TreeFile_Open(&tre, "OBJECTS.TRE") != 1) return 0;
  zero(p, sizeof *p);
  Palette_InitFields(p);
  Palette_Load(p, file);
  File_Close(&tre.file);
  for (int k = 0; k < 8; k++) MemBlock_dtor_orig(&tre.children[k]);
  for (int k = 0; k < 8; k++) if (g_TreeFiles[k] == &tre) g_TreeFiles[k] = 0;
  return p->shade_tables != 0;
}
const Test palette_tests[] = {{"palettes (load, shade, haze, fades, gamma)", t_palette}, {0}};
#else
const Test palette_tests[] = {{0}};
#endif
