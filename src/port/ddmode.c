/* DirectDraw fullscreen: entering it (the window made a topmost popup over
   the screen, exclusive mode, 640x480x8 with a flipping pair, or a lone
   primary surface; the palette; a 320x240 back surface), leaving it (the
   display mode restored, the window put back), clearing a surface with a
   colour fill, the palette's entries; and the command line and WC3.CON
   token reader. Ported from the assembly (WC3W.EXE 430ec0-43143e,
   431990-431b44). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define P(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)

#define HWND GLOBAL(0x004a5aac, u32)
#define DD GLOBAL(0x004a3290, u8 *P32)
#define PRIMARY GLOBAL(0x004a3294, u8 *P32)
#define BACK GLOBAL(0x004a3298, u8 *P32)
#define LORES GLOBAL(0x004a329c, u8 *P32)     /* the 320x240 surface */
#define DDPAL GLOBAL(0x004a32a0, u8 *P32)
#define CAN_FLIP_HW B(0x004a32a4)
#define CAN_BLT_HW B(0x004a32a8)
#define PITCH GLOBAL(0x004a32ac, s32)
#define OLD_STYLE GLOBAL(0x004a32b0, s32)
#define OLD_X GLOBAL(0x004a32b4, s32)
#define OLD_Y GLOBAL(0x004a32b8, s32)
#define LEAVING B(0x004a32bc)
#define LOGPAL_ENTRIES GLOBAL(0x0049f970, u8 *P32)

typedef s32(__stdcall *GetWindowLongA_t)(u32, int);
typedef s32(__stdcall *SetWindowLongA_t)(u32, int, s32);
typedef int(__stdcall *GetSystemMetrics_t)(int);
typedef int(__stdcall *SetWindowPos_t)(u32, s32, int, int, int, int, u32);
typedef int(__stdcall *ShowWindow_t)(u32, int);
typedef int(__stdcall *InvalidateRect_t)(u32, void *, int);
typedef int(__stdcall *GetWindowPlacement_t)(u32, void *);
#define GetWindowLongA NAT(GLOBAL(0x004b5438, GetWindowLongA_t P32))
#define SetWindowLongA NAT(GLOBAL(0x004b5454, SetWindowLongA_t P32))
#define GetSystemMetrics NAT(GLOBAL(0x004b5430, GetSystemMetrics_t P32))
#define SetWindowPos NAT(GLOBAL(0x004b542c, SetWindowPos_t P32))
#define ShowWindow NAT(GLOBAL(0x004b5444, ShowWindow_t P32))
#define InvalidateRect NAT(GLOBAL(0x004b5464, InvalidateRect_t P32))
#define GetWindowPlacement NAT(GLOBAL(0x004b5450, GetWindowPlacement_t P32))

#define crt_printf ORIG(0x00491000, s32(__cdecl *)(const char *, ...))
#define crt_strchr ORIG(0x00490dc0, char *(__cdecl *)(const char *, s32))
#define DirectDrawCreate ORIG(0x0046d31e, u32(__stdcall *)(void *, u8 *P32 *, void *))
#define File_Exists ORIG(0x00485190, s32(__cdecl *)(const char *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define X_Leave ORIG(0x00430ec0, u8(__cdecl *)(void))
#define X_SetMode ORIG(0x00431220, u8(__cdecl *)(u32))
#define X_ClearBlt ORIG(0x00431390, u8(__cdecl *)(u8 *, u32))
#define X_LoresSurface ORIG(0x004313d0, u8(__cdecl *)(void))

#define VT(o, off) ((*(void *P32 *P32 *)(o))[(off) / 4])
static u32 com_release(u8 *o) { return ((u32(__stdcall *)(u8 *))VT(o, 8))(o); }

