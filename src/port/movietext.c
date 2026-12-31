/* Text for movies and credits: the movie font and its glyph widths, a
   line-fitting word breaker, two-line subtitles rendered into a strip
   buffer, and left / centred / right text. Ported from the assembly. */
#include "../port.h"
#include "../gfx.h"
#include "trace.h"

#define Font_GetGlyph ORIG(0x0047522b, s32(__cdecl *)(u8 *, s32))
#define Font_Height ORIG(0x00475218, s32(__cdecl *)(u8 *))
#define Font_DrawString ORIG(0x004753e1, void(__cdecl *)(SurfaceClip *, s32, s32, u8 *, const char *, s32))

#define I32_AT(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define PTR_AT(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_MovieFont GLOBAL(0x004a3f88, u8 *P32)
#define g_Fonts GLOBAL(0x004a95d0, u8 *P32 *P32)
#define g_MovieFontHeight GLOBAL(0x004b1488, s8)
#define g_GlyphWidth ((u8 *)0x004b1490)

/* 004467d0 */
void __cdecl MovieText_SelectFont(u32 big) {
  g_MovieFont = (u8)big ? g_Fonts[4] : g_Fonts[5];
  for (s32 i = 0; i < 0x100; i++) g_GlyphWidth[i] = (u8)Font_GetGlyph(g_MovieFont, i);
  g_MovieFontHeight = (s8)Font_Height(g_MovieFont);
}

/* 00446820 */
void __cdecl MovieText_ClearFont(void) { g_MovieFont = 0; }

/* 00446970: cut s at the last space that fits in w (or at the first
   character that does not, if there is none); returns the characters kept
   and the offset that centres them */
s32 __cdecl MovieText_FitLine(char *s, s32 w, s32 *xoff) {
  s32 n = 0, tw = 0;
  if (*s) {
    for (;;) {
      n++;
      tw += g_GlyphWidth[(u8)*s];
      if (tw > w) break;
      s++;
      if (!*s) goto done;
    }
    s32 k = n, bw = tw;
    char *q = s;
    if (k) {
      while (*q != ' ') {
        k--;
        bw -= g_GlyphWidth[(u8)*q];
        q--;
        if (!k) break;
      }
      if (k) {
        s = q;
        tw = bw - g_GlyphWidth[' '];
        n = k;
      }
    }
  }
done:
  *s = 0;
  if (tw > w) *xoff = 0;
  else *xoff = (w - tw) / 2;
  return n;
}

/* 00446830: a subtitle (length-prefixed) as up to two centred lines in a
   0x26-row strip as wide as the screen */
void __cdecl Subtitle_Render(const u8 *text, u8 *pixels) {
  char buf[0x100];
  u32 len = (u32)text[0] + 1;
  for (u32 i = 0; i < len; i++) buf[i] = (char)text[i];
  s32 last = (u8)(buf[0] - 1);
  if (!buf[last]) do last--; while (!buf[last]);
  Surface sf;
  SurfaceClip clip;
  sf.pixels = pixels;
  sf.max_x = I32_AT(g_Screen, 0xc);
  sf.max_y = 0x25;
  sf.unk_0c = 0;
  sf.unk_10 = 0;
  clip.surface = &sf;
  clip.x0 = 0;
  clip.y0 = 0;
  clip.x1 = sf.max_x;
  clip.y1 = 0x25;
  u32 sz = (u32)(sf.max_x + 1 + (sf.max_x * 9 + 9) * 2) * 2;
  for (u32 i = 0; i < sz; i++) pixels[i] = 0;
  if (last <= 0) return;
  s32 x1, x2;
  s32 n = MovieText_FitLine(buf + 1, I32_AT(g_Screen, 0xc) + 1, &x1);
  if (n < last) {
    char *l2 = buf + 1 + n;
    MovieText_FitLine(l2, I32_AT(g_Screen, 0xc) + 1, &x2);
    Font_DrawString(&clip, x2, g_MovieFontHeight + 4, g_MovieFont, l2, 0);
  }
  Font_DrawString(&clip, x1, 0, g_MovieFont, buf + 1, 0);
}

