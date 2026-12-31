/* The input layer's polling: the keyboard queue's first non-modifier key
   press, the joystick (winmm: buttons, the throttle as Z, the hat, the
   rudder as R) and its axes scaled with a dead zone, the calibration
   ranges, the pointer driven by the joystick, and a queued event put in
   the dispatcher's form. Ported from the assembly. */
#include "../port.h"
#include "trace.h"

#define G(a) GLOBAL(a, s32)
#define B(a) GLOBAL(a, u8)
#define Keyboard_Poll ORIG(0x00482920, void(__cdecl *)(void))
#define Keyboard_Init ORIG(0x004827a0, void(__cdecl *)(void))
#define Mouse_ReadState ORIG(0x004833f0, u8 *(__cdecl *)(void))
#define Mouse_IsPresent ORIG(0x004709d0, u8(__cdecl *)(void))
#define Mouse_SetPos ORIG(0x00470930, void(__cdecl *)(s32, s32))
#define Mouse_SetRangeX ORIG(0x00483330, void(__cdecl *)(s32, s32))
#define Mouse_SetRangeY ORIG(0x00483340, void(__cdecl *)(s32, s32))
#define printf_ ORIG(0x00491000, s32(__cdecl *)(const char *, ...))
#define Gameflow_Step40f780 ORIG(0x0040f780, void(__stdcall *)(THIS_(void *) s32, s32))
#define k_joyGetDevCaps NAT(*(u32(__stdcall *P32 *)(u32, void *, u32))0x004b54a4)
#define k_joyGetPosEx NAT(*(u32(__stdcall *P32 *)(u32, u32 *))0x004b54a8)
#define X_PollKeyboard ORIG(0x004082d0, void(__cdecl *)(void))
#define X_JoyPollThunk ORIG(0x004083b0, void(__cdecl *)(void))
#define X_PollMouse ORIG(0x004083c0, void(__cdecl *)(void))
#define X_PollDevices ORIG(0x004083f0, void(__cdecl *)(void))
#define X_Joystick_Poll ORIG(0x00482a90, void(__cdecl *)(void))
#define X_Joystick_UpdateAxes ORIG(0x00482df0, void(__cdecl *)(s32))
#define KEYEV ((u32 *)0x004a9b80)   /* scan, modifiers, type (1 pressed) */
#define QUEUE ((const u32 *)0x004b2208)

static int is_modifier(u32 k) { return k == 0x54 || k == 0x38 || k == 0x55 || k == 0x1d || k == 0x36 || k == 0x2a; }
/* 004082d0: the queue's first key press that is not a modifier, or 0 */
void __cdecl Input_PollKeyboard(void) {
  u32 i = 0, have = 0;
  Keyboard_Poll();
  u32 n = (u32)G(0x004a7e28);
  if (n) { KEYEV[0] = QUEUE[0]; KEYEV[1] = QUEUE[1]; KEYEV[2] = QUEUE[2]; have = 1; }
  while (have && (KEYEV[2] != 1 || is_modifier(KEYEV[0]))) {   /* (releases and modifiers skipped) */
    i++;
    have = 0;
    if (i < n) { const u32 *e = QUEUE + 3 * i; KEYEV[0] = e[0]; KEYEV[1] = e[1]; KEYEV[2] = e[2]; have = 1; }
  }
  if (KEYEV[2] != 1 || !have) KEYEV[0] = 0;
}

/* 004083c0 */
void __cdecl Input_PollMouse(void) {
  const u8 *p = Mouse_ReadState();
  u8 *d = (u8 *)0x004a9b90;
  for (int k = 0; k < 6; k++) d[k] = p[k];
}

/* 004083f0 */
void __cdecl Input_PollDevices(void) {
  X_PollKeyboard();
  u8 j = B(0x004a7e30);
  if (j & 1 && j & 2) { X_JoyPollThunk(); X_Joystick_UpdateAxes(0); }
  else { G(0x004b2330) = 0; G(0x004b24d0) = 0; }
  if (B(0x004a7e54)) X_PollMouse();
}