/* 00430ec0: out of fullscreen (once; 0) */
u8 __cdecl Video_ShutdownDirectDraw(void) {
  if (!DD || LEAVING) return 0;
  LEAVING = 1;
  if (PRIMARY) {
    com_release(PRIMARY);
    PRIMARY = 0;
    BACK = 0;
  }
  if (LORES) { com_release(LORES); LORES = 0; }
  if (DDPAL) { com_release(DDPAL); DDPAL = 0; }
  ((u32(__stdcall *)(u8 *))VT(DD, 0x4c))(DD);   /* RestoreDisplayMode */
  com_release(DD);
  DD = 0;
  LEAVING = 0;
  SetWindowLongA(HWND, -16, OLD_STYLE);
  s32 cy = GetSystemMetrics(0x21) * 2;
  cy += GetSystemMetrics(4);
  cy += GLOBAL(0x0049f9ac, s32);
  s32 cx = GetSystemMetrics(0x20) * 2 + GLOBAL(0x0049f9a8, s32);
  SetWindowPos(HWND, -2, OLD_X, OLD_Y, cx, cy, 0x108);
  if (B(0x004a7e44)) ShowWindow(HWND, 0);
  InvalidateRect(0, 0, 1);
  return 0;
}
/* 00430ff0: fullscreen on (1 when it is) or off (1) */
u8 __cdecl Video_SetFullscreen(u32 hwnd, s32 full) {
  u8 bad = 0;
  if (!DD && full) {
    u8 wp[0x2c];
    I32(wp, 0) = 0x2c;
    if (GetWindowPlacement(HWND, wp)) {
      OLD_X = I32(wp, 0x1c);
      OLD_Y = I32(wp, 0x20);
    }
    OLD_STYLE = GetWindowLongA(hwnd, -16);
    SetWindowLongA(hwnd, -16, (s32)0x80000000);
    s32 h = GetSystemMetrics(1);
    SetWindowPos(hwnd, -1, 0, 0, GetSystemMetrics(0), h, 8);
    ShowWindow(hwnd, 5);
    if ((u8)DirectDrawCreate(0, &DD, 0)) return X_Leave();
    bad = (u8)((u32(__stdcall *)(u8 *, u32, u32))VT(DD, 0x50))(DD, hwnd, 0x13);   /* SetCooperativeLevel */
  }
  if (bad) return X_Leave();
  if (PRIMARY) X_ClearBlt(PRIMARY, 0);
  if (!full) {
    X_Leave();
    return 1;
  }
  if (DDPAL) com_release(DDPAL);
  if (PRIMARY) com_release(PRIMARY);
  if (LORES) com_release(LORES);
  PRIMARY = 0;
  LORES = 0;
  DDPAL = 0;
  BACK = 0;
  u8 drv[0x13c], hel[0x13c];
  I32(hel, 0) = 0x13c;
  I32(drv, 0) = 0x13c;
  if (((u32(__stdcall *)(u8 *, void *, void *))VT(DD, 0x2c))(DD, drv, hel)) return X_Leave();   /* GetCaps */
  CAN_BLT_HW = (I32(drv, 4) & 0x200) != 0;
  CAN_FLIP_HW = (I32(drv, 4) & 0x8000000) != 0;
  if (CAN_FLIP_HW) {
    B(0x0049f990) = 0;
    crt_printf((const char *)0x004a32f8);
  } else crt_printf((const char *)0x004a32c0);
  if (full == 1 && X_SetMode(hwnd) && X_LoresSurface()) return 1;
  return X_Leave();
}
typedef u32(__stdcall *CreateSurface_t)(u8 *, void *, u8 *P32 *, void *);
/* 00431220: 640x480x8, a primary with a back buffer (or alone), the palette */
u8 __cdecl Video_SetModeCreatePrimary(u32 hwnd) {
  u8 caps[4], d[0x6c];
  u32 r = ((u32(__stdcall *)(u8 *, u32, u32, u32))VT(DD, 0x54))(DD, 0x280, 0x1e0, 8);   /* SetDisplayMode */
  if (!r) {
    SetWindowPos(hwnd, -1, 0, 0, 0x280, 0x1e0, 0x48);
    I32(d, 0) = 0x6c;
    I32(d, 4) = 0x21;
    I32(d, 0x68) = 0x218;
    I32(d, 0x14) = 1;
    if (!((CreateSurface_t)VT(DD, 0x18))(DD, d, &PRIMARY, 0)) {
      I32(caps, 0) = 4;
      r = ((u32(__stdcall *)(u8 *, void *, u8 *P32 *))VT(PRIMARY, 0x30))(PRIMARY, caps, &BACK);   /* GetAttachedSurface */
    } else {
      I32(d, 0) = 0x6c;
      I32(d, 4) = 1;
      I32(d, 0x68) = 0x200;
      r = ((CreateSurface_t)VT(DD, 0x18))(DD, d, &PRIMARY, 0);
    }
    if (!r) {
      r = ((u32(__stdcall *)(u8 *, u32, u8 *, u8 *P32 *, void *))VT(DD, 0x14))(DD, 0x44, LOGPAL_ENTRIES, &DDPAL, 0);   /* CreatePalette */
      if (!r) ((u32(__stdcall *)(u8 *, u8 *))VT(PRIMARY, 0x7c))(PRIMARY, DDPAL);   /* SetPalette */
      ((u32(__stdcall *)(u8 *, void *))VT(PRIMARY, 0x58))(PRIMARY, d);   /* GetSurfaceDesc */
      PITCH = d[4] & 8 ? I32(d, 0x10) : 0x280;
    }
  }
  return r == 0;
}
/* 00431360: the palette's 256 entries from the logical palette (the
   argument is not used) */
