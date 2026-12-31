/* The window's video: its colour depth, the window messages the game
   handles itself (size, paint, close, activation, the menu's fullscreen
   toggle, palette changes), the 640x480x8 DIB section (windowed mode) with
   its palette, the palette range upload (the DIB's colours and the logical
   palette, or the DirectDraw palette), clearing the screen, and presenting
   rows of the 640-wide frame buffer (StretchDIBits, or copied into the
   locked surface at its pitch). Ported from the assembly (WC3W.EXE
   405060-405a4e). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)

#define HWND GLOBAL(0x004a5aac, u32)
#define DIB_MODE B(0x0049f984)
#define BITS GLOBAL(0x0049f968, u8 *P32)       /* the 640x480 frame */
#define DIB GLOBAL(0x0049f96c, u32)
#define BMI GLOBAL(0x0049f964, u8 *P32)
#define LOGPAL_ENTRIES GLOBAL(0x0049f970, u8 *P32)
#define LOGPAL GLOBAL(0x0049f974, void *P32)
#define HPAL GLOBAL(0x0049f978, u32)
#define PAL_DIRTY B(0x0049f99c)
#define DEPTH GLOBAL(0x0049f9a4, s32)
#define CURSOR_HIDDEN B(0x0049f998)
#define PITCH GLOBAL(0x004a32ac, s32)
#define PALETTE ((u8 *)0x004a9778)     /* 256 x rgb, 6 bits */
#define CLIENT_W GLOBAL(0x0049f9a8, s32)
#define CLIENT_H GLOBAL(0x0049f9ac, s32)

typedef u32(__stdcall *GetDC_t)(u32);
typedef int(__stdcall *ReleaseDC_t)(u32, u32);
typedef int(__stdcall *GetDeviceCaps_t)(u32, int);
typedef int(__stdcall *DeleteObject_t)(u32);
typedef u32(__stdcall *CreatePalette_t)(void *);
typedef u32(__stdcall *CreateDIBSection_t)(u32, void *, u32, void *, u32, u32);
typedef u32(__stdcall *SelectPalette_t)(u32, u32, int);
typedef u32(__stdcall *RealizePalette_t)(u32);
typedef int(__stdcall *StretchDIBits_t)(u32, int, int, int, int, int, int, int, int, void *, void *, u32, u32);
typedef int(__stdcall *ValidateRect_t)(u32, void *);
typedef int(__stdcall *InvalidateRect_t)(u32, void *, int);
typedef s32(__stdcall *GetWindowLongA_t)(u32, int);
typedef s32(__stdcall *SetWindowLongA_t)(u32, int, s32);
typedef int(__stdcall *ShowCursor_t)(int);
typedef int(__stdcall *PostMessageA_t)(u32, u32, u32, u32);
typedef int(__stdcall *SetWindowPos_t)(u32, u32, int, int, int, int, u32);
typedef int(__stdcall *ShowWindow_t)(u32, int);
typedef u32(__stdcall *EnableMenuItem_t)(u32, u32, u32);
#define GetDC NAT(GLOBAL(0x004b5468, GetDC_t P32))
#define ReleaseDC NAT(GLOBAL(0x004b546c, ReleaseDC_t P32))
#define GetDeviceCaps NAT(GLOBAL(0x004b52f8, GetDeviceCaps_t P32))
#define DeleteObject NAT(GLOBAL(0x004b52ec, DeleteObject_t P32))
#define CreatePalette NAT(GLOBAL(0x004b52f0, CreatePalette_t P32))
#define CreateDIBSection NAT(GLOBAL(0x004b52fc, CreateDIBSection_t P32))
#define SelectPalette NAT(GLOBAL(0x004b5308, SelectPalette_t P32))
#define RealizePalette NAT(GLOBAL(0x004b5304, RealizePalette_t P32))
#define StretchDIBits NAT(GLOBAL(0x004b5300, StretchDIBits_t P32))
#define ValidateRect NAT(GLOBAL(0x004b545c, ValidateRect_t P32))
#define InvalidateRect NAT(GLOBAL(0x004b5464, InvalidateRect_t P32))
#define GetWindowLongA NAT(GLOBAL(0x004b5438, GetWindowLongA_t P32))
#define SetWindowLongA NAT(GLOBAL(0x004b5454, SetWindowLongA_t P32))
#define ShowCursor NAT(GLOBAL(0x004b543c, ShowCursor_t P32))
#define PostMessageA NAT(GLOBAL(0x004b5458, PostMessageA_t P32))
#define SetWindowPos NAT(GLOBAL(0x004b542c, SetWindowPos_t P32))
#define ShowWindow NAT(GLOBAL(0x004b5444, ShowWindow_t P32))
#define EnableMenuItem NAT(GLOBAL(0x004b5460, EnableMenuItem_t P32))

