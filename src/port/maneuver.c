/* AI maneuvers: each fighter control runs one active maneuver (control
   +0x640), which steers the ship's input until its timer runs out and
   then hands back to the one it interrupted. Ported from the assembly.

   Maneuver: +4 target ref, +8 timer (ends when negative), +0xc destination,
   +0x18 the interrupted maneuver, +0x1c control, +0x20 ship, +0x24 input,
   +0x28 id; then each class's own fields. Input: +4 fire bits (1 guns, 4
   missile), +5 flags (2 track target, 0x10 afterburner, 0x20 ...), +8
   throttle, +0x18 pitch, +0x1c yaw, +0x20 roll. Control: +0x634 skill,
   +0x6e4 the target's radius, +0x6e8 may fire, +0x7ac its target, +0x710
   / +0x711 formation flags. g_AiGeom (0x4b18a4) is the current target
   geometry: +0x1c range. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_dtor ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Ship_GetInput ORIG(0x0046c1d0, u8 *(__fastcall *)(u8 *))
#define Input_SteerToward ORIG(0x004104b0, void(__thiscall *)(u8 *, s32, s32, s32, s32))
#define Maneuver_dtor_ ORIG(0x0043b2e0, void(__fastcall *)(u8 *))
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_AiRange GLOBAL(0x004b18c0, s32)
#define VT_MANEUVER 0x0049c9b0
#define KIND_FIGHTER 0xbeef0002u
#define KIND_CAPITAL 0xbeef0003u
#define M_TARGET(m) PTR(m, 4)
#define M_CTRL(m) PTR(m, 0x1c)
#define M_SHIP(m) PTR(m, 0x20)
#define M_IN(m) PTR(m, 0x24)
static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }

/* the shared steps */
static void push_active(u8 *m) { PTR(m, 0x18) = PTR(M_CTRL(m), 0x640); PTR(M_CTRL(m), 0x640) = m; }
static void pop_active(u8 *m) { PTR(M_CTRL(m), 0x640) = PTR(m, 0x18); PTR(m, 0x18) = 0; }
static void end_if_expired(u8 *m) { if ((s16)(I32(m, 8) >> 16) < 0) pop_active(m); }
static void start(u8 *m) { U8(M_IN(m), 5) &= 0xfd; ((void(__thiscall *)(u8 *))VT(m)[2])(m); }
static void steer_to(u8 *m, const s32 *p, s32 f) { Input_SteerToward(M_IN(m), p[0], p[1], p[2], f); }
/* the target is ahead of the ship (by its up axis, as in the original) */
static s32 ahead(u8 *m, u8 *t) {
  s32 d[3], dot;
  for (int k = 0; k < 3; k++) d[k] = I32(t, 0x28 + 4 * k) - I32(M_SHIP(m), 0x28 + 4 * k);
  Vec3_DotTo(&dot, d, (s32 *)(M_SHIP(m) + 0x40));
  return dot;
}
static s32 rnd_mask(s32 n) { return crt_rand() & n; }   /* rand() % (n + 1), rand() being non-negative */

u8 *__thiscall Maneuver_ctor(u8 *m, u8 *c) {                                                      /* 0043b290 */
  *(u32 *)m = VT_MANEUVER;
  PTR(m, 0x1c) = c;
  PTR(m, 4) = 0;
  PTR(m, 0x20) = PTR(c, 4);
  PTR(m, 0x24) = Ship_GetInput(PTR(c, 4));
  U8(m, 0x28) = 0;
  return m;
}
u8 *__thiscall Maneuver_DeletingDtor(u8 *m, u8 flags) {                                           /* 0043b2c0 */
  Maneuver_dtor_(m);
  if (flags & 1) op_delete(m);
  return m;
}
void __fastcall Maneuver_dtor(u8 *m) { *(u32 *)m = VT_MANEUVER; ObjRef_dtor(m + 4); }             /* 0043b2e0 */

