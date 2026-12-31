/* The keyboard and the mouse below the input layer: window-message
   handlers that keep the key states (0x4b2180, by mapped scan code), a
   queue of 16 key events (0x4b2028: key, modifiers, 1 pressed / 2
   released) and the mouse state (0x4a7e58: buttons, x, y in 640x480);
   the mouse events made from its changes; the pointer object's show and
   hide. Ported from the assembly. */
#include "../port.h"
#include "trace.h"

#define G(a) GLOBAL(a, s32)
#define B(a) GLOBAL(a, u8)
#define W(a) GLOBAL(a, u16)
#define VT(o, off, T) ((T)(*(void *P32 *P32 *)(o))[(off) / 4])
#define App_PumpMessages ORIG(0x00482fb0, void(__cdecl *)(s32, s32))
#define WndProc_PushHandler ORIG(0x00483090, void(__cdecl *)(void *))
#define WndProc_RemoveHandler ORIG(0x004830d0, void(__cdecl *)(void *))
#define Mouse_Detect ORIG(0x004832c0, u8(__cdecl *)(void))
#define Video_PresentRows ORIG(0x00405890, void(__cdecl *)(u32, s32, s32))
#define Joystick_Calibrate ORIG(0x00407f90, void(__thiscall *)(u8 *, s32))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define k_SetCursorPos NAT(*(s32(__stdcall *P32 *)(s32, s32))0x004b5478)
#define k_ClientToScreen NAT(*(s32(__stdcall *P32 *)(u32, s32 *))0x004b5480)
#define X_HandleKey ORIG(0x004827f0, void(__cdecl *)(u32, u32, u32))
#define X_Mouse_Init ORIG(0x00470700, void(__cdecl *)(void))
#define X_Mouse_SetPos ORIG(0x00470930, void(__cdecl *)(s32, s32))
#define X_Mouse_SetRangeX ORIG(0x00470950, void(__cdecl *)(s32, s32))
#define X_Mouse_SetRangeY ORIG(0x00470980, void(__cdecl *)(s32, s32))
#define X_MouseRangeX ORIG(0x00483330, s32(__cdecl *)(s32, s32))
#define X_MouseRangeY ORIG(0x00483340, s32(__cdecl *)(s32, s32))
#define X_SetPosImpl ORIG(0x00483350, s32(__cdecl *)(s32, s32))
#define X_ReadState ORIG(0x004833f0, u8 *(__cdecl *)(void))
#define X_Differs ORIG(0x004706c0, u8(__cdecl *)(u32, u32, u32, u32))
#define X_PtrBegin ORIG(0x00470660, void(__thiscall *)(u8 *, u8 *))
#define X_PtrEnd ORIG(0x00470680, void(__thiscall *)(u8 *, u8 *))
#define X_Nop4709b0 ORIG(0x004709b0, void(__cdecl *)(void))
#define X_Nop4709c0 ORIG(0x004709c0, void(__cdecl *)(void))
#define KEYMAP ((u8 *)0x004b20e8)
#define KEYSTATE ((u8 *)0x004b2180)
#define CB_KEYS ((void *)0x00482980)
#define CB_MOUSE ((void *)0x00483410)

/* ---- keyboard */
/* 004827a0 */
void __cdecl Keyboard_Init(void) {
  if (!B(0x004a7e20)) WndProc_PushHandler(CB_KEYS);
  B(0x004a7e20) = 1;
  G(0x004a7e24) = 0;
  G(0x004a7e28) = 0;
  for (int i = 0; i < 0x88; i++) KEYMAP[i] = (u8)i;
  for (int i = 0; i < 0x88; i++) KEYSTATE[i] = 0;
}

/* 004827f0: a key's change: its state, and an event queued (the shift
   the extended keys fake and a held key's repeats dropped; the right Alt
   and Ctrl given codes of their own) */
