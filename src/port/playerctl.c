/* The player's ship control: reads the keyboard, joystick, mouse and
   keypad into the ship input each frame. Ported from the assembly.

   PlayerControl (0x664 bytes, a ShipControl): +4 ship, +8 factory, +0xc
   pilot, +0x650 input, +0x654..0x657 the double-tap afterburner state
   (+0x654 pressed, +0x655 afterburning, +0x656 released, +0x657 wait for
   release), +0x658 controls even when dead, +0x65a missile button held,
   +0x65c double-tap timer, +0x660 afterburner latched, +0x661 autopilot
   style steering (the ship type's +0x4d allows it).
   Input (0x24): +4 / +5 button bits, +8 throttle percent, +0xc pitch,
   +0x10 yaw, +0x14 roll. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define B(a) GLOBAL(a, u8)
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_printf ORIG(0x00491000, int(__cdecl *)(const char *, ...))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define ObjectList_Count ORIG(0x004868a0, s32(__fastcall *)(u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define ObjectList_RemoveAndDelete ORIG(0x00486970, u8(__thiscall *)(u8 *, u8 *))
#define g_Objects ((u8 *)0x004b2540)
#define ShipInput_Clear_ ORIG(0x00410440, void(__fastcall *)(u8 *))
#define ShipInput_ctor_ ORIG(0x004103c0, u8 *(__fastcall *)(u8 *))
#define Pilot_ctor_ ORIG(0x00432ba0, u8 *(__fastcall *)(u8 *))
#define ShipControl_SetKindBase_ ORIG(0x00460890, void(__fastcall *)(u8 *))
#define ShipControl_dtor_ ORIG(0x00460910, void(__fastcall *)(u8 *))
#define ControlFactory_dtor_ ORIG(0x004607d0, void(__fastcall *)(u8 *))
#define Fixed_FromInt_2 ORIG(0x00424fe0, s32 *(__thiscall *)(s32 *, s32))
#define HudMessage_Show ORIG(0x00459450, void(__thiscall *)(u8 *, s32, s32))
#define g_HudMessage ((u8 *)0x004ab128)
#define PC_HandleInput ORIG(0x00429470, void(__fastcall *)(u8 *))
#define PC_ResetInput ORIG(0x00429390, void(__fastcall *)(u8 *))
#define PC_Init ORIG(0x00429450, void(__thiscall *)(u8 *, u8 *, u8 *))
#define PC_dtor ORIG(0x0042a4a0, void(__fastcall *)(u8 *))
#define PCF_dtor ORIG(0x004291d0, void(__fastcall *)(u8 *))
#define Joystick_GetThrottlePercent_ ORIG(0x00429320, s32(__cdecl *)(void))
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_KeyScanCode GLOBAL(0x004a9b80, s32)
#define g_KeyModifiers GLOBAL(0x004a9b84, u32)
#define KEY(sc) B(0x004b2180 + (sc))
#define g_JoyButtons (*(volatile u8 *)0x004b2334)
#define g_ControlMouse B(0x004a2de8)      /* the names follow Ghidra's */
#define g_ControlJoystick B(0x004a2dec)
#define g_ControlKeyboard B(0x004a2df0)
#define g_RudderOnAxis B(0x004a2df8)
#define g_ThrottleMoved GLOBAL(0x004a2e04, s32)
#define g_ThrottleLast GLOBAL(0x004a2e08, s32)
#define g_DebugKeys B(0x0049f718)
#define SHIP(c) PTR(c, 4)
#define IN(c) PTR(c, 0x650)

static s32 iabs(s32 v) { return v < 0 ? -v : v; }
static void throttle_resync(void) { s32 v = Joystick_GetThrottlePercent_(); g_ThrottleMoved = 0; g_ThrottleLast = v; }
static int steer_locked(u8 *c) { return U8(c, 0x661) || (U8(IN(c), 5) & 0x40); }