void __cdecl DDraw_SetPalette(void *unused) {
  if (DDPAL) ((u32(__stdcall *)(u8 *, u32, u32, u32, u8 *))VT(DDPAL, 0x18))(DDPAL, 0, 0, 0x100, LOGPAL_ENTRIES);
}
/* 00431390: a colour fill (1 when done, or with no surface) */
u8 __cdecl Surface_ClearBlt(u8 *s, u32 colour) {
  u8 fx[0x64];
  u32 r = 0;
  I32(fx, 0x50) = (s32)colour;
  I32(fx, 0) = 0x64;
  if (s) r = ((u32(__stdcall *)(u8 *, void *, void *, void *, u32, void *))VT(s, 0x14))(s, 0, 0, 0, 0x1000400, fx);   /* Blt */
  return r == 0;
}
/* 004313d0: the 320x240 surface (in system memory unless the card blits
   but does not flip) */
u8 __cdecl Video_CreateLoresSurface(void) {
  u8 d[0x6c];
  for (int i = 0; i < 0x6c; i += 4) I32(d, i) = 0;
  I32(d, 0) = 0x6c;
  I32(d, 4) = 7;
  if (CAN_FLIP_HW || !CAN_BLT_HW) I32(d, 0x68) = 0x800;
  I32(d, 8) = 0xf0;
  I32(d, 0xc) = 0x140;
  return ((CreateSurface_t)VT(DD, 0x18))(DD, d, &LORES, 0) == 0;
}
/* 00431990: tokens from the command line (spaces skipped), then the file's
   lines when it exists */
u8 *__thiscall ConfigReader_Open(u8 *c, const char *cmd, const char *file) {
  I32(c, 0x78) = 0; I32(c, 0x7c) = 0; I32(c, 0x6c) = 0; c[0x4f] = 0; c[0] = 0; c[0x74] = 0;
  if (!cmd) I32(c, 0x84) = 0;
  else {
    while (*cmd == ' ') cmd++;
    s32 n = 0;
    while (cmd[n]) n++;
    I32(c, 0x84) = n;
  }
  P(c, 0x12c) = (u8 *)cmd;
  I32(c, 0x88) = 0;
  if (file && File_Exists(file)) File_Open(c, file, 1, 1, 0);
  I32(c, 0x80) = 0;
  return c;
}
/* 00431a20: the next word of the command line, else the file's next line
   (0 at the end of both) */