void __cdecl Keyboard_HandleKey(u32 scan_, u32 ext_, u32 down_) {
  u8 k = (u8)scan_ & 0x7f, ext = (u8)ext_, down = (u8)down_;
  if (k == 0x2a && ext) return;
  if (KEYSTATE[k] == 1 && down) return;
  u8 st = 1;
  if (ext) { if (k == 0x38) k = 0x54; else if (k == 0x1d) k = 0x55; }
  G(0x004b2178) = 1;
  u8 m = KEYMAP[k];
  if (!down) { G(0x004b2178) = 2; st = 0; }
  G(0x004b2174) = 0;
  G(0x004b2170) = m;
  KEYSTATE[m] = st;
  if (KEYSTATE[0x38]) G(0x004b2174) = 2;
  if (KEYSTATE[0x54]) G(0x004b2174) |= 1;
  if (KEYSTATE[0x1d]) G(0x004b2174) |= 8;
  if (KEYSTATE[0x55]) G(0x004b2174) |= 4;
  if (KEYSTATE[0x2a]) G(0x004b2174) |= 0x10;
  if (KEYSTATE[0x36]) G(0x004b2174) |= 0x10;
  u32 n = (u32)G(0x004a7e24);
  if (n >= 0x10) return;
  u32 *e = (u32 *)0x004b2028 + 3 * n;
  e[0] = (u32)G(0x004b2170);
  G(0x004a7e24) = (s32)(n + 1);
  e[1] = (u32)G(0x004b2174);
  e[2] = (u32)G(0x004b2178);
}

/* 00482920: the messages pumped, the queue handed over */
void __cdecl Keyboard_Poll(void) {
  App_PumpMessages(0, 0);
  u32 *d = (u32 *)0x004b2208;
  const u32 *s = (const u32 *)0x004b2028;
  for (int i = 0; i < 0x30; i++) d[i] = s[i];
  G(0x004a7e28) = G(0x004a7e24);
  G(0x004a7e24) = 0;
}

/* 00482960 */
void __cdecl Keyboard_SetKeyMap(const u8 *map) {
  for (int i = 0; i < 0x88; i++) if (map[i] < 0x88) KEYMAP[i] = map[i];
}

/* the scan code, extended flag and pressed flag from a key message's
   lParam, as the original pushes them */
static void key_msg(u32 lp) { X_HandleKey((lp >> 16) & 0xff7f, (lp >> 24) & 1, (lp >> 31) ^ 1); }
/* 00482980: the keyboard's window-message handler; 1 when the message
   is taken (the system keys) */
u8 __cdecl Keyboard_WndProc(u32 hwnd, u32 msg, u32 wp, u32 lp) {
  (void)hwnd;
  switch (msg) {
    case 0x100: case 0x101: key_msg(lp); return 0;
    case 0x008: case 0x116: for (int i = 0; i < 0x88; i++) KEYSTATE[i] = 0; return 0;   /* focus lost, a menu */
    case 0x102: if (!(lp >> 31)) B(0x004a7e2c) = (u8)wp; return 0;
    case 0x104: case 0x105: {   /* (with Alt held, whatever the state says) */
      u8 alt = KEYSTATE[0x38];
      KEYSTATE[0x38] = 1;
      key_msg(lp);
      KEYSTATE[0x38] = alt;
      return 1;
    }
    default: return 0;
  }
}

/* ---- mouse */
/* 00483300 */
void __cdecl Mouse_Shutdown(void) {
  if (!G(0x004a7e54)) return;
  WndProc_RemoveHandler(CB_MOUSE);
  G(0x004a7e54) = 0;
}
/* 00483330, 00483340: the range set on the system's pointer (nothing) */
s32 __cdecl Mouse_SysRangeX(s32 lo, s32 hi) { (void)lo; (void)hi; return G(0x004a7e54); }
s32 __cdecl Mouse_SysRangeY(s32 lo, s32 hi) { (void)lo; (void)hi; return G(0x004a7e54); }

/* 00483350: the system's cursor put there (scaled to the window when it
   is not 640x480) */
