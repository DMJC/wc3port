/* Flight dynamics: the per-ship-type data (DYNM: turn rates, speeds,
   drift, acceleration), the base, fighter and capital dynamics, and the
   ShipInput they read (with the AI's steer-toward-a-point). Ported from
   the assembly.

   DynamicsData (0x20): vt, +4 pitch, +8 yaw, +0xc roll rate (deg/s),
   +0x10 max speed, +0x14 afterburner speed, +0x18 drift %, +0x1c accel.
   FighterDynamics (0x78): vt 0049c090, +4 data, +8 ship, +0xc input,
   +0x10/+0x14 status max/status, +0x18 forward, +0x24 side, +0x30 up
   velocity, +0x3c speed, +0x40 slip, +0x44 target speed, +0x48 drift,
   +0x4c/50/54 pitch/yaw/roll this frame, +0x58 tumble spin, +0x64 throttle,
   +0x68 stick, +0x74 afterburner, +0x75 inverted axes (damage).
   CapitalDynamics (0x64): vt 0049d168, +0x10 forward, +0x1c side, +0x28 up,
   +0x34 speed, +0x38 slip, +0x3c target, +0x40 drift, +0x44/48/4c rates,
   +0x50 throttle, +0x60 afterburner.
   ShipInput (0x24): +0 ship, +4 buttons, +5 flags (0x10 afterburner, 0x40
   no slide), +8 throttle %, +0xc stick, +0x18 AI turn rates.
   Ship: +0x20 appearance (slot 5 marks it moved), +0x28 position, +0x34
   orientation rows, +0x58 velocity, +0xa4 damage (+0x20 component group 2:
   [0] afterburner, [2] engine), +0xc0 afterburner fuel, +0xe8 no turning. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FDiv ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define Terrain_HeightAt ORIG(0x0045bf10, s32 *(__thiscall *)(u8 *, s32 *, s32 *, s32 *, u32))
#define Matrix3_Pitch ORIG(0x0046e6c0, u32(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Roll ORIG(0x0046e6f0, u32(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Yaw ORIG(0x0046e720, u32(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, s32 *(__fastcall *)(u8 *))
#define Vec3_Cross ORIG(0x0046d5e0, s32 *(__cdecl *)(s32 *, const u8 *, const s32 *))
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const u8 *))
#define Angle_Cos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define Vec3_ShiftDownTo256 ORIG(0x0046dd90, s32 *(__fastcall *)(s32 *))
#define Random_Signed ORIG(0x0046fc50, s32(__cdecl *)(s32))
#define Dynamics_InitFields_ ORIG(0x00426b00, void(__fastcall *)(u8 *))
#define Dynamics_Init_ ORIG(0x00426b10, void(__thiscall *)(u8 *, u8 *))
#define Dynamics_dtor_ ORIG(0x00426b80, void(__fastcall *)(u8 *))
#define DynFactory_dtor_ ORIG(0x00426a30, void(__fastcall *)(u8 *))
#define DynFactory_Adopt ORIG(0x00426a60, void(__thiscall *)(u8 *, u8 *))
#define FDynFactory_Adopt ORIG(0x004270e0, void(__thiscall *)(u8 *, u8 *))
#define CDynFactory_Adopt ORIG(0x004597c0, void(__thiscall *)(u8 *, u8 *))
#define DynamicsData_Clear_ ORIG(0x004270f0, void(__fastcall *)(u8 *))
#define CDynamicsData_Clear_ ORIG(0x004597d0, void(__fastcall *)(u8 *))
#define FighterDynamics_ClearMotion_ ORIG(0x004271f0, void(__fastcall *)(u8 *))
#define FighterDynamics_Init_ ORIG(0x00427220, void(__thiscall *)(u8 *, u8 *))
#define FighterDynamics_dtor_ ORIG(0x00428040, void(__fastcall *)(u8 *))
#define FDynFactory_dtor_ ORIG(0x004270b0, void(__fastcall *)(u8 *))
#define CapitalDynamics_Clear_ ORIG(0x004598d0, void(__fastcall *)(u8 *))
#define CapitalDynamics_Init_ ORIG(0x004598f0, void(__thiscall *)(u8 *, u8 *))
#define CapitalDynamics_dtor_ ORIG(0x0045a1e0, void(__fastcall *)(u8 *))
#define CDynFactory_dtor_ ORIG(0x00459790, void(__fastcall *)(u8 *))
#define ShipInput_Clear_ ORIG(0x00410440, void(__fastcall *)(u8 *))

#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_Terrain GLOBAL(0x004a2708, u8 *P32)
#define g_FrameCount GLOBAL(0x004a26f0, s32)
#define g_DetailLocked GLOBAL(0x004a3524, u8)   /* also skips damage effects on the controls */
#define g_ControlsDamaged GLOBAL(0x004abb64, s32)
#define g_NoSlide GLOBAL(0x004a2d90, u8)
#define VT_DYN 0x0049c060
#define VT_FDYN 0x0049c090
#define VT_CDYN 0x0049d168
#define VT_DYNF 0x0049c050
#define VT_FDYNF 0x0049c080
#define VT_CDYNF 0x0049d158

static s32 iabs(s32 x) { return x < 0 ? -x : x; }
#define SHL(x, n) ((s32)((u32)(x) << (n)))
static void vscale(s32 *out, const s32 *v, s32 k) { out[0] = FM(v[0], k); out[1] = FM(v[1], k); out[2] = FM(v[2], k); }