/* 00446a20 */
s32 __cdecl MovieText_DrawLeft(SurfaceClip *c, const char *s, s32 x, s32 y) {
  if (*s) Font_DrawString(c, x, y, g_MovieFont, s, 0);
  return g_MovieFontHeight;
}

/* 00446a60 */
s32 __cdecl MovieText_DrawCentred(SurfaceClip *c, char *s, s32 x, s32 y, s32 w) {
  s32 off;
  if (*s) {
    MovieText_FitLine(s, w, &off);
    Font_DrawString(c, x + off, y, g_MovieFont, s, 0);
  }
  return g_MovieFontHeight;
}

/* 00446ac0 */
s32 __cdecl MovieText_DrawRight(SurfaceClip *c, const char *s, s32 x, s32 y, s32 w) {
  s32 tw = 0;
  for (const char *p = s; *p; p++) tw += g_GlyphWidth[(u8)*p];
  if (tw) Font_DrawString(c, x + w - tw, y, g_MovieFont, s, 0);
  return g_MovieFontHeight;
}

const Hook movietext_hooks[] = {
  {0x004467d0, (void *)MovieText_SelectFont, "MovieText_SelectFont"}, {0x00446820, (void *)MovieText_ClearFont, "MovieText_ClearFont"},
  {0x00446830, (void *)Subtitle_Render, "Subtitle_Render"}, {0x00446970, (void *)MovieText_FitLine, "MovieText_FitLine"},
  {0x00446a20, (void *)MovieText_DrawLeft, "MovieText_DrawLeft"}, {0x00446a60, (void *)MovieText_DrawCentred, "MovieText_DrawCentred"},
  {0x00446ac0, (void *)MovieText_DrawRight, "MovieText_DrawRight"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: glyph widths and text in an arena, a strip buffer, the
   font calls logged */
static u8 g_mt_ar[0x2400];
enum { T_TXT = 0, T_STR = 0x100, T_CLIP = 0x200, T_FT = 0x220, T_SCR = 0x240, T_PIX = 0x260 /* up to 38 x 0x81 */ };
static s32 mt_glyph(u32 ecx, const u32 *a) { return (s32)((a[1] * 7 + (a[0] >> 3)) % 13); }
static s32 mt_height(u32 ecx, const u32 *a) { return (s32)(a[0] >> 4 & 0x1f) - 4; }
static u32 g_mt_seen;
static s32 mt_draw(u32 ecx, const u32 *a) {   /* fold the string drawn (it may be on the stack) */
  for (const u8 *p = (const u8 *)a[4]; *p; p++) g_mt_seen = g_mt_seen * 31 + *p;
  g_mt_seen = g_mt_seen * 31 + 0x100;
  return 0;
}
static int t_movietext(void) {
  static TraceDef defs[] = {{0x47522b, 2, 0, 1, 0, 0, mt_glyph}, {0x475218, 1, 0, 1, 0, 0, mt_height}, {0x4753e1, 6, 0, 1, 0, 0, mt_draw}};
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x49f97c, 4}, {0x4a3f88, 4}, {0x4a95d0, 4}, {0x4b1488, 1}, {0x4b1490, 0x100}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0x10d };
  static u8 save[sizeof g_mt_ar], mout[2][sizeof g_mt_ar], gsave[NG], gin[NG], gout[2][NG];
  #define MG(body) { u32 o = 0; for (u32 r = 0; r < NR; r++) for (u32 i = 0; i < rg[r][1]; i++, o++) { u8 *g = (u8 *)rg[r][0] + i; body; } }
  #define MB(o) (g_mt_ar + (o))
  #define MS(a, v) MG(if ((u32)g == (a)) { *(u32 *)(gin + o) = (u32)(v); })
  MG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof movietext_hooks / sizeof movietext_hooks[0] - 1 };
  for (int it = 0; it < 12000; it++) {
    const Hook *hk = &movietext_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_mt_ar, sizeof g_mt_ar);
    u32 r0 = rng_next();
    /* text: words of letters and spaces, sometimes trailing zeros */
    u32 len = 1 + rng_next() % 0xa0;
    for (u32 i = 0; i < len; i++) MB(T_STR)[i] = rng_next() % 5 ? (u8)('a' + rng_next() % 26) : ' ';
    MB(T_STR)[len] = 0;
    if (r0 & 1) for (u32 i = len - rng_next() % (len < 8 ? len : 8); i < len; i++) MB(T_STR)[i] = 0;
    MB(T_TXT)[0] = (u8)(len < 0xf0 ? len : 0xf0);
    for (u32 i = 0; i < len && i < 0xf0; i++) MB(T_TXT)[1 + i] = MB(T_STR)[i];
    if (!(r0 & 6)) MB(T_TXT)[1] = 0;
    MB(T_TXT)[MB(T_TXT)[0]] = 0;   /* (the length takes in a terminator: the copy is that long, the stack past it garbage) */
    for (int i = 0; i < 6; i++) PTR_AT(MB(T_FT), 4 * i) = (u8 *)(0x00ab0000 + 0x100 * i);
    I32_AT(MB(T_SCR), 0xc) = (s32)(rng_next() % 0x80);
    MG((void)g; gin[o] = (u8)rng_next());
    MS(0x49f97c, MB(T_SCR)); MS(0x4a95d0, MB(T_FT));
    MG(if ((u32)g >= 0x4b1490) gin[o] = (u8)(rng_next() % 12));
    u32 seed = rng_next();
    s32 ax = (s32)(seed % 300) - 20, ay = (s32)(seed >> 9 & 0xff), aw = (s32)(seed >> 17 & 0x1ff) - 0x20;
    for (u32 i = 0; i < sizeof g_mt_ar; i++) save[i] = g_mt_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_mt_ar; i++) g_mt_ar[i] = save[i];
      MG(*g = gin[o]);
      void *fn = s ? hk->fn : (void *)x;
      s32 off = 0x5a5a;
      g_mt_seen = 0;
      trace_begin(defs, ND);
      switch (x) {
        case 0x004467d0: ((void(__cdecl *)(u32))fn)(seed); break;
        case 0x00446820: ((void(__cdecl *)(void))fn)(); break;
        case 0x00446830: ((void(__cdecl *)(const u8 *, u8 *))fn)(MB(T_TXT), MB(T_PIX)); break;
        case 0x00446970: ret[s] = (u32)((s32(__cdecl *)(char *, s32, s32 *))fn)((char *)MB(T_STR), aw, &off) ^ (u32)off * 77; break;
        case 0x00446a20: ret[s] = (u32)((s32(__cdecl *)(SurfaceClip *, const char *, s32, s32))fn)((SurfaceClip *)MB(T_CLIP), (const char *)MB(T_STR), ax, ay); break;
        case 0x00446a60: ret[s] = (u32)((s32(__cdecl *)(SurfaceClip *, char *, s32, s32, s32))fn)((SurfaceClip *)MB(T_CLIP), (char *)MB(T_STR), ax, ay, aw); break;
        default: ret[s] = (u32)((s32(__cdecl *)(SurfaceClip *, const char *, s32, s32, s32))fn)((SurfaceClip *)MB(T_CLIP), (const char *)MB(T_STR), ax, ay, aw); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_mt_seen;
      MG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_mt_ar; i++) mout[s][i] = g_mt_ar[i];
    }
    int dd = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    MG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_mt_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= gd || md;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += dd;
  }
  MG(*g = gsave[o]);
  return bad;
}
const Test movietext_tests[] = {{"movie text", t_movietext}, {0}};
#else
const Test movietext_tests[] = {{0}};
#endif