s32 __cdecl Mouse_SetPosImpl(s32 x, s32 y) {
  if (G(0x004a7e54)) {
    if (B(0x0049f984)) {
      s32 pt[2] = {x * G(0x0049f9a8) / 0x280, y * G(0x0049f9ac) / 0x1e0};
      if (k_ClientToScreen((u32)G(0x004a5aac), pt)) k_SetCursorPos(pt[0], pt[1]);
    } else k_SetCursorPos(x, y);
    W(0x004a7e5a) = (u16)x;
    W(0x004a7e5c) = (u16)y;
  }
  return G(0x004a7e54);
}

/* 004833f0 */
u8 *__cdecl Mouse_ReadState(void) { App_PumpMessages(0, 0); return (u8 *)0x004a7e58; }

/* 00483410: the mouse's window-message handler (moves and button
   changes: the buttons, the position in 640x480) */
u8 __cdecl Mouse_WndProc(u32 hwnd, u32 msg, u32 wp, u32 lp) {
  (void)hwnd;
  u32 k = msg - 0x200;
  if (k > 5 || k == 3) return 0;
  W(0x004a7e58) = 0;
  if (wp & 1) W(0x004a7e58) = 1;
  if (wp & 2) B(0x004a7e58) |= 2;
  if (wp & 0x10) B(0x004a7e58) |= 4;
  if (B(0x0049f984)) {
    W(0x004a7e5a) = (u16)((s32)((lp & 0xffff) * 640) / G(0x0049f9a8));
    W(0x004a7e5c) = (u16)((s32)(((lp >> 16) & 0xffff) * 480) / G(0x0049f9ac));
  } else {
    W(0x004a7e5a) = (u16)lp;
    W(0x004a7e5c) = (u16)(lp >> 16);
  }
  return 0;
}

/* 004706c0: two states (buttons, x, y words, passed by value) differ */
u8 __cdecl MouseState_Differs(u32 a0, u32 a1, u32 b0, u32 b1) {
  return (u16)(a0 >> 16) != (u16)(b0 >> 16) || (u16)a1 != (u16)b1 || (u16)a0 != (u16)b0;
}

/* 00470700 */
void __cdecl Mouse_Init(void) {
  G(0x004a5af4) = (s32)op_new(1);
  if (!G(0x004a5af4)) G(0x004a5af4) = 0;
  B(0x004b19d0) = Mouse_Detect();
  X_Mouse_SetPos(0, 0);
  W(0x004b19d4) = 0;
  W(0x004b19c4) = 0;
}
/* 004706f0 */
u8 *__fastcall Mouse_ctor(u8 *m) { X_Mouse_Init(); return m; }

/* 00470750: the next mouse event (0x4b19a8: type 1 pressed / 2 released
   / 3 moved, button 1 left / 2 right / 3 both, x, y, .., 0) */
#define EV ((s32 *)0x004b19a8)
s32 *__cdecl Mouse_GetEvent(s32 *out) {
  if (!B(0x004b19d0)) goto none;
  u8 L[8];
  {
    const u8 *p = X_ReadState();
    for (int k = 0; k < 6; k++) L[k] = p[k];
    L[6] = 0; L[7] = 0;
  }
  if (!X_Differs(*(u32 *)L, *(u32 *)(L + 4), (u32)G(0x004b19c8), W(0x004b19cc))) goto none;
  u16 bt = *(u16 *)L, x = *(u16 *)(L + 2), y = *(u16 *)(L + 4);
  if (W(0x004b19ca) != x || W(0x004b19cc) != y) { EV[0] = 3; EV[1] = 0; EV[2] = x; EV[3] = y; }
  if (W(0x004b19c8) != bt) {
    u16 ch = W(0x004b19c8) ^ bt;
    u8 ld = 0, lu = 0, rd = 0, ru = 0;
    if (ch & 1) { if (bt & 1) ld = 1; else lu = 1; }
    if (ch & 2) { if (bt & 2) rd = 1; else ru = 1; }
    if ((ld || lu) && (rd || ru)) { EV[1] = 3; EV[0] = 1; if (!ld) EV[0] = 2; }
    if (lu + ld) { EV[1] = 1; EV[0] = 1; if (!ld) EV[0] = 2; }
    if (ru + rd) { EV[1] = 2; EV[0] = 1; if (!rd) EV[0] = 2; }
  }
  G(0x004b19c8) = (s32)*(u32 *)L;
  W(0x004b19cc) = y;
  goto copy;
none:
  EV[0] = 0; EV[1] = 0;
copy:
  EV[5] = 0;
  for (int k = 0; k < 6; k++) out[k] = EV[k];
  return out;
}