u8 *__thiscall PlayerControlFactory_DeletingDtor(u8 *f, u8 flags) {                               /* 004291e0 */
  PCF_dtor(f);
  if (flags & 1) op_delete(f);
  return f;
}
void __fastcall PlayerControlFactory_dtor(u8 *f) { *(u32 *)f = 0x0049c160; ControlFactory_dtor_(f); }   /* 004291d0 */
void __thiscall PlayerControlFactory_InitFields(u8 *f, u8 *iff) { (void)iff; ORIG(0x00429210, void(__fastcall *)(u8 *))(f); }   /* 00429220 */
u32 __fastcall PlayerControlFactory_Kind(u8 *f) { (void)f; return 2; }                              /* 00429230 */
u8 *__thiscall PlayerControlFactory_Create(u8 *f, u8 *ship) {                                       /* 00429240 */
  u8 *c = op_new(0x664);
  if (c) {
    Pilot_ctor_(c + 0xc);
    *(u32 *)(c + 0xc) = 0x0049c180;
    *(u32 *)c = 0x0049c170;
    ShipControl_SetKindBase_(c);
    *(u32 *)c = 0x0049c188;
    PC_Init(c, f, ship);
  }
  ORIG(0x00429200, void(__thiscall *)(u8 *, u8 *))(f, c);
  PTR(c, 4) = ship;   /* unchecked, as in the original */
  u8 *in = op_new(0x24);
  if (in) { ShipInput_ctor_(in); PTR(c, 0x650) = in; }
  else PTR(c, 0x650) = 0;
  return c;
}
u8 *__thiscall PlayerControl_DeletingDtor(u8 *c, u8 flags) {                                        /* 00429300 */
  PC_dtor(c);
  if (flags & 1) op_delete(c);
  return c;
}
/* 00429320: the joystick throttle wheel as 0..100, or -1 */
s32 __cdecl Joystick_GetThrottlePercent(void) {
  s32 z = GLOBAL(0x004a7e3c, s32);
  if (g_ControlMouse && (B(0x004b2398) & 1) && z >= 0) {
    u32 range = GLOBAL(0x004b2370, u32) - GLOBAL(0x004b236c, u32);
    if (!range) return -1;
    return 100 - (s32)((u32)(z - GLOBAL(0x004b236c, s32)) * 100u / range);
  }
  g_ThrottleMoved = 0;
  g_ThrottleLast = -1;
  return -1;
}
void __fastcall PlayerControl_ResetInput(u8 *c) {                                                   /* 00429390 */
  I32(c, 0x650) = 0;
  U8(c, 0x654) = 0; U8(c, 0x655) = 0; I32(c, 0x65c) = 0; U8(c, 0x656) = 0; U8(c, 0x657) = 0;
  U8(c, 0x660) = 0; U8(c, 0x661) = 0; U8(c, 0x658) = 0;
  switch (GLOBAL(0x004a9728, u32)) {
    case 0: case 1: case 2: g_ControlMouse = 1; g_ControlJoystick = 0; g_ControlKeyboard = 0; break;
    case 3: g_ControlKeyboard = 1; g_ControlMouse = 0; g_ControlJoystick = 0; break;
    case 4: g_ControlJoystick = 1; g_ControlMouse = 0; g_ControlKeyboard = 0; break;
  }
  g_ThrottleLast = Joystick_GetThrottlePercent_();
  g_ThrottleMoved = 0;
}
void __thiscall PlayerControl_Init(u8 *c, u8 *f, u8 *ship) {                                        /* 00429450 */
  PTR(c, 8) = f; PTR(c, 4) = ship;
  PC_ResetInput(c);
}
/* double-tap the second button for the afterburner: press, release, and
   press again within `window`; a held press with the first button is a
   missile, not a tap */