/* ---- base classes */
void __fastcall DynFactory_dtor(u8 *f) { *(u32 *)f = VT_DYNF; }                                   /* 00426a30 */
u8 *__thiscall DynFactory_DeletingDtor(u8 *f, u8 flags) {                                          /* 00426a40 */
  DynFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
u8 *__thiscall DynFactory_Create(u8 *f, u8 *ship) {                                                /* 00426a90 */
  u8 *d = op_new(0xc);
  if (d) { *(u32 *)d = VT_DYN; Dynamics_Init_(d, f); }
  DynFactory_Adopt(f, d);
  PTR(d, 8) = ship;
  return d;
}
void __fastcall Dynamics_dtor(u8 *d) { *(u32 *)d = VT_DYN; }                                       /* 00426b80 */
u8 *__thiscall Dynamics_DeletingDtor(u8 *d, u8 flags) {                                            /* 00426ae0 */
  Dynamics_dtor_(d);
  if (flags & 1) op_delete(d);
  return d;
}
void __fastcall Dynamics_InitFields(u8 *d) { PTR(d, 4) = 0; }                                      /* 00426b00 */
void __thiscall Dynamics_Init(u8 *d, u8 *data) { Dynamics_InitFields_(d); PTR(d, 4) = data; }      /* 00426b10 */
s32 *__thiscall Dynamics_Predict(u8 *d, s32 *out, s32 t) { out[0] = out[1] = out[2] = 0; return out; }   /* 00426b50 */

/* ---- data */
void __fastcall DynamicsData_Clear(u8 *x) { for (int o = 4; o <= 0x18; o += 4) I32(x, o) = 0; }   /* 004270f0, 004597d0 */
static void data_read(u8 *x, u8 *f) { for (int o = 4; o <= 0x1c; o += 4) I32(x, o) = File_ReadLong(f); }
void __thiscall DynamicsData_Load(u8 *x, u8 *f) { DynamicsData_Clear_(x); data_read(x, f); }       /* 00427110 */
void __thiscall CDynamicsData_Read(u8 *x, u8 *f) { CDynamicsData_Clear_(x); data_read(x, f); }     /* 004597f0 */

/* ---- fighter */
void __fastcall FDynFactory_dtor(u8 *f) { *(u32 *)f = VT_FDYNF; DynFactory_dtor_(f); }             /* 004270b0 */
u8 *__thiscall FDynFactory_DeletingDtor(u8 *f, u8 flags) {                                         /* 004270c0 */
  FDynFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
u8 *__thiscall FDynFactory_Create(u8 *f, u8 *ship) {                                               /* 00427180 */
  u8 *d = op_new(0x78);
  if (d) {
    *(u32 *)d = VT_DYN;
    Dynamics_InitFields_(d);
    *(u32 *)d = VT_FDYN;
    FighterDynamics_Init_(d, f);
  }
  FDynFactory_Adopt(f, d);
  PTR(d, 8) = ship;
  return d;
}
void __fastcall FighterDynamics_dtor(u8 *d) { *(u32 *)d = VT_FDYN; Dynamics_dtor_(d); }            /* 00428040 */
u8 *__thiscall FighterDynamics_DeletingDtor(u8 *d, u8 flags) {                                     /* 004271d0 */
  FighterDynamics_dtor_(d);
  if (flags & 1) op_delete(d);
  return d;
}
void __fastcall FighterDynamics_ClearMotion(u8 *d) {                                               /* 004271f0 */
  for (int o = 0x18; o <= 0x38; o += 4) I32(d, o) = 0;
  I32(d, 0x58) = I32(d, 0x5c) = I32(d, 0x60) = 0;
  U8(d, 0x75) = U8(d, 0x76) = U8(d, 0x77) = 0;
}
void __thiscall FighterDynamics_Init(u8 *d, u8 *data) {                                            /* 00427220 */
  FighterDynamics_ClearMotion_(d);
  Dynamics_Init_(d, data);
  I32(d, 0x48) = SHL(I32(PTR(d, 4), 0x18), 8) / 100;
  I32(d, 0x3c) = 0;
  I32(d, 0x44) = 0;
  I32(d, 0x10) = I32(d, 0x14) = 0x40;
}
/* 00427270: flying straight ahead at this speed */
void __thiscall FighterDynamics_SetSpeed(u8 *d, s32 s) {
  for (int o = 0x24; o <= 0x38; o += 4) I32(d, o) = 0;
  s32 v = SHL(s, 8);
  vscale((s32 *)(d + 0x18), (s32 *)(PTR(d, 8) + 0x40), v);
  I32(d, 0x3c) = v;
  I32(PTR(d, 0xc), 8) = v / I32(PTR(d, 4), 0x10) * 100 >> 8;
}

/* 00427310: one frame: rates from the stick (player: with damage jitter)
   or the AI's turn request, speed toward the throttle's target, slip
   while turning (drift, off afterburner), terrain avoidance, rotation,
   velocity and position */
u8 __fastcall FighterDynamics_Update(u8 *d) {
  s32 ft = g_FrameTime;
  u8 *in = PTR(d, 0xc), *data = PTR(d, 4), *ship = PTR(d, 8);
  I32(d, 0x64) = I32(in, 8);
  U8(d, 0x74) = (U8(in, 5) & 0x10) >> 4;
  u8 noslide = (U8(in, 5) & 0x40) >> 6;
  s32 pf = 0, yf = 0;   /* pitch and yaw as fractions of their full rates; the original leaves
                           them stale for the player with turning off (unused unless sliding) */
  if (g_Player == ship) {
    I32(d, 0x68) = I32(in, 0xc); I32(d, 0x6c) = I32(in, 0x10); I32(d, 0x70) = I32(in, 0x14);
    if (!U8(ship, 0xe8)) {
      if (g_ControlsDamaged && !g_DetailLocked) {
        for (int o = 0x68; o <= 0x70; o += 4) { s32 v = I32(d, o); I32(d, o) = iabs(v) <= 8 ? v + v : v >> 1; }
        if (U8(d, 0x75)) I32(d, 0x68) = -I32(d, 0x68);
        if (U8(d, 0x76)) I32(d, 0x70) = -I32(d, 0x70);
        if (U8(d, 0x77)) I32(d, 0x6c) = -I32(d, 0x6c);
        s32 r = crt_rand();
        r = r < 0 ? -((-r) & 0x7f) : r & 0x7f;
        if (r == 0) U8(d, 0x75) ^= 1;
        else if (r == 0x40) U8(d, 0x76) ^= 1;
        else if (r == 0x7f) U8(d, 0x77) ^= 1;
      }
      pf = SHL(I32(d, 0x68), 8) >> 4;
      I32(d, 0x4c) = FM(FM(pf, SHL(I32(data, 4), 8)), ft);
      yf = SHL(I32(d, 0x6c), 8) >> 4;
      I32(d, 0x50) = FM(FM(yf, SHL(I32(data, 8), 8)), ft);
      s32 rf = SHL(I32(d, 0x70), 8) >> 4;
      I32(d, 0x54) = FM(FM(rf, SHL(I32(data, 0xc), 8)), ft);
    }
  } else {
    s32 a, m;
    I32(d, 0x4c) = I32(in, 0x18);
    a = SHL(I32(data, 4), 8); m = FM(a, ft);
    if (m < iabs(I32(d, 0x4c))) I32(d, 0x4c) = I32(d, 0x4c) < 0 ? -m : m;
    pf = FDiv(I32(d, 0x4c), a);
    I32(d, 0x50) = I32(in, 0x1c);
    a = SHL(I32(data, 8), 8); m = FM(a, ft);
    if (m < iabs(I32(d, 0x50))) I32(d, 0x50) = I32(d, 0x50) < 0 ? -m : m;
    yf = FDiv(I32(d, 0x50), a);
    I32(d, 0x54) = I32(in, 0x20);
    a = SHL(I32(data, 0xc), 8); m = FM(a, ft);
    if (m < iabs(I32(d, 0x54))) I32(d, 0x54) = I32(d, 0x54) < 0 ? -m : m;
  }
  if (I32(ship, 0xc0) <= 0) U8(d, 0x74) = 0;
  I32(d, 0x44) = FDiv(SHL(I32(d, 0x64), 8), 0x6400);
  s32 ms = SHL(I32(data, 0x10), 8), cap = ms;
  if (!g_DetailLocked && I32(d, 0x14) < 0x40) cap = FM(ms, SHL(I32(d, 0x14), 2));
  I32(d, 0x44) = FM(I32(d, 0x44), cap);
  if (U8(d, 0x74)) {
    s32 ab = SHL(I32(data, 0x14), 8);
    ab -= FM(ab, (PTR(PTR(ship, 0xa4), 0x20)[0] << 8) / 100);
    if (I32(d, 0x44) < ab) I32(d, 0x44) = ab;
  }
  s32 acc = SHL(I32(data, 0x1c), 8);
  if (I32(d, 0x14)) acc = FM(acc, I32(d, 0x14));
  acc -= FM(acc, (PTR(PTR(ship, 0xa4), 0x20)[2] << 8) / 100);
  acc = FM(acc, ft);
  s32 spd = I32(d, 0x3c), tgt = I32(d, 0x44);
  if (spd != tgt) {
    if (spd > tgt) acc = -acc;
    I32(d, 0x3c) = iabs(tgt - spd) < acc ? tgt : spd + acc;
    if (I32(d, 0x3c) < 0) I32(d, 0x3c) = 0;
  }
  if (!noslide && !g_NoSlide) {
    s32 speed = I32(d, 0x3c);
    s32 vs = FM(-speed, pf), hs = FM(speed, yf);
    if (!U8(d, 0x74)) { vs = FM(vs, I32(d, 0x48)); hs = FM(hs, I32(d, 0x48)); }
    s32 lim = iabs(acc);
    if (iabs(vs) > lim) vs = vs > 0 ? acc : -acc;
    if (iabs(hs) > lim) hs = hs > 0 ? acc : -acc;
    I32(d, 0x40) = iabs(hs) + iabs(vs);
    vscale((s32 *)(d + 0x24), (s32 *)(ship + 0x34), hs);
    vscale((s32 *)(d + 0x30), (s32 *)(ship + 0x4c), vs);
    vscale((s32 *)(d + 0x18), (s32 *)(ship + 0x40), I32(d, 0x3c) - I32(d, 0x40));
  }
  if (g_Terrain && g_FrameCount > 5) {   /* pull up near the ground, ease off high up */
    s32 vz = I32(d, 0x38) + I32(d, 0x2c) + I32(d, 0x20), h, nrm[3];
    s32 z = I32(ship, 0x30) >> 8;
    s32 hz = *Terrain_HeightAt(g_Terrain, &h, (s32 *)(ship + 0x28), nrm, 1) >> 8;
    GLOBAL(0x004a2de4, u8) = U8(g_Terrain, 0x1cc);
    GLOBAL(0x004a2ddc, s32) = z;
    GLOBAL(0x004a2de0, s32) = hz;
    s32 alt = z - hz, k = 0x100, e;
    int scale = 0;
    if (vz > 0) {
      scale = 1;
      e = alt - 4000;
      if (e > 0) {
        if (alt <= 5000) {
          k = SHL(e, 8) / 1000;
          if (ship != g_Player) I32(d, 0x4c) = FM(FM(0x100, SHL(I32(data, 4), 8)), ft);
        } else k = SHL(e, 8) / -1000;
      }
    } else if (vz < 0 && ship != g_Player) {
      scale = 1;
      e = alt - 800;
      if (e < 0) {
        k = SHL(e, 8) / 500;
        I32(d, 0x4c) = FM(FM(0x100, SHL(I32(data, 4), 8)), ft);
        if (alt < 300) k = SHL(e, 8) / 300;
      }
    }
    if (scale) { I32(d, 0x2c) = FM(I32(d, 0x2c), k); I32(d, 0x38) = FM(I32(d, 0x38), k); I32(d, 0x20) = FM(I32(d, 0x20), k); }
  }
  if (!U8(ship, 0xe8) && (I32(d, 0x4c) || I32(d, 0x54) || I32(d, 0x50))) {
    u8 *a = PTR(ship, 0x20);
    if (a) ((void(__thiscall *)(u8 *))VT(a)[5])(a);
    Matrix3_Yaw(ship + 0x34, (s32 *)(d + 0x50));
    Matrix3_Pitch(ship + 0x34, (s32 *)(d + 0x4c));
    Matrix3_Roll(ship + 0x34, (s32 *)(d + 0x54));
  }
  for (int i = 0; i < 3; i++) I32(ship, 0x58 + 4 * i) = I32(d, 0x24 + 4 * i);
  for (int i = 0; i < 3; i++) I32(ship, 0x58 + 4 * i) += I32(d, 0x30 + 4 * i);
  for (int i = 0; i < 3; i++) I32(ship, 0x58 + 4 * i) += I32(d, 0x18 + 4 * i);
  static const int part[3] = {0x24, 0x30, 0x18};
  for (int p = 0; p < 3; p++) {
    s32 v[3];
    vscale(v, (s32 *)(d + part[p]), ft);
    for (int i = 0; i < 3; i++) I32(ship, 0x28 + 4 * i) += v[i];
  }
  return 1;
}


/* position after t at the current velocity */
static s32 *predict(u8 *d, s32 *out, s32 t, int side, int up, int fwd) {
  s32 p[3], v[3];
  u8 *ship = PTR(d, 8);
  for (int i = 0; i < 3; i++) p[i] = I32(ship, 0x28 + 4 * i);
  const int part[3] = {side, up, fwd};
  for (int k = 0; k < 3; k++) {
    vscale(v, (s32 *)(d + part[k]), t);
    for (int i = 0; i < 3; i++) p[i] += v[i];
  }
  for (int i = 0; i < 3; i++) out[i] = p[i];
  return out;
}
s32 *__thiscall FighterDynamics_Predict(u8 *d, s32 *out, s32 t) { return predict(d, out, t, 0x24, 0x30, 0x18); }   /* 00427c70 */
s32 *__thiscall CapitalDynamics_Predict(u8 *d, s32 *out, s32 t) { return predict(d, out, t, 0x1c, 0x28, 0x10); }   /* 00459f00 */

/* place at pos facing dir (row 1) at speed; the throttle follows */
static void place_orient(u8 *ship, const s32 *pos, const s32 *dir) {
  s32 c[3];
  for (int i = 0; i < 3; i++) I32(ship, 0x28 + 4 * i) = pos[i];
  Vec3_Cross(c, ship + 0x34, dir);
  if (!c[0] && !c[1] && !c[2]) { I32(ship, 0x34) = dir[1]; I32(ship, 0x38) = dir[0]; }   /* row 0 along dir: any other row 0 */
  for (int i = 0; i < 3; i++) I32(ship, 0x40 + 4 * i) = dir[i];
  Matrix3_Orthonormalize(ship + 0x34);
}
static void place_rest(u8 *d, const s32 *dir, s32 speed, int fwd, int side, int up) {
  s32 v[3];
  vscale(v, dir, speed);
  for (int i = 0; i < 3; i++) I32(d, fwd + 4 * i) = v[i];
  for (int i = 0; i < 3; i++) I32(PTR(d, 8), 0x58 + 4 * i) = v[i];
  for (int i = 0; i < 3; i++) I32(d, side + 4 * i) = I32(d, up + 4 * i) = 0;
}
void __thiscall FighterDynamics_Place(u8 *d, const s32 *pos, const s32 *dir, s32 speed) {         /* 00427e00 */
  place_orient(PTR(d, 8), pos, dir);
  I32(d, 0x3c) = speed;
  place_rest(d, dir, speed, 0x18, 0x24, 0x30);
  s32 t = speed / I32(PTR(d, 4), 0x10);
  if (t > 0x100) t = 0x100;
  ShipInput_Clear_(PTR(d, 0xc));
  I32(PTR(d, 0xc), 8) = t * 100 >> 8;
}
void __thiscall CapitalDynamics_Place(u8 *d, const s32 *pos, const s32 *dir, s32 speed) {         /* 0045a060 */
  place_orient(PTR(d, 8), pos, dir);
  s32 ms = SHL(I32(PTR(d, 4), 0x10), 8);
  if (ms < speed) speed = ms;
  I32(d, 0x34) = speed;
  place_rest(d, dir, speed, 0x10, 0x1c, 0x28);
  s32 m = I32(PTR(d, 4), 0x10), t = speed;
  if (m) t = speed / m;
  if (t > 0x100) t = 0x100;
  ShipInput_Clear_(PTR(d, 0xc));
  I32(PTR(d, 0xc), 8) = t * 100 >> 8;
}

/* 00427f60: dying: a random spin, kept */
u32 __fastcall FighterDynamics_Tumble(u8 *d) {
  if (!I32(d, 0x58)) {
    I32(d, 0x58) = Random_Signed(0x9600);
    I32(d, 0x5c) = Random_Signed(0x9600);
    I32(d, 0x60) = Random_Signed(0x9600);
  }
  u8 *ship = PTR(d, 8), *a = PTR(ship, 0x20);
  if (a) ((void(__thiscall *)(u8 *))VT(a)[5])(a);
  s32 r;
  r = FM(I32(d, 0x5c), g_FrameTime); Matrix3_Yaw(PTR(d, 8) + 0x34, &r);
  r = FM(I32(d, 0x58), g_FrameTime); Matrix3_Pitch(PTR(d, 8) + 0x34, &r);
  r = FM(I32(d, 0x60), g_FrameTime); return Matrix3_Roll(PTR(d, 8) + 0x34, &r);
}

/* ---- capital */
void __fastcall CDynFactory_dtor(u8 *f) { *(u32 *)f = VT_CDYNF; DynFactory_dtor_(f); }             /* 00459790 */
u8 *__thiscall CDynFactory_DeletingDtor(u8 *f, u8 flags) {                                         /* 004597a0 */
  CDynFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
u8 *__thiscall CDynFactory_Create(u8 *f, u8 *ship) {                                               /* 00459860 */
  u8 *d = op_new(0x64);
  if (d) {
    *(u32 *)d = VT_DYN;
    Dynamics_InitFields_(d);
    *(u32 *)d = VT_CDYN;
    CapitalDynamics_Init_(d, f);
  }
  CDynFactory_Adopt(f, d);
  PTR(d, 8) = ship;
  return d;
}
void __fastcall CapitalDynamics_dtor(u8 *d) { *(u32 *)d = VT_CDYN; Dynamics_dtor_(d); }            /* 0045a1e0 */
u8 *__thiscall CapitalDynamics_DeletingDtor(u8 *d, u8 flags) {                                     /* 004598b0 */
  CapitalDynamics_dtor_(d);
  if (flags & 1) op_delete(d);
  return d;
}
void __fastcall CapitalDynamics_Clear(u8 *d) { for (int o = 0x10; o <= 0x30; o += 4) I32(d, o) = 0; }   /* 004598d0 */
void __thiscall CapitalDynamics_Init(u8 *d, u8 *data) {                                            /* 004598f0 */
  CapitalDynamics_Clear_(d);
  Dynamics_Init_(d, data);
  I32(d, 0x40) = SHL(I32(PTR(d, 4), 0x18), 8) / 100;
  I32(d, 0x34) = 0;
  I32(d, 0x3c) = 0;
}
void __thiscall CapitalDynamics_SetSpeed(u8 *d, s32 s) {                                           /* 00459930 */
  for (int o = 0x1c; o <= 0x30; o += 4) I32(d, o) = 0;
  s32 v = SHL(s, 8);
  vscale((s32 *)(d + 0x10), (s32 *)(PTR(d, 8) + 0x40), v);
  I32(d, 0x34) = v;
  s32 m = I32(PTR(d, 4), 0x10);
  if (m) I32(PTR(d, 0xc), 8) = v / m * 100 >> 8;
}

/* 004599d0: as the fighter's, for the AI only: rates clamped to the full
   rate (then scaled by the frame), no damage, no terrain */
u8 __fastcall CapitalDynamics_Update(u8 *d) {
  s32 ft = g_FrameTime;
  u8 *in = PTR(d, 0xc), *data = PTR(d, 4), *ship = PTR(d, 8);
  I32(d, 0x50) = I32(in, 8);
  U8(d, 0x60) = (U8(in, 5) & 0x10) >> 4;
  s32 pf = 0, yf = ft, a;   /* pf: the original's stale stack when the pitch rate is 0 */
  I32(d, 0x44) = I32(in, 0x18);
  a = SHL(I32(data, 4), 8);
  if (a) {
    if (a < iabs(I32(d, 0x44))) I32(d, 0x44) = I32(d, 0x44) < 0 ? -a : a;
    I32(d, 0x44) = FM(I32(d, 0x44), ft);
    pf = FDiv(I32(d, 0x44), a);
  }
  I32(d, 0x48) = I32(in, 0x1c);
  s32 ya = SHL(I32(data, 8), 8);
  if (ya) {
    if (ya < iabs(I32(d, 0x48))) I32(d, 0x48) = I32(d, 0x48) < 0 ? -ya : ya;
    I32(d, 0x48) = FM(I32(d, 0x48), ft);
    yf = FDiv(I32(d, 0x48), ya);
  }
  I32(d, 0x4c) = I32(in, 0x20);
  a = SHL(I32(data, 0xc), 8);
  if (ya) {   /* (sic: the yaw rate decides) */
    if (a < iabs(I32(d, 0x4c))) I32(d, 0x4c) = I32(d, 0x4c) < 0 ? -a : a;
    I32(d, 0x4c) = FM(I32(d, 0x4c), ft);
  }
  if (!I32(data, 0x10)) I32(d, 0x4c) = I32(d, 0x44) = I32(d, 0x48) = 0;
  if (!U8(d, 0x60)) {
    I32(d, 0x3c) = FDiv(SHL(I32(d, 0x50), 8), 0x6400);
    I32(d, 0x3c) = FM(I32(d, 0x3c), SHL(I32(data, 0x10), 8));
  } else I32(d, 0x3c) = SHL(I32(data, 0x14), 8);
  s32 acc = FM(SHL(I32(data, 0x1c), 8), ft);
  s32 tgt = I32(d, 0x3c), spd = I32(d, 0x34);
  if (tgt != spd) {
    if (tgt < spd) acc = -acc;
    I32(d, 0x34) = iabs(tgt - spd) < acc ? tgt : spd + acc;
    if (I32(d, 0x34) < 0) I32(d, 0x34) = 0;
  }
  if (!g_NoSlide) {
    s32 speed = I32(d, 0x34);
    s32 vs = FM(-speed, pf), hs = FM(speed, yf);
    if (!U8(d, 0x60)) { vs = FM(vs, I32(d, 0x40)); hs = FM(hs, I32(d, 0x40)); }
    s32 lim = iabs(acc);
    if (iabs(vs) > lim) vs = vs > 0 ? acc : -acc;
    if (iabs(hs) > lim) hs = hs > 0 ? acc : -acc;
    I32(d, 0x38) = iabs(hs) + iabs(vs);
    vscale((s32 *)(d + 0x1c), (s32 *)(ship + 0x34), hs);
    vscale((s32 *)(d + 0x28), (s32 *)(ship + 0x4c), vs);
    vscale((s32 *)(d + 0x10), (s32 *)(ship + 0x40), I32(d, 0x34) - I32(d, 0x38));
  }
  if (I32(d, 0x44) || I32(d, 0x4c) || I32(d, 0x48)) {
    u8 *ap = PTR(ship, 0x20);
    if (ap) ((void(__thiscall *)(u8 *))VT(ap)[5])(ap);
    Matrix3_Yaw(ship + 0x34, (s32 *)(d + 0x48));
    Matrix3_Pitch(ship + 0x34, (s32 *)(d + 0x44));
    Matrix3_Roll(ship + 0x34, (s32 *)(d + 0x4c));
  }
  for (int i = 0; i < 3; i++) I32(ship, 0x58 + 4 * i) = I32(d, 0x1c + 4 * i);
  for (int i = 0; i < 3; i++) I32(ship, 0x58 + 4 * i) += I32(d, 0x28 + 4 * i);
  for (int i = 0; i < 3; i++) I32(ship, 0x58 + 4 * i) += I32(d, 0x10 + 4 * i);
  static const int part[3] = {0x1c, 0x28, 0x10};
  for (int p = 0; p < 3; p++) {
    s32 v[3];
    vscale(v, (s32 *)(d + part[p]), ft);
    for (int i = 0; i < 3; i++) I32(ship, 0x28 + 4 * i) += v[i];
  }
  return 1;
}

/* ---- ShipInput */
void __fastcall ShipInput_ctor(u8 *in) {                                                           /* 004103c0 */
  U8(in, 4) = 0; U8(in, 5) = 0;
  for (int o = 8; o <= 0x20; o += 4) I32(in, o) = 0;
}
void __fastcall ShipInput_Clear(u8 *in) {                                                          /* 00410440: keeps the throttle and flags 2, 0x20 */
  U8(in, 4) = 0; U8(in, 5) &= 0x22;
  for (int o = 0xc; o <= 0x20; o += 4) I32(in, o) = 0;
}

/* turn rate for a sideways offset s against the forward distance f:
   the larger s is relative to f, the harder the turn */
static int steer_rate(s32 s, s32 f, int levels, s32 *out) {
  static const s32 rate[6] = {0x2d00, 0x1b00, 0xf00, 0x800, 0x400, 0x200};
  for (int i = 0; i < levels; i++) if (SHL(s, i + 1) > f) { *out = rate[i]; return 1; }
  return 0;
}

/* 004104b0: turn rates (and throttle) toward a point; away from it unless
   chasing; when chasing, a lined-up shot snaps the nose on and fires */
void __thiscall ShipInput_SteerToward(u8 *in, s32 x, s32 y, s32 z, u8 chase) {
  u8 *ship = PTR(in, 0);
  s32 dv[3] = {x - I32(ship, 0x28), y - I32(ship, 0x2c), z - I32(ship, 0x30)};
  s32 L[3] = {dv[0], dv[1], dv[2]}, D2[3] = {dv[0], dv[1], dv[2]}, v;
  Vec3_MulMatrix(L, ship + 0x34);
  if (!chase && L[1] > 0 && L[2] < 0x6400 && L[2] > -0x6400) {   /* just ahead: loop away */
    I32(in, 8) = 100;
    U8(in, 5) &= ~0x10;
    I32(in, 0x20) = L[0] > 0 ? -0x2d00 : 0x2d00;
    I32(in, 0x18) = 0x2d00;
    return;
  }
  if (L[1] < 0) I32(in, 0x1c) = L[0] > 0 ? -0x2d00 : 0x2d00;   /* behind: turn hard */
  else if (L[0] <= 0) { if (steer_rate(-L[0], L[1], 6, &v)) I32(in, 0x1c) = v; }
  else if (steer_rate(L[0], L[1], 6, &v)) I32(in, 0x1c) = -v;
  if (L[2] <= 0) {
    s32 t = L[1] > 0 ? -L[2] : L[2];
    if (steer_rate(t, L[1], 5, &v)) I32(in, 0x18) = -v;
  } else if (steer_rate(L[2], L[1], 6, &v)) I32(in, 0x18) = v;
  I32(in, 0x20) = -FM(I32(in, 0x1c), g_FrameTime);
  if (!chase) { I32(in, 0x1c) = -I32(in, 0x1c); I32(in, 0x18) = -I32(in, 0x18); I32(in, 0x20) = -I32(in, 0x20); }
  s32 len;
  Vec3_Length(L, &len);
  s32 dist = len >> 8, thr = 0;
  u8 ab = 0;
  if (!chase) thr = 100;
  else if (dist > 5000) { thr = 100; ab = 1; }
  else if (dist > 2000) thr = 100;
  else if (dist > 1000) thr = 60;
  else if (dist > 200) thr = 10;
  I32(in, 8) = thr;
  U8(in, 5) = (U8(in, 5) & ~0x10) | (ab << 4);
  if (!(U8(in, 5) & 2) || dist >= 0x1194) return;
  ship = PTR(in, 0);
  if (crt_rand() % (4 - U8(PTR(ship, 0x94), 0x630)) && !U8(ship, 0x87)) return;
  s32 dot, ang, c;
  Vec3_DotTo(&dot, D2, PTR(in, 0) + 0x40);
  if (dot < 0) return;
  ang = SHL(U8(PTR(in, 0), 0x87) + 4, 8);
  c = *Angle_Cos(&dv[0], &ang);
  if (FM(len, c) > dot) return;
  ship = PTR(in, 0);
  if (U8(ship, 0xc6)) return;
  if (U8(ship, 0xc5)) { U8(in, 5) |= 0x80; return; }
  if (I32(ship, 0x70) == -1 && PTR(PTR(ship, 0x94), 0x7ac) != g_Player && crt_rand() % 2) return;
  Vec3_ShiftDownTo256(D2);
  for (int i = 0; i < 3; i++) I32(PTR(in, 0), 0x40 + 4 * i) = D2[i];
  Matrix3_Orthonormalize(PTR(in, 0) + 0x34);
  U8(in, 4) |= 1;
  I32(in, 0x1c) = I32(in, 0x18) = I32(in, 0x20) = 0;
}

const Hook dynamics_hooks[] = {
  {0x00426a30, (void *)DynFactory_dtor, "DynamicsFactory_dtor"}, {0x00426a40, (void *)DynFactory_DeletingDtor, "DynamicsFactory_DeletingDtor"},
  {0x00426a90, (void *)DynFactory_Create, "DynamicsFactory_Create"}, {0x00426ae0, (void *)Dynamics_DeletingDtor, "Dynamics_DeletingDtor"},
  {0x00426b00, (void *)Dynamics_InitFields, "Dynamics_InitFields"}, {0x00426b10, (void *)Dynamics_Init, "Dynamics_Init"},
  {0x00426b50, (void *)Dynamics_Predict, "Dynamics_Predict"}, {0x00426b80, (void *)Dynamics_dtor, "Dynamics_dtor"},
  {0x004270b0, (void *)FDynFactory_dtor, "FighterDynamicsFactory_dtor"}, {0x004270c0, (void *)FDynFactory_DeletingDtor, "FighterDynamicsFactory_DeletingDtor"},
  {0x004270f0, (void *)DynamicsData_Clear, "DynamicsData_Clear"}, {0x00427110, (void *)DynamicsData_Load, "DynamicsData_Load"},
  {0x00427180, (void *)FDynFactory_Create, "FighterDynamicsFactory_Create"}, {0x004271d0, (void *)FighterDynamics_DeletingDtor, "FighterDynamics_DeletingDtor"},
  {0x004271f0, (void *)FighterDynamics_ClearMotion, "FighterDynamics_ClearMotion"}, {0x00427220, (void *)FighterDynamics_Init, "FighterDynamics_Init"},
  {0x00427270, (void *)FighterDynamics_SetSpeed, "FighterDynamics_SetSpeed"}, {0x00427310, (void *)FighterDynamics_Update, "FighterDynamics_Update"},
  {0x00427c70, (void *)FighterDynamics_Predict, "FighterDynamics_Predict"},
  {0x00427e00, (void *)FighterDynamics_Place, "FighterDynamics_Place"}, {0x00427f60, (void *)FighterDynamics_Tumble, "FighterDynamics_Tumble"},
  {0x00428040, (void *)FighterDynamics_dtor, "FighterDynamics_dtor"},
  {0x00459790, (void *)CDynFactory_dtor, "CapitalDynamicsFactory_dtor"}, {0x004597a0, (void *)CDynFactory_DeletingDtor, "CapitalDynamicsFactory_DeletingDtor"},
  {0x004597d0, (void *)DynamicsData_Clear, "CapitalDynamicsData_Clear"}, {0x004597f0, (void *)CDynamicsData_Read, "CapitalDynamicsData_Read"},
  {0x00459860, (void *)CDynFactory_Create, "CapitalDynamicsFactory_Create"}, {0x004598b0, (void *)CapitalDynamics_DeletingDtor, "CapitalDynamics_DeletingDtor"},
  {0x004598d0, (void *)CapitalDynamics_Clear, "CapitalDynamics_Clear"}, {0x004598f0, (void *)CapitalDynamics_Init, "CapitalDynamics_Init"},
  {0x00459930, (void *)CapitalDynamics_SetSpeed, "CapitalDynamics_SetSpeed"}, {0x004599d0, (void *)CapitalDynamics_Update, "CapitalDynamics_Update"},
  {0x00459f00, (void *)CapitalDynamics_Predict, "CapitalDynamics_Predict"}, {0x0045a060, (void *)CapitalDynamics_Place, "CapitalDynamics_Place"},
  {0x0045a1e0, (void *)CapitalDynamics_dtor, "CapitalDynamics_dtor"},
  {0x004103c0, (void *)ShipInput_ctor, "ShipInput_ctor"}, {0x00410440, (void *)ShipInput_Clear, "ShipInput_Clear"},
  {0x004104b0, (void *)ShipInput_SteerToward, "ShipInput_SteerToward"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: every routine against the original on random ships,
   with recorders for rand, the random spin, the terrain height, file
   reads, allocation and the appearance's moved mark */
typedef struct {
  u8 dyn[0x80], ship[0x100], data[0x20], input[0x24], dmg[0x30], comp[4], appr[8], terrain[0x200], file[0xa0];
  u8 ctrl[0x800], heap[0x200];
  s32 out[3], pos[3], dir[3];
} DSide;
static DSide g_ds[2];
static int g_dsd;
static u32 g_dlog[2][256], g_dln[2], g_dheap[2], g_dstream[64], g_dpos[2];
static void dlog(u32 v) { if (g_dln[g_dsd] < 256) g_dlog[g_dsd][g_dln[g_dsd]] = v; g_dln[g_dsd]++; }
static u32 doff(const void *p) {
  const u8 *b = (const u8 *)&g_ds[g_dsd];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(DSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 dnext(void) { return g_dstream[g_dpos[g_dsd]++ & 63]; }
static s32 __cdecl dr_rand(void) { dlog(0x100); return (s32)(dnext() & 0x7fff); }
static s32 __cdecl dr_rsigned(s32 n) { dlog(0x110); dlog((u32)n); return (s32)(dnext() % (u32)(2 * n)) - n; }
static s32 __fastcall dr_long(u8 *f) { dlog(0x120); dlog(doff(f)); return (s32)dnext(); }
static s32 *__thiscall dr_height(u8 *t, s32 *out, s32 *xyz, s32 *nrm, u32 det) {
  dlog(0x130); dlog(doff(t)); dlog(doff(xyz)); dlog(det);
  *out = (s32)(dnext() & 0x1fffff); nrm[0] = nrm[1] = nrm[2] = 0x55;
  return out;
}
static u8 *__cdecl dr_new(u32 n) {
  dlog(0x140); dlog(n);
  u32 at = (g_dheap[g_dsd] + 3) & ~3u;
  if (at + n > sizeof g_ds[0].heap) return 0;
  g_dheap[g_dsd] = at + n;
  return g_ds[g_dsd].heap + at;
}
static void __cdecl dr_delete(void *p) { dlog(0x150); dlog(doff(p)); }
static void __fastcall dr_moved(u8 *a) { dlog(0x160); dlog(doff(a)); }
static void *g_dapprvt[6] = {0, 0, 0, 0, 0, (void *)dr_moved};
static s32 drnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u8 *g_dother;   /* a player that is not this ship */

static void d_build(DSide *S, int capital) {
  rng_fill(S, sizeof(DSide));
  u8 *d = S->dyn, *sh = S->ship, *da = S->data, *in = S->input;
  PTR(d, 4) = da; PTR(d, 8) = sh; PTR(d, 0xc) = in;
  I32(da, 4) = capital && !drnd(0, 5) ? 0 : drnd(1, 200);
  I32(da, 8) = capital && !drnd(0, 5) ? 0 : drnd(1, 200);
  I32(da, 0xc) = capital && !drnd(0, 5) ? 0 : drnd(1, 200);
  I32(da, 0x10) = capital && !drnd(0, 7) ? 0 : drnd(1, 1500);
  I32(da, 0x14) = drnd(0, 2000); I32(da, 0x18) = drnd(0, 30); I32(da, 0x1c) = drnd(0, 1500);
  s32 ms = I32(da, 0x10) << 8;
  if (capital) {
    for (int o = 0x10; o <= 0x30; o += 4) I32(d, o) = drnd(-0x8000, 0x8000);
    I32(d, 0x34) = drnd(0, ms + 0x100); I32(d, 0x3c) = drnd(0, ms + 0x100); I32(d, 0x40) = drnd(0, 0x50);
  } else {
    I32(d, 0x10) = 0x40; I32(d, 0x14) = drnd(0, 3) ? 0x40 : drnd(0, 0x40);
    for (int o = 0x18; o <= 0x38; o += 4) I32(d, o) = drnd(-0x8000, 0x8000);
    I32(d, 0x3c) = drnd(0, ms + 0x100); I32(d, 0x44) = drnd(0, ms + 0x100); I32(d, 0x48) = drnd(0, 0x50);
    I32(d, 0x58) = drnd(0, 1) ? 0 : drnd(-0x9600, 0x9600);
    for (int o = 0x75; o <= 0x77; o++) U8(d, o) = (u8)drnd(0, 1);
  }
  PTR(in, 0) = sh;
  U8(in, 4) = (u8)rng_next(); U8(in, 5) = (u8)rng_next();
  I32(in, 8) = drnd(0, 100);
  for (int o = 0xc; o <= 0x14; o += 4) I32(in, o) = drnd(-0x20, 0x20);
  for (int o = 0x18; o <= 0x20; o += 4) I32(in, o) = drnd(-0x4000, 0x4000);
  PTR(sh, 0x20) = drnd(0, 3) ? S->appr : 0;
  *(void *P32 *P32 *)S->appr = g_dapprvt;
  I32(sh, 0x28) = drnd(-0x100000, 0x100000); I32(sh, 0x2c) = drnd(-0x100000, 0x100000); I32(sh, 0x30) = drnd(0, 0x700000);
  for (int o = 0x34; o < 0x58; o += 4) I32(sh, o) = drnd(-0x100, 0x100);
  if (!I32(sh, 0x34) && !I32(sh, 0x38) && !I32(sh, 0x3c)) I32(sh, 0x34) = 0x100;
  PTR(sh, 0xa4) = S->dmg; PTR(S->dmg, 0x20) = S->comp;
  S->comp[0] = (u8)drnd(0, 100); S->comp[2] = (u8)drnd(0, 100);
  I32(sh, 0xc0) = drnd(-5, 100);
  U8(sh, 0xe8) = (u8)!drnd(0, 3);
  PTR(sh, 0x94) = S->ctrl; U8(S->ctrl, 0x630) = (u8)drnd(0, 3);
  U8(sh, 0x87) = (u8)drnd(0, 3); U8(sh, 0xc5) = (u8)!drnd(0, 3); U8(sh, 0xc6) = (u8)!drnd(0, 3);
  I32(sh, 0x70) = drnd(0, 1) ? -1 : 0;
  for (int i = 0; i < 3; i++) {
    S->pos[i] = drnd(-0x100000, 0x100000);
    S->dir[i] = drnd(-0x100, 0x100);
  }
  if (!drnd(0, 5)) { S->dir[0] = I32(sh, 0x34) * 2; S->dir[1] = I32(sh, 0x38) * 2; S->dir[2] = I32(sh, 0x3c) * 2; }   /* parallel to row 0 */
  if (!S->dir[0] && !S->dir[1] && !S->dir[2]) S->dir[2] = 0x100;
}

#define DNOP 39
static u32 d_op(int op, int s, DSide *S, u32 a, const s32 *rv) {
#define D1(ad, Ty, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define DV(ad, Ty, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  u8 *d = S->dyn;
  s32 t = rv[0];
  switch (op) {
    case 0: DV(0x00426a30, void(__fastcall *)(u8 *), DynFactory_dtor, S->data); return 0;
    case 1: return doff((void *)D1(0x00426a40, u8 *(__thiscall *)(u8 *, u8), DynFactory_DeletingDtor, S->data, (u8)a));
    case 2: return doff((void *)D1(0x00426a90, u8 *(__thiscall *)(u8 *, u8 *), DynFactory_Create, S->data, S->ship));
    case 3: return doff((void *)D1(0x00426ae0, u8 *(__thiscall *)(u8 *, u8), Dynamics_DeletingDtor, d, (u8)a));
    case 4: DV(0x00426b00, void(__fastcall *)(u8 *), Dynamics_InitFields, d); return 0;
    case 5: DV(0x00426b10, void(__thiscall *)(u8 *, u8 *), Dynamics_Init, d, S->data); return 0;
    case 6: return doff((void *)D1(0x00426b50, s32 *(__thiscall *)(u8 *, s32 *, s32), Dynamics_Predict, d, S->out, t));
    case 7: DV(0x00426b80, void(__fastcall *)(u8 *), Dynamics_dtor, d); return 0;
    case 8: DV(0x004270b0, void(__fastcall *)(u8 *), FDynFactory_dtor, S->data); return 0;
    case 9: return doff((void *)D1(0x004270c0, u8 *(__thiscall *)(u8 *, u8), FDynFactory_DeletingDtor, S->data, (u8)a));
    case 10: DV(0x004270f0, void(__fastcall *)(u8 *), DynamicsData_Clear, S->data); return 0;
    case 11: DV(0x00427110, void(__thiscall *)(u8 *, u8 *), DynamicsData_Load, S->data, S->file); return 0;
    case 12: return doff((void *)D1(0x00427180, u8 *(__thiscall *)(u8 *, u8 *), FDynFactory_Create, S->data, S->ship));
    case 13: return doff((void *)D1(0x004271d0, u8 *(__thiscall *)(u8 *, u8), FighterDynamics_DeletingDtor, d, (u8)a));
    case 14: DV(0x004271f0, void(__fastcall *)(u8 *), FighterDynamics_ClearMotion, d); return 0;
    case 15: DV(0x00427220, void(__thiscall *)(u8 *, u8 *), FighterDynamics_Init, d, S->data); return 0;
    case 16: DV(0x00427270, void(__thiscall *)(u8 *, s32), FighterDynamics_SetSpeed, d, rv[1]); return 0;
    case 17: return 0xff & D1(0x00427310, u8(__fastcall *)(u8 *), FighterDynamics_Update, d);
    case 18: return doff((void *)D1(0x00427c70, s32 *(__thiscall *)(u8 *, s32 *, s32), FighterDynamics_Predict, d, S->out, t));
    case 19: return 0;   /* 00427dd0 is vecmat.c's */
    case 20: DV(0x00427e00, void(__thiscall *)(u8 *, const s32 *, const s32 *, s32), FighterDynamics_Place, d, S->pos, S->dir, rv[2]); return 0;
    case 21: return doff((void *)D1(0x00427f60, u32(__fastcall *)(u8 *), FighterDynamics_Tumble, d));
    case 22: DV(0x00428040, void(__fastcall *)(u8 *), FighterDynamics_dtor, d); return 0;
    case 23: DV(0x00459790, void(__fastcall *)(u8 *), CDynFactory_dtor, S->data); return 0;
    case 24: return doff((void *)D1(0x004597a0, u8 *(__thiscall *)(u8 *, u8), CDynFactory_DeletingDtor, S->data, (u8)a));
    case 25: DV(0x004597d0, void(__fastcall *)(u8 *), DynamicsData_Clear, S->data); return 0;
    case 26: DV(0x004597f0, void(__thiscall *)(u8 *, u8 *), CDynamicsData_Read, S->data, S->file); return 0;
    case 27: return doff((void *)D1(0x00459860, u8 *(__thiscall *)(u8 *, u8 *), CDynFactory_Create, S->data, S->ship));
    case 28: return doff((void *)D1(0x004598b0, u8 *(__thiscall *)(u8 *, u8), CapitalDynamics_DeletingDtor, d, (u8)a));
    case 29: DV(0x004598d0, void(__fastcall *)(u8 *), CapitalDynamics_Clear, d); return 0;
    case 30: DV(0x004598f0, void(__thiscall *)(u8 *, u8 *), CapitalDynamics_Init, d, S->data); return 0;
    case 31: DV(0x00459930, void(__thiscall *)(u8 *, s32), CapitalDynamics_SetSpeed, d, rv[1]); return 0;
    case 32: return 0xff & D1(0x004599d0, u8(__fastcall *)(u8 *), CapitalDynamics_Update, d);
    case 33: return doff((void *)D1(0x00459f00, s32 *(__thiscall *)(u8 *, s32 *, s32), CapitalDynamics_Predict, d, S->out, t));
    case 34: DV(0x0045a060, void(__thiscall *)(u8 *, const s32 *, const s32 *, s32), CapitalDynamics_Place, d, S->pos, S->dir, rv[2]); return 0;
    case 35: DV(0x0045a1e0, void(__fastcall *)(u8 *), CapitalDynamics_dtor, d); return 0;
    case 36: DV(0x004103c0, void(__fastcall *)(u8 *), ShipInput_ctor, S->input); return 0;
    case 37: DV(0x00410440, void(__fastcall *)(u8 *), ShipInput_Clear, S->input); return 0;
    case 38: {
      s32 x = I32(S->ship, 0x28) + rv[3], y = I32(S->ship, 0x2c) + rv[4], z = I32(S->ship, 0x30) + rv[5];
      DV(0x004104b0, void(__thiscall *)(u8 *, s32, s32, s32, u8), ShipInput_SteerToward, S->input, x, y, z, (u8)(a & 1));
      return 0; }
  }
  return 0;
}
static const u32 g_dglob[][2] = {{0x004ab280, 4}, {0x004ab3c0, 4}, {0x004a2708, 4}, {0x004a26f0, 4}, {0x004a3524, 1}, {0x004abb64, 4},
                                 {0x004a2d90, 1}, {0x004a2de4, 1}, {0x004a2ddc, 4}, {0x004a2de0, 4}};
#define DG_N (sizeof g_dglob / sizeof g_dglob[0])
static int t_dynamics(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491050, (void *)dr_rand}, {0x46fc50, (void *)dr_rsigned}, {0x483e70, (void *)dr_long}, {0x45bf10, (void *)dr_height},
    {0x491080, (void *)dr_new}, {0x490810, (void *)dr_delete}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u32 gsave[DG_N], gres[2][DG_N];
  static u8 other[0x100];
  g_dother = other;
  for (u32 i = 0; i < DG_N; i++) gsave[i] = g_dglob[i][1] == 4 ? GLOBAL(g_dglob[i][0], u32) : GLOBAL(g_dglob[i][0], u8);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    static const u8 extra[5] = {17, 32, 38, 17, 38};
    int op = it % (DNOP + 5);
    if (op >= DNOP) op = extra[op - DNOP];
    int capital = op >= 23 && op <= 35;
    d_build(&g_ds[0], capital);
    for (int i = 0; i < 64; i++) g_dstream[i] = rng_next();
    u32 a = rng_next(), r[2];
    s32 rv[6], sr = drnd(4, 23);
    rv[0] = drnd(0, 0x400); rv[1] = drnd(0, 1500); rv[2] = drnd(0, 0x80000);
    for (int i = 3; i < 6; i++) rv[i] = drnd(-(1 << sr), 1 << sr);
    /* the globals */
    u32 gv[DG_N];
    int pl = drnd(0, 2) == 0;
    gv[0] = (u32)drnd(1, 0x40); gv[2] = drnd(0, 2) ? 0 : 1; gv[3] = (u32)drnd(0, 10);
    gv[4] = !drnd(0, 5); gv[5] = (u32)drnd(0, 1); gv[6] = !drnd(0, 5);
    gv[7] = rng_next() & 0xff; gv[8] = rng_scrub(rng_next()); gv[9] = rng_scrub(rng_next());
    U8(g_ds[0].terrain, 0x1cc) = (u8)rng_next();
    if (pl && U8(g_ds[0].ship, 0xe8) && !(U8(g_ds[0].input, 5) & 0x40)) gv[6] = 1;   /* the original slides on stale rates here */
    if (capital && !I32(g_ds[0].data, 4)) gv[6] = 1;                                   /* and here */
    const u8 *A = (const u8 *)&g_ds[0]; u8 *B = (u8 *)&g_ds[1];
    for (u32 i = 0; i + 4 <= sizeof(DSide); i += 4) {
      u32 x = *(const u32 *)(A + i);
      if (x >= (u32)A && x < (u32)A + sizeof(DSide)) x = x - (u32)A + (u32)B;
      *(u32 *)(B + i) = x;
    }
    for (int s = 0; s < 2; s++) {
      DSide *S = &g_ds[s];
      g_dsd = s; g_dln[s] = 0; g_dheap[s] = 0; g_dpos[s] = 0;
      gv[1] = (u32)(pl ? S->ship : g_dother);
      u32 gt = gv[2]; gv[2] = gt ? (u32)S->terrain : 0;
      for (u32 i = 0; i < DG_N; i++) { if (g_dglob[i][1] == 4) GLOBAL(g_dglob[i][0], u32) = gv[i]; else GLOBAL(g_dglob[i][0], u8) = (u8)gv[i]; }
      gv[2] = gt;
      r[s] = d_op(op, s, S, a, rv);
      for (u32 i = 0; i < DG_N; i++) gres[s][i] = g_dglob[i][1] == 4 ? doff((void *)GLOBAL(g_dglob[i][0], u32)) : GLOBAL(g_dglob[i][0], u8);
    }
    int ld = g_dln[0] != g_dln[1];
    for (u32 i = 0; !ld && i < g_dln[0] && i < 256; i++) ld = g_dlog[0][i] != g_dlog[1][i];
    int gd = 0;
    for (u32 i = 0; i < DG_N; i++) if (gres[0][i] != gres[1][i]) gd = (int)i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(DSide); i++) {
      if (A[i] != B[i] && i % 4 == 0) {
        u32 p = *(const u32 *)(A + i), q = *(const u32 *)(B + i);
        if (p >= (u32)A && p < (u32)A + sizeof(DSide) && p - (u32)A == q - (u32)B) { i += 3; continue; }
      }
      if (A[i] != B[i]) { md = (int)i + 1; break; }
    }
    int d = ld || gd || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %d mem %x ret %x/%x\n", op, it, ld, g_dln[0], g_dln[1], gd, md ? md - 1 : 0, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (u32 i = 0; i < DG_N; i++) { if (g_dglob[i][1] == 4) GLOBAL(g_dglob[i][0], u32) = gsave[i]; else GLOBAL(g_dglob[i][0], u8) = (u8)gsave[i]; }
  return bad;
}
const Test dynamics_tests[] = {{"dynamics", t_dynamics}, {0}};
#else
const Test dynamics_tests[] = {{0}};
#endif