/* 00470930 */
void __cdecl Mouse_SetPos(s32 x, s32 y) { X_SetPosImpl(x, y); }
/* 00470950 */
void __cdecl Mouse_SetRangeX(s32 lo, s32 hi) {
  if (!B(0x004b19d0)) return;
  X_MouseRangeX(lo, hi);
  G(0x004a5ae4) = hi; G(0x004a5aec) = lo;
}
/* 00470980 */
void __cdecl Mouse_SetRangeY(s32 lo, s32 hi) {
  if (!B(0x004b19d0)) return;
  X_MouseRangeY(lo, hi);
  G(0x004a5ae8) = hi; G(0x004a5af0) = lo;
}
/* 004709d0 */
u8 __cdecl Mouse_IsPresent(void) { return B(0x004b19d0); }
/* 004709e0 */
void __cdecl Mouse_SetBounds(s32 x0, s32 y0, s32 x1, s32 y1) {
  X_Mouse_SetRangeX(x0, x1);
  X_Mouse_SetRangeY(y0, y1);
  G(0x004a5ae4) = x1; G(0x004a5aec) = x0; G(0x004a5ae8) = y1; G(0x004a5af0) = y0;
}

/* ---- the pointer object: +4 x, +6 y (words), +8 shown, +0xc drawing
   allowed; vt +4 draw over, +8 draw at, +0xc restore, +0x10 erase */
/* 004705d0 */
u8 *__fastcall PointerBase_ctor(u8 *p) {
  *(u32 *)p = 0x0049d5b8;
  *(u16 *)(p + 4) = 0; p[8] = 0; *(u16 *)(p + 6) = 0;
  *(u32 *)(p + 0x10) = 0;
  *(u32 *)(p + 0xc) = 1;
  return p;
}
/* 004705f0 */
void __fastcall PointerBase_Show(u8 *p) {
  u32 en = *(u32 *)(p + 0xc);
  *(u32 *)(p + 0xc) = 0;
  if (p[8]) VT(p, 0x10, void(__fastcall *)(u8 *))(p);
  VT(p, 8, void(__thiscall *)(u8 *, u32, u32))(p, *(u16 *)(p + 4), *(u16 *)(p + 6));
  p[8] = 1;
  *(u32 *)(p + 0xc) = en;
}
/* 00470630 */
void __fastcall PointerBase_Hide(u8 *p) {
  u32 en = *(u32 *)(p + 0xc);
  *(u32 *)(p + 0xc) = 0;
  if (p[8]) VT(p, 0x10, void(__fastcall *)(u8 *))(p);
  p[8] = 0;
  *(u32 *)(p + 0xc) = en;
}
/* 00470660: drawn over the frame before it is shown */
void __thiscall PointerBase_BeginPresent(u8 *p, u8 *clip) {
  *(u32 *)(p + 0xc) = 0;
  VT(p, 4, void(__thiscall *)(u8 *, u8 *))(p, clip);
}
/* 00470680: and the frame restored after */
void __thiscall PointerBase_EndPresent(u8 *p, u8 *clip) {
  VT(p, 0xc, void(__thiscall *)(u8 *, u8 *))(p, clip);
  *(u32 *)(p + 0xc) = 1;
}
/* 00482740: the clip's rows shown, with the pointer over them */
void __cdecl Video_PresentWithPointer(void) {
  if (GLOBAL(0x004b19a4, u8 *P32)) X_PtrBegin(GLOBAL(0x004b19a4, u8 *P32), GLOBAL(0x0049f97c, u8 *P32));
  else X_Nop4709c0();
  u8 *c = GLOBAL(0x0049f97c, u8 *P32);
  s32 y0 = *(s32 *)(c + 8);
  Video_PresentRows(*GLOBAL(0x0049f980, u32 *P32), y0, *(s32 *)(c + 0x10) - y0 + 1);
  if (GLOBAL(0x004b19a4, u8 *P32)) X_PtrEnd(GLOBAL(0x004b19a4, u8 *P32), GLOBAL(0x0049f97c, u8 *P32));
  else X_Nop4709b0();
}