/* 00408430 */
void __cdecl Input_Init(void) {
  if (B(0x0049fe60)) return;
  Keyboard_Init();
  X_JoyPollThunk();
  if (B(0x004a7e54)) {
    Mouse_SetRangeX(0, 0x280);
    Mouse_SetRangeY(0, 0x1e0);
    Mouse_SetPos(0x140, 0xf0);
    G(0x004a9b78) = 0x140;
    G(0x004a9b98) = 0xf0;
    B(0x0049fe60) = 1;
    return;
  }
  printf_((const char *)0x0049fe64);
  B(0x0049fe60) = 1;
}

/* 0040f740: a pending gameflow step run, the devices polled; 0 when a
   quit was asked for (and the request taken) */
u8 __cdecl Input_PollFrame(void) {
  if (!B(0x004a09e0) && G(0x004a09dc) != G(0x004a09d8)) Gameflow_Step40f780(THISARG_(0) G(0x004a09dc), 1);
  X_PollDevices();
  if (B(0x004b17c0)) { B(0x004b17c0) = 0; return 0; }
  return 1;
}

/* 00481b30: a queued event (type, button or key, x, y, modifiers byte,
   flags) as the dispatcher's current event */
void __stdcall Input_TranslateQueued(THIS_(void *this_unused) const s32 *e) {
  switch (e[0]) {
    case 1:
      G(0x004b1ef4) = 1;
      switch (e[1]) {
        case 1: G(0x004b1ee8) = 2; break;
        case 2: G(0x004b1ee8) = 4; break;
        case 3: G(0x004b1ee8) = 0x10; break;
      }
      goto common;
    case 2: G(0x004b1ee8) = 0x40; break;
    case 3: G(0x004b1ee8) = 0x20; break;
    default: G(0x004b1ee8) = 1; break;
  }
  G(0x004b1ef4) = e[1];
common:
  G(0x004b1eec) = e[2];
  G(0x004b1ef0) = e[3];
  G(0x004b1ef4) += e[5] << 16;
  G(0x004b1ef8) = 0; G(0x004b1efc) = 0; G(0x004b1f00) = 0;
  G(0x004b1f04) = ((const u8 *)e)[0x10];
}

/* 00481c00: the pointer moved by the joystick's scaled axes (the last
   frame's) and its buttons made into press and release events; 0 when
   nothing came from the joystick */
#define PX G(0x004b1eec)
#define PY G(0x004b1ef0)
u8 __stdcall Input_PollPointer(THIS_(void *this_unused) s32 unused) {
  (void)unused;
  s32 dx = G(0x004b24d0), dy = G(0x004b2330);
  u32 b1 = B(0x004b2334) & 1, b2 = (B(0x004b2334) & 2) >> 1;
  if (Mouse_IsPresent()) {
    const u8 *p = Mouse_ReadState();
    PX = *(const u16 *)(p + 2);
    PY = *(const u16 *)(p + 4);
    G(0x004a7b74) = PX; G(0x004a7b78) = PY;
  } else { PX = G(0x004a7b74); PY = G(0x004a7b78); }
  u8 j = B(0x004a7e30);
  if (!(j & 1) || !(j & 2)) goto none;
  X_Joystick_Poll();
  X_Joystick_UpdateAxes(0);
  if (!dx && !dy && !b1 && !b2 && !B(0x004a7b6c) && !B(0x004a7b70)) goto none;
  if (dx || dy) {
    PX += dx;
    s32 y = PY + dy;
    PY = y;
    G(0x004b1ee8) = 0x20;
    u32 cx = ((u32)y & 0xffff0000u) | (u16)(s16)(s8)B(0x004b2334);   /* (ecx's upper half as the original leaves it) */
    G(0x004b1ef4) = (s16)cx;
    if (G(0x004a5aec) > PX) PX = G(0x004a5aec);
    if (G(0x004a5ae4) < PX) PX = G(0x004a5ae4);
    if (G(0x004a5af0) > PY) PY = G(0x004a5af0);
    if (G(0x004a5ae8) < PY) PY = G(0x004a5ae8);
    u8 *o = GLOBAL(0x004b19a4, u8 *P32);
    ((void(__thiscall *)(u8 *, s32, u32, s32, s32))(*(void *P32 *P32 *)o)[0x14 / 4])(o, 0, cx, PX, PY);
    Mouse_SetPos(PX, PY);
    G(0x004a7b74) = PX; G(0x004a7b78) = PY;
  }
  if (!b1 && !b2 && !B(0x004a7b6c) && !B(0x004a7b70)) return 1;
  if (!b1 && B(0x004a7b6c)) { G(0x004b1ee8) = 0x40; G(0x004b1ef4) = 1; }
  if (!b2 && B(0x004a7b70)) { G(0x004b1ee8) = 0x40; G(0x004b1ef4) = 2; }
  if (b1 && !B(0x004a7b6c)) { G(0x004b1ee8) = 2; G(0x004b1ef4) = 1; }
  if (b2 && !B(0x004a7b70)) { G(0x004b1ee8) = 4; G(0x004b1ef4) = 1; }
  B(0x004a7b6c) = (u8)b1;
  G(0x004b1f04) = (s8)B(0x004b2334);
  B(0x004a7b70) = (u8)b2;
  return 1;
none:
  G(0x004b1ee8) = 1;
  G(0x004b1ef4) = (s8)B(0x004b2334);
  G(0x004b1ef8) = 0; G(0x004b1efc) = 0; G(0x004b1f00) = 0;
  return 0;
}