/* ---- fly to a point (or an object's position) */
void __thiscall ManeuverFlyTo_Begin(u8 *m, u8 *o, s32 t) {                                        /* 0043b2f0 */
  push_active(m);
  if (o) cp3((s32 *)(m + 0xc), (s32 *)(o + 0x28));
  I32(m, 8) = t;
  start(m);
}
void __fastcall ManeuverFlyTo_Update(u8 *m) {                                                     /* 0043b340 */
  I32(m, 8) -= g_FrameTime;
  steer_to(m, (s32 *)(m + 0xc), 1);
  end_if_expired(m);
}
/* ---- afterburn straight ahead; the roll rate is 0 (negated at random), as in the original */
void __thiscall ManeuverAfterburn_Begin(u8 *m, u8 *o, s32 t) {                                    /* 0043b8c0 */
  (void)o;
  push_active(m);
  I32(m, 8) = t;
  ObjRef_Set(m + 4, 0);
  I32(m, 0x2c) = 0;
  if (crt_rand() & 1) I32(m, 0x2c) = -I32(m, 0x2c);
  start(m);
}
void __fastcall ManeuverAfterburn_Update(u8 *m) {                                                 /* 0043b930 */
  I32(m, 8) -= g_FrameTime;
  I32(M_IN(m), 8) = 100;
  U8(M_IN(m), 5) |= 0x10;
  I32(M_IN(m), 0x20) = I32(m, 0x2c);
  if ((s16)(I32(m, 8) >> 16) < 0) {
    if ((u32)I32(M_SHIP(m), 0xd0) == KIND_FIGHTER) { U8(M_CTRL(m), 0x711) = 0; U8(M_CTRL(m), 0x710) = 0; }
    pop_active(m);
  }
}
u32 __thiscall ManeuverAfterburn_Score(u8 *m, u8 *o) { (void)m; (void)o; return 0; }              /* 0043b9a0 */
/* ---- break: turn and roll hard (rates by skill) while the attacker is behind */
void __thiscall ManeuverBreak_Begin(u8 *m, u8 *o, s32 t) {                                        /* 0043b9b0 */
  (void)t;
  push_active(m);
  I32(m, 8) = 0x100;
  ObjRef_Set(m + 4, o);
  U8(m, 0x34) = 0;
  s32 roll, pitch, burn;
  u8 skill = U8(M_CTRL(m), 0x634);
  if (skill == 0) { roll = rnd_mask(3); pitch = rnd_mask(3); burn = rnd_mask(7) == 0; }
  else if (skill == 1) { roll = rnd_mask(3) + 1; pitch = rnd_mask(3) + 1; burn = rnd_mask(3) == 0; }
  else { roll = crt_rand() % 3 + 3; pitch = crt_rand() % 3 + 3; burn = rnd_mask(1) == 0; }
  if (burn) U8(m, 0x34) = 1;
  I32(m, 0x2c) = roll << 12;
  I32(m, 0x30) = pitch << 11;
  if (crt_rand() & 1) I32(m, 0x2c) = -I32(m, 0x2c);
  start(m);
}
void __fastcall ManeuverBreak_Update(u8 *m) {                                                     /* 0043baf0 */
  I32(m, 8) -= g_FrameTime;
  u8 *t = M_TARGET(m);
  if (t) {
    u8 *in = M_IN(m);
    if (ahead(m, t) >= 0) {
      /* got round: chase it */
      if ((u32)I32(M_SHIP(m), 0xd0) == KIND_FIGHTER) { if (PTR(M_CTRL(m), 0x7ac) == M_TARGET(m)) U8(in, 5) |= 2; }
      else U8(in, 5) &= 0xfd;
      steer_to(m, (s32 *)(M_TARGET(m) + 0x28), 0);
    } else {
      I32(in, 0x18) = FM(I32(m, 0x30), g_FrameTime);
      I32(M_IN(m), 0x20) = FM(I32(m, 0x2c), g_FrameTime);
      in = M_IN(m);
      U8(in, 5) = (u8)(((U8(m, 0x34) << 4) ^ U8(in, 5)) & 0x10) ^ U8(in, 5);
      if (U8(M_CTRL(m), 0x634)) I32(M_IN(m), 8) = 100;
      else {
        /* a novice matches the attacker's throttle (at least 30) */
        I32(M_IN(m), 8) = I32(Ship_GetInput(M_TARGET(m)), 8) + 10;
        if (I32(M_IN(m), 8) < 0x1e) I32(M_IN(m), 8) = 0x1e;
      }
    }
  }
  end_if_expired(m);
}
u32 __thiscall ManeuverBreak_Score(u8 *m, u8 *o) { (void)m; (void)o; return 1; }                  /* 0043bc60 */
/* ---- clear a capital ship: run past it on afterburner until well clear (no timer) */
void __thiscall ManeuverAvoidCapital_Begin(u8 *m, u8 *o, s32 t) {                                 /* 0043bc70 */
  (void)t;
  push_active(m);
  I32(m, 8) = 0x800;
  ObjRef_Set(m + 4, o);
  start(m);
}
void __fastcall ManeuverAvoidCapital_Update(u8 *m) {                                              /* 0043bcc0 */
  s32 gap = 0x1388;
  u8 *t = M_TARGET(m);
  if (t) {
    if (ahead(m, t) >= 0) {
      steer_to(m, (s32 *)(M_TARGET(m) + 0x28), 0);
      if (PTR(M_CTRL(m), 0x7ac) == M_TARGET(m)) U8(M_IN(m), 4) |= 4;
    } else {
      I32(M_IN(m), 0x18) = 0;
      I32(M_IN(m), 0x20) = 0;
      I32(M_IN(m), 8) = 100;
      U8(M_IN(m), 5) |= 0x10;
    }
    s32 d[3];
    for (int k = 0; k < 3; k++) d[k] = I32(M_TARGET(m), 0x28 + 4 * k) - I32(M_SHIP(m), 0x28 + 4 * k);
    gap = (Vec3_ApproxLength(d[0], d[1], d[2]) >> 8) - I32(M_CTRL(m), 0x6e4);
  }
  if (gap >= 0xfa0) pop_active(m);
}
u32 __thiscall ManeuverAvoidCapital_Score(u8 *m, u8 *o) { (void)m; (void)o; return 1; }           /* 0043bdf0 */
/* ---- attack run: fly at the target's position, firing guns when close and ahead */
void __thiscall ManeuverId0B_Begin(u8 *m, u8 *o, s32 t) {                                         /* 0043be00 */
  push_active(m);
  if (o) {
    ObjRef_Set(m + 4, o);
    cp3((s32 *)(m + 0xc), (s32 *)(o + 0x28));
  } else {
    ObjRef_Set(m + 4, PTR(M_CTRL(m), 0x7ac));
    if (!M_TARGET(m)) { pop_active(m); return; }
    cp3((s32 *)(m + 0xc), (s32 *)(M_TARGET(m) + 0x28));
  }
  I32(m, 8) = t;
  start(m);
}
void __fastcall ManeuverId0B_Update(u8 *m) {                                                      /* 0043bea0 */
  I32(m, 8) -= g_FrameTime;
  if (M_TARGET(m)) {
    steer_to(m, (s32 *)(m + 0xc), 1);
    if ((u32)I32(M_SHIP(m), 0xd0) == KIND_FIGHTER && U8(M_CTRL(m), 0x6e8) && ahead(m, M_TARGET(m)) >= 0
        && g_AiRange - I32(M_CTRL(m), 0x6e4) <= 0xbb8 && (crt_rand() & 1))
      U8(M_IN(m), 4) |= 1;
  }
  end_if_expired(m);
}
u32 __thiscall ManeuverId0B_Score(u8 *m, u8 *o) { (void)m; return o && g_AiRange > 0x1770 ? 10 : 0; }  /* 0043bfa0 */
#define g_AiGeom0 GLOBAL(0x004b18a4, s32)
#define g_AiGeomC GLOBAL(0x004b18b0, s32)
#define Vec3_Normalize2 ORIG(0x0046dc20, void(__fastcall *)(s32 *))
static s32 iabs(s32 v) { return v < 0 ? -v : v; }
/* ---- wander to a random point 0x2710 units away until a target turns up */
void __thiscall ManeuverWander_Begin(u8 *m, u8 *o, s32 t) {                                       /* 0043bfc0 */
  (void)t;
  push_active(m);
  I32(m, 8) = 0x2200;
  ObjRef_Set(m + 4, o);
  s32 *d = (s32 *)(m + 0xc);
  for (int k = 0; k < 3; k++) d[k] = (crt_rand() % 0x4e20 - 0x2710) << 8;
  Vec3_Normalize2(d);
  for (int k = 0; k < 3; k++) d[k] = FM(d[k], 0x271000);
  for (int k = 0; k < 3; k++) d[k] += I32(M_SHIP(m), 0x28 + 4 * k);
  start(m);
}
void __fastcall ManeuverWander_Update(u8 *m) {                                                    /* 0043c0b0 */
  I32(m, 8) -= g_FrameTime;
  steer_to(m, (s32 *)(m + 0xc), 1);
  I32(M_IN(m), 0x18) = FM(I32(M_IN(m), 0x18), g_FrameTime);
  I32(M_IN(m), 0x1c) = FM(I32(M_IN(m), 0x1c), g_FrameTime);
  I32(M_IN(m), 8) = 0x3c;
  U8(M_IN(m), 5) &= 0xef;
  s32 d[3];
  for (int k = 0; k < 3; k++) d[k] = I32(m, 0xc + 4 * k) - I32(M_SHIP(m), 0x28 + 4 * k);
  s32 dist = Vec3_ApproxLength(d[0], d[1], d[2]) >> 8;
  u8 found = (u32)I32(M_SHIP(m), 0xd0) == KIND_FIGHTER && PTR(M_CTRL(m), 0x7ac);
  if ((s16)(I32(m, 8) >> 16) < 0 || dist < 0x258 || found) pop_active(m);
}
u32 __thiscall ManeuverWander_Score(u8 *m, u8 *o) { (void)m; return o ? 0 : 10; }                  /* 0043c1c0 */
/* ---- jink: fixed pitch and roll rates by skill (the roll side at random) */
void __thiscall ManeuverJink_Begin(u8 *m, u8 *o, s32 t) {                                         /* 0043c1e0 */
  (void)t;
  push_active(m);
  if (o) ObjRef_Set(m + 4, o);
  else {
    ObjRef_Set(m + 4, PTR(M_CTRL(m), 0x7ac));
    if (!M_TARGET(m)) { pop_active(m); return; }
  }
  U8(m, 0x3c) = 0;
  u32 skill = U8(M_CTRL(m), 0x634);
  static const s32 roll[3][3] = {{0, 0, 0x1900}, {0x4100, 0x1400, 0}, {0x5f00, 0x5500, 0x4000}};
  static const s32 pitch[3][3] = {{0, 0, 0x1900}, {0, 0x2d00, 0x1900}, {0x1e00, 0x3700, 0x1900}};
  if (skill <= 2) I32(m, 0x30) = roll[skill][crt_rand() % 3];
  if (skill <= 2) I32(m, 0x2c) = pitch[skill][crt_rand() % 3];
  if (!I32(m, 0x30)) I32(m, 0x2c) = 0;
  u8 sk = U8(M_CTRL(m), 0x634);
  if (sk && (sk != 1 || rnd_mask(7) == 0)) U8(m, 0x3c) = 1;
  I32(m, 0x34) = 0;
  if (rnd_mask(1) == 0) I32(m, 0x30) = -I32(m, 0x30);
  I32(m, 8) = 0x1000;
  ((void(__thiscall *)(u8 *))VT(m)[2])(m);
}
void __fastcall ManeuverJink_Update(u8 *m) {                                                      /* 0043c4d0 */
  I32(m, 8) -= g_FrameTime;
  s32 range = M_TARGET(m) ? g_AiRange : 0xed8;
  I32(M_IN(m), 8) = 100;
  u8 *in = M_IN(m);
  U8(in, 5) = (u8)(((U8(m, 0x3c) << 4) ^ U8(in, 5)) & 0x10) ^ U8(in, 5);
  if (range <= 0x834 && iabs(g_AiGeomC) > 0x96) {
    I32(M_IN(m), 0x18) = I32(m, 0x2c);
    I32(M_IN(m), 0x20) = I32(m, 0x30);
  } else {
    I32(M_IN(m), 0x18) = FM(I32(m, 0x2c), g_FrameTime);
    I32(M_IN(m), 0x20) = FM(I32(m, 0x30), g_FrameTime);
  }
  I32(M_IN(m), 0x1c) = 0;
  if ((s16)(I32(m, 8) >> 16) < 0 || (M_TARGET(m) && range >= 0xce4)) pop_active(m);
}
u32 __thiscall ManeuverJink_Score(u8 *m, u8 *o) {                                                  /* 0043c5c0 */
  (void)m;
  if (!o || g_AiRange > 0xaf0) return 0;
  if (iabs(g_AiGeomC) <= 0x82) return 6;
  return g_AiGeom0 > 0x28 ? 0 : 10;
}
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define Mission_GetWingmanSlot ORIG(0x0044f1b0, u8(__thiscall *)(u8 *, u8 *))
#define Mission_CarrierPos ORIG(0x00450e30, s32 *(__thiscall *)(u8 *, s32 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
/* a random point 0x2710 units from the ship */
static void random_dest(u8 *m) {
  s32 *d = (s32 *)(m + 0xc);
  for (int k = 0; k < 3; k++) d[k] = (crt_rand() % 0x4e20 - 0x2710) << 8;
  Vec3_Normalize2(d);
  for (int k = 0; k < 3; k++) d[k] = FM(d[k], 0x271000);
  for (int k = 0; k < 3; k++) d[k] += I32(M_SHIP(m), 0x28 + 4 * k);
}
/* ---- launch: full burn out of the carrier, then a climbing turn away */
void __thiscall ManeuverLaunch_Begin(u8 *m, u8 *o, s32 t) {                                       /* 0043c610 */
  (void)o; (void)t;
  push_active(m);
  I32(m, 8) = 0x300;
  ObjRef_Set(m + 4, 0);
  start(m);
}
void __fastcall ManeuverLaunch_Update(u8 *m) {                                                    /* 0043c660 */
  s32 c[3], d[3], len;
  cp3(c, Mission_CarrierPos(g_Mission, d));
  for (int k = 0; k < 3; k++) d[k] = I32(M_SHIP(m), 0x28 + 4 * k) - c[k];
  s32 dd[3];
  cp3(dd, d);
  if (*Vec3_Length(dd, &len) <= 0x51400) {
    I32(M_IN(m), 8) = 100;
    U8(M_IN(m), 5) |= 0x10;
  } else {
    I32(m, 8) -= g_FrameTime;
    if (I32(m, 8) <= 0x100) {
      I32(M_IN(m), 8) = 0;
      U8(M_IN(m), 5) &= 0xef;
      I32(M_IN(m), 0x1c) = g_FrameTime * 40;
      I32(M_IN(m), 0x20) = -(g_FrameTime * 35);
    } else if (I32(m, 8) <= 0x300) {
      I32(M_IN(m), 8) = 0x50;
      U8(M_IN(m), 5) &= 0xef;
      I32(M_IN(m), 0x1c) = -(g_FrameTime * 22);
      I32(M_IN(m), 0x20) = g_FrameTime * 25;
    }
  }
  end_if_expired(m);
}
u32 __thiscall ManeuverLaunch_Score(u8 *m, u8 *o) { (void)m; (void)o; return 1; }                 /* 0043c7b0 */
/* ---- land: drift slowly toward a random point (the carrier takes over) */
void __thiscall ManeuverLand_Begin(u8 *m, u8 *o, s32 t) {                                         /* 0043c7c0 */
  (void)t;
  push_active(m);
  I32(m, 8) = 0x400;
  ObjRef_Set(m + 4, o);
  random_dest(m);
  start(m);
}
void __fastcall ManeuverLand_Update(u8 *m) {                                                      /* 0043c8b0 */
  I32(m, 8) -= g_FrameTime;
  steer_to(m, (s32 *)(m + 0xc), 1);
  I32(M_IN(m), 8) = 0x28;
  U8(M_IN(m), 5) &= 0xef;
  end_if_expired(m);
}
u32 __thiscall ManeuverLand_Score(u8 *m, u8 *o) { (void)m; (void)o; return 1; }                   /* 0043c910 */
/* ---- form up on the player at the wingman slot's offset (no timer) */
void __thiscall ManeuverFormUp_Begin(u8 *m, u8 *o, s32 t) {                                       /* 0043c920 */
  (void)o; (void)t;
  push_active(m);
  I32(m, 8) = 0x400;
  ObjRef_Set(m + 4, g_Player);
  u32 slot = Mission_GetWingmanSlot(g_Mission + 0x3b, M_SHIP(m));
  static const s32 off[3][3] = {{0x1f400, -0xc800, -0x5000}, {-0x1f400, -0xc800, -0x5000}, {0, -0x1f400, 0x5000}};
  if (slot >= 1 && slot <= 3) cp3((s32 *)(m + 0x30), off[slot - 1]);
  start(m);
}
void __fastcall ManeuverFormUp_Update(u8 *m) {                                                    /* 0043ca20 */
  I32(m, 8) -= g_FrameTime;
  u8 *t = M_TARGET(m);
  if (!t) return;
  s32 off[3];
  cp3(off, (s32 *)(m + 0x30));
  Vec3_MulMatrixT(off, t + 0x34);
  if (ahead(m, M_TARGET(m)) >= 0 || g_AiGeom0 >= 0x23 || g_AiRange > 0x4b0) {
    s32 p[3];
    for (int k = 0; k < 3; k++) p[k] = I32(M_TARGET(m), 0x28 + 4 * k) + off[k];
    steer_to(m, p, 1);
    I32(M_IN(m), 8) = 0x96;
    if (g_AiRange >= 0xfa0) U8(M_IN(m), 5) |= 0x10;
    else if (g_AiRange <= 0x3e8) {
      I32(M_IN(m), 8) = I32(Ship_GetInput(M_TARGET(m)), 8);
      I32(M_IN(m), 8) += 0x28;
    }
  }
  if (g_AiRange <= 0x2bc) { U8(M_CTRL(m), 0x710) = 1; pop_active(m); }
}
u32 __thiscall ManeuverFormUp_Score(u8 *m, u8 *o) { (void)m; (void)o; return 1; }                 /* 0043cb90 */
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, void(__fastcall *)(u8 *))
#define Vec3_Normalize ORIG(0x0046dc80, void(__fastcall *)(s32 *))
#define Mission_DepartPoint ORIG(0x00450d60, s32 *(__thiscall *)(u8 *, s32 *, u8 *))
#define VT_WINGFORM 0x0049c9c0
/* ---- fly in close formation on the player: the ship slides toward its
   slot and copies the leader's throttle, afterburner and orientation as
   the average of the last 32 samples (one per 0x20 time units) */