/* 004082c0 */
void __cdecl Joystick_CalibrateStick(void) { Joystick_Calibrate((u8 *)0x004a957c, 1); }

const Hook kbmouse_hooks[] = {
  {0x004827a0, (void *)Keyboard_Init, "Keyboard_Init"},
  {0x004827f0, (void *)Keyboard_HandleKey, "Keyboard_HandleKey"},
  {0x00482920, (void *)Keyboard_Poll, "Keyboard_Poll"},
  {0x00482960, (void *)Keyboard_SetKeyMap, "Keyboard_SetKeyMap"},
  {0x00482980, (void *)Keyboard_WndProc, "Keyboard_WndProc"},
  {0x00483300, (void *)Mouse_Shutdown, "Mouse_Shutdown"},
  {0x00483330, (void *)Mouse_SysRangeX, "FUN_00483330"},
  {0x00483340, (void *)Mouse_SysRangeY, "FUN_00483340"},
  {0x00483350, (void *)Mouse_SetPosImpl, "Mouse_SetPosImpl"},
  {0x004833f0, (void *)Mouse_ReadState, "Mouse_ReadState"},
  {0x00483410, (void *)Mouse_WndProc, "Mouse_WndProc"},
  {0x004706c0, (void *)MouseState_Differs, "MouseState_Differs"},
  {0x00470700, (void *)Mouse_Init, "Mouse_Init"},
  {0x004706f0, (void *)Mouse_ctor, "Mouse_ctor"},
  {0x00470750, (void *)Mouse_GetEvent, "Mouse_GetEvent"},
  {0x00470930, (void *)Mouse_SetPos, "Mouse_SetPos"},
  {0x00470950, (void *)Mouse_SetRangeX, "Mouse_SetRangeX"},
  {0x00470980, (void *)Mouse_SetRangeY, "Mouse_SetRangeY"},
  {0x004709d0, (void *)Mouse_IsPresent, "Mouse_IsPresent"},
  {0x004709e0, (void *)Mouse_SetBounds, "Mouse_SetBounds"},
  {0x004705d0, (void *)PointerBase_ctor, "PointerBase_ctor"},
  {0x004705f0, (void *)PointerBase_Show, "PointerBase_Show"},
  {0x00470630, (void *)PointerBase_Hide, "PointerBase_Hide"},
  {0x00470660, (void *)PointerBase_BeginPresent, "PointerBase_BeginPresent"},
  {0x00470680, (void *)PointerBase_EndPresent, "PointerBase_EndPresent"},
  {0x00482740, (void *)Video_PresentWithPointer, "FUN_00482740"},
  {0x004082c0, (void *)Joystick_CalibrateStick, "Joystick_CalibrateStick"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: the globals randomised and saved by range, the Win32 and
   device calls stubbed, a pointer object with a vtable of thunks */
static const u32 g_km_rng[][2] = {{0x4b2028, 0x4b22c8}, {0x4a7e20, 0x4a7e60}, {0x4b19a4, 0x4b19d8}, {0x4a5aac, 0x4a5af8}, {0x49f97c, 0x49f9b0}};
enum { KM_NR = sizeof g_km_rng / sizeof g_km_rng[0], KM_BYTES = 0x2a0 + 0x40 + 0x34 + 0x4c + 0x34 };
static u32 g_km_seed, g_km_n;
static u8 g_km_st[8], g_km_ptr[0x20], g_km_vt[0x20], g_km_clip[0x20], g_km_surf[8], g_km_map[0x88], g_km_heap[8];
static u32 kmh(u32 k) { u32 h = g_km_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; return h ^ (h >> 16); }
static s32 kms(s32 lo, s32 hi) { return lo + (s32)(kmh(g_km_n++) % (u32)(hi - lo + 1)); }
static s32 kmr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void km_copy(u8 *buf, int out) {
  u32 o = 0;
  for (int r = 0; r < KM_NR; r++)
    for (u32 a = g_km_rng[r][0]; a < g_km_rng[r][1]; a++, o++) { if (out) buf[o] = *(u8 *)a; else *(u8 *)a = buf[o]; }
}
static s32 km_byte(u32 ecx, const u32 *a) { return 0x7700 | (u32)kms(0, 1); }
static s32 km_new(u32 ecx, const u32 *a) { return kms(0, 3) ? (s32)g_km_heap : 0; }
static s32 km_c2s(u32 ecx, const u32 *a) { s32 *pt = (s32 *)a[1]; pt[0] += kms(0, 100); pt[1] += kms(0, 100); return kms(0, 3) != 0; }
static s32 km_state(u32 ecx, const u32 *a) {
  for (int k = 0; k < 8; k++) g_km_st[k] = (u8)kms(0, 255);
  if (kms(0, 1)) { *(u16 *)g_km_st = (u16)kms(0, 3); }
  if (!kms(0, 2)) { *(u32 *)g_km_st = (u32)G(0x004b19c8); *(u16 *)(g_km_st + 4) = W(0x004b19cc); if (kms(0, 1)) g_km_st[kms(0, 5)] ^= (u8)(1 << kms(0, 7)); }
  return (s32)g_km_st;
}
static s32 km_differs(u32 ecx, const u32 *a) {
  return (u16)(a[0] >> 16) != (u16)(a[2] >> 16) || (u16)a[1] != (u16)a[3] || (u16)a[0] != (u16)a[2];
}
static int t_kbmouse(void) {
  static const TraceDef defs[] = {
    {0x00482fb0, 2, 0, 1}, {0x00483090, 1, 0, 1}, {0x004830d0, 1, 0, 1}, {0x004832c0, 0, 0, 1, 0, 0, km_byte}, {0x00405890, 3, 0, 1},
    {0x00407f90, 1, 1, 0}, {0x00491080, 1, 0, 1, 0, 0, km_new},
    {0x004827f0, 3, 0, 1}, {0x00470700, 0, 0, 1}, {0x00470930, 2, 0, 1}, {0x00470950, 2, 0, 1}, {0x00470980, 2, 0, 1},
    {0x00483330, 2, 0, 1, 0x55}, {0x00483340, 2, 0, 1, 0x66}, {0x00483350, 2, 0, 1, 0x77}, {0x004833f0, 0, 0, 1, 0, 0, km_state},
    {0x004706c0, 0, 0, 1, 0, 0, km_differs}, {0x00470660, 1, 1, 0}, {0x00470680, 1, 1, 0}, {0x004709b0, 0, 0, 1}, {0x004709c0, 0, 0, 1},
    {0, 2, 0, 0, 1}, {0, 2, 0, 0, 0, 0, km_c2s}, {0, 1, 1, 0}, {0, 2, 1, 0}, {0, 1, 1, 0}, {0, 0, 1, 0},
  };
  enum { ND = sizeof defs / sizeof defs[0], T_SCP = ND - 6, T_C2S = ND - 5, T_V4 = ND - 4 };
  static TraceDef wd[ND];
  static u8 save[KM_BYTES], in[KM_BYTES], out[2][KM_BYTES];
  u32 iscp = *(u32 *)0x004b5478, ic2s = *(u32 *)0x004b5480;
  km_copy(save, 1);
  enum { NH = sizeof kbmouse_hooks / sizeof kbmouse_hooks[0] - 1 };
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    const Hook *hk = &kbmouse_hooks[it % NH];
    u32 x = hk->addr;
    for (int r = 0; r < KM_NR; r++) for (u32 a = g_km_rng[r][0]; a < g_km_rng[r][1]; a += 4) *(u32 *)a = rng_next();
    for (int i = 0; i < 0x88; i++) ((u8 *)0x004b2180)[i] = (u8)(kmr(0, 3) ? kmr(0, 1) : kmr(0, 255));
    for (int i = 0; i < 0x88; i++) ((u8 *)0x004b20e8)[i] = (u8)(kmr(0, 3) ? i : kmr(0, 0x87));
    G(0x004a7e24) = kmr(0, 3) ? kmr(0, 0x10) : (s32)rng_next();
    G(0x004a7e54) = kmr(0, 3) ? kmr(0, 1) : (s32)rng_next(); B(0x0049f984) = (u8)kmr(0, 1); B(0x004b19d0) = (u8)kmr(0, 1); B(0x004a7e20) = (u8)kmr(0, 1);
    G(0x0049f9a8) = kmr(1, 2000); G(0x0049f9ac) = kmr(1, 2000);
    G(0x004b19a4) = kmr(0, 1) ? (s32)g_km_ptr : 0; G(0x0049f97c) = (s32)g_km_clip; G(0x0049f980) = (s32)g_km_surf;
    *(u32 *)g_km_surf = rng_next(); *(s32 *)(g_km_clip + 8) = kmr(0, 479); *(s32 *)(g_km_clip + 0x10) = kmr(0, 479);
    if (kmr(0, 1)) { G(0x004b19c8) = kmr(0, 3) | (kmr(0, 639) << 16); W(0x004b19cc) = (u16)kmr(0, 479); }
    for (int i = 0; i < 0x88; i++) g_km_map[i] = (u8)(kmr(0, 3) ? kmr(0, 0x87) : kmr(0x88, 255));
    for (int k = 0; k < 0x20; k++) g_km_ptr[k] = (u8)rng_next();
    g_km_ptr[8] = (u8)(kmr(0, 1) ? kmr(0, 1) : kmr(0, 255));
    static const u32 msgs[] = {8, 0x100, 0x101, 0x102, 0x103, 0x104, 0x105, 0x116, 0x200, 0x201, 0x202, 0x203, 0x204, 0x205, 0x206, 0x1ff, 0x117, 0xff};
    u32 msg = kmr(0, 7) ? msgs[kmr(0, 17)] : rng_next(), wp = rng_next(), lp = rng_next();
    if (kmr(0, 1)) lp = (lp & 0x81ff0000u) | (u32)kmr(0, 1) << 24 | (u32)(kmr(0, 1) ? 0x2a : kmr(0, 1) ? 0x38 : 0x1d) << 16 | (lp & 0xffff);
    u32 a0 = rng_next(), a1 = rng_next(), a2 = rng_next(), a3 = rng_next();
    if (x == 0x004827f0) { a0 = (a0 & ~0xffu) | (u32)(kmr(0, 1) ? (kmr(0, 1) ? 0x2a : kmr(0, 1) ? 0x38 : 0x1d) | (kmr(0, 1) << 7) : kmr(0, 255)); a1 = kmr(0, 1) ? (u32)kmr(0, 1) : a1; a2 = kmr(0, 1) ? (u32)kmr(0, 1) : a2; }
    if (x == 0x004706c0) { if (kmr(0, 1)) a2 = a0 ^ (kmr(0, 1) ? 0 : 1u << kmr(0, 31)); if (kmr(0, 1)) a3 = a1 ^ (kmr(0, 1) ? 0xffff0000u : 1u << kmr(0, 15)); }
    u32 seed = rng_next();
    km_copy(in, 1);
    u8 pin[0x20]; for (int k = 0; k < 0x20; k++) pin[k] = g_km_ptr[k];
    u32 h[2], ret[2] = {0, 0}, ev[2][6], pout[2][4];
    for (int s = 0; s < 2; s++) {
      km_copy(in, 0);
      for (int k = 0; k < 0x20; k++) g_km_ptr[k] = pin[k];
      g_km_seed = seed; g_km_n = 0;
      s32 evb[6] = {0, 0, 0, 0, 0, 0};
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(wd, ND);
      *(void *P32 *)0x004b5478 = g_trace_thunks[T_SCP]; *(void *P32 *)0x004b5480 = g_trace_thunks[T_C2S];
      *(void *P32 *)g_km_ptr = g_km_vt;
      for (int k = 0; k < 4; k++) *(void *P32 *)(g_km_vt + 4 + 4 * k) = g_trace_thunks[T_V4 + k];
      switch (x) {
        case 0x004827f0: case 0x00470950: case 0x00470980: case 0x00470930: ((void(__cdecl *)(u32, u32, u32))fn)(a0, a1, a2); break;
        case 0x00482960: ((void(__cdecl *)(const u8 *))fn)(g_km_map); break;
        case 0x00482980: case 0x00483410: ret[s] = ((u8(__cdecl *)(u32, u32, u32, u32))fn)(a0, msg, wp, lp) & 0xff; break;
        case 0x00483330: case 0x00483340: case 0x00483350: ret[s] = (u32)((s32(__cdecl *)(s32, s32))fn)((s32)(a0 % 1000), (s32)(a1 % 1000)); break;
        case 0x004833f0: ret[s] = (u32)((u8 *(__cdecl *)(void))fn)(); break;
        case 0x004706c0: ret[s] = ((u8(__cdecl *)(u32, u32, u32, u32))fn)(a0, a1, a2, a3) & 0xff; break;
        case 0x004706f0: case 0x004705d0: ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(g_km_ptr) - (u32)g_km_ptr; break;
        case 0x004705f0: case 0x00470630: ((void(__fastcall *)(u8 *))fn)(g_km_ptr); break;
        case 0x00470660: case 0x00470680: ((void(__thiscall *)(u8 *, u8 *))fn)(g_km_ptr, g_km_clip); break;
        case 0x00470750: ret[s] = (u32)((s32 *(__cdecl *)(s32 *))fn)(evb) - (u32)evb; break;
        case 0x004709d0: ret[s] = ((u8(__cdecl *)(void))fn)() & 0xff; break;
        case 0x004709e0: ((void(__cdecl *)(u32, u32, u32, u32))fn)(a0, a1, a2, a3); break;
        default: ((void(__cdecl *)(void))fn)(); break;
      }
      *(u32 *)0x004b5478 = iscp; *(u32 *)0x004b5480 = ic2s;
      trace_end();
      h[s] = trace_hash();
      km_copy(out[s], 1);
      for (int k = 0; k < 6; k++) ev[s][k] = (u32)evb[k];
      for (int k = 0; k < 4; k++) pout[s][k] = ((u32 *)g_km_ptr)[1 + k];
    }
    int md = 0;
    for (u32 i = 0; i < KM_BYTES; i++) if (out[0][i] != out[1][i]) { md = (int)i + 1; break; }
    for (int k = 0; k < 6; k++) md |= ev[0][k] != ev[1][k] ? 0x10000 : 0;
    for (int k = 0; k < 4; k++) md |= pout[0][k] != pout[1][k] ? 0x20000 : 0;
    int dd = h[0] != h[1] || ret[0] != ret[1] || md;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], md);
    bad += dd;
  }
  km_copy(save, 0);
  return bad;
}
const Test kbmouse_tests[] = {{"keyboard mouse", t_kbmouse}, {0}};
#else
const Test kbmouse_tests[] = {{0}};
#endif
