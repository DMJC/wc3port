/* gdi32: the game's windowed frame is an 8-bit DIB section shown with
   StretchDIBits; the DIB's own colour table holds the palette (the screen
   reports 32 bits, so the logical palette calls have nothing to do). */
#include <stdlib.h>
#include <string.h>
#include "sa.h"

typedef int BOOL;
void sa_video_present8(const u8 *bits, int w, int h, int pitch, const u8 *bgrx);

SA_WINAPI int g_GetDeviceCaps(u32 dc, int i) {
  switch (i) {
    case 8: return 640;    /* HORZRES */
    case 10: return 480;   /* VERTRES */
    case 12: return 32;    /* BITSPIXEL */
    case 14: return 1;     /* PLANES */
    case 24: return 0;     /* NUMCOLORS */
    case 38: return 0;     /* RASTERCAPS: no palette */
    case 104: return 0;    /* SIZEPALETTE */
  }
  return 0;
}
SA_WINAPI u32 g_GetStockObject(int i) { return 0x00040000u | i; }
SA_WINAPI u32 g_CreatePalette(const void *lp) { return 0x00050001u; }
SA_WINAPI BOOL g_DeleteObject(u32 h) { return 1; }
SA_WINAPI u32 g_SelectPalette(u32 dc, u32 pal, BOOL bg) { return 0x00050001u; }
SA_WINAPI u32 g_RealizePalette(u32 dc) { return 0; }
/* BITMAPINFOHEADER: width 4, height 8 (negative: top-down), bits 14 */
SA_WINAPI u32 g_CreateDIBSection(u32 dc, const u8 *bmi, u32 usage, u32 *bits, u32 sec, u32 off) {   /* (the bits pointer out in 4 bytes) */
  s32 w = *(s32 *)(bmi + 4), h = *(s32 *)(bmi + 8);
  int bpp = *(u16 *)(bmi + 14);
  u32 pitch = ((u32)w * bpp / 8 + 3) & ~3u;
  void *p = calloc(1, pitch * (u32)(h < 0 ? -h : h));
  if (bits) *bits = (u32)(unsigned long)p;
  return p ? (u32)(unsigned long)p : 0;
}
SA_WINAPI int g_StretchDIBits(u32 dc, int xd, int yd, int wd, int hd, int xs, int ys, int ws, int hs, const u8 *bits, const u8 *bmi, u32 usage, u32 rop) {
  s32 w = *(s32 *)(bmi + 4), h = *(s32 *)(bmi + 8);
  if (*(u16 *)(bmi + 14) != 8) return 0;
  int pitch = (w + 3) & ~3;
  sa_video_present8(bits, w, h < 0 ? -h : h, h < 0 ? pitch : -pitch, bmi + 0x28);
  return hs;
}

const SaImport sa_gdi_imports[] = {
  {"GDI32.dll", "GetDeviceCaps", (void *)g_GetDeviceCaps},
  {"GDI32.dll", "GetStockObject", (void *)g_GetStockObject},
  {"GDI32.dll", "CreatePalette", (void *)g_CreatePalette},
  {"GDI32.dll", "DeleteObject", (void *)g_DeleteObject},
  {"GDI32.dll", "SelectPalette", (void *)g_SelectPalette},
  {"GDI32.dll", "RealizePalette", (void *)g_RealizePalette},
  {"GDI32.dll", "CreateDIBSection", (void *)g_CreateDIBSection},
  {"GDI32.dll", "StretchDIBits", (void *)g_StretchDIBits},
  {0, 0, 0}};