void __thiscall ManeuverWingForm_Begin(u8 *m, u8 *o, s32 t) {                                     /* 0043cba0 */
  (void)o; (void)t;
  push_active(m);
  ObjRef_Set(m + 4, g_Player);
  u32 slot = Mission_GetWingmanSlot(g_Mission + 0x3b, M_SHIP(m));
  static const s32 off[3][3] = {{0x1f400, -0xc800, -0x5000}, {-0x1f400, -0xc800, -0x5000}, {0, -0x1f400, 0x5000}};
  if (slot >= 1 && slot <= 3) cp3((s32 *)(m + 0x2c), off[slot - 1]);
  I32(m, 0x38) = 0; I32(m, 0x3c) = 0; I32(m, 0x44) = 0;
  U8(m, 0x48) = 0; U8(m, 0x49) = 0; U8(m, 0x4a) = 0;
  if (!PTR(m, 0x40)) {
    u8 *p = op_new(0x480);
    if (p) { for (int i = 0; i < 32; i++) Matrix3_ctor(p + 0x24 * i); }
    PTR(m, 0x40) = p;
  }
  for (int i = 0; i < 32; i++) Matrix3_Copy(PTR(m, 0x40) + 0x24 * i, M_SHIP(m) + 0x34);   /* unchecked, as in the original */
  I32(m, 0x38) = 0; I32(m, 0x3c) = 0;
  start(m);
}
void __fastcall ManeuverWingForm_Update(u8 *m) {                                                  /* 0043cd10 */
  if (M_TARGET(m)) {
    s32 mt[9];
    Matrix3_ctor((u8 *)mt);
    u8 *in = M_IN(m);
    I32(in, 8) = I32(m, 0x44);
    in = M_IN(m); U8(in, 5) = (u8)(((U8(m, 0x48) << 4) ^ U8(in, 5)) & 0x10) ^ U8(in, 5);
    in = M_IN(m); U8(in, 5) = (u8)(((U8(m, 0x49) << 6) ^ U8(in, 5)) & 0x40) ^ U8(in, 5);
    in = M_IN(m); U8(in, 5) = (u8)(((U8(m, 0x4a) << 7) ^ U8(in, 5)) & 0x7f) ^ (u8)(U8(m, 0x4a) << 7);
    s32 off[3], d[3], dot, len;
    cp3(off, (s32 *)(m + 0x2c));
    Vec3_MulMatrixT(off, M_TARGET(m) + 0x34);
    for (int k = 0; k < 3; k++) d[k] = I32(M_TARGET(m), 0x28 + 4 * k) + off[k] - I32(M_SHIP(m), 0x28 + 4 * k);
    if (*Vec3_DotTo(&dot, d, (s32 *)(M_SHIP(m) + 0x40)) < 0) {
      I32(M_IN(m), 8) = 0;
      U8(M_IN(m), 5) &= 0xef;
    } else {
      s32 step = *Vec3_Length(d, &len) >> 2;
      if (step > 0x5000) step = 0x5000;
      Vec3_Normalize(d);
      step = FM(step, g_FrameTime);
      for (int k = 0; k < 3; k++) d[k] = FM(d[k], step);
      for (int k = 0; k < 3; k++) I32(M_SHIP(m), 0x28 + 4 * k) += d[k];
    }
    if (I32(m, 0x3c) >= 0x20) {
      I32(m, 0x44) = I32(Ship_GetInput(M_TARGET(m)), 8);
      U8(m, 0x48) = (U8(Ship_GetInput(M_TARGET(m)), 5) & 0x10) >> 4;
      U8(m, 0x49) = (U8(Ship_GetInput(M_TARGET(m)), 5) & 0x40) >> 6;
      U8(m, 0x4a) = U8(Ship_GetInput(M_TARGET(m)), 5) >> 7;
      while (I32(m, 0x3c) >= 0x20) {
        Matrix3_Copy(PTR(m, 0x40) + 0x24 * I32(m, 0x38), M_TARGET(m) + 0x34);
        I32(m, 0x38) = (I32(m, 0x38) + 1) & 0x1f;
        I32(m, 0x3c) -= 0x20;
      }
    }
    I32(m, 0x3c) += g_FrameTime;
    Matrix3_Copy((u8 *)mt, PTR(m, 0x40));
    for (int i = 1; i < 32; i++) for (int j = 0; j < 9; j++) mt[j] += I32(PTR(m, 0x40), 0x24 * i + 4 * j);
    for (int j = 0; j < 9; j++) mt[j] >>= 5;
    Matrix3_Orthonormalize((u8 *)mt);
    Matrix3_Copy(M_SHIP(m) + 0x34, (u8 *)mt);
    if (g_AiRange < 0xa0) I32(M_IN(m), 8) = 0;
  }
  if (g_AiRange > 0x2bc) { U8(M_CTRL(m), 0x710) = 0; pop_active(m); }
}
u32 __thiscall ManeuverWingForm_Score(u8 *m, u8 *o) { (void)m; (void)o; return 1; }               /* 0043d030 */
void __fastcall ManeuverWingForm_dtor(u8 *m) {                                                    /* 0043d040 */
  *(u32 *)m = VT_WINGFORM;
  if (PTR(m, 0x40)) { op_delete(PTR(m, 0x40)); PTR(m, 0x40) = 0; }
  Maneuver_dtor_(m);
}
u8 *__thiscall ManeuverWingForm_DeletingDtor(u8 *m, u8 flags) {                                   /* 0043d070 */
  ORIG(0x0043d040, void(__fastcall *)(u8 *))(m);
  if (flags & 1) op_delete(m);
  return m;
}
/* ---- depart: fly to the mission's departure point until far from the player (no timer) */
void __thiscall ManeuverDepart_Begin(u8 *m, u8 *o, s32 t) {                                       /* 0043d090 */
  (void)o;
  push_active(m);
  I32(m, 8) = t;
  s32 tmp[3];
  cp3((s32 *)(m + 0xc), Mission_DepartPoint(g_Mission, tmp, M_SHIP(m)));
  start(m);
}
void __fastcall ManeuverDepart_Update(u8 *m) {                                                    /* 0043d0f0 */
  I32(m, 8) -= g_FrameTime;
  steer_to(m, (s32 *)(m + 0xc), 1);
  s32 d[3];
  for (int k = 0; k < 3; k++) d[k] = I32(M_SHIP(m), 0x28 + 4 * k) - I32(g_Player, 0x28 + 4 * k);
  if (Vec3_ApproxLength(d[0], d[1], d[2]) >= 0x4e2000) {
    if ((u32)I32(M_SHIP(m), 0xd0) == KIND_FIGHTER) U8(M_CTRL(m), 0x716) = 0;
    pop_active(m);
  }
}
u32 __thiscall ManeuverDepart_Score(u8 *m, u8 *o) { (void)m; (void)o; return 1; }                 /* 0043d1a0 */
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const u8 *))
/* ---- Id0D: a four-stage attack run.  Stage 0 closes on the control's
   aim point (ace pilots instead loop on the spot); stage 1 picks a flank
   offset; stage 2 flies to it; stage 3 holds the throttle until clear */