/* 00482a70: 1 when joystick 1 is there (its caps kept at 0x4b2338) */
u8 __cdecl Joystick_Detect(void) { return k_joyGetDevCaps(0, (void *)0x004b2338, 0x194) == 0; }

/* 00482a90: position, buttons, throttle, hat (when the caps have one) and
   the rudder as -1 / 0 / 1 past an eighth of its range */
void __cdecl Joystick_Poll(void) {
  u32 ji[13];
  B(0x004b2334) = 0;
  G(0x004a7e38) = 0;
  G(0x004a7e34) = 0xffff;
  G(0x004a7e3c) = -1;
  if (!(B(0x004a7e30) & 3)) return;
  ji[0] = 0x34; ji[1] = 0xcf;
  if (k_joyGetPosEx(0, ji)) { B(0x004a7e30) &= 0xfc; return; }
  G(0x004b231c) = (s32)ji[2];
  G(0x004b232c) = (s32)ji[3];
  B(0x004b2334) = (u8)(ji[8] & 0xf);
  G(0x004a7e3c) = (s32)ji[4];
  if (G(0x004b2398) & 0x10) G(0x004a7e34) = (s32)ji[10];
  if (!(G(0x004b2398) & 2)) return;
  u32 max = (u32)G(0x004b2384), e = max >> 3;
  if (ji[5] + e >= max) { G(0x004a7e38) = 1; return; }
  if ((s32)(ji[5] - e) <= G(0x004b2380)) G(0x004a7e38) = -1;
}

/* 00482ba0: the buttons alone */
void __cdecl Joystick_ReadButtons(void) {
  u32 ji[13];
  B(0x004b2334) = 0;
  ji[0] = 0x34; ji[1] = 0x80;
  if (!k_joyGetPosEx(0, ji)) B(0x004b2334) = (u8)(ji[8] & 0xf);
}

static void at_least_1(s32 a) { if (G(a) <= 0) G(a) = 1; }
/* 00482c00: the spans from the centre to each edge (the calibrated set,
   with a tenth of the throw taken off each side, or the raw one) */
void __cdecl Joystick_ComputeRanges(u8 calibrated) {
  if (calibrated) {
    G(0x004b24f0) = 0x100; G(0x004b24f4) = 0x100;
    G(0x004b2508) = G(0x004b24e0) + (G(0x004b24e8) - G(0x004b24e0)) * 10 / 100;
    G(0x004b250c) = G(0x004b24e4) + (G(0x004b24ec) - G(0x004b24e4)) * 10 / 100;
    G(0x004b24f8) = G(0x004b24e8) - G(0x004b2508);
    G(0x004b2500) = G(0x004b24ec) - G(0x004b250c);
    G(0x004b2510) = G(0x004b24e0) + (G(0x004b24d8) - G(0x004b24e0)) * 10 / 100;
    G(0x004b2514) = G(0x004b24e4) + (G(0x004b24dc) - G(0x004b24e4)) * 10 / 100;
    G(0x004b24fc) = G(0x004b2510) - G(0x004b24d8);
    G(0x004b2504) = G(0x004b2514) - G(0x004b24dc);
    at_least_1(0x004b24f8); at_least_1(0x004b2500); at_least_1(0x004b24fc); at_least_1(0x004b2504);
  } else {
    G(0x004b22f0) = 0x100; G(0x004b22f4) = 0x100;
    G(0x004b22f8) = G(0x004b22e8) - G(0x004b2308);
    G(0x004b2300) = G(0x004b22ec) - G(0x004b230c);
    G(0x004b22fc) = G(0x004b2310) - G(0x004b22d8);
    G(0x004b2304) = G(0x004b2314) - G(0x004b22dc);
    at_least_1(0x004b22f8); at_least_1(0x004b2300); at_least_1(0x004b22fc); at_least_1(0x004b2304);
  }
}