#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Window_FixClientSize ORIG(0x00404b90, u8(__cdecl *)(u32, u32))
#define Video_LockSurface ORIG(0x00404a70, u8 *(__cdecl *)(void))
#define Video_UnlockSurface ORIG(0x00404b20, u8(__cdecl *)(void))
#define Video_SetFullscreen ORIG(0x00430ff0, u8(__cdecl *)(u32, u32))
#define DDraw_SetPalette ORIG(0x00431360, void(__cdecl *)(u8 *))
#define Surface_ClearBlt ORIG(0x00431390, u8(__cdecl *)(u8 *, u32))
#define Audio_SetFormat ORIG(0x0041e2a0, void(__cdecl *)(void *))
#define Movie_dtor ORIG(0x00444b30, void(__fastcall *)(u8 *))
#define X_QueryDepth ORIG(0x00405060, void(__cdecl *)(u32))
#define X_ClearScreen ORIG(0x004057e0, void(__cdecl *)(void))
#define X_Present ORIG(0x00405890, void(__cdecl *)(u8 *, s32, s32))
#define X_CopyRows ORIG(0x00405a00, void(__cdecl *)(u8 *, s32, s32))
#define X_PaletteImpl ORIG(0x00405630, void(__cdecl *)(u8 *, u32, s32))

/* a 6-bit level to 8 bits (in a byte) */
static u8 lvl(u8 v) { return (u8)(v << 2) | (u8)(v >> 6); }