void __thiscall ManeuverId0D_Begin(u8 *m, u8 *o, s32 t) {                                         /* 0043d1b0 */
  (void)t;
  push_active(m);
  I32(m, 8) = 0x1400;
  ObjRef_Set(m + 4, o ? o : PTR(M_CTRL(m), 0x7ac));
  I32(m, 0x38) = 0;
  I32(m, 0x2c) = rnd_mask(1) << 8;
  I32(m, 0x34) = 0;
  I32(m, 0x30) = rnd_mask(1) << 8;
  ((void(__thiscall *)(u8 *))VT(m)[2])(m);
}
static void id0d_fly_offset(u8 *m) {
  s32 off[3], p[3];
  cp3(off, (s32 *)(m + 0x2c));
  Vec3_MulMatrixT(off, M_TARGET(m) + 0x34);
  for (int k = 0; k < 3; k++) p[k] = I32(M_TARGET(m), 0x28 + 4 * k) + off[k];
  U8(M_IN(m), 5) &= 0xfd;
  steer_to(m, p, 1);
  I32(M_IN(m), 8) = 100;
}
void __fastcall ManeuverId0D_Update(u8 *m) {                                                      /* 0043d250 */
  I32(m, 8) -= g_FrameTime;
  u8 *t = M_TARGET(m);
  if (t) switch (I32(m, 0x38)) {
  case 0:
    if (iabs(g_AiGeomC) > 0x1e && U8(M_CTRL(m), 0x634) == 2) {
      I32(M_IN(m), 8) = 0;
      if (I32(m, 0x2c)) I32(M_IN(m), 0x1c) = 0x6400;
      else I32(M_IN(m), 0x18) = 0x6400;
      if (I32(m, 0x30)) {
        I32(M_IN(m), 0x1c) = -I32(M_IN(m), 0x1c);
        I32(M_IN(m), 0x18) = -I32(M_IN(m), 0x18);
      }
    } else {
      U8(M_IN(m), 5) |= 2;
      steer_to(m, (s32 *)(M_CTRL(m) + 0x644), 1);
      I32(M_IN(m), 8) = 0x1e;
    }
    if (g_AiRange <= 0x3e8) {
      if (iabs(g_AiGeom0) < 0x14) { I32(m, 0x38)++; I32(m, 0x2c) = 0; I32(m, 0x30) = 0; }
      if (U8(M_SHIP(m), 0x87)) U8(M_IN(m), 4) |= 4;
    }
    break;
  case 1: {
    /* the target's absolute position, not its offset, goes through the ship's matrix */
    s32 p[3];
    cp3(p, (s32 *)(t + 0x28));
    Vec3_MulMatrix(p, M_SHIP(m) + 0x34);
    if (rnd_mask(1)) I32(m, 0x2c) = p[0] >= 0 ? 0x3e800 : -0x3e800;
    else I32(m, 0x34) = p[2] >= 0 ? -0x3e800 : 0x3e800;
    I32(m, 0x30) = -0x32000;
    id0d_fly_offset(m);
    I32(m, 0x38)++;
    break;
  }
  case 2:
    id0d_fly_offset(m);
    if (iabs(g_AiGeomC) >= 0x5a) I32(m, 0x38)++;
    break;
  case 3: {
    /* the original turns an offset by the target's matrix and drops it */
    s32 off[3];
    I32(m, 0x2c) = 0; I32(m, 0x30) = -0x7d000;
    cp3(off, (s32 *)(m + 0x2c));
    Vec3_MulMatrixT(off, t + 0x34);
    I32(M_IN(m), 8) = 100;
    if (g_AiRange >= 0x708) { pop_active(m); return; }
    break;
  }
  }
  u8 clear = I32(m, 0x38) && g_AiGeom0 <= 0x28 && iabs(g_AiGeomC) >= 0x91;
  if ((s16)(I32(m, 8) >> 16) < 0 || clear) pop_active(m);
}
u32 __thiscall ManeuverId0D_Score(u8 *m, u8 *o) {                                                  /* 0043d600 */
  if (!o || g_AiRange > 0x1770) return 0;
  if (U8(M_SHIP(m), 0x87) && g_AiRange < 0xaf0) return 0;
  if (g_AiGeom0 > 0x28) return 0;
  if (iabs(g_AiGeomC) <= 0x3c) return 10;
  return g_AiRange >= 0xaf0 ? 10 : 4;
}
#define FixedMul_To ORIG(0x00427dd0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Vec3_ctor ORIG(0x00406030, s32 *(__fastcall *)(s32 *))
#define g_AiRelVec ((s32 *)0x004b1898)
#define Vec3_ScaleS16 ORIG(0x0043dab0, s32 *(__cdecl *)(s32 *, const s32 *, s16))
/* ---- Id0E: close on the aim point, then swing out 0x7d0 units to the side
   the target is not on (along the ship's right or up axis) plus 0x9c4 ahead.
   It has no timer: it ends once 0x320 units clear in stage 3 */