static void double_tap(u8 *c, volatile u8 *btn, s32 window) {
  if (*btn & 2) {
    if (!(*btn & 1) && !U8(c, 0x654) && !U8(c, 0x655) && !U8(c, 0x657)) {
      U8(c, 0x654) = 1;
      if (!U8(c, 0x656)) I32(c, 0x65c) = window;
    }
  } else if (U8(c, 0x654)) { U8(c, 0x656) = 1; U8(c, 0x654) = 0; I32(c, 0x65c) = window; }
  if (*btn & 2) {
    if (!(*btn & 1) && U8(c, 0x654) && I32(c, 0x65c) > 0 && U8(c, 0x656)) {
      U8(c, 0x655) = 1; I32(c, 0x65c) = 0; U8(c, 0x654) = 0; U8(c, 0x656) = 0;
    }
  } else if (U8(c, 0x655)) { U8(c, 0x655) = 0; I32(c, 0x65c) = 0; U8(c, 0x654) = 0; U8(c, 0x656) = 0; }
  u8 p = U8(c, 0x654);
  if (p || U8(c, 0x656)) I32(c, 0x65c) -= g_FrameTime;
  if (I32(c, 0x65c) < 0 && (p || U8(c, 0x656))) {
    I32(c, 0x65c) = 0; U8(c, 0x654) = 0; U8(c, 0x656) = 0; U8(c, 0x657) = 1;
  }
  if (!(*btn & 2) && U8(c, 0x657)) U8(c, 0x657) = 0;
  u8 *in = IN(c);
  U8(in, 5) = (U8(in, 5) & ~0x10) | ((u8)(U8(c, 0x655) << 4) & 0x10);
}
static void fire_buttons(u8 *in, u8 b) { if (b & 1) U8(in, 4) |= (b & 2) ? 4 : 1; }
static void throttle_by(u8 *in, s32 d) {
  I32(in, 8) += d;   /* clamped only on the side it moves */
  if (d > 0 && I32(in, 8) > 100) I32(in, 8) = 100;
  if (d < 0 && I32(in, 8) < 0) I32(in, 8) = 0;
}
/* Ctrl-W: destroy every enemy ship (Alt too), or the locked target */
static s32 debug_kill(u8 *c, s32 *slot10) {
  s32 n = 0;
  if (g_KeyModifiers & 3) {
    u8 *prev = 0, *cur = 0;
    s32 cnt = ObjectList_Count(g_Objects);
    if (cnt <= 0) return 0;
    for (*slot10 = cnt; *slot10; --*slot10) {
      u8 *P32 it = cur, *o = cur ? PTR(cur, 0x10) : 0;
      if (!o) o = ObjectList_Next(g_Objects, &it);
      cur = o;
      if (prev) { ObjectList_RemoveAndDelete(g_Objects, prev); prev = 0; }
      if (!((u32(__thiscall *)(u8 *))VT(o)[3])(o)) continue;
      if (((u32(__thiscall *)(u8 *))VT(o)[7])(o) != 0x28 || I32(o, 0x70) != -1) continue;
      u8 *ty = PTR(o, 0x24);
      if (((u8(__thiscall *)(u8 *, u8 *, s32))VT(ty)[3])(ty, o, 0)) { prev = o; n++; }
    }
    if (prev) ObjectList_RemoveAndDelete(g_Objects, prev);
    return n;
  }
  u8 *o = PTR(PTR(SHIP(c), 0x9c), 0x68);
  if (!o) return 0;
  u8 *ty = PTR(o, 0x24);
  ((u8(__thiscall *)(u8 *, u8 *, s32))VT(ty)[3])(ty, o, 0);
  ObjectList_RemoveAndDelete(g_Objects, o);
  return 1;
}
/* 00429470 */
void __fastcall PlayerControl_HandleInput(u8 *c) {
  s32 slot10 = 0;   /* a stack slot the original reads uninitialised in one case */
  ShipInput_Clear_(IN(c));
  if (B(0x004a2df4)) return;
  if (g_JoyButtons & 1) U8(IN(c), 4) |= (g_JoyButtons & 2) ? 4 : 1;
  if (!U8(c, 0x661)) {
    if (!g_ControlJoystick) double_tap(c, &g_JoyButtons, 0x80);
    if (!U8(c, 0x661) && (KEY(0x0f) || U8(c, 0x660))) U8(IN(c), 5) |= 0x10;   /* Tab */
  }
  if (g_KeyScanCode == 0x2e && (g_KeyModifiers & 0xc)) U8(IN(c), 5) |= 0x80;   /* Ctrl-C cloak */
  if (!B(0x004a2c94) && !U8(SHIP(c), 0xe8) && !U8(c, 0x658)) goto tail;
  if (KEY(0x3a) || U8(c, 0x661)) {
    if (U8(PTR(SHIP(c), 0x24), 0x4d)) U8(IN(c), 5) |= 0x40;
    if (U8(c, 0x661)) goto axis;
  }
  if (!(U8(IN(c), 5) & 0x40)) {
    if (KEY(0x4e) || KEY(0x0d)) { throttle_by(IN(c), 2); throttle_resync(); }   /* + = */
    if (KEY(0x0c) || KEY(0x4a)) { throttle_by(IN(c), -2); throttle_resync(); }  /* - */
  }
axis: {
    s32 t = Joystick_GetThrottlePercent_();
    if (t >= 0) {
      if (!g_ThrottleMoved) {
        if (g_ThrottleLast < 0) g_ThrottleLast = t;
        else if (iabs(g_ThrottleLast - t) > 10) g_ThrottleMoved = 1;
      }
      if (g_ThrottleMoved) {
        if (t > 0x5e) t = 100;
        else if (t < 10) t = 0;
        if (iabs(I32(IN(c), 8) - t) > 5) I32(IN(c), 8) = t;
      }
    }
  }
  u8 *in;
  u32 mods = g_KeyModifiers;
  s32 sc = g_KeyScanCode;
  switch (sc) {
    case 0x0e:   /* Backspace: stop */
      if (steer_locked(c)) break;
      I32(IN(c), 8) = 0;
      g_ThrottleLast = Joystick_GetThrottlePercent_();
      g_ThrottleMoved = 0;
      break;
    case 0x11:   /* Ctrl-W (debug) */
      if ((mods & 0xc) && g_DebugKeys) crt_printf((const char *)0x004a2e0c, debug_kill(c, &slot10));
      break;
    case 0x12:   /* E, Ctrl-E */
      if (mods & 0xc) {
        char b1[12] = {0}, b2[12] = {0}, b3[12] = {0};
        crt_strncpy(b1, (const char *)0x004a2e40, 8); b1[8] = 0;
        crt_strncpy(b2, (const char *)0x004a2e34, 8); b2[8] = 0;
        crt_strncpy(b3, (const char *)0x004a2e2c, 8); b3[8] = 0;
        slot10 = *(s32 *)b1;
        s32 m0 = I32(g_Mission, 0);
        int mis = (m0 == *(s32 *)b1 && I32(g_Mission, 4) == *(s32 *)(b1 + 4)) || (*(s32 *)b2 == m0 && I32(g_Mission, 4) == *(s32 *)(b2 + 4));
        if (mis && I32(PTR(g_Player, 0x24), 0x2d) == *(s32 *)b3 && I32(PTR(g_Player, 0x24), 0x31) == *(s32 *)(b3 + 4)) {
          s32 v;
          Fixed_FromInt_2(&v, 3);
          HudMessage_Show(g_HudMessage, 0x1c, v);
        } else { B(0x004a2da0) = 1; B(0x004a2d90) = 1; }
      } else if (I32(PTR(SHIP(c), 0x9c), 0x5c)) U8(IN(c), 5) |= 1;
      break;
    case 0x13: U8(IN(c), 4) |= 0x20; break;                          /* R */
    case 0x14: if (!(mods & 3)) U8(IN(c), 4) |= 0x40; break;          /* T */
    case 0x15: U8(IN(c), 4) |= 0x80; break;                          /* Y */
    case 0x1e:                                                        /* A */
      if (mods & 0xc) {
        u8 *w = PTR(SHIP(c), 0x9c);
        if (U8(PTR(w, 8), 0x2c)) U8(w, 0x74) ^= 1;
      } else if (!mods && B(0x004a2c94)) B(0x004a2da4) = 1;
      break;
    case 0x1f: if (mods & 0xc) U8(PTR(SHIP(c), 0x9c), 0x73) ^= 1; break;   /* Ctrl-S */
    case 0x21: if (!(mods & 3)) U8(IN(c), 5) |= 4; break;                 /* F */
    case 0x22:                                                             /* G */
      if (mods & 0xc) U8(PTR(SHIP(c), 0x9c), 0x65) ^= 1;
      else U8(IN(c), 4) |= 2;
      break;
    case 0x26: if (!(mods & 0xc)) U8(IN(c), 4) |= 0x10; break;            /* L */
    case 0x29: if (!steer_locked(c)) U8(c, 0x660) ^= 1; break;            /* ` latch afterburner */
    case 0x2b:                                                             /* \ full throttle */
      if (steer_locked(c)) break;
      I32(IN(c), 8) = 100;
      throttle_resync();
      break;
    case 0x2d: if (mods & 0xc) B(0x004a2e00) ^= 1; break;                  /* Ctrl-X */
    case 0x2e: if (mods & 0xc) U8(IN(c), 5) |= 0x80;                       /* Ctrl-C */
      /* fall through */
    case 0x01: if (B(0x004a2df4)) B(0x004a2df4) = 0; break;                 /* Esc */
    case 0x30: if (!(mods & 3)) U8(IN(c), 5) |= 8; break;                  /* B */
    case 0x32: if (!(mods & 3)) U8(IN(c), 4) |= 8; break;                  /* M */
    case 0x33: case 0x34:                                                  /* Ctrl-, Ctrl-. (debug) */
      if ((mods & 0xc) && g_DebugKeys)
        for (s32 i = 0; i < 4; i++) {
          u8 *d = PTR(SHIP(c), 0xa4);
          ((void(__thiscall *)(u8 *, s32, s32))VT(d)[2])(d, i, sc == 0x33 ? -10 : 10);
        }
      break;
    case 0x35: if (U8(PTR(SHIP(c), 0x24), 0x4d)) U8(c, 0x661) ^= 1; break;   /* / */
  }
  in = IN(c);
  if (KEY(0x39)) U8(in, 4) |= 1;   /* Space */
  if (KEY(0x1c)) U8(in, 4) |= 4;   /* Enter */
  if (KEY(0x52) || KEY(0x33) || GLOBAL(0x004a7e38, s32) < 0) I32(IN(c), 0x14) = -0x10;
  if (KEY(0x53) || KEY(0x34) || GLOBAL(0x004a7e38, s32) > 0) I32(IN(c), 0x14) = 0x10;
  if (g_ControlMouse) {
    s32 dy = GLOBAL(0x004b24d0, s32);
    I32(IN(c), 0xc) = GLOBAL(0x004b2330, s32);
    I32(IN(c), 0x10) = -dy;
    if (g_RudderOnAxis) I32(IN(c), 0x14) = dy;
    if (g_JoyButtons == 2) {   /* second button: the stick moves the throttle */
      if (!steer_locked(c)) {
        s32 x = GLOBAL(0x004b2330, s32), e;
        in = IN(c);
        if (x > 0) {
          e = -(s32)(((u32)x & ~4u) >> 2);
          I32(in, 8) += e;
          if (I32(in, 8) < 0) I32(in, 8) = 0;
        } else if (x < 0) {
          e = -x; e >>= 3; e = -e; e += e;
          I32(in, 8) -= e;
          if (I32(in, 8) > 100) I32(in, 8) = 100;
        } else e = slot10;
        if (e >= 2) throttle_resync();
      }
      I32(IN(c), 0x14) = dy; I32(IN(c), 0x10) = 0; I32(IN(c), 0xc) = 0;
    }
    if (g_JoyButtons & 4) U8(IN(c), 4) |= 4;
    if (g_JoyButtons & 8) {
      if (!U8(c, 0x65a)) { U8(IN(c), 4) |= 0x80; U8(c, 0x65a) = 1; }
    } else U8(c, 0x65a) = 0;
  } else if (g_ControlJoystick) {
    s32 x = (s32)GLOBAL(0x004a9b92, u16) - GLOBAL(0x004a9b78, s32);
    x = iabs(x) < 10 ? 0 : x / 20;
    s32 y = (s32)GLOBAL(0x004a9b94, u16) - GLOBAL(0x004a9b98, s32);
    y = iabs(y) < 10 ? 0 : y / 15;
    I32(IN(c), 0xc) = -y;
    I32(IN(c), 0x10) = -x;
    if (g_RudderOnAxis) I32(IN(c), 0x14) = x;
    if (!steer_locked(c)) double_tap(c, (volatile u8 *)0x004a9b90, 0x100);
    if (B(0x004a9b90) & 2) {   /* second button: the stick moves the throttle */
      if (!steer_locked(c)) {
        in = IN(c);
        if (y > 0) { I32(in, 8) -= (s32)((u32)y >> 2); if (I32(in, 8) < 0) I32(in, 8) = 0; }
        else { I32(in, 8) += (s32)((u32)-y >> 2); if (I32(in, 8) > 100) I32(in, 8) = 100; }
      }
      I32(IN(c), 0x14) = x; I32(IN(c), 0x10) = 0; I32(IN(c), 0xc) = 0;
    }
    fire_buttons(IN(c), B(0x004a9b90));
    if (!U8(c, 0x661) && (KEY(0x0f) || U8(c, 0x660))) U8(IN(c), 5) |= 0x10;
  } else if (g_ControlKeyboard) {   /* the keypad, doubled with Shift */
    s32 p = 0, yw = 0;
    if (KEY(0x50)) p = 8;
    if (KEY(0x48)) p = -8;
    if (KEY(0x4b)) yw = 8;
    if (KEY(0x4d)) yw = -8;
    if (KEY(0x49)) p = yw = -8;
    if (KEY(0x47)) { p = -8; yw = 8; }
    if (KEY(0x4f)) yw = p = 8;
    if (KEY(0x51)) { p = 8; yw = -8; }
#define SH (KEY(0x2a) || KEY(0x36))
    if (KEY(0x48) && SH) p = -16;
    if (KEY(0x50) && SH) p = 16;
    if (KEY(0x4b) && SH) yw = 16;
    if (KEY(0x4d) && SH) yw = -16;
    if (KEY(0x51) && SH) { yw = -16; p = 16; }
    if (KEY(0x47) && SH) { p = -16; yw = 16; }
    if (KEY(0x4f) && SH) yw = p = 16;
    if (KEY(0x49) && SH) yw = p = -16;
    I32(IN(c), 0xc) = p;
    I32(IN(c), 0x10) = yw;
    if (g_RudderOnAxis) I32(IN(c), 0x14) = -yw;
    if ((KEY(0x52) || KEY(0x33)) && SH) I32(IN(c), 0x14) = -16;
    if ((KEY(0x53) || KEY(0x34)) && SH) I32(IN(c), 0x14) = 16;
#undef SH
  }
tail:
  in = IN(c);
  if (U8(in, 5) & 0x10) {   /* no afterburner without the fuel for a frame */
    u8 *s = SHIP(c);
    if (I32(s, 0xc0) < I32(PTR(s, 0x24), 0x6c) * g_FrameTime) U8(in, 5) &= ~0x10;
  }
}
/* 0042a410: input, then whether roll follows yaw (the Excalibur in
   one mission, a setting, or Ctrl-X) */