/* 00405060 */
void __cdecl Video_QueryBitDepth(u32 hwnd) {
  u32 dc = GetDC(hwnd);
  DEPTH = GetDeviceCaps(dc, 12);
  ReleaseDC(hwnd, dc);
}
static void new_palette(void) {
  DeleteObject(HPAL);
  HPAL = CreatePalette(LOGPAL);
}
/* windowed again: the window back, and an 8-bit desktop's palette */
static u8 windowed(void) {
  PITCH = 0x280;
  X_QueryDepth(HWND);
  SetWindowPos(HWND, 0, 0, 0, 0, 0, 0x10b);
  ShowWindow(HWND, 5);
  return DEPTH == 8;
}
/* 00405090: 1 when handled here */
u8 __cdecl App_HandleMessage(u32 hwnd, u32 msg, u32 wp, u32 lp) {
  switch (msg) {
    case 5: return Window_FixClientSize(hwnd, lp);
    case 0xf:
      X_Present(0, 0, 0x1e0);
      ValidateRect(hwnd, 0);
      return 1;
    case 0x10: {
      u8 *m = GLOBAL(0x004a3a74, u8 *P32);
      if (m) { Movie_dtor(m); op_delete(m); }
      GLOBAL(0x004a3a74, u8 *P32) = 0;
      return 0;
    }
    case 0x1c:
      if (!(GetWindowLongA(hwnd, -16) & 0xc00000)) {
        if (wp) SetWindowLongA(hwnd, -16, GetWindowLongA(hwnd, -16) & ~0x80000);
        else SetWindowLongA(hwnd, -16, GetWindowLongA(hwnd, -16) | 0x80000);
      }
      if (wp) {
        if (CURSOR_HIDDEN) return 0;
        ShowCursor(0);
        CURSOR_HIDDEN = 1;
      } else {
        if (!CURSOR_HIDDEN) return 0;
        ShowCursor(1);
        CURSOR_HIDDEN = 0;
      }
      return 0;
    case 0x111:
      if ((u16)wp == 0x9c45) { PostMessageA(hwnd, 0x10, 0, 0); return 0; }
      if ((u16)wp == 0x9c44) { ORIG(0x004082c0, void(__cdecl *)(void))(); return 0; }
      if ((u16)wp != 0x9c42) return 0;
      if (DIB_MODE) {   /* to fullscreen */
        if (Video_SetFullscreen(HWND, 1)) {
          DIB_MODE = 0;
          DDraw_SetPalette(BMI + 0x28);
          X_ClearScreen();
        } else {
          if (!windowed()) return 0;
          new_palette();
          PAL_DIRTY = 1;
          return 0;
        }
      } else if (Video_SetFullscreen(HWND, 0)) {   /* to a window */
        DIB_MODE = 1;
        if (windowed()) {
          new_palette();
          PAL_DIRTY = 1;
        }
      }
      X_Present(0, 0, 0x1e0);
      ValidateRect(hwnd, 0);
      return 0;
    case 0x116:
      if (!DIB_MODE) {
        EnableMenuItem(wp, 0xf010, 1);
        u8 *dd = GLOBAL(0x004a3290, u8 *P32);
        if (dd) ((u32(__stdcall *)(u8 *))(*(void *P32 *P32 *)dd)[0x28 / 4])(dd);
      }
      if (!CURSOR_HIDDEN) return 0;
      ShowCursor(1);
      CURSOR_HIDDEN = 0;
      return 0;
    case 0x11f:
      if ((u16)(wp >> 16) == 0xffff && !lp && !CURSOR_HIDDEN) {
        ShowCursor(0);
        CURSOR_HIDDEN = 1;
      }
      return 0;
    case 0x30f:
      if (DIB_MODE && HWND == hwnd) {
        PAL_DIRTY = 1;
        InvalidateRect(hwnd, 0, 0);
      }
      return 0;
    case 0x311:
      if (DIB_MODE && HWND != wp) {
        PAL_DIRTY = 1;
        InvalidateRect(hwnd, 0, 0);
      }
      return 1;
  }
  return 0;
}
/* 004054b0: the frame as a top-down 8-bit DIB with the palette given */
u8 __cdecl Video_CreateDIBSection(const u8 *pal) {
  u8 *b = BMI;
  if (DIB) DeleteObject(DIB);
  DIB = 0;
  I32(b, 0) = 0x28;
  I32(b, 4) = 0x280;
  I32(b, 8) = -0x1e0;
  *(u16 *)(b + 0xc) = 1;
  *(u16 *)(b + 0xe) = 8;
  I32(b, 0x10) = 0;
  I32(b, 0x14) = 0x4b000;
  I32(b, 0x18) = 0x64;
  I32(b, 0x1c) = 0x64;
  I32(b, 0x20) = 0x100;
  I32(b, 0x24) = 0x100;
  for (int i = 0; i < 0x100; i++) I32(b, 0x28 + 4 * i) = 0;
  for (int i = 0; i < 0x100; i++) {
    u8 *q = b + 0x28 + 4 * i;
    q[2] = lvl(pal[3 * i]);
    q[1] = lvl(pal[3 * i + 1]);
    q[0] = lvl(pal[3 * i + 2]);
  }
  u32 dc = GetDC(HWND);
  DIB = CreateDIBSection(dc, b, 0, (void *)0x0049f968, 0, 0);
  ReleaseDC(HWND, dc);
  return DIB != 0;
}
/* 004055b0: 22050 Hz, 16-bit mono */
void __cdecl Audio_SetPrimaryFormat(void) {
  u16 w[9];
  w[0] = 1;
  w[1] = 1;
  *(u32 *)(w + 2) = 0x5622;
  *(u32 *)(w + 4) = 0xac44;
  w[6] = 2;
  w[7] = 0x10;
  w[8] = 0;
  Audio_SetFormat(w);
}
/* 00405630: colours first.. into the palette, then the whole palette into
   the DIB's colours and the logical palette (or DirectDraw's) */