void __thiscall ManeuverId0E_Begin(u8 *m, u8 *o, s32 t) {                                         /* 0043d670 */
  push_active(m);
  I32(m, 8) = t;
  ObjRef_Set(m + 4, o ? o : PTR(M_CTRL(m), 0x7ac));
  I32(m, 0x38) = 0;
  ((void(__thiscall *)(u8 *))VT(m)[2])(m);
}
s32 *__cdecl Vec3_ScaleS16_(s32 *out, const s32 *v, s16 s) {                                     /* 0043dab0 */
  s32 f = (s32)s << 8, r[3];
  for (int k = 0; k < 3; k++) r[k] = FM(v[k], f);
  cp3(out, r);
  return out;
}
static void id0e_steer(u8 *m) {
  s32 p[3];
  U8(M_IN(m), 5) &= 0xfd;
  for (int k = 0; k < 3; k++) p[k] = I32(M_TARGET(m), 0x28 + 4 * k) + I32(m, 0x2c + 4 * k);
  steer_to(m, p, 1);
}
void __fastcall ManeuverId0E_Update(u8 *m) {                                                      /* 0043d6c0 */
  if (!M_TARGET(m)) return;
  s32 l[3];
  cp3(l, g_AiRelVec);
  Vec3_MulMatrix(l, M_SHIP(m) + 0x34);
  switch (I32(m, 0x38)) {
  case 0:
    U8(M_IN(m), 5) |= 2;
    steer_to(m, (s32 *)(M_CTRL(m) + 0x644), 1);
    if (g_AiRange <= 0xbb8) I32(m, 0x38)++;
    break;
  case 1: {
    s32 off[3], r, s, fw[3];
    const s32 *row;
    if (iabs(l[2] >> 8) < iabs(l[0] >> 8)) {
      row = (s32 *)(M_SHIP(m) + 0x34);
      if ((s32)(l[0] & 0xffffff00) > 0) {
        off[0] = FM(row[0], -0x7d000);
        s = -0x7d000; off[1] = *FixedMul_To(&r, row + 1, &s);
        s = -0x7d000; off[2] = *FixedMul_To(&r, row + 2, &s);
        goto have;
      }
    } else {
      row = (s32 *)(M_SHIP(m) + 0x4c);
      if ((s32)(l[2] & 0xffffff00) <= 0) Vec3_ctor(off);
      else {
        for (int k = 0; k < 3; k++) { s = -0x7d000; off[k] = *FixedMul_To(&r, row + k, &s); }
        goto have;
      }
    }
    for (int k = 0; k < 3; k++) { s = 0x7d000; off[k] = *FixedMul_To(&r, row + k, &s); }
  have:
    cp3((s32 *)(m + 0x2c), off);
    Vec3_ScaleS16(fw, (s32 *)(M_SHIP(m) + 0x40), 0x9c4);
    for (int k = 0; k < 3; k++) I32(m, 0x2c + 4 * k) += fw[k];
    id0e_steer(m);
    I32(m, 0x38)++;
    break;
  }
  case 2:
    id0e_steer(m);
    if (iabs(g_AiGeomC) >= 0x5a) I32(m, 0x38)++;
    break;
  case 3:
    I32(M_IN(m), 8) = 100;
    if (g_AiRange >= 0x320) pop_active(m);
    break;
  }
}
u32 __thiscall ManeuverId0E_Score(u8 *m, u8 *o) {                                                  /* 0043db20 */
  u8 r = 0;
  if (!o) return 0;
  if (g_AiRange <= 0x1770 && g_AiRange >= 0xaf0 && g_AiGeom0 <= 0x28) r = 10;
  if (U8(M_SHIP(m), 0x87)) r = 0;
  return r;
}
/* ---- pursue: chase the control's aim point, matching the player's throttle */
void __thiscall ManeuverPursue_Begin(u8 *m, u8 *o, s32 t) {                                       /* 0043db70 */
  push_active(m);
  I32(m, 8) = t;
  ObjRef_Set(m + 4, o ? o : PTR(M_CTRL(m), 0x7ac));
  U8(M_IN(m), 5) &= 0xdf;
  U8(M_IN(m), 5) |= 2;
  ((void(__thiscall *)(u8 *))VT(m)[2])(m);
}
void __fastcall ManeuverPursue_Update(u8 *m) {                                                    /* 0043dbc0 */
  I32(m, 8) -= g_FrameTime;
  if (M_TARGET(m)) {
    steer_to(m, (s32 *)(M_CTRL(m) + 0x644), 1);
    u8 *t = M_TARGET(m);
    s32 thr;
    if (t == g_Player) {
      thr = I32(Ship_GetInput(t), 8);
      if (thr >= 100) thr += 0x14;
    } else {
      thr = I32(M_IN(m), 8);
      if ((u32)I32(t, 0xd0) != KIND_CAPITAL && thr < 0x28) thr = 0x28;
    }
    if (g_AiRange > 0xbb8) thr = 0xa0;   /* always overridden by the next test */
    if (g_AiRange > 0x708) thr = 0x78;
    if (g_AiRange <= 0x320) thr -= 0x14;
    I32(M_IN(m), 8) = thr;
  }
  end_if_expired(m);
}
u32 __thiscall ManeuverPursue_Score(u8 *m, u8 *o) {                                                /* 0043dca0 */
  (void)m;
  return o && g_AiRange <= 0x1770 && g_AiGeom0 > 0x28 ? 10 : 0;
}
/* ---- Id0C: a timed roll and pitch at skill-based rates (capital ships
   turn twice as hard for longer), then resume */
void __thiscall ManeuverId0C_Begin(u8 *m, u8 *o, s32 t) {                                         /* 0043dcd0 */
  (void)t;
  push_active(m);
  ObjRef_Set(m + 4, o ? o : PTR(M_CTRL(m), 0x7ac));
  U8(m, 0x3c) = 0;
  u32 skill = U8(M_CTRL(m), 0x634);
  static const s32 roll[3][3] = {{0x2d00, 0x2300, 0x1900}, {0x4100, 0x3700, 0x2d00}, {0x5f00, 0x5500, 0x4b00}};
  static const s32 pitch[3][3] = {{0x2d00, 0x2300, 0x1900}, {0x4100, 0x2d00, 0x1900}, {0x5500, 0x3700, 0x1900}};
  if (skill <= 2) I32(m, 0x30) = roll[skill][crt_rand() % 3];
  if (skill <= 2) I32(m, 0x2c) = pitch[skill][crt_rand() % 3];
  u8 sk = U8(M_CTRL(m), 0x634);
  if (sk == 0) { U8(m, 0x3c) = 0; I32(m, 0x38) = 0x100; I32(m, 8) = 0x200; }
  else if (sk == 1) {
    if (rnd_mask(7) == 0) U8(m, 0x3c) = 1;
    I32(m, 0x38) = 0x100; I32(m, 8) = 0x100;
  } else {
    U8(m, 0x3c) = 1; I32(m, 0x38) = 0x100; I32(m, 8) = 0x100;
    if (rnd_mask(1) == 0) I32(m, 0x2c) = -I32(m, 0x2c);
  }
  I32(m, 0x34) = 0;
  if (rnd_mask(1) == 0) I32(m, 0x30) = -I32(m, 0x30);
  U8(M_IN(m), 5) &= 0xfd;
  if ((u32)I32(M_SHIP(m), 0xd0) == KIND_CAPITAL) {
    I32(m, 8) = 0xc00;
    I32(m, 0x30) <<= 1; I32(m, 0x2c) <<= 1;
    if (rnd_mask(1)) I32(m, 0x34) = I32(m, 0x30);
  }
  U8(m, 0x3d) = U8(M_IN(m), 8);
  ((void(__thiscall *)(u8 *))VT(m)[2])(m);
}
void __fastcall ManeuverId0C_Update(u8 *m) {                                                      /* 0043e020 */
  I32(m, 8) -= g_FrameTime;
  if ((s16)(I32(m, 0x38) >> 16) >= 0) {
    I32(M_IN(m), 0x18) = FM(I32(m, 0x2c), g_FrameTime);
    I32(M_IN(m), 0x20) = FM(I32(m, 0x30), g_FrameTime);
    I32(M_IN(m), 0x1c) = FM(I32(m, 0x34), g_FrameTime);
    I32(m, 0x38) -= g_FrameTime;
  }
  u8 *in = M_IN(m);
  U8(in, 5) = (u8)(((U8(m, 0x3c) << 4) ^ U8(in, 5)) & 0x10) ^ U8(in, 5);
  u8 sk = U8(M_CTRL(m), 0x634);
  if (sk == 1) I32(M_IN(m), 8) = 100;
  else if (sk) I32(M_IN(m), 8) = 0x78;
  else {
    if (!M_TARGET(m)) I32(M_IN(m), 8) = 0x32;
    else I32(M_IN(m), 8) = I32(Ship_GetInput(M_TARGET(m)), 8) + 10;
    if (I32(M_IN(m), 8) < 0x1e) I32(M_IN(m), 8) = 0x1e;
  }
  if ((s16)(I32(m, 8) >> 16) < 0 || g_AiRange > 0xbb8 || !M_TARGET(m)) {
    pop_active(m);
    I32(M_IN(m), 8) = 0;
    if ((u32)I32(M_SHIP(m), 0xd0) == KIND_CAPITAL) I32(M_IN(m), 8) = U8(m, 0x3d);
  }
}
u32 __thiscall ManeuverId0C_Score(u8 *m, u8 *o) {                                                  /* 0043e160 */
  (void)m; (void)o;
  if (g_AiRange > 0xaf0) return 0;
  if (iabs(g_AiGeomC) <= 0x91) return 6;
  return g_AiGeom0 > 0x28 ? 0 : 10;
}
/* ---- cloak: scoring only, it never runs; it sets the cloak button when
   uncloaked and close (> 0x2d: when cloaked and not yet engaging) */