char *__fastcall ConfigReader_NextToken(u8 *c) {
  u32 pos = (u32)I32(c, 0x88);
  if ((u32)I32(c, 0x84) > pos) {
    char *t = (char *)P(c, 0x12c) + pos;
    char *e = crt_strchr(t, ' ');
    if (!e) {
      I32(c, 0x88) = I32(c, 0x84);
      return t;
    }
    while (*e == ' ') *e++ = 0;
    I32(c, 0x88) = (s32)(e - (char *)P(c, 0x12c));
    return t;
  }
  if (!I32(c, 0x6c)) return 0;
  s32 size = I32(c, 0x64), at = I32(c, 0x80);
  if (size <= at) return 0;
  char *line = (char *)c + 0x8c, *start = line;
  I32(c, 0x60) = at;
  s32 n = File_Read(c, line, 0xa0);
  int seen = 0, done = 0;
  s32 i = 0;
  do {
    char *p = line + i;
    s32 ch = *p;
    if (ch == 0 || ch == 0x1b) {
      *p = 0;
      if (!i) start = 0;
      I32(c, 0x80) = size;
      done = 1;
    } else if (ch == '\r' || ch == '\n') {
      if (*start) seen = 1;
      i++;
      *p = 0;
    } else if (seen) done = 1;
    else {
      if (!start) start = p;
      i++;
      if (i == n) line[i] = 0;
    }
  } while (!done && i < n);
  I32(c, 0x80) += i;
  return start;
}