void __cdecl Video_SetPaletteRangeImpl(const u8 *rgb, u32 first, s32 n) {
  u8 k = (u8)first;
  for (s32 c = n; c > 0; c--, k++, rgb += 3) {
    u8 *d = PALETTE + 3 * k;
    *(u16 *)d = *(const u16 *)rgb;
    d[2] = rgb[2];
  }
  u8 *q = BMI + 0x28;
  for (int i = 0; i < 0x100; i++) {
    const u8 *s = PALETTE + 3 * i;
    u8 v = lvl(s[0]);
    q[4 * i + 2] = v;
    LOGPAL_ENTRIES[4 * i] = v;
    v = lvl(s[1]);
    q[4 * i + 1] = v;
    LOGPAL_ENTRIES[4 * i + 1] = v;
    v = lvl(s[2]);
    q[4 * i] = v;
    LOGPAL_ENTRIES[4 * i + 2] = v;
    LOGPAL_ENTRIES[4 * i + 3] = 0;
  }
  if (!DIB_MODE) {
    DDraw_SetPalette(q);
    return;
  }
  if (!B(0x0049f9a0) && DEPTH == 8) {
    new_palette();
    PAL_DIRTY = 1;
  }
  X_Present(BITS, 0, 0x1e0);
}
/* 00405760 */
void __cdecl Video_SetPaletteRange(const u8 *rgb, u32 first, s32 n) { X_PaletteImpl((u8 *)rgb, first, n); }
static void clear_locked(void) {
  u8 *p = Video_LockSurface();
  if (!p) return;
  u32 n = (u32)(PITCH * 0x1e0) >> 2;
  for (u32 i = 0; i < n; i++) ((u32 *)p)[i] = 0;
  Video_UnlockSurface();
}
/* 004057e0 */
void __cdecl Video_ClearScreen(void) {
  if (DIB_MODE) {
    for (int i = 0; i < 0x12c00; i++) ((u32 *)BITS)[i] = 0;
    X_Present(BITS, 0, 0x1e0);
    return;
  }
  if (Surface_ClearBlt(GLOBAL(0x004a3294, u8 *P32), 0) && Surface_ClearBlt(GLOBAL(0x004a3298, u8 *P32), 0)) return;
  clear_locked();
  clear_locked();
}
/* rows y.. of the frame into a surface */
static void put_rows(u8 *p, s32 y, s32 n) {
  if (PITCH == 0x280) {
    u32 c = (u32)(n * 0x280) >> 2;
    const u32 *s = (const u32 *)(BITS + y * 0x280);
    u32 *d = (u32 *)(p + y * 0x280);
    for (u32 i = 0; i < c; i++) d[i] = s[i];
  } else X_CopyRows(p, y, n);
  Video_UnlockSurface();
}
/* 00405890: n rows from y to the screen (the whole frame in a window); a
   part goes to both pages */
void __cdecl Video_PresentRows(u8 *unused, s32 y, s32 n) {
  if (DIB_MODE) {
    u32 dc = GetDC(HWND);
    if (DEPTH == 8) {
      SelectPalette(dc, HPAL, 0);
      if (PAL_DIRTY) {
        PAL_DIRTY = 0;
        RealizePalette(dc);
      }
    }
    StretchDIBits(dc, 0, 0, CLIENT_W, CLIENT_H, 0, 0, 0x280, 0x1e0, BITS, BMI, 0, 0xcc0020);
    ReleaseDC(HWND, dc);
    return;
  }
  if (!GLOBAL(0x004a3294, u8 *P32)) return;
  u8 *p = Video_LockSurface();
  if (p) put_rows(p, y, n);
  if (n >= 0x1e0) return;
  p = Video_LockSurface();
  if (p) put_rows(p, y, n);
}
/* 00405a00: rows into a surface of another pitch */
void __cdecl Video_CopyDIBRows(u8 *d, s32 y, s32 n) {
  s32 pitch = PITCH;
  const u8 *s = BITS + y * 0x280;
  d += pitch * y;
  while (n--) {
    for (int i = 0; i < 0xa0; i++) ((u32 *)d)[i] = ((const u32 *)s)[i];
    s += 0x280;
    d += pitch;
  }
}