u32 __thiscall ManeuverCloak_Score(u8 *m, u8 *o) {                                                /* 0043e1c0 */
  (void)o;
  u8 *s = M_SHIP(m);
  if (g_AiGeom0 <= 0x2d) {
    if (!U8(s, 0xc5) && !U8(s, 0xc6)) U8(M_IN(m), 5) |= 0x80;
  } else if (U8(s, 0xc5) && !U8(s, 0xc6)) U8(M_IN(m), 5) |= 0x80;
  return 0;
}

const Hook maneuver_hooks[] = {
  {0x0043b290, (void *)Maneuver_ctor, "Maneuver_ctor"}, {0x0043b2c0, (void *)Maneuver_DeletingDtor, "Maneuver_DeletingDtor"},
  {0x0043b2e0, (void *)Maneuver_dtor, "Maneuver_dtor"},
  {0x0043b2f0, (void *)ManeuverFlyTo_Begin, "ManeuverFlyTo_Begin"}, {0x0043b340, (void *)ManeuverFlyTo_Update, "ManeuverFlyTo_Update"},
  {0x0043b8c0, (void *)ManeuverAfterburn_Begin, "ManeuverAfterburn_Begin"}, {0x0043b930, (void *)ManeuverAfterburn_Update, "ManeuverAfterburn_Update"},
  {0x0043b9a0, (void *)ManeuverAfterburn_Score, "ManeuverAfterburn_Score"},
  {0x0043b9b0, (void *)ManeuverBreak_Begin, "ManeuverBreak_Begin"}, {0x0043baf0, (void *)ManeuverBreak_Update, "ManeuverBreak_Update"},
  {0x0043bc60, (void *)ManeuverBreak_Score, "ManeuverBreak_Score"},
  {0x0043bc70, (void *)ManeuverAvoidCapital_Begin, "ManeuverAvoidCapital_Begin"}, {0x0043bcc0, (void *)ManeuverAvoidCapital_Update, "ManeuverAvoidCapital_Update"},
  {0x0043bdf0, (void *)ManeuverAvoidCapital_Score, "ManeuverAvoidCapital_Score"},
  {0x0043be00, (void *)ManeuverId0B_Begin, "ManeuverId0B_Begin"}, {0x0043bea0, (void *)ManeuverId0B_Update, "ManeuverId0B_Update"},
  {0x0043bfa0, (void *)ManeuverId0B_Score, "ManeuverId0B_Score"},
  {0x0043bfc0, (void *)ManeuverWander_Begin, "ManeuverWander_Begin"}, {0x0043c0b0, (void *)ManeuverWander_Update, "ManeuverWander_Update"},
  {0x0043c1c0, (void *)ManeuverWander_Score, "ManeuverWander_Score"},
  {0x0043c1e0, (void *)ManeuverJink_Begin, "ManeuverJink_Begin"}, {0x0043c4d0, (void *)ManeuverJink_Update, "ManeuverJink_Update"},
  {0x0043c5c0, (void *)ManeuverJink_Score, "ManeuverJink_Score"},
  {0x0043c610, (void *)ManeuverLaunch_Begin, "ManeuverLaunch_Begin"}, {0x0043c660, (void *)ManeuverLaunch_Update, "ManeuverLaunch_Update"},
  {0x0043c7b0, (void *)ManeuverLaunch_Score, "ManeuverLaunch_Score"},
  {0x0043c7c0, (void *)ManeuverLand_Begin, "ManeuverLand_Begin"}, {0x0043c8b0, (void *)ManeuverLand_Update, "ManeuverLand_Update"},
  {0x0043c910, (void *)ManeuverLand_Score, "ManeuverLand_Score"},
  {0x0043c920, (void *)ManeuverFormUp_Begin, "ManeuverFormUp_Begin"}, {0x0043ca20, (void *)ManeuverFormUp_Update, "ManeuverFormUp_Update"},
  {0x0043cb90, (void *)ManeuverFormUp_Score, "ManeuverFormUp_Score"},
  {0x0043cba0, (void *)ManeuverWingForm_Begin, "ManeuverWingForm_Begin"}, {0x0043cd10, (void *)ManeuverWingForm_Update, "ManeuverWingForm_Update"},
  {0x0043d030, (void *)ManeuverWingForm_Score, "ManeuverWingForm_Score"}, {0x0043d040, (void *)ManeuverWingForm_dtor, "ManeuverWingForm_dtor"},
  {0x0043d070, (void *)ManeuverWingForm_DeletingDtor, "ManeuverWingForm_DeletingDtor"},
  {0x0043d090, (void *)ManeuverDepart_Begin, "ManeuverDepart_Begin"}, {0x0043d0f0, (void *)ManeuverDepart_Update, "ManeuverDepart_Update"},
  {0x0043d1a0, (void *)ManeuverDepart_Score, "ManeuverDepart_Score"},
  {0x0043d1b0, (void *)ManeuverId0D_Begin, "ManeuverId0D_Begin"}, {0x0043d250, (void *)ManeuverId0D_Update, "ManeuverId0D_Update"},
  {0x0043d600, (void *)ManeuverId0D_Score, "ManeuverId0D_Score"},
  {0x0043d670, (void *)ManeuverId0E_Begin, "ManeuverId0E_Begin"}, {0x0043d6c0, (void *)ManeuverId0E_Update, "ManeuverId0E_Update"},
  {0x0043dab0, (void *)Vec3_ScaleS16_, "Vec3_ScaleS16"}, {0x0043db20, (void *)ManeuverId0E_Score, "ManeuverId0E_Score"},
  {0x0043db70, (void *)ManeuverPursue_Begin, "ManeuverPursue_Begin"}, {0x0043dbc0, (void *)ManeuverPursue_Update, "ManeuverPursue_Update"},
  {0x0043dca0, (void *)ManeuverPursue_Score, "ManeuverPursue_Score"},
  {0x0043dcd0, (void *)ManeuverId0C_Begin, "ManeuverId0C_Begin"}, {0x0043e020, (void *)ManeuverId0C_Update, "ManeuverId0C_Update"},
  {0x0043e160, (void *)ManeuverId0C_Score, "ManeuverId0C_Score"}, {0x0043e1c0, (void *)ManeuverCloak_Score, "ManeuverCloak_Score"},
  /* the per-class deleting dtors are all the base one */
  {0x0042a9e0, (void *)Maneuver_DeletingDtor, "ManeuverFlyTo_DeletingDtor"}, {0x0042aa00, (void *)Maneuver_DeletingDtor, "ManeuverId0C_DeletingDtor"},
  {0x00463450, (void *)Maneuver_DeletingDtor, "ManeuverAfterburn_DeletingDtor"}, {0x00463470, (void *)Maneuver_DeletingDtor, "ManeuverPursue_DeletingDtor"},
  {0x004634b0, (void *)Maneuver_DeletingDtor, "ManeuverBreak_DeletingDtor"}, {0x004634d0, (void *)Maneuver_DeletingDtor, "ManeuverAvoidCapital_DeletingDtor"},
  {0x004634f0, (void *)Maneuver_DeletingDtor, "ManeuverId0B_DeletingDtor"}, {0x00463510, (void *)Maneuver_DeletingDtor, "ManeuverWander_DeletingDtor"},
  {0x00463530, (void *)Maneuver_DeletingDtor, "ManeuverId0D_DeletingDtor"}, {0x00463550, (void *)Maneuver_DeletingDtor, "ManeuverId0E_DeletingDtor"},
  {0x00463570, (void *)Maneuver_DeletingDtor, "ManeuverJink_DeletingDtor"}, {0x00463590, (void *)Maneuver_DeletingDtor, "ManeuverLaunch_DeletingDtor"},
  {0x004635b0, (void *)Maneuver_DeletingDtor, "ManeuverLand_DeletingDtor"}, {0x004635d0, (void *)Maneuver_DeletingDtor, "ManeuverFormUp_DeletingDtor"},
  {0x004635f0, (void *)Maneuver_DeletingDtor, "ManeuverDepart_DeletingDtor"}, {0x00463610, (void *)Maneuver_DeletingDtor, "ManeuverCloak_DeletingDtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: against the original with recorded callees; the vector,
   matrix and fixed-point math runs for real */
#define Matrix3_Rotate ORIG(0x0046e750, void(__thiscall *)(u8 *, const s32 *, const s32 *, const s32 *))
typedef struct {
  u8 pad[0x20], man[0x60], prev[0x10], ctrl[0x800], ship[0x100], tgt[0x100], inp[0x30], tinp[0x30];
  u8 mission[0x40], mats[0x480], vec[0x10], heap[0x600];
} MSide;
static MSide g_ms[2];
static int g_msd;
static u32 g_mlog[2][256], g_mln[2], g_mheap[2], g_mstream[128], g_mpos[2], g_mstk;
static void mlog(u32 v) { if (g_mln[g_msd] < 256) g_mlog[g_msd][g_mln[g_msd]] = v; g_mln[g_msd]++; }
static u32 moff(const void *p) {
  const u8 *b = (const u8 *)&g_ms[g_msd];
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(MSide)) return 0x80000000u | (u32)((const u8 *)p - b);
  if ((u32)p - g_mstk + 0x10000 < 0x20000) return 5;
  return (u32)p;
}
static u32 mnext(void) { return g_mstream[g_mpos[g_msd]++ & 127]; }
static u8 *__cdecl mr_new(u32 n) {
  mlog(0x800); mlog(n);
  u32 at = (g_mheap[g_msd] + 3) & ~3u;
  if (at + n > sizeof g_ms[0].heap) return 0;
  g_mheap[g_msd] = at + n;
  return g_ms[g_msd].heap + at;
}
static void __cdecl mr_delete(void *p) { mlog(0x801); mlog(moff(p)); }
static s32 __cdecl mr_rand(void) { mlog(0x802); return (s32)(mnext() & 0x7fff); }
static void __thiscall mr_refset(u8 *r, u8 *o) { mlog(0x807); mlog(moff(r)); mlog(moff(o)); *(u8 *P32 *)r = o; }
static void __fastcall mr_refdtor(u8 *r) { mlog(0x808); mlog(moff(r)); }
static void __thiscall mr_steer(u8 *in, s32 x, s32 y, s32 z, s32 f) { mlog(0x809); mlog(moff(in)); mlog((u32)x); mlog((u32)y); mlog((u32)z); mlog((u32)f); }
static u8 *__fastcall mr_getinput(u8 *o) { mlog(0x80a); mlog(moff(o)); MSide *S = &g_ms[g_msd]; return o == S->ship ? S->inp : S->tinp; }
static u8 __thiscall mr_wingslot(u8 *l, u8 *o) { mlog(0x810); mlog(moff(l)); mlog(moff(o)); return (u8)(mnext() % 5); }
static s32 *__thiscall mr_carrier(u8 *mi, s32 *out) {
  mlog(0x811); mlog(moff(mi)); mlog(moff(out));
  for (int k = 0; k < 3; k++) out[k] = (s32)(mnext() % 0x100000) - 0x80000;
  return out;
}
static s32 *__thiscall mr_depart(u8 *mi, s32 *out, u8 *s) {
  mlog(0x812); mlog(moff(mi)); mlog(moff(out)); mlog(moff(s));
  for (int k = 0; k < 3; k++) out[k] = (s32)(mnext() % 0x100000) - 0x80000;
  return out;
}
static void __thiscall mv_start(u8 *m) { mlog(0x902); mlog(moff(m)); }
static void *g_vt_man[4] = {0, 0, (void *)mv_start, 0};
static s32 mrnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void m_orient(u8 *x) {
  for (int i = 0; i < 9; i++) I32(x, 4 * i) = i % 4 == 0 ? 0x100 : 0;
  if (mrnd(0, 3)) { s32 a = mrnd(0, 0x167ff), b = mrnd(0, 0x167ff), c = mrnd(0, 0x167ff); Matrix3_Rotate(x, &a, &b, &c); }
}
static void m_build(MSide *S, int op) {
  rng_fill(S, sizeof(MSide));
  u8 *objs[2] = {S->ship, S->tgt};
  for (int i = 0; i < 2; i++) {
    u8 *x = objs[i];
    for (int k = 0; k < 3; k++) I32(x, 0x28 + 4 * k) = mrnd(-0x400000, 0x400000);
    if (!mrnd(0, 3)) for (int k = 0; k < 3; k++) I32(x, 0x28 + 4 * k) = I32(objs[0], 0x28 + 4 * k) + mrnd(-0x40000, 0x40000);
    m_orient(x + 0x34);
    static const u32 kinds[3] = {0xbeef0001u, KIND_FIGHTER, KIND_CAPITAL};
    I32(x, 0xd0) = (s32)kinds[mrnd(0, 2)];
    U8(x, 0x87) = (u8)mrnd(0, 1); U8(x, 0xc5) = (u8)mrnd(0, 1); U8(x, 0xc6) = (u8)mrnd(0, 1);
  }
  for (int i = 0; i < 32; i++) {
    m_orient(S->mats + 0x24 * i);
    for (int j = 0; j < 9; j++) I32(S->mats, 0x24 * i + 4 * j) += mrnd(-8, 8);
  }
  u8 *c = S->ctrl, *m = S->man;
  PTR(c, 4) = S->ship;
  U8(c, 0x634) = (u8)mrnd(0, 3);
  PTR(c, 0x640) = mrnd(0, 1) ? S->prev : 0;
  for (int k = 0; k < 3; k++) I32(c, 0x644 + 4 * k) = mrnd(-0x400000, 0x400000);
  I32(c, 0x6e4) = mrnd(0, 0x400);
  PTR(c, 0x7ac) = mrnd(0, 3) ? S->tgt : 0;
  I32(S->inp, 8) = mrnd(0, 0xa0); I32(S->tinp, 8) = mrnd(0, 0xa0);
  *(void *P32 *P32 *)m = g_vt_man;
  int ts = mrnd(0, 4);
  PTR(m, 4) = ts == 0 ? 0 : ts == 1 ? S->ship : S->tgt;
  I32(m, 8) = mrnd(0, 3) ? mrnd(-0x40, 0x2000) : mrnd(-0x100000, 0x100000);
  for (int k = 0; k < 3; k++) I32(m, 0xc + 4 * k) = mrnd(-0x400000, 0x400000);
  PTR(m, 0x18) = mrnd(0, 1) ? S->prev : 0;
  PTR(m, 0x1c) = c; PTR(m, 0x20) = S->ship; PTR(m, 0x24) = S->inp;
  for (int o2 = 0x2c; o2 < 0x40; o2 += 4) I32(m, o2) = mrnd(0, 3) ? mrnd(-0x8000, 0x8000) : (s32)rng_next();
  if (mrnd(0, 3)) I32(m, 0x38) = mrnd(0, 4);
  if (op == 34 || op == 36 || op == 37) {   /* WingForm Update and dtors: the history buffer */
    PTR(m, 0x40) = S->mats; I32(m, 0x38) = mrnd(0, 31); I32(m, 0x3c) = mrnd(-0x10, 0x90);
  } else if (op == 32 || op == 33) PTR(m, 0x40) = op == 33 ? S->mats : 0;
  for (int k = 0; k < 3; k++) I32(S->vec, 4 * k) = mrnd(-0x10000, 0x10000);
}
#define MNOP 56
static u32 m_op(int op, int s, MSide *S, u32 a) {
#define M1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
  typedef void(__thiscall *B)(u8 *, u8 *, s32);
  typedef void(__fastcall *U)(u8 *);
  typedef u32(__thiscall *Sc)(u8 *, u8 *);
  u8 *m = S->man;
  int os = a % 3;
  u8 *o = os == 0 ? 0 : os == 1 ? S->tgt : S->ship;
  s32 t = (s32)((a >> 4) % 0x3000);
  static const u32 ad[MNOP] = {
    0x43b290, 0x43b2c0, 0x43b2e0, 0x43b2f0, 0x43b340, 0x43b8c0, 0x43b930, 0x43b9a0, 0x43b9b0, 0x43baf0, 0x43bc60,
    0x43bc70, 0x43bcc0, 0x43bdf0, 0x43be00, 0x43bea0, 0x43bfa0, 0x43bfc0, 0x43c0b0, 0x43c1c0, 0x43c1e0, 0x43c4d0,
    0x43c5c0, 0x43c610, 0x43c660, 0x43c7b0, 0x43c7c0, 0x43c8b0, 0x43c910, 0x43c920, 0x43ca20, 0x43cb90, 0x43cba0,
    0x43cba0, 0x43cd10, 0x43d030, 0x43d040, 0x43d070, 0x43d090, 0x43d0f0, 0x43d1a0, 0x43d1b0, 0x43d250, 0x43d600,
    0x43d670, 0x43d6c0, 0x43dab0, 0x43db20, 0x43db70, 0x43dbc0, 0x43dca0, 0x43dcd0, 0x43e020, 0x43e160, 0x43e1c0, 0x463450};
  static void *const fn[MNOP] = {
    Maneuver_ctor, Maneuver_DeletingDtor, Maneuver_dtor, ManeuverFlyTo_Begin, ManeuverFlyTo_Update, ManeuverAfterburn_Begin,
    ManeuverAfterburn_Update, ManeuverAfterburn_Score, ManeuverBreak_Begin, ManeuverBreak_Update, ManeuverBreak_Score,
    ManeuverAvoidCapital_Begin, ManeuverAvoidCapital_Update, ManeuverAvoidCapital_Score, ManeuverId0B_Begin, ManeuverId0B_Update,
    ManeuverId0B_Score, ManeuverWander_Begin, ManeuverWander_Update, ManeuverWander_Score, ManeuverJink_Begin, ManeuverJink_Update,
    ManeuverJink_Score, ManeuverLaunch_Begin, ManeuverLaunch_Update, ManeuverLaunch_Score, ManeuverLand_Begin, ManeuverLand_Update,
    ManeuverLand_Score, ManeuverFormUp_Begin, ManeuverFormUp_Update, ManeuverFormUp_Score, ManeuverWingForm_Begin,
    ManeuverWingForm_Begin, ManeuverWingForm_Update, ManeuverWingForm_Score, ManeuverWingForm_dtor, ManeuverWingForm_DeletingDtor,
    ManeuverDepart_Begin, ManeuverDepart_Update, ManeuverDepart_Score, ManeuverId0D_Begin, ManeuverId0D_Update, ManeuverId0D_Score,
    ManeuverId0E_Begin, ManeuverId0E_Update, Vec3_ScaleS16_, ManeuverId0E_Score, ManeuverPursue_Begin, ManeuverPursue_Update,
    ManeuverPursue_Score, ManeuverId0C_Begin, ManeuverId0C_Update, ManeuverId0C_Score, ManeuverCloak_Score, Maneuver_DeletingDtor};
  void *f = s ? fn[op] : (void *)ad[op];
  switch (op) {
    case 0: return moff(((u8 *(__thiscall *)(u8 *, u8 *))f)(m, S->ctrl));
    case 1: case 37: case 55: return moff(((u8 *(__thiscall *)(u8 *, u8))f)(m, (u8)a));
    case 2: case 36: ((U)f)(m); return 0;
    case 46: return moff(((s32 *(__cdecl *)(s32 *, const s32 *, s16))f)((s32 *)(S->vec), (s32 *)(S->ship + 0x40), (s16)a));
  }
  static const char kind[MNOP] = "...BUBUSBUSBUSBUSBUSBUSBUSBUSBUSBBUS..BUSBUSBU.SBUSBUSS.";
  if (kind[op] == 'B') { ((B)f)(m, o, t); return 0; }
  if (kind[op] == 'U') { ((U)f)(m); return 0; }
  return 0xff & ((Sc)f)(m, o);
}
static const struct { u32 at, len; } g_mreg[] = {{0x004b1898, 0x30}};
static const u32 g_mptr[] = {0x004ab280, 0x004ab3c0, 0x004a41ac};
enum { NMREG = 1, NMPTR = 3 };
static int t_maneuver(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)mr_new}, {0x490810, (void *)mr_delete}, {0x491050, (void *)mr_rand}, {0x48cb40, (void *)mr_refset},
    {0x48cb20, (void *)mr_refdtor}, {0x4104b0, (void *)mr_steer}, {0x46c1d0, (void *)mr_getinput}, {0x44f1b0, (void *)mr_wingslot},
    {0x450e30, (void *)mr_carrier}, {0x450d60, (void *)mr_depart}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u8 gsave[0x30], gval[0x30], gres[2][0x30];
  u32 psave[NMPTR], pres[2][NMPTR];
  int anchor;
  g_mstk = (u32)&anchor;
  for (u32 j = 0; j < 0x30; j++) gsave[j] = *(u8 *)(g_mreg[0].at + j);
  for (int i = 0; i < NMPTR; i++) psave[i] = GLOBAL(g_mptr[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    int op = it % MNOP;
    m_build(&g_ms[0], op);
    for (int i = 0; i < 128; i++) g_mstream[i] = rng_next();
    u32 a = rng_next(), r[2];
    s32 *gv = (s32 *)gval;
    for (int k = 0; k < 3; k++) gv[k] = mrnd(-0x40000, 0x40000);
    gv[3] = mrnd(0, 3) ? mrnd(-0x60, 0x60) : (s32)rng_next();
    for (int k = 4; k < 12; k++) gv[k] = (s32)rng_next();
    gv[6] = mrnd(-0xc0, 0xc0);
    gv[10] = mrnd(0, 4) ? mrnd(0, 0x2000) : mrnd(-0x100, 0x8000);
    {  /* often right at a threshold */
      static const s32 rng_t[] = {0xa0, 0x258, 0x2bc, 0x320, 0x3e8, 0x4b0, 0x708, 0x834, 0xaf0, 0xbb8, 0xce4, 0xed8, 0xfa0, 0x1770};
      static const s32 gc_t[] = {0x1e, 0x3c, 0x5a, 0x82, 0x91, 0x96}, g0_t[] = {0x14, 0x23, 0x28, 0x2d};
      if (!mrnd(0, 2)) gv[10] = rng_t[mrnd(0, 13)] + mrnd(-1, 1);
      if (!mrnd(0, 2)) gv[6] = (mrnd(0, 1) ? 1 : -1) * (gc_t[mrnd(0, 5)] + mrnd(-1, 1));
      if (!mrnd(0, 2)) gv[3] = (mrnd(0, 3) ? 1 : -1) * (g0_t[mrnd(0, 3)] + mrnd(-1, 1));
    }
    int psel = mrnd(0, 1);
    s32 ft = mrnd(1, 0x40);
    const u8 *A = (const u8 *)&g_ms[0]; u8 *Bp = (u8 *)&g_ms[1];
    for (u32 i = 0; i + 4 <= sizeof(MSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(MSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      MSide *S = &g_ms[s];
      g_msd = s; g_mln[s] = 0; g_mheap[s] = 0; g_mpos[s] = 0;
      for (u32 j = 0; j < 0x30; j++) *(u8 *)(g_mreg[0].at + j) = gval[j];
      GLOBAL(0x004ab280, s32) = ft;
      GLOBAL(0x004ab3c0, u8 *P32) = psel ? S->tgt : S->ship;
      GLOBAL(0x004a41ac, u8 *P32) = S->mission;
      r[s] = m_op(op, s, S, a);
      for (u32 j = 0; j < 0x30; j++) gres[s][j] = *(u8 *)(g_mreg[0].at + j);
      for (int i = 0; i < NMPTR; i++) pres[s][i] = moff((void *)GLOBAL(g_mptr[i], u32));
    }
    int ld = g_mln[0] != g_mln[1];
    u32 li = 0;
    for (; !ld && li < g_mln[0] && li < 256; li++) ld = g_mlog[0][li] != g_mlog[1][li];
    int gd = 0;
    for (u32 i = 0; i < 0x30; i++) if (gres[0][i] != gres[1][i]) { gd = (int)i + 1; break; }
    for (int i = 0; i < NMPTR; i++) if (pres[0][i] != pres[1][i]) gd = 0x1000 + i;
    int md = 0;
    for (u32 i = 0; i < sizeof(MSide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(MSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(Bp + j);
        if (p >= (u32)A && p < (u32)A + sizeof(MSide) && p - (u32)A == q - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10)
      log_fmt("  op %d step %d: log %d at %u (%u/%u: %x/%x) globals %x mem %x ret %x/%x\n", op, it, ld, li ? li - 1 : 0, g_mln[0], g_mln[1],
              li && li <= 256 ? g_mlog[0][li - 1] : 0, li && li <= 256 ? g_mlog[1][li - 1] : 0, gd, md ? md - 1 : 0, r[0], r[1]);
    if (dd && bad < 3) for (int s2 = 0; s2 < 2; s2++) {
      log_fmt("   side %d:", s2);
      for (u32 i = 0; i < g_mln[s2] && i < 40; i++) log_fmt(" %x", g_mlog[s2][i]);
      log_fmt("\n");
    }
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (u32 j = 0; j < 0x30; j++) *(u8 *)(g_mreg[0].at + j) = gsave[j];
  for (int i = 0; i < NMPTR; i++) GLOBAL(g_mptr[i], u32) = psave[i];
  return bad;
}
const Test maneuver_tests[] = {{"maneuvers", t_maneuver}, {0}};
#else
const Test maneuver_tests[] = {{0}};
#endif