/* one axis: -0x100..0x100 from the centre, clamped near the ends, 0
   inside the dead zone (24 x 0x4a7e40); the step a sixteenth of it */
static void axis(s32 v, s32 dz, s32 raw, s32 step) {
  if (v >= 0xf8) { G(raw) = 0x100; G(step) = 0x10; return; }
  if (v <= -0xf8) { G(raw) = -0x100; G(step) = -0x10; return; }
  if (v > 0 ? v <= dz * 24 : v < 0 ? v >= -(dz * 24) : 1) { G(step) = 0; G(raw) = 0; return; }
  G(raw) = v;
  G(step) = v / 16;
}
/* 00482df0 */
void __cdecl Joystick_UpdateAxes(s32 unused) {
  (void)unused;
  s32 cx = G(0x004b22e0), cy = G(0x004b22e4);
  if (!cx || !cy) return;
  s32 x = ((G(0x004b231c) - cx) << 8) / cx;
  s32 y = ((G(0x004b232c) - cy) << 8) / G(0x004b22e4);
  s32 dz = G(0x004a7e40);
  axis(x, dz, 0x004b2324, 0x004b24d0);
  axis(y, dz, 0x004b22cc, 0x004b2330);
}

const Hook inputpoll_hooks[] = {
  {0x004082d0, (void *)Input_PollKeyboard, "Input_PollKeyboard"},
  {0x004083c0, (void *)Input_PollMouse, "Input_PollMouse"},
  {0x004083f0, (void *)Input_PollDevices, "Input_PollDevices"},
  {0x00408430, (void *)Input_Init, "Input_Init"},
  {0x0040f740, (void *)Input_PollFrame, "Input_PollFrame"},
  {0x00481b30, (void *)Input_TranslateQueued, "Input_TranslateQueued"},
  {0x00481c00, (void *)Input_PollPointer, "Input_PollPointer"},
  {0x00482a70, (void *)Joystick_Detect, "Joystick_Detect"},
  {0x00482a90, (void *)Joystick_Poll, "Joystick_Poll"},
  {0x00482ba0, (void *)Joystick_ReadButtons, "Joystick_ReadButtons"},
  {0x00482c00, (void *)Joystick_ComputeRanges, "Joystick_ComputeRanges"},
  {0x00482df0, (void *)Joystick_UpdateAxes, "Joystick_UpdateAxes"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: the globals randomised (and saved, by range), winmm's two
   imports and the device calls stubbed */
static const u32 g_ip_rng[][2] = {{0x4a9b78, 0x4a9b9c}, {0x4a7e28, 0x4a7e58}, {0x49fe60, 0x49fe64}, {0x4a09d8, 0x4a09e4}, {0x4b17c0, 0x4b17c4},
                                  {0x4b1ee8, 0x4b1f08}, {0x4b2208, 0x4b2268}, {0x4b22c8, 0x4b2518}, {0x4a7b6c, 0x4a7b7c}, {0x4a5ae4, 0x4a5af4},
                                  {0x4b19a4, 0x4b19a8}};
enum { IP_NR = sizeof g_ip_rng / sizeof g_ip_rng[0], IP_BYTES = 0x24 + 0x30 + 4 + 0xc + 4 + 0x20 + 0x60 + 0x250 + 0x10 + 0x10 + 4 };
static u32 g_ip_seed, g_ip_n;
static u8 g_ip_mouse[8], g_ip_obj[8], g_ip_vt[0x20];
static u32 iph(u32 k) { u32 h = g_ip_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; return h ^ (h >> 16); }
static s32 ips(s32 lo, s32 hi) { return lo + (s32)(iph(g_ip_n++) % (u32)(hi - lo + 1)); }
static s32 ipr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void ip_copy(u8 *buf, int out) {
  u32 o = 0;
  for (int r = 0; r < IP_NR; r++)
    for (u32 a = g_ip_rng[r][0]; a < g_ip_rng[r][1]; a++, o++) { if (out) buf[o] = *(u8 *)a; else *(u8 *)a = buf[o]; }
}
static s32 ip_caps(u32 ecx, const u32 *a) { return ips(0, 3) ? 0 : 0xa5; }
static s32 ip_pos(u32 ecx, const u32 *a) {
  u32 *ji = (u32 *)a[1];
  g_ip_n += ji[1];   /* (the flags asked for steer the values) */
  if (!ips(0, 5)) return 0xa7;
  for (int k = 2; k < 13; k++) ji[k] = (u32)ips(0, 0xffff);
  ji[5] = ips(0, 1) ? (u32)ips(0, 0x200) : (u32)ips(0xfe00, 0x10000);
  return 0;
}
static s32 ip_byte(u32 ecx, const u32 *a) { return 0x1234500 | (u32)ips(0, 1); }
static s32 ip_mouse(u32 ecx, const u32 *a) { for (int k = 0; k < 8; k++) g_ip_mouse[k] = (u8)ips(0, 255); return (s32)g_ip_mouse; }
static int t_inputpoll(void) {
  static const TraceDef defs[] = {
    {0x00482920, 0, 0, 1}, {0x004827a0, 0, 0, 1}, {0x004833f0, 0, 0, 1, 0, 0, ip_mouse}, {0x004709d0, 0, 0, 1, 0, 0, ip_byte},
    {0x00470930, 2, 0, 1}, {0x00483330, 2, 0, 1}, {0x00483340, 2, 0, 1}, {0x00491000, 1, 0, 1}, {0x0040f780, 2, 0, 0},
    {0x004082d0, 0, 0, 1}, {0x004083b0, 0, 0, 1}, {0x004083c0, 0, 0, 1}, {0x004083f0, 0, 0, 1}, {0x00482a90, 0, 0, 1}, {0x00482df0, 1, 0, 1},
    {0, 3, 0, 0, 0, 0, ip_caps}, {0, 2, 0, 0, 0, 0, ip_pos}, {0, 4, 1, 0},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static TraceDef wd[ND];
  static u8 save[IP_BYTES], in[IP_BYTES], out[2][IP_BYTES];
  u32 icaps = *(u32 *)0x004b54a4, ipos = *(u32 *)0x004b54a8;
  ip_copy(save, 1);
  enum { NH = sizeof inputpoll_hooks / sizeof inputpoll_hooks[0] - 1 };
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    const Hook *hk = &inputpoll_hooks[it % NH];
    u32 x = hk->addr;
    for (int r = 0; r < IP_NR; r++) for (u32 a = g_ip_rng[r][0]; a < g_ip_rng[r][1]; a += 4) *(u32 *)a = rng_next();
    static const u8 mods[] = {0x54, 0x38, 0x55, 0x1d, 0x36, 0x2a};
    G(0x004a7e28) = ipr(0, 3) ? ipr(0, 8) : ipr(0, 2);
    for (int k = 0; k < 8; k++) {
      u32 *e = (u32 *)0x004b2208 + 3 * k;
      e[0] = ipr(0, 1) ? mods[ipr(0, 5)] : (u32)ipr(0, 0x80);
      e[2] = ipr(0, 3) ? 1 : (u32)ipr(0, 3);
    }
    B(0x004a7e30) = (u8)(ipr(0, 3) ? 3 : ipr(0, 255)); B(0x004a7e54) = (u8)ipr(0, 1); B(0x0049fe60) = (u8)ipr(0, 1);
    B(0x004a09e0) = (u8)ipr(0, 1); if (ipr(0, 1)) G(0x004a09dc) = G(0x004a09d8); B(0x004b17c0) = (u8)ipr(0, 1);
    G(0x004b24d0) = ipr(0, 2) ? 0 : ipr(-16, 16); G(0x004b2330) = ipr(0, 2) ? 0 : ipr(-16, 16);
    B(0x004b2334) = (u8)(ipr(0, 1) ? ipr(0, 3) : ipr(0, 255)); B(0x004a7b6c) = (u8)ipr(0, 1); B(0x004a7b70) = (u8)ipr(0, 1);
    G(0x004a5aec) = ipr(0, 50); G(0x004a5ae4) = ipr(300, 639); G(0x004a5af0) = ipr(0, 50); G(0x004a5ae8) = ipr(200, 479);
    G(0x004b1eec) = ipr(-50, 700); G(0x004b1ef0) = ipr(-50, 500); G(0x004a7b74) = ipr(0, 0x1ffff); G(0x004a7b78) = ipr(0, 0x1ffff);
    G(0x004b22e0) = ipr(0, 7) ? ipr(1, 0x8000) : 0; G(0x004b22e4) = ipr(0, 7) ? ipr(1, 0x8000) : 0;
    G(0x004b231c) = (s32)((u32)G(0x004b22e0) * (u32)ipr(0, 2)) + ipr(-200, 200); G(0x004b232c) = (s32)((u32)G(0x004b22e4) * (u32)ipr(0, 2)) + ipr(-200, 200);
    if (ipr(0, 2)) { G(0x004b231c) = G(0x004b22e0) + ipr(-0x40, 0x40) * (G(0x004b22e0) >> 8); G(0x004b232c) = G(0x004b22e4) + ipr(-0x40, 0x40) * (G(0x004b22e4) >> 8); }
    G(0x004a7e40) = ipr(0, 3) ? ipr(0, 5) : (s32)rng_next();
    G(0x004b2380) = ipr(0, 0x300); G(0x004b2384) = ipr(0, 3) ? 0xffff : ipr(0, 0x10000);
    for (u32 a = 0x4b22d8; a < 0x4b2318; a += 4) *(s32 *)a = ipr(0, 0xffff);
    for (u32 a = 0x4b24d8; a < 0x4b2518; a += 4) *(s32 *)a = ipr(0, 0xffff);
    G(0x004b19a4) = (s32)g_ip_obj;
    s32 ev[6] = {ipr(0, 4), ipr(0, 4), (s32)rng_next(), (s32)rng_next(), (s32)rng_next(), (s32)rng_next()};
    u32 arg = rng_next(), seed = rng_next();
    ip_copy(in, 1);
    u32 h[2], ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      ip_copy(in, 0);
      g_ip_seed = seed; g_ip_n = 0;
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(wd, ND);
      *(void *P32 *)0x004b54a4 = g_trace_thunks[ND - 3]; *(void *P32 *)0x004b54a8 = g_trace_thunks[ND - 2];
      *(void *P32 *)g_ip_obj = g_ip_vt; *(void *P32 *)(g_ip_vt + 0x14) = g_trace_thunks[ND - 1];
      switch (x) {
        case 0x0040f740: case 0x00482a70: ret[s] = ((u8(__cdecl *)(void))fn)(); break;
        case 0x00481b30: ((void(__stdcall *)(const s32 *))fn)(ev); break;
        case 0x00481c00: ret[s] = ((u8(__stdcall *)(s32))fn)((s32)arg); break;
        case 0x00482c00: case 0x00482df0: ((void(__cdecl *)(u32))fn)(arg & 0x1ff); break;
        default: ((void(__cdecl *)(void))fn)(); break;
      }
      *(u32 *)0x004b54a4 = icaps; *(u32 *)0x004b54a8 = ipos;
      trace_end();
      h[s] = trace_hash();
      ret[s] &= 0xff;
      ip_copy(out[s], 1);
    }
    int md = 0;
    for (u32 i = 0; i < IP_BYTES; i++) if (out[0][i] != out[1][i]) { md = (int)i + 1; break; }
    int dd = h[0] != h[1] || ret[0] != ret[1] || md;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x mem %d\n", hk->name, it, h[0], h[1], ret[0], ret[1], md - 1);
    bad += dd;
  }
  ip_copy(save, 0);
  return bad;
}
const Test inputpoll_tests[] = {{"input poll", t_inputpoll}, {0}};
#else
const Test inputpoll_tests[] = {{0}};
#endif