const Hook video_hooks[] = {
  {0x00405060, (void *)Video_QueryBitDepth, "Video_QueryBitDepth"},
  {0x00405090, (void *)App_HandleMessage, "App_HandleMessage"},
  {0x004054b0, (void *)Video_CreateDIBSection, "Video_CreateDIBSection"},
  {0x004055b0, (void *)Audio_SetPrimaryFormat, "Audio_SetPrimaryFormat"},
  {0x00405630, (void *)Video_SetPaletteRangeImpl, "Video_SetPaletteRangeImpl"},
  {0x00405760, (void *)Video_SetPaletteRange, "Video_SetPaletteRange"},
  {0x004057e0, (void *)Video_ClearScreen, "Video_ClearScreen"},
  {0x00405890, (void *)Video_PresentRows, "Video_PresentRows"},
  {0x00405a00, (void *)Video_CopyDIBRows, "Video_CopyDIBRows"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_vd_seed, g_vd_fold, g_vd_ddvt[16], g_vd_pitch;
static u8 g_vd_bits[0x4b000], g_vd_surf[0x400 * 0x1e0], g_vd_bmi[0x430], g_vd_logpal[0x404], g_vd_dd[4], g_vd_movie[8];
static u32 vd_rand(void) { g_vd_seed = g_vd_seed * 1103515245u + 12345u; return g_vd_seed >> 8; }
static s32 vd_r(s32 lo, s32 hi) { return lo + (s32)(vd_rand() % (u32)(hi - lo + 1)); }
static u32 vd_word(void) { return ((vd_rand() << 8) ^ vd_rand()) | 0x10000000u; }
static u32 vd_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void vd_mix(u32 v) { g_vd_fold = g_vd_fold * 31 + v; }
static s32 vd_fold_n(u32 ecx, const u32 *a, int n) { u32 v = vd_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + vd_canon(a[i]); vd_mix(v); return (s32)vd_word(); }
static s32 vd_f0(u32 ecx, const u32 *a) { return vd_fold_n(ecx, a, 0); }
static s32 vd_f1(u32 ecx, const u32 *a) { return vd_fold_n(ecx, a, 1); }
static s32 vd_f2(u32 ecx, const u32 *a) { return vd_fold_n(ecx, a, 2); }
static s32 vd_f3(u32 ecx, const u32 *a) { return vd_fold_n(ecx, a, 3); }
static s32 vd_f4(u32 ecx, const u32 *a) { return vd_fold_n(ecx, a, 4); }
static s32 vd_f7(u32 ecx, const u32 *a) { return vd_fold_n(ecx, a, 7); }
static s32 vd_f13(u32 ecx, const u32 *a) { return vd_fold_n(ecx, a, 13); }
static s32 vd_bool2(u32 ecx, const u32 *a) { vd_fold_n(ecx, a, 2); return vd_rand() & 1 ? (s32)(vd_word() & ~0xffu) | 1 : (s32)(vd_word() & ~0xffu); }
static s32 vd_depth(u32 ecx, const u32 *a) { vd_fold_n(ecx, a, 2); return vd_rand() & 1 ? 8 : vd_r(4, 32); }
static s32 vd_style(u32 ecx, const u32 *a) { vd_fold_n(ecx, a, 2); return (s32)(vd_word() ^ (vd_rand() & 1 ? 0xc00000 : 0)); }
static s32 vd_dib(u32 ecx, const u32 *a) { vd_fold_n(ecx, a, 6); return vd_rand() % 3 ? (s32)vd_word() : 0; }
static s32 vd_fmt(u32 ecx, const u32 *a) { const u8 *w = (const u8 *)a[0]; for (int i = 0; i < 18; i++) vd_mix(w[i]); return 0; }
static s32 vd_lock(u32 ecx, const u32 *a) { vd_mix(19); PITCH = (s32)g_vd_pitch; return vd_rand() % 4 ? (s32)g_vd_surf : 0; }
static s32 vd_unlock(u32 ecx, const u32 *a) { vd_mix(23); return (s32)(vd_word() & ~0xffu) | 1; }
static const u32 g_vd_b[] = {0x0049f984, 0x0049f99c, 0x0049f998, 0x0049f9a0};
static const u32 g_vd_w[] = {0x004a5aac, 0x0049f968, 0x0049f96c, 0x0049f964, 0x0049f970, 0x0049f974, 0x0049f978, 0x0049f9a4, 0x004a32ac,
                             0x0049f9a8, 0x0049f9ac, 0x004a3a74, 0x004a3290, 0x004a3294, 0x004a3298,
                             0x004b5468, 0x004b546c, 0x004b52f8, 0x004b52ec, 0x004b52f0, 0x004b52fc, 0x004b5308, 0x004b5304, 0x004b5300,
                             0x004b545c, 0x004b5464, 0x004b5438, 0x004b5454, 0x004b543c, 0x004b5458, 0x004b542c, 0x004b5444, 0x004b5460};
enum { VD_NB = sizeof g_vd_b / 4, VD_NW = sizeof g_vd_w / 4, VD_NI = 18 };
static u32 vd_big(void) {
  u32 h = 0;
  for (int i = 0; i < 0x4b000 / 4; i++) h = h * 31 + ((u32 *)g_vd_bits)[i];
  for (u32 i = 0; i < sizeof g_vd_surf / 4; i++) h = h * 31 + ((u32 *)g_vd_surf)[i];
  return h;
}
static u32 vd_state(int big) {
  u32 h = big ? vd_big() : 0;
  for (int i = 0; i < VD_NB; i++) h = h * 31 + B(g_vd_b[i]);
  for (int i = 0; i < VD_NW; i++) h = h * 31 + *(u32 *)g_vd_w[i];
  for (int i = 0; i < 0x300; i++) h = h * 31 + PALETTE[i];
  for (int i = 0; i < 0x430; i++) h = h * 31 + g_vd_bmi[i];
  for (int i = 0; i < 0x404; i++) h = h * 31 + g_vd_logpal[i];
  return h;
}
static int t_video(void) {
  static const TraceDef defs[] = {
    {0x00490810, 1, 0, 1, 0, 0, vd_f1}, {0x00404b90, 2, 0, 1, 0, 0, vd_bool2}, {0x00404a70, 0, 0, 1, 0, 0, vd_lock},
    {0x00404b20, 0, 0, 1, 0, 0, vd_unlock}, {0x00430ff0, 2, 0, 1, 0, 0, vd_bool2}, {0x00431360, 1, 0, 1, 0, 0, vd_f1},
    {0x00431390, 2, 0, 1, 0, 0, vd_bool2}, {0x0041e2a0, 1, 0, 1, 0, 0, vd_fmt}, {0x00444b30, 0, 1, 0, 0, 0, vd_f0},
    {0x004082c0, 0, 0, 1, 0, 0, vd_f0}, {0x00405060, 1, 0, 1, 0, 0, vd_f1}, {0x004057e0, 0, 0, 1, 0, 0, vd_f0},
    {0x00405890, 3, 0, 1, 0, 0, vd_f3}, {0x00405a00, 3, 0, 1, 0, 0, vd_f3}, {0x00405630, 3, 0, 1, 0, 0, vd_f3},
    /* imports, in g_vd_w's order from GetDC; then DirectDraw's FlipToGDISurface */
    {0, 1, 0, 0, 0, 0, vd_f1}, {0, 2, 0, 0, 0, 0, vd_f2}, {0, 2, 0, 0, 0, 0, vd_depth}, {0, 1, 0, 0, 0, 0, vd_f1},
    {0, 1, 0, 0, 0, 0, vd_f1}, {0, 6, 0, 0, 0, 0, vd_dib}, {0, 3, 0, 0, 0, 0, vd_f3}, {0, 1, 0, 0, 0, 0, vd_f1},
    {0, 13, 0, 0, 0, 0, vd_f13}, {0, 2, 0, 0, 0, 0, vd_f2}, {0, 3, 0, 0, 0, 0, vd_f3}, {0, 2, 0, 0, 0, 0, vd_style},
    {0, 3, 0, 0, 0, 0, vd_f3}, {0, 1, 0, 0, 0, 0, vd_f1}, {0, 4, 0, 0, 0, 0, vd_f4}, {0, 7, 0, 0, 0, 0, vd_f7},
    {0, 2, 0, 0, 0, 0, vd_f2}, {0, 3, 0, 0, 0, 0, vd_f3},
    {0, 1, 0, 0, 0, 0, vd_f1},
  };
  enum { ND = sizeof defs / sizeof defs[0], T0 = ND - VD_NI - 1, NH = sizeof video_hooks / sizeof video_hooks[0] - 1 };
  static TraceDef wd[ND];
  g_vd_ddvt[0x28 / 4] = (u32)g_trace_thunks[ND - 1];
  *(u32 *P32 *)g_vd_dd = g_vd_ddvt;
  u8 keepb[VD_NB], keeppal[0x300];
  u32 keepw[VD_NW];
  for (int i = 0; i < VD_NB; i++) keepb[i] = B(g_vd_b[i]);
  for (int i = 0; i < VD_NW; i++) keepw[i] = *(u32 *)g_vd_w[i];
  for (int i = 0; i < 0x300; i++) keeppal[i] = PALETTE[i];
  int bad = 0;
  for (int it = 0; it < 4500; it++) {
    const Hook *hk = &video_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    int big = x == 0x004057e0 || x == 0x00405890 || x == 0x00405a00;
    for (int s = 0; s < 2; s++) {
      g_vd_seed = seed; g_vd_fold = 0;
      for (int i = 0; i < VD_NB; i++) B(g_vd_b[i]) = vd_rand() & 1 ? 0 : (u8)(vd_rand() & 1 ? 1 : vd_rand());
      for (int i = 0; i < VD_NW; i++) *(u32 *)g_vd_w[i] = vd_rand() & 1 ? (u32)vd_r(0, 9) : vd_word();
      for (int i = 0; i < 0x300; i++) PALETTE[i] = (u8)vd_rand();
      for (int i = 0; i < 0x430; i++) g_vd_bmi[i] = (u8)vd_rand();
      for (int i = 0; i < 0x404; i++) g_vd_logpal[i] = (u8)vd_rand();
      if (big) {
        u32 v = vd_word();
        for (int i = 0; i < 0x4b000 / 4; i++) ((u32 *)g_vd_bits)[i] = v = v * 1664525u + 1013904223u;
        for (u32 i = 0; i < sizeof g_vd_surf / 4; i++) ((u32 *)g_vd_surf)[i] = v = v * 1664525u + 1013904223u;
      }
      BITS = g_vd_bits; BMI = g_vd_bmi; LOGPAL_ENTRIES = g_vd_logpal + 4; LOGPAL = g_vd_logpal;
      GLOBAL(0x004a3290, u8 *P32) = vd_rand() & 1 ? g_vd_dd : 0;
      GLOBAL(0x004a3294, u32) = vd_rand() % 4 ? vd_word() : 0;
      GLOBAL(0x004a3a74, u8 *P32) = vd_rand() & 1 ? g_vd_movie : 0;
      DEPTH = vd_rand() & 1 ? 8 : vd_r(4, 32);
      g_vd_pitch = vd_rand() & 1 ? 0x280 : (u32)vd_r(0x280, 0x400) & ~3u;
      PITCH = (s32)g_vd_pitch;
      for (int k = 0; k < VD_NI; k++) *(u32 *)g_vd_w[15 + k] = (u32)g_trace_thunks[T0 + k];
      static const u32 msgs[] = {5, 0xf, 0x10, 0x1c, 0x111, 0x116, 0x11f, 0x30f, 0x311, 0x111, 0x111, 0x1c, 0x2};
      u32 msg = msgs[vd_r(0, 12)];
      u32 hwnd = vd_rand() & 1 ? HWND : vd_word();
      static const u16 cmds[] = {0x9c45, 0x9c42, 0x9c44, 0x9c43, 0x9c42, 0x9c42};
      u32 wp = vd_rand() & 1 ? (vd_word() & 0xffff0000u) | cmds[vd_r(0, 5)] : vd_rand() & 1 ? 0xffff0000u | (u32)vd_r(0, 9) : (u32)vd_r(0, 1);
      if (vd_rand() % 4 == 0) wp = HWND;
      u32 lp = vd_rand() & 1 ? 0 : vd_word();
      s32 y = vd_rand() % 4 ? vd_r(0, 0x1e0) : 0, n = vd_rand() & 1 ? 0x1e0 - y : vd_r(0, 0x1e0 - y);
      u8 pal[0x300];
      for (int i = 0; i < 0x300; i++) pal[i] = (u8)vd_rand();
      u32 first = vd_rand() & 1 ? (u32)vd_r(0, 0xff) : vd_word();
      s32 cnt = vd_rand() & 1 ? vd_r(-2, 0x100) : vd_r(0, 4);
      if (cnt > 0x100) cnt = 0x100;
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00405060: ((void(__cdecl *)(u32))fn)(hwnd); break;
        case 0x00405090: r = ((u8(__cdecl *)(u32, u32, u32, u32))fn)(hwnd, msg, wp, lp); break;
        case 0x004054b0: r = ((u8(__cdecl *)(const u8 *))fn)(pal); break;
        case 0x004055b0: case 0x004057e0: ((void(__cdecl *)(void))fn)(); break;
        case 0x00405630: case 0x00405760: ((void(__cdecl *)(const u8 *, u32, s32))fn)(pal, first, cnt); break;
        case 0x00405890: ((void(__cdecl *)(u8 *, s32, s32))fn)(BITS, y, n); break;
        case 0x00405a00: ((void(__cdecl *)(u8 *, s32, s32))fn)(g_vd_surf, y, n); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = vd_state(big); rv[s] = r & 0xff; fo[s] = g_vd_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < 0x300; i++) PALETTE[i] = keeppal[i];
  for (int i = VD_NW - 1; i >= 0; i--) *(u32 *)g_vd_w[i] = keepw[i];
  for (int i = 0; i < VD_NB; i++) B(g_vd_b[i]) = keepb[i];
  return bad;
}
const Test video_tests[] = {{"video", t_video}, {0}};
#else
const Test video_tests[] = {{0}};
#endif