u8 __fastcall PlayerControl_Update(u8 *c) {
  PC_HandleInput(c);
  char b[12] = {0};
  crt_strncpy(b, (const char *)0x004a2e4c, 8);
  b[8] = 0;
  u8 r = 0;
  if (GLOBAL(0x004a26f0, s32) == 1) {
    u8 *ty = PTR(SHIP(c), 0x24);
    if (GLOBAL(0x004a2708, s32) || (I32(ty, 0x2d) == *(s32 *)b && I32(ty, 0x31) == *(s32 *)(b + 4))) r = 1;
  }
  if (!r && B(0x004a2e00)) r = 1;
  g_RudderOnAxis = r;
  return 1;
}
void __fastcall PlayerControl_dtor(u8 *c) {                                                         /* 0042a4a0 */
  *(u32 *)c = 0x0049c188;
  if (PTR(c, 0x650)) op_delete(PTR(c, 0x650));
  PTR(c, 0x650) = 0;
  ShipControl_dtor_(c);
}

const Hook playerctl_hooks[] = {
  {0x004291d0, (void *)PlayerControlFactory_dtor, "PlayerControlFactory_dtor"}, {0x004291e0, (void *)PlayerControlFactory_DeletingDtor, "PlayerControlFactory_DeletingDtor"},
  {0x00429220, (void *)PlayerControlFactory_InitFields, "PlayerControlFactory_InitFields"}, {0x00429230, (void *)PlayerControlFactory_Kind, "PlayerControlFactory_Kind"},
  {0x00429240, (void *)PlayerControlFactory_Create, "PlayerControlFactory_Create"},
  {0x00429300, (void *)PlayerControl_DeletingDtor, "PlayerControl_DeletingDtor"}, {0x00429320, (void *)Joystick_GetThrottlePercent, "Joystick_GetThrottlePercent"},
  {0x00429390, (void *)PlayerControl_ResetInput, "PlayerControl_ResetInput"}, {0x00429450, (void *)PlayerControl_Init, "PlayerControl_Init"},
  {0x00429470, (void *)PlayerControl_HandleInput, "PlayerControl_HandleInput"}, {0x0042a410, (void *)PlayerControl_Update, "PlayerControl_Update"},
  {0x0042a4a0, (void *)PlayerControl_dtor, "PlayerControl_dtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test */
typedef struct {
  u8 pad[0x10], ctrl[0x700], ship[0x100], type[0x80], otype[0x20], w[0x80], wt[0x40], dmg[0x10], inp[0x30], fac[0x20], obj[4][0x100], mission[0x10], heap[0x800];
} PSide;
static PSide g_ps[2];
static int g_psd;
static u32 g_plog[2][192], g_pln[2], g_pheap[2], g_pstream[64], g_ppos[2];
static void plog(u32 v) { if (g_pln[g_psd] < 192) g_plog[g_psd][g_pln[g_psd]] = v; g_pln[g_psd]++; }
static u32 poff(const void *p) {
  const u8 *b = (const u8 *)&g_ps[g_psd];
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(PSide)) return 0x80000000u | (u32)((const u8 *)p - b);
  return (u32)p;
}
static u32 pnext(void) { return g_pstream[g_ppos[g_psd]++ & 63]; }
static u8 *__cdecl pr_new(u32 n) {
  plog(0x800); plog(n);
  if (n != 0x664 && !(pnext() & 7)) return 0;   /* Create writes through a failed control unchecked */
  u32 at = (g_pheap[g_psd] + 3) & ~3u;
  if (at + n > sizeof g_ps[0].heap) return 0;
  g_pheap[g_psd] = at + n;
  return g_ps[g_psd].heap + at;
}
static void __cdecl pr_delete(void *p) { plog(0x801); plog(poff(p)); }
static void __fastcall pr_inclear(u8 *a) { plog(0x824); plog(poff(a)); }
static u8 *__fastcall pr_inctor(u8 *a) { plog(0x825); plog(poff(a)); return a; }
static u8 *__fastcall pr_pilot(u8 *a) { plog(0x826); plog(poff(a)); return a; }
static void __fastcall pr_kindbase(u8 *a) { plog(0x827); plog(poff(a)); plog(*(u32 *)a); }
static void __fastcall pr_scdtor(u8 *a) { plog(0x828); plog(poff(a)); plog(*(u32 *)a); }
static void __fastcall pr_cfdtor(u8 *a) { plog(0x829); plog(poff(a)); plog(*(u32 *)a); }
static int __cdecl pr_printf(const char *f, u32 a) { plog(0x835); plog((u32)f); plog(a); return 0; }
static s32 __fastcall pr_count(u8 *l) { plog(0x810); plog(poff(l)); return (s32)(pnext() % 6) - 1; }
static u8 *__thiscall pr_next(u8 *l, u8 **it) { plog(0x811); plog(poff(l)); plog(poff(*it)); return g_ps[g_psd].obj[pnext() % 4]; }
static u8 __thiscall pr_remove(u8 *l, u8 *o) { plog(0x812); plog(poff(l)); plog(poff(o)); return 1; }
static void __thiscall pr_hud(u8 *h, s32 id, s32 v) { plog(0x813); plog(poff(h)); plog((u32)id); plog((u32)v); }
static u32 __thiscall pv_alive(u8 *o) { plog(0x904); plog(poff(o)); return pnext() % 4 != 0; }
static u32 __thiscall pv_class(u8 *o) { plog(0x905); plog(poff(o)); return pnext() % 4 ? 0x28 : 0x32; }
static u8 __thiscall pv_kill(u8 *t, u8 *o, s32 z) { plog(0x906); plog(poff(t)); plog(poff(o)); plog((u32)z); return (u8)(pnext() & 1); }
static void __thiscall pv_dmg(u8 *d, s32 i, s32 v) { plog(0x907); plog(poff(d)); plog((u32)i); plog((u32)v); }
static void *g_vt_pobj[8] = {0, 0, 0, (void *)pv_alive, 0, 0, 0, (void *)pv_class};
static void *g_vt_ptype[4] = {0, 0, 0, (void *)pv_kill};
static void *g_vt_pdmg[3] = {0, 0, (void *)pv_dmg};
static s32 prnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static __attribute__((noinline)) void stack_zero(void) { volatile u8 b[2048]; for (int i = 0; i < 2048; i++) b[i] = 0; }
static void p_build(PSide *S) {
  rng_fill(S, sizeof(PSide));   /* (scrubbed: words in the DLL range are relocated by side copies) */
  u8 *c = S->ctrl, *in = S->inp;
  PTR(c, 4) = S->ship; PTR(c, 8) = S->fac; PTR(c, 0x650) = in;
  for (int i = 0x654; i <= 0x661; i++) U8(c, i) = (u8)(prnd(0, 2) == 0);
  I32(c, 0x65c) = prnd(-0x20, 0x120);
  I32(in, 8) = prnd(-5, 105);
  U8(in, 5) &= (u8)(prnd(0, 1) ? 0xbf : 0xff);
  PTR(S->ship, 0x24) = S->type; PTR(S->ship, 0x9c) = S->w; PTR(S->ship, 0xa4) = S->dmg;
  U8(S->ship, 0xe8) = (u8)prnd(0, 1);
  I32(S->ship, 0xc0) = prnd(0, 0x1000); I32(S->type, 0x6c) = prnd(0, 0x80);
  U8(S->type, 0x4d) = (u8)prnd(0, 1);
  static const char *nm[3] = {"EXCALP\0\0", "IMPERAP\0", "XXXXXXXX"};
  const char *n = nm[prnd(0, 2)];
  for (int i = 0; i < 8; i++) U8(S->type, 0x2d + i) = (u8)n[i];
  static const char *mn[3] = {"MISNB002", "MISNC002", "MISNA001"};
  const char *m = mn[prnd(0, 2)];
  for (int i = 0; i < 8; i++) S->mission[i] = (u8)m[i];
  PTR(S->w, 8) = S->wt; U8(S->wt, 0x2c) = (u8)prnd(0, 1);
  I32(S->w, 0x5c) = prnd(0, 1);
  PTR(S->w, 0x68) = prnd(0, 1) ? S->obj[prnd(0, 3)] : 0;
  *(void *P32 *P32 *)S->dmg = g_vt_pdmg;
  *(void *P32 *P32 *)S->otype = g_vt_ptype;
  for (int i = 0; i < 4; i++) {
    *(void *P32 *P32 *)S->obj[i] = g_vt_pobj;
    PTR(S->obj[i], 0x10) = prnd(0, 2) ? 0 : S->obj[prnd(0, 3)];
    PTR(S->obj[i], 0x24) = S->otype;
    I32(S->obj[i], 0x70) = prnd(-1, 1);
  }
}
static const struct { u32 at, len; } g_preg[] = {
  {0x004b2180, 0x80}, {0x004b2330, 4}, {0x004b2334, 1}, {0x004b24d0, 4}, {0x004a9b78, 4}, {0x004a9b80, 8}, {0x004a9b90, 1}, {0x004a9b92, 4},
  {0x004a9b98, 4}, {0x004a2de8, 1}, {0x004a2dec, 1}, {0x004a2df0, 1}, {0x004a2df4, 1}, {0x004a2df8, 1}, {0x004a2e00, 1}, {0x004a2e04, 8},
  {0x004a2c94, 1}, {0x004a2d90, 1}, {0x004a2da0, 1}, {0x004a2da4, 1}, {0x0049f718, 1}, {0x004a7e38, 8}, {0x004b236c, 8}, {0x004b2398, 1},
  {0x004a9728, 4}, {0x004a26f0, 4}, {0x004a2708, 4}};
enum { NPREG = sizeof g_preg / sizeof g_preg[0] };
static u32 p_op(int op, int s, PSide *S, u32 a) {
#define P1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (stack_zero(), (u32)ORIG(ad, Ty)(__VA_ARGS__)))
#define PV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else { stack_zero(); ORIG(ad, Ty)(__VA_ARGS__); } } while (0)
  typedef void(__fastcall *V1)(u8 *);
  u8 *c = S->ctrl;
  switch (op) {
    case 0: PV(0x00429470, V1, PlayerControl_HandleInput, c); return 0;
    case 1: return P1(0x0042a410, u8(__fastcall *)(u8 *), PlayerControl_Update, c) & 0xff;
    case 2: PV(0x00429390, V1, PlayerControl_ResetInput, c); return 0;
    case 3: PV(0x00429450, void(__thiscall *)(u8 *, u8 *, u8 *), PlayerControl_Init, c, S->fac, S->ship); return 0;
    case 4: return P1(0x00429320, s32(__cdecl *)(void), Joystick_GetThrottlePercent);
    case 5: return poff((void *)P1(0x00429240, u8 *(__thiscall *)(u8 *, u8 *), PlayerControlFactory_Create, S->fac, S->ship));
    case 6: PV(0x0042a4a0, V1, PlayerControl_dtor, c); return 0;
    case 7: return poff((void *)P1(0x00429300, u8 *(__thiscall *)(u8 *, u8), PlayerControl_DeletingDtor, c, (u8)a));
    case 9: PV(0x004291d0, V1, PlayerControlFactory_dtor, S->fac); return 0;
    case 10: return poff((void *)P1(0x004291e0, u8 *(__thiscall *)(u8 *, u8), PlayerControlFactory_DeletingDtor, S->fac, (u8)a));
    case 11: PV(0x00429220, void(__thiscall *)(u8 *, u8 *), PlayerControlFactory_InitFields, S->fac, S->mission); return 0;
    case 12: return P1(0x00429230, u32(__fastcall *)(u8 *), PlayerControlFactory_Kind, S->fac);
  }
  return 0;
}
static int t_player(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)pr_new}, {0x490810, (void *)pr_delete}, {0x410440, (void *)pr_inclear}, {0x4103c0, (void *)pr_inctor},
    {0x432ba0, (void *)pr_pilot}, {0x460890, (void *)pr_kindbase}, {0x460910, (void *)pr_scdtor}, {0x4607d0, (void *)pr_cfdtor},
    {0x491000, (void *)pr_printf}, {0x4868a0, (void *)pr_count}, {0x486a40, (void *)pr_next}, {0x486970, (void *)pr_remove},
    {0x459450, (void *)pr_hud}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5], gsave[0x140], gval[0x140], gres[2][0x140];
  u32 psave[3];
  static const u32 PP[3] = {0x004ab280, 0x004ab3c0, 0x004a41ac};
  u32 n = 0;
  for (int i = 0; i < NPREG; i++) for (u32 j = 0; j < g_preg[i].len; j++) gsave[n++] = *(u8 *)(g_preg[i].at + j);
  for (int i = 0; i < 3; i++) psave[i] = GLOBAL(PP[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  static const u8 scs[] = {0x01, 0x0e, 0x11, 0x12, 0x13, 0x14, 0x15, 0x1e, 0x1f, 0x21, 0x22, 0x26, 0x29, 0x2b, 0x2d, 0x2e, 0x30, 0x32, 0x33, 0x34, 0x35, 0x00, 0x36};
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    int op = it % 20 < 8 ? 0 : it % 20 < 10 ? 1 : it % 20 - 8;
    if (op > 12) op = 0;
    p_build(&g_ps[0]);
    for (int i = 0; i < 64; i++) g_pstream[i] = rng_next();
    rng_fill(gval, n);
    for (u32 i = 0; i < 0x80; i++) gval[i] = (u8)(prnd(0, 7) == 0);   /* keys */
    u32 o = 0x80;
    *(s32 *)(gval + o) = prnd(0, 3) ? prnd(-0x40, 0x40) : (s32)rng_next();
    if (!prnd(0, 3)) *(s32 *)(gval + o) = 0;
    o += 4; gval[o] = (u8)prnd(0, 15); o += 1;            /* buttons */
    *(s32 *)(gval + o) = prnd(-0x40, 0x40); o += 4;
    *(s32 *)(gval + o) = prnd(0, 0x10000); o += 4;          /* 9b78 */
    *(s32 *)(gval + o) = scs[prnd(0, sizeof scs - 1)]; *(u32 *)(gval + o + 4) = (u32)prnd(0, 15); o += 8;
    gval[o] = (u8)prnd(0, 3); o += 1;
    *(u32 *)(gval + o) = rng_next(); o += 4;
    *(s32 *)(gval + o) = prnd(0, 0x10000); o += 4;
    for (int i = 0; i < 6; i++) gval[o++] = (u8)prnd(0, 1);  /* modes */
    if (prnd(0, 1)) { gval[o - 6] = 1; gval[o - 5] = gval[o - 4] = 0; }
    *(s32 *)(gval + o) = prnd(0, 1); *(s32 *)(gval + o + 4) = prnd(-2, 100); o += 8;
    for (int i = 0; i < 5; i++) gval[o++] = (u8)prnd(0, 1);
    *(s32 *)(gval + o) = prnd(-1, 1); *(s32 *)(gval + o + 4) = prnd(0, 3) ? prnd(-5, 0x400) : -1; o += 8;
    *(s32 *)(gval + o) = prnd(0, 0x100); *(s32 *)(gval + o + 4) = prnd(0, 3) ? prnd(0x100, 0x400) : *(s32 *)(gval + o); o += 8;
    gval[o++] = (u8)prnd(0, 3);
    *(s32 *)(gval + o) = prnd(0, 6); o += 4;
    *(s32 *)(gval + o) = prnd(0, 2); *(s32 *)(gval + o + 4) = prnd(0, 3) == 0; o += 8;
    /* HandleInput reads a stack slot uninitialised when the mouse is still
       with button 2 held; under Update that slot differs between the sides */
    if (op == 1 && !*(s32 *)(gval + 0x80)) *(s32 *)(gval + 0x80) = 1;
    s32 ft = prnd(1, 0x80);
    u32 a = rng_next(), r[2];
    const u8 *A = (const u8 *)&g_ps[0]; u8 *Bp = (u8 *)&g_ps[1];
    for (u32 i = 0; i + 4 <= sizeof(PSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(PSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      PSide *S = &g_ps[s];
      g_psd = s; g_pln[s] = 0; g_pheap[s] = 0; g_ppos[s] = 0;
      u32 q = 0;
      for (int i = 0; i < NPREG; i++) for (u32 j = 0; j < g_preg[i].len; j++) *(u8 *)(g_preg[i].at + j) = gval[q++];
      GLOBAL(0x004ab280, s32) = ft; GLOBAL(0x004ab3c0, u8 *P32) = S->ship; GLOBAL(0x004a41ac, u8 *P32) = S->mission;
      r[s] = p_op(op, s, S, a);
      q = 0;
      for (int i = 0; i < NPREG; i++) for (u32 j = 0; j < g_preg[i].len; j++) gres[s][q++] = *(u8 *)(g_preg[i].at + j);
    }
    int ld = g_pln[0] != g_pln[1];
    u32 li = 0;
    for (; !ld && li < g_pln[0] && li < 192; li++) ld = g_plog[0][li] != g_plog[1][li];
    int gd = 0;
    for (u32 i = 0; i < n; i++) if (gres[0][i] != gres[1][i]) { gd = (int)i + 1; break; }
    int md = 0;
    for (u32 i = 0; i < sizeof(PSide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(PSide); j++) {
        u32 p = *(const u32 *)(A + j), qq = *(const u32 *)(Bp + j);
        if (p >= (u32)A && p < (u32)A + sizeof(PSide) && p - (u32)A == qq - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10)
      log_fmt("  op %d step %d sc %x: log %d at %u (%u/%u) globals %x mem %x (%x/%x) ret %x/%x\n", op, it, *(s32 *)(gval + 0x80 + 4 + 1 + 4 + 4), ld, li ? li - 1 : 0,
              g_pln[0], g_pln[1], gd ? gd - 1 : 0, md ? md - 1 : 0, md ? A[md - 1] : 0, md ? Bp[md - 1] : 0, r[0], r[1]);
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  n = 0;
  for (int i = 0; i < NPREG; i++) for (u32 j = 0; j < g_preg[i].len; j++) *(u8 *)(g_preg[i].at + j) = gsave[n++];
  for (int i = 0; i < 3; i++) GLOBAL(PP[i], u32) = psave[i];
  return bad;
}
const Test playerctl_tests[] = {{"players", t_player}, {0}};
#else
const Test playerctl_tests[] = {{0}};
#endif