const Hook ddmode_hooks[] = {
  {0x00430ec0, (void *)Video_ShutdownDirectDraw, "Video_ShutdownDirectDraw"},
  {0x00430ff0, (void *)Video_SetFullscreen, "Video_SetFullscreen"},
  {0x00431220, (void *)Video_SetModeCreatePrimary, "Video_SetModeCreatePrimary"},
  {0x00431360, (void *)DDraw_SetPalette, "DDraw_SetPalette"},
  {0x00431390, (void *)Surface_ClearBlt, "Surface_ClearBlt"},
  {0x004313d0, (void *)Video_CreateLoresSurface, "Video_CreateLoresSurface"},
  {0x00431990, (void *)ConfigReader_Open, "ConfigReader_Open"},
  {0x00431a20, (void *)ConfigReader_NextToken, "ConfigReader_NextToken"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_dm_seed, g_dm_fold;
static u32 g_dm_vdd[0x60 / 4], g_dm_vsurf[0x80 / 4 + 1], g_dm_vpal[8];
static u8 g_dm_dd[8], g_dm_surf[3][8], g_dm_pal[8], g_dm_cr[0x130], g_dm_logpal[0x400];
static char g_dm_cmd[48];
static u32 dm_rand(void) { g_dm_seed = g_dm_seed * 1103515245u + 12345u; return g_dm_seed >> 8; }
static s32 dm_r(s32 lo, s32 hi) { return lo + (s32)(dm_rand() % (u32)(hi - lo + 1)); }
static u32 dm_word(void) { return ((dm_rand() << 8) ^ dm_rand()) | 0x10000000u; }
static u32 dm_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void dm_mix(u32 v) { g_dm_fold = g_dm_fold * 31 + v; }
static s32 dm_fold_n(u32 ecx, const u32 *a, int n) { u32 v = dm_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + dm_canon(a[i]); dm_mix(v); return (s32)dm_word(); }
static s32 dm_err(void) { return dm_rand() % 3 ? 0 : (s32)(dm_word() & ~0xffu) | (dm_rand() & 1 ? 0 : dm_r(1, 0xff)); }
static s32 dm_f1(u32 ecx, const u32 *a) { return dm_fold_n(ecx, a, 1); }
static s32 dm_f2(u32 ecx, const u32 *a) { return dm_fold_n(ecx, a, 2); }
static s32 dm_f3(u32 ecx, const u32 *a) { return dm_fold_n(ecx, a, 3); }
static s32 dm_f7(u32 ecx, const u32 *a) { return dm_fold_n(ecx, a, 7); }
static s32 dm_e1(u32 ecx, const u32 *a) { dm_fold_n(ecx, a, 1); return dm_err(); }
static s32 dm_e3(u32 ecx, const u32 *a) { dm_fold_n(ecx, a, 3); return dm_err(); }
static s32 dm_e4(u32 ecx, const u32 *a) { dm_fold_n(ecx, a, 4); return dm_err(); }
static s32 dm_e5(u32 ecx, const u32 *a) { dm_fold_n(ecx, a, 5); return dm_err(); }
static s32 dm_b0(u32 ecx, const u32 *a) { dm_mix(dm_canon(ecx) + 3); return (s32)(dm_word() & ~0xffu) | (dm_rand() & 1); }
static s32 dm_b1(u32 ecx, const u32 *a) { dm_fold_n(ecx, a, 1); return (s32)(dm_word() & ~0xffu) | (dm_rand() & 1); }
static s32 dm_b2(u32 ecx, const u32 *a) { dm_fold_n(ecx, a, 2); return (s32)(dm_word() & ~0xffu) | (dm_rand() & 1); }
static s32 dm_gsm(u32 ecx, const u32 *a) { dm_mix(a[0] + 17); return dm_r(0, 1300); }
static s32 dm_place(u32 ecx, const u32 *a) { dm_mix(a[0] + 5 * *(u32 *)a[1]); I32(a[1], 0x1c) = (s32)dm_word(); I32(a[1], 0x20) = (s32)dm_word(); return dm_rand() & 1; }
static s32 dm_create(u32 ecx, const u32 *a) { dm_fold_n(ecx, a, 3); s32 r = dm_err(); if (!(u8)r || dm_rand() & 1) *(u8 *P32 *)a[1] = g_dm_dd; return r; }
static s32 dm_caps(u32 ecx, const u32 *a) {
  dm_mix(dm_canon(a[1]) + *(u32 *)a[1] * 3 + *(u32 *)a[2] * 5);
  I32(a[1], 4) = (s32)(dm_word() ^ (dm_rand() & 0x200) ^ (dm_rand() & 1 ? 0x8000000 : 0));
  return dm_err();
}
static s32 dm_csurf(u32 ecx, const u32 *a) {
  const u8 *d = (const u8 *)a[1];
  dm_mix(a[0] + I32(d, 0) * 3 + I32(d, 4) * 5 + I32(d, 0x68) * 7 + a[3]);
  if (I32(d, 4) & 0x20) dm_mix((u32)I32(d, 0x14));
  if (I32(d, 4) & 6) dm_mix((u32)I32(d, 8) * 3 + (u32)I32(d, 0xc));
  dm_mix(dm_canon(a[2]) == 0x57ac0000u ? 1 : a[2]);
  s32 r = dm_err();
  if (!r || dm_rand() & 1) *(u8 *P32 *)a[2] = g_dm_surf[dm_r(0, 2)];
  return r;
}
static s32 dm_attached(u32 ecx, const u32 *a) { dm_mix(a[0] + 3 * *(u32 *)a[1] + 5 * a[2]); s32 r = dm_err(); if (!r || dm_rand() & 1) *(u8 *P32 *)a[2] = g_dm_surf[dm_r(0, 2)]; return r; }
static s32 dm_cpal(u32 ecx, const u32 *a) { dm_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[4]); s32 r = dm_err(); if (!r || dm_rand() & 1) *(u8 *P32 *)a[3] = g_dm_pal; return r; }
static s32 dm_desc(u32 ecx, const u32 *a) { dm_mix(a[0] + 3 * I32(a[1], 0)); I32(a[1], 4) = (s32)(dm_word() ^ (dm_rand() & 8)); I32(a[1], 0x10) = dm_r(0, 2000); return dm_err(); }
static s32 dm_blt(u32 ecx, const u32 *a) { dm_mix(a[0] + 3 * a[1] + 5 * a[2] + 7 * a[3] + 11 * a[4] + 13 * I32(a[5], 0) + 17 * I32(a[5], 0x50)); return dm_err(); }
static s32 dm_strchr(u32 ecx, const u32 *a) { const char *s = (const char *)a[0]; dm_mix(dm_canon(a[0]) + a[1]); for (; *s; s++) if (*s == (char)a[1]) return (s32)s; return 0; }
static s32 dm_open(u32 ecx, const u32 *a) { dm_fold_n(ecx, a, 4); I32(ecx, 0x6c) = dm_rand() & 1; I32(ecx, 0x64) = dm_r(0, 300); return 1; }
static s32 dm_read(u32 ecx, const u32 *a) {
  dm_fold_n(ecx, a, 2);
  dm_mix((u32)I32(ecx, 0x60));
  u8 *d = (u8 *)a[0];
  for (int i = 0; i < 0xa0; i++) { s32 k = dm_r(0, 15); d[i] = k == 0 ? '\r' : k == 1 ? '\n' : k == 2 && dm_rand() % 8 == 0 ? (dm_rand() & 1 ? 0 : 0x1b) : (u8)('a' + k); }
  return dm_rand() % 8 ? dm_r(1, 0xa0) : dm_r(-1, 0);
}
static const u32 g_dm_b[] = {0x004a32a4, 0x004a32a8, 0x004a32bc, 0x004a7e44, 0x0049f990};
static const u32 g_dm_w[] = {0x004a5aac, 0x004a3290, 0x004a3294, 0x004a3298, 0x004a329c, 0x004a32a0, 0x004a32ac, 0x004a32b0, 0x004a32b4,
                             0x004a32b8, 0x0049f9a8, 0x0049f9ac, 0x0049f970,
                             0x004b5438, 0x004b5454, 0x004b5430, 0x004b542c, 0x004b5444, 0x004b5464, 0x004b5450};
enum { DM_NB = sizeof g_dm_b / 4, DM_NW = sizeof g_dm_w / 4, DM_NI = 7 };
static u32 dm_state(void) {
  u32 h = 0;
  for (int i = 0; i < DM_NB; i++) h = h * 31 + B(g_dm_b[i]);
  for (int i = 0; i < DM_NW; i++) h = h * 31 + *(u32 *)g_dm_w[i];
  for (int i = 0; i < 0x130; i++) h = h * 31 + g_dm_cr[i];
  for (int i = 0; i < 48; i++) h = h * 31 + (u8)g_dm_cmd[i];
  return h;
}
static int t_ddmode(void) {
  static const TraceDef defs[] = {
    {0x00491000, 1, 0, 1, 0, 0, dm_f1}, {0x00490dc0, 2, 0, 1, 0, 0, dm_strchr}, {0x0046d31e, 3, 0, 0, 0, 0, dm_create},
    {0x00485190, 1, 0, 1, 0, 0, dm_b1}, {0x00483a00, 4, 1, 0, 0, 0, dm_open}, {0x00483c50, 2, 1, 0, 0, 0, dm_read},
    {0x00430ec0, 0, 0, 1, 0, 0, dm_b0}, {0x00431220, 1, 0, 1, 0, 0, dm_b1}, {0x00431390, 2, 0, 1, 0, 0, dm_b2},
    {0x004313d0, 0, 0, 1, 0, 0, dm_b0},
    /* imports in g_dm_w's order from GetWindowLongA */
    {0, 2, 0, 0, 0, 0, dm_f2}, {0, 3, 0, 0, 0, 0, dm_f3}, {0, 1, 0, 0, 0, 0, dm_gsm}, {0, 7, 0, 0, 0, 0, dm_f7},
    {0, 2, 0, 0, 0, 0, dm_f2}, {0, 3, 0, 0, 0, 0, dm_f3}, {0, 2, 0, 0, 0, 0, dm_place},
    /* methods: Release, RestoreDisplayMode, SetCooperativeLevel, GetCaps, SetDisplayMode, CreateSurface, CreatePalette;
       GetAttachedSurface, SetPalette, GetSurfaceDesc, Blt; SetEntries */
    {0, 1, 0, 0, 0, 0, dm_f1}, {0, 1, 0, 0, 0, 0, dm_e1}, {0, 3, 0, 0, 0, 0, dm_e3}, {0, 3, 0, 0, 0, 0, dm_caps},
    {0, 4, 0, 0, 0, 0, dm_e4}, {0, 4, 0, 0, 0, 0, dm_csurf}, {0, 5, 0, 0, 0, 0, dm_cpal},
    {0, 3, 0, 0, 0, 0, dm_attached}, {0, 2, 0, 0, 0, 0, dm_f2}, {0, 2, 0, 0, 0, 0, dm_desc}, {0, 6, 0, 0, 0, 0, dm_blt},
    {0, 5, 0, 0, 0, 0, dm_e5},
  };
  enum { ND = sizeof defs / sizeof defs[0], T0 = 10, M0 = T0 + DM_NI, NH = sizeof ddmode_hooks / sizeof ddmode_hooks[0] - 1 };
  static TraceDef wd[ND];
  void **th = (void *P32 *)g_trace_thunks;
  g_dm_vdd[0x08 / 4] = (u32)th[M0]; g_dm_vdd[0x4c / 4] = (u32)th[M0 + 1]; g_dm_vdd[0x50 / 4] = (u32)th[M0 + 2];
  g_dm_vdd[0x2c / 4] = (u32)th[M0 + 3]; g_dm_vdd[0x54 / 4] = (u32)th[M0 + 4]; g_dm_vdd[0x18 / 4] = (u32)th[M0 + 5];
  g_dm_vdd[0x14 / 4] = (u32)th[M0 + 6];
  g_dm_vsurf[0x08 / 4] = (u32)th[M0]; g_dm_vsurf[0x30 / 4] = (u32)th[M0 + 7]; g_dm_vsurf[0x7c / 4] = (u32)th[M0 + 8];
  g_dm_vsurf[0x58 / 4] = (u32)th[M0 + 9]; g_dm_vsurf[0x14 / 4] = (u32)th[M0 + 10];
  g_dm_vpal[0x08 / 4] = (u32)th[M0]; g_dm_vpal[0x18 / 4] = (u32)th[M0 + 11];
  *(u32 *P32 *)g_dm_dd = g_dm_vdd; *(u32 *P32 *)g_dm_pal = g_dm_vpal;
  for (int k = 0; k < 3; k++) *(u32 *P32 *)g_dm_surf[k] = g_dm_vsurf;
  u8 keepb[DM_NB];
  u32 keepw[DM_NW];
  for (int i = 0; i < DM_NB; i++) keepb[i] = B(g_dm_b[i]);
  for (int i = 0; i < DM_NW; i++) keepw[i] = *(u32 *)g_dm_w[i];
  int bad = 0;
  for (int it = 0; it < 4800; it++) {
    const Hook *hk = &ddmode_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_dm_seed = seed; g_dm_fold = 0;
      for (int i = 0; i < DM_NB; i++) B(g_dm_b[i]) = dm_rand() & 1 ? 0 : (u8)(dm_rand() & 1 ? 1 : dm_rand());
      for (int i = 0; i < DM_NW; i++) *(u32 *)g_dm_w[i] = dm_rand() & 1 ? (u32)dm_r(0, 9) : dm_word();
      DD = dm_rand() % 3 || x == 0x00431220 || x == 0x004313d0 ? g_dm_dd : 0;   /* (those two always have one) */
      PRIMARY = dm_rand() % 3 ? g_dm_surf[0] : 0;
      BACK = dm_rand() & 1 ? g_dm_surf[1] : 0;
      LORES = dm_rand() & 1 ? g_dm_surf[2] : 0;
      DDPAL = dm_rand() & 1 ? g_dm_pal : 0;
      LOGPAL_ENTRIES = g_dm_logpal;
      for (int k = 0; k < DM_NI; k++) *(u32 *)g_dm_w[13 + k] = (u32)th[T0 + k];
      for (int i = 0; i < 0x130; i += 4) *(u32 *)(g_dm_cr + i) = dm_word();
      for (int i = 0; i < 48; i++) g_dm_cmd[i] = dm_rand() % 3 ? ' ' : (char)('a' + dm_r(0, 25));
      g_dm_cmd[dm_r(0, 47)] = 0;
      g_dm_cmd[47] = 0;
      s32 full = dm_rand() & 1 ? dm_r(0, 2) : (s32)dm_word();
      u32 hwnd = dm_rand() & 1 ? HWND : dm_word();
      u32 colour = dm_word();
      u8 *srf = dm_rand() % 4 ? g_dm_surf[dm_r(0, 2)] : 0;
      const char *cmd = dm_rand() % 5 ? g_dm_cmd : 0;
      const char *file = dm_rand() % 4 ? (const char *)0x0049f798 : 0;
      if (x == 0x00431a20) {   /* a reader part way through */
        s32 len = 0;
        while (g_dm_cmd[len]) len++;
        I32(g_dm_cr, 0x84) = dm_rand() & 1 ? len : dm_r(0, 50);
        if (I32(g_dm_cr, 0x84) > len) I32(g_dm_cr, 0x84) = len;
        I32(g_dm_cr, 0x88) = dm_rand() & 1 ? dm_r(0, len) : dm_r(len, len + 2);
        if (dm_rand() & 1) I32(g_dm_cr, 0x84) = 0;
        P(g_dm_cr, 0x12c) = (u8 *)g_dm_cmd;
        I32(g_dm_cr, 0x6c) = dm_rand() % 3 ? 1 : 0;
        I32(g_dm_cr, 0x64) = dm_r(0, 200);
        I32(g_dm_cr, 0x80) = dm_rand() & 1 ? dm_r(0, 200) : I32(g_dm_cr, 0x64);
      }
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00430ec0: case 0x004313d0: r = ((u8(__cdecl *)(void))fn)(); break;
        case 0x00430ff0: r = ((u8(__cdecl *)(u32, s32))fn)(hwnd, full); break;
        case 0x00431220: r = ((u8(__cdecl *)(u32))fn)(hwnd); break;
        case 0x00431360: ((void(__cdecl *)(void *))fn)((void *)colour); break;
        case 0x00431390: r = ((u8(__cdecl *)(u8 *, u32))fn)(srf, colour); break;
        case 0x00431990: r = ((u32(__thiscall *)(u8 *, const char *, const char *))fn)(g_dm_cr, cmd, file); break;
        case 0x00431a20: r = ((u32(__fastcall *)(u8 *))fn)(g_dm_cr); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = dm_state(); rv[s] = x == 0x00431990 || x == 0x00431a20 ? r : r & 0xff; fo[s] = g_dm_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = DM_NW - 1; i >= 0; i--) *(u32 *)g_dm_w[i] = keepw[i];
  for (int i = 0; i < DM_NB; i++) B(g_dm_b[i]) = keepb[i];
  return bad;
}
const Test ddmode_tests[] = {{"directdraw modes", t_ddmode}, {0}};
#else
const Test ddmode_tests[] = {{0}};
#endif
