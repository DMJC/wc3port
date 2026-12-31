/* Shields: the base shields system, fighter shields (four quadrants,
   shield then armour, recharging from the damage pool at the ship's
   power setting), capital-ship shields, and the shield flash. Ported
   from the assembly.

   Quadrants by the angle between the ship's forward axis (row 1) and the
   hit direction: 2 front (under 55 deg), 0 rear (over 125), 3 left, 1
   right. FighterShieldData (0x24 at +4): +4 recharge rate, +8 shields,
   +0x18 armour (four each). FighterShields (0x50): +4 ship, +8 data,
   +0x10/+0x14 (0x40), +0x18 recharge fraction, +0x1c quadrant flags,
   +0x20 shields, +0x30 drained (recharges back), +0x40 armour.
   CapitalShields (0x44): +4 ship, +8 data, +0x10 fraction, +0x14
   shields, +0x24 drained, +0x34 armour. ShieldFx (0x7c): Mobile; +0x74
   ship ref (ship +0x78: a flash is showing). */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define SHL(x, n) ((s32)((u32)(x) << (n)))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define Object_ThrowDebris ORIG(0x0046ccf0, void(__thiscall *)(u8 *, u8 *, s32, s32))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjectList_Add ORIG(0x004867b0, void(__thiscall *)(u8 *, u8 *))
#define SoundBank_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define SoundBank_Play3D ORIG(0x00438d20, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Vec3_Normalize ORIG(0x0046dc80, void(__fastcall *)(s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Angle_Acos ORIG(0x0046fa00, s32 *(__cdecl *)(s32 *, const s32 *))
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, void(__fastcall *)(u8 *))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define ObjectType_dtor ORIG(0x0046c910, void(__fastcall *)(u8 *))
#define ObjectType_InitInstance ORIG(0x0046c970, void(__thiscall *)(u8 *, u8 *))
#define ObjectType_LoadBase ORIG(0x0046c9e0, void(__thiscall *)(u8 *, u8 *))
#define Resource_ctor ORIG(0x00486f10, void(__fastcall *)(u8 *))
#define Object_ctor ORIG(0x0048c880, void(__fastcall *)(u8 *))
#define Mobile_ctor ORIG(0x0045dd10, void(__fastcall *)(u8 *))
#define Mobile_InitType ORIG(0x0045dd40, void(__thiscall *)(u8 *, u8 *))
#define Mobile_dtor ORIG(0x0045dd60, void(__fastcall *)(u8 *))
#define ShieldsFactory_dtor_ ORIG(0x00458120, void(__fastcall *)(u8 *))
#define ShieldsFactory_InitInstance ORIG(0x00458150, void(__thiscall *)(u8 *, u8 *))
#define Shields_InitFields_ ORIG(0x004581c0, void(__fastcall *)(u8 *))
#define Shields_Init_ ORIG(0x004581d0, void(__thiscall *)(u8 *, u8 *))
#define Shields_dtor_ ORIG(0x00458220, void(__fastcall *)(u8 *))
#define FighterShieldsFactory_dtor_ ORIG(0x00458270, void(__fastcall *)(u8 *))
#define FighterShields_Clear_ ORIG(0x00458320, void(__fastcall *)(u8 *))
#define FighterShields_Init_ ORIG(0x00458360, void(__thiscall *)(u8 *, u8 *))
#define FighterShields_dtor_ ORIG(0x004588d0, void(__fastcall *)(u8 *))
#define CapShieldsFactory_dtor_ ORIG(0x0041dc40, void(__fastcall *)(u8 *))
#define CapShields_InitFields_ ORIG(0x0041dd10, void(__fastcall *)(u8 *))
#define CapShields_Init_ ORIG(0x0041dd30, void(__thiscall *)(u8 *, u8 *))
#define CapShields_dtor_ ORIG(0x0041e080, void(__fastcall *)(u8 *))
#define ShieldFxType_Clear ORIG(0x00434f10, void(__fastcall *)(u8 *))
#define ShieldFxType_dtor_ ORIG(0x00435000, void(__fastcall *)(u8 *))
#define ShieldFx_dtor_ ORIG(0x00435100, void(__fastcall *)(u8 *))
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_Objects ((u8 *)0x004b2540)
#define g_SoundBank ((u8 *)0x004a9580)
#define g_PanLeft GLOBAL(0x004a3a78, s32)
#define g_PanRight GLOBAL(0x004a3a7c, s32)
#define g_PanCentre GLOBAL(0x004a3a80, s32)
#define g_GameMode GLOBAL(0x004a41c8, s32)
#define g_SavedShieldsValid GLOBAL(0x004a4b54, u8)
#define g_SavedArmour ((s32 *)0x004b1808)
#define g_SavedShields ((s32 *)0x004b1818)
#define VT_SHIELDSFACTORY 0x0049d108
#define VT_FSHIELDSFACTORY 0x0049d118
#define VT_CSHIELDSFACTORY 0x0049bcb0
#define VT_SHIELDS 0x0049bcd8
#define VT_FSHIELDS 0x0049d128
#define VT_CSHIELDS 0x0049bcc0
#define VT_RESOBJ 0x0049b460
#define VT_MOBILE 0x0049b430
#define VT_SHIELDFX 0x0049c858
#define VT_SHIELDFXTYPE 0x0049c888
static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }

/* ---- the base system */
void __fastcall ShieldsFactory_dtor(u8 *f) { *(u32 *)f = VT_SHIELDSFACTORY; }                       /* 00458120 */
u8 *__thiscall ShieldsFactory_DeletingDtor(u8 *f, u8 flags) {                                     /* 00458130 */
  ShieldsFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
u8 *__thiscall ShieldsFactory_Create(u8 *f, u8 *ship) {                                           /* 00458180 */
  u8 *s = op_new(8);
  if (s) { *(u32 *)s = VT_SHIELDS; Shields_Init_(s, f); }
  ShieldsFactory_InitInstance(f, s);
  PTR(s, 4) = ship;
  return s;
}
void __thiscall Shields_Init(u8 *s, u8 *f) { (void)f; Shields_InitFields_(s); }                    /* 004581d0 */
void __fastcall Shields_dtor(u8 *s) { *(u32 *)s = VT_SHIELDS; }                                     /* 00458220 */
u8 *__thiscall Shields_DeletingDtor(u8 *s, u8 flags) {                                            /* 0041dcd0 */
  Shields_dtor_(s);
  if (flags & 1) op_delete(s);
  return s;
}
static void shield_load(u8 *f, u8 *iff) {
  if (I32(iff, 0x90) == 0x24) { File_Read(iff, f + 4, 0x24); return; }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a2628, iff);
  FatalError(g_ErrorMsg);
}
/* the hit quadrant: the angle from the ship's forward axis, signed by the
   (normalised) direction's x */
static int shield_quadrant(u8 *s, const s32 *dir, s32 *v) {
  s32 up[3], dot, a;
  cp3(v, dir);
  cp3(up, (s32 *)(PTR(s, 4) + 0x40));
  Vec3_Normalize(v);
  Vec3_DotTo(&dot, up, v);
  Angle_Acos(&a, &dot);
  if (v[0] < 0) a = -a;
  s32 m = a < 0 ? -a : a;
  if (m < 0x3700) return 2;
  if (m > 0x7d00) return 0;
  return a < 0 ? 3 : 1;   /* a == 0 is always the front */
}

/* ---- fighter shields */
void __thiscall FighterShieldData_Load(u8 *f, u8 *iff) { shield_load(f, iff); }                   /* 00458230 */
void __fastcall FighterShieldsFactory_dtor(u8 *f) { *(u32 *)f = VT_FSHIELDSFACTORY; ShieldsFactory_dtor_(f); }  /* 00458270 */
u8 *__thiscall FighterShieldsFactory_DeletingDtor(u8 *f, u8 flags) {                              /* 00458280 */
  FighterShieldsFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
u32 __cdecl FighterShieldsFactory_Kind(void) { return 1; }                                         /* 004582a0 */
u8 *__thiscall FighterShieldsFactory_Create(u8 *f, u8 *ship) {                                    /* 004582b0 */
  u8 *s = op_new(0x50);
  if (s) {
    *(u32 *)s = VT_SHIELDS;
    Shields_InitFields_(s);
    *(u32 *)s = VT_FSHIELDS;
    FighterShields_Init_(s, f);
  }
  PTR(s, 4) = ship;
  return s;
}
u8 *__thiscall FighterShields_DeletingDtor(u8 *s, u8 flags) {                                     /* 00458300 */
  FighterShields_dtor_(s);
  if (flags & 1) op_delete(s);
  return s;
}
void __fastcall FighterShields_Clear(u8 *s) {                                                     /* 00458320 */
  I32(s, 8) = 0;
  for (int k = 0; k < 4; k++) { U8(s, 0x1c + k) = 1; I32(s, 0x30 + 4 * k) = 0; I32(s, 0x40 + 4 * k) = 0; I32(s, 0x20 + 4 * k) = 0; }
  I32(s, 0x18) = 0; I32(s, 0x10) = 0; I32(s, 0x14) = 0;
}
void __thiscall FighterShields_Init(u8 *s, u8 *f) {                                               /* 00458360 */
  FighterShields_Clear_(s);
  PTR(s, 8) = f;
  I32(s, 0x10) = 0x40; I32(s, 0x18) = 0; I32(s, 0x14) = 0x40;
  for (int k = 0; k < 4; k++) { I32(s, 0x20 + 4 * k) = I32(f, 8 + 4 * k); I32(s, 0x40 + 4 * k) = I32(f, 0x18 + 4 * k); }
}
/* the whole points (and the carried fraction) moved back from the drained
   pools to the shields */
static void shield_refill(u8 *s, s32 z, int fo, int po, int so) {
  s32 n = z >> 8, acc = I32(s, fo) + (z & 0xff);
  I32(s, fo) = acc;
  if (acc > 0xff) { I32(s, fo) = acc & 0xff; n += acc >> 8; }
  for (int k = 0; k < 4; k++) {
    s32 av = I32(s, po + 4 * k), g = n < av ? n : av;
    I32(s, po + 4 * k) = av - g;
    I32(s, so + 4 * k) += g;
  }
}
/* 004583c0: the rate shared among the drained quadrants, less the power
   diverted from the shields (the ship's power setting, percent) */
u8 __fastcall Shields_Recharge(u8 *s) {
  s32 rate = I32(PTR(s, 8), 4), n = 0;
  for (int k = 0; k < 4; k++) n += I32(s, 0x30 + 4 * k) != 0;
  if (n) rate /= n;
  s32 x = I32(s, 0x14) * rate;
  s32 pct = SHL(U8(PTR(PTR(PTR(s, 4), 0xa4), 0x1c), 1), 8) / 100;
  s32 y = FM(x, pct);
  shield_refill(s, FM(x - y, g_FrameTime), 0x18, 0x30, 0x20);
  return 1;
}
/* 004584a0 */
u8 __thiscall FighterShields_IsUp(u8 *s, const s32 *dir) {
  s32 v[3];
  s32 h = I32(s, 0x20 + 4 * shield_quadrant(s, dir, v));
  if (h >= 1) h = 1;
  return h > 0;
}
/* 004585a0: the shield takes what it can (drained, to recharge), then the
   armour; armour damage sometimes throws debris; a shield-only hit shows
   the flash. Returns what got through. */
s32 __thiscall Shields_Hit(u8 *s, const s32 *dir, s32 dmg) {
  s32 v[3];
  int q = shield_quadrant(s, dir, v);
  s32 pan = q == 3 ? g_PanLeft : q == 1 ? g_PanRight : g_PanCentre;
  s32 sh = I32(s, 0x20 + 4 * q), t = dmg < sh ? dmg : sh;
  I32(s, 0x20 + 4 * q) = sh - t;
  dmg -= t;
  I32(s, 0x30 + 4 * q) += t;
  s32 ar = I32(s, 0x40 + 4 * q), t2 = dmg < ar ? dmg : ar;
  I32(s, 0x40 + 4 * q) = ar - t2;
  dmg -= t2;
  u8 *ship;
  if (t2 > 0) {
    if (crt_rand() % 3 == 0) {
      ship = PTR(s, 4);
      s32 k = crt_rand() % 3 + 1;
      Object_ThrowDebris(PTR(ship, 0x24), ship, k, 0);
    }
    ship = PTR(s, 4);
    if (g_Player == ship) SoundBank_Play(g_SoundBank, 0xdeaf0024, pan, 6, 0);
    else SoundBank_Play3D(g_SoundBank, 0xdeaf0026, I32(ship, 0x28), I32(ship, 0x2c), I32(ship, 0x30));
    return dmg;
  }
  if (U8(PTR(s, 4), 0x78)) return dmg;
  u8 *fx = Object_Spawn((const char *)0x004a4b58);
  cp3((s32 *)(fx + 0x40), v);
  Matrix3_Orthonormalize(fx + 0x34);
  for (int k = 0; k < 3; k++) v[k] = -dir[k];
  Vec3_MulMatrix(v, PTR(s, 4) + 0x34);
  Vec3_Normalize(v);
  for (int k = 0; k < 3; k++) v[k] = FM(v[k], 0xf00);
  Vec3_MulMatrixT(v, PTR(s, 4) + 0x34);
  ship = PTR(s, 4);
  for (int k = 0; k < 3; k++) I32(fx, 0x28 + 4 * k) = I32(ship, 0x28 + 4 * k) + v[k];
  ObjRef_Set(fx + 0x74, PTR(s, 4));
  U8(PTR(s, 4), 0x78) = 1;
  ObjectList_Add(g_Objects, fx);
  ship = PTR(s, 4);
  if (g_Player == ship) SoundBank_Play(g_SoundBank, 0xdeaf002a, pan, 6, 0);
  else SoundBank_Play3D(g_SoundBank, 0xdeaf0027, I32(ship, 0x28), I32(ship, 0x2c), I32(ship, 0x30));
  return dmg;
}
u32 __cdecl FighterShields_Kind(void) { return 1; }                                                /* 004588c0 */
/* 004588d0: the player's shields and armour carry over to the next
   mission in modes 8-10 */
void __fastcall FighterShields_dtor(u8 *s) {
  *(u32 *)s = VT_FSHIELDS;
  if (PTR(s, 4) == g_Player) {
    if (g_GameMode == 9 || g_GameMode == 10 || g_GameMode == 8) {
      for (int k = 0; k < 4; k++) { g_SavedShields[k] = I32(s, 0x20 + 4 * k); g_SavedArmour[k] = I32(s, 0x40 + 4 * k); }
      g_SavedShieldsValid = 1;
    } else g_SavedShieldsValid = 0;
  }
  Shields_dtor_(s);
}

/* ---- capital-ship shields */
void __thiscall CapitalShieldData_Load(u8 *f, u8 *iff) { shield_load(f, iff); }                   /* 0041dc00 */
void __fastcall CapitalShieldsFactory_dtor(u8 *f) { *(u32 *)f = VT_CSHIELDSFACTORY; ShieldsFactory_dtor_(f); }  /* 0041dc40 */
u8 *__thiscall CapitalShieldsFactory_DeletingDtor(u8 *f, u8 flags) {                              /* 0041dc50 */
  CapShieldsFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
u32 __cdecl CapitalShieldsFactory_Kind(void) { return 1; }                                         /* 0041dc70 */
u8 *__thiscall CapitalShieldsFactory_Create(u8 *f, u8 *ship) {                                    /* 0041dc80 */
  u8 *s = op_new(0x44);
  if (s) {
    *(u32 *)s = VT_SHIELDS;
    Shields_InitFields_(s);
    *(u32 *)s = VT_CSHIELDS;
    CapShields_Init_(s, f);
  }
  PTR(s, 4) = ship;
  return s;
}
u8 *__thiscall CapitalShields_DeletingDtor(u8 *s, u8 flags) {                                     /* 0041dcf0 */
  CapShields_dtor_(s);
  if (flags & 1) op_delete(s);
  return s;
}
void __fastcall CapitalShields_InitFields(u8 *s) {                                                /* 0041dd10 */
  I32(s, 8) = 0; I32(s, 0x10) = 0;
  for (int k = 0; k < 4; k++) { I32(s, 0x24 + 4 * k) = 0; I32(s, 0x34 + 4 * k) = 0; I32(s, 0x14 + 4 * k) = 0; }
}
void __thiscall CapitalShields_Init(u8 *s, u8 *f) {                                               /* 0041dd30 */
  CapShields_InitFields_(s);
  I32(s, 0x10) = 0;
  PTR(s, 8) = f;
  for (int k = 0; k < 4; k++) { I32(s, 0x14 + 4 * k) = I32(f, 8 + 4 * k); I32(s, 0x34 + 4 * k) = I32(f, 0x18 + 4 * k); }
}
u8 __fastcall CapitalShields_Recharge(u8 *s) {                                                    /* 0041dd80 */
  shield_refill(s, FM(I32(PTR(s, 8), 4) * g_FrameTime, g_FrameTime), 0x10, 0x24, 0x14);
  return 1;
}
u8 __thiscall CapitalShields_IsUp(u8 *s, const s32 *dir) {                                        /* 0041de00 */
  s32 v[3];
  s32 h = I32(s, 0x14 + 4 * shield_quadrant(s, dir, v));
  if (h >= 1) h = 1;
  return h > 0;
}
/* 0041df00: as the fighter's, without the flash */
s32 __thiscall CapitalShields_Hit(u8 *s, const s32 *dir, s32 dmg) {
  s32 v[3];
  int q = shield_quadrant(s, dir, v);
  s32 sh = I32(s, 0x14 + 4 * q), t = dmg < sh ? dmg : sh;
  I32(s, 0x14 + 4 * q) = sh - t;
  dmg -= t;
  I32(s, 0x24 + 4 * q) += t;
  s32 ar = I32(s, 0x34 + 4 * q), t2 = dmg < ar ? dmg : ar;
  I32(s, 0x34 + 4 * q) = ar - t2;
  dmg -= t2;
  if (t2 > 0) {
    if (crt_rand() % 0x19 == 0) {
      u8 *ship = PTR(s, 4);
      s32 k = crt_rand() % 6 + 1;
      Object_ThrowDebris(PTR(ship, 0x24), ship, k, 0);
    }
    u8 *ship = PTR(s, 4);
    SoundBank_Play3D(g_SoundBank, 0xdeaf0026, I32(ship, 0x28), I32(ship, 0x2c), I32(ship, 0x30));
  }
  return dmg;
}
u32 __cdecl CapitalShields_Kind(void) { return 1; }                                                /* 0041e070 */
void __fastcall CapitalShields_dtor(u8 *s) { *(u32 *)s = VT_CSHIELDS; Shields_dtor_(s); }           /* 0041e080 */

/* ---- the shield flash */
void __thiscall ShieldFxType_Load(u8 *t, u8 *iff) { ShieldFxType_Clear(t); ObjectType_LoadBase(t, iff); }  /* 00434f20 */
u8 *__thiscall ShieldFxType_Create(u8 *t) {                                                       /* 00434f40 */
  u8 *o = op_new(0x7c);
  if (o) {
    Resource_ctor(o);
    Matrix3_ctor(o + 0x34);
    *(u32 *)o = VT_RESOBJ;
    Object_ctor(o);
    PTR(o, 0x74) = 0;
    *(u32 *)o = VT_MOBILE;
    Mobile_ctor(o);
    *(u32 *)o = VT_SHIELDFX;
    ObjRef_Set(o + 0x74, 0);
    Mobile_InitType(o, t);
    U8(o, 0x1c) |= 1 | 0x10;
  }
  ObjectType_InitInstance(t, o);
  I32(o, 0x18) = 0;
  return o;
}
u8 *__thiscall ShieldFx_DeletingDtor(u8 *o, u8 flags) {                                           /* 00434fd0 */
  ShieldFx_dtor_(o);
  if (flags & 1) op_delete(o);
  return o;
}
u32 __cdecl ShieldFxType_ClassId(void) { return 0x3c; }                                            /* 00434ff0 */
void __fastcall ShieldFxType_dtor(u8 *t) { *(u32 *)t = VT_SHIELDFXTYPE; ObjectType_dtor(t); }      /* 00435000 */
u8 *__thiscall ShieldFxType_DeletingDtor(u8 *t, u8 flags) {                                       /* 00435010 */
  ShieldFxType_dtor_(t);
  if (flags & 1) op_delete(t);
  return t;
}
/* 00435030: rides with the ship while its animation runs, then frees the ship's flash */
u8 __fastcall ShieldFx_Update(u8 *o) {
  u8 keep = 0, *a = PTR(o, 0x20);
  if (a) keep = ((u8(__fastcall *)(u8 *))VT(a)[4])(a);
  u8 *ship = PTR(o, 0x74);
  if (!ship) keep = 0;
  if (keep) {
    s32 v[3] = {0, 0, 0};
    if (ship) cp3(v, (s32 *)(ship + 0x58));
    s32 dx = FM(v[0], g_FrameTime), dy = FM(v[1], g_FrameTime), dz = FM(v[2], g_FrameTime);
    I32(o, 0x28) += dx; I32(o, 0x2c) += dy; I32(o, 0x30) += dz;
    return keep;
  }
  if (ship) U8(ship, 0x78) = 0;
  return 0;
}
u32 __cdecl ShieldFx_TargetClass(void) { return 0x3c; }                                            /* 004350f0 */
void __fastcall ShieldFx_dtor(u8 *o) { *(u32 *)o = VT_SHIELDFX; Mobile_dtor(o); }                  /* 00435100 */

const Hook shields_hooks[] = {
  {0x00458120, (void *)ShieldsFactory_dtor, "ShieldsFactory_dtor"}, {0x00458130, (void *)ShieldsFactory_DeletingDtor, "ShieldsFactory_DeletingDtor"},
  {0x00458180, (void *)ShieldsFactory_Create, "ShieldsFactory_Create"}, {0x004581d0, (void *)Shields_Init, "Shields_Init"},
  {0x00458220, (void *)Shields_dtor, "Shields_dtor"}, {0x0041dcd0, (void *)Shields_DeletingDtor, "Shields_DeletingDtor"},
  {0x00458230, (void *)FighterShieldData_Load, "FighterShieldData_Load"}, {0x00458270, (void *)FighterShieldsFactory_dtor, "FighterShieldsFactory_dtor"},
  {0x00458280, (void *)FighterShieldsFactory_DeletingDtor, "FighterShieldsFactory_DeletingDtor"}, {0x004582a0, (void *)FighterShieldsFactory_Kind, "FighterShieldsFactory_Kind"},
  {0x004582b0, (void *)FighterShieldsFactory_Create, "FighterShieldsFactory_Create"}, {0x00458300, (void *)FighterShields_DeletingDtor, "FighterShields_DeletingDtor"},
  {0x00458320, (void *)FighterShields_Clear, "FighterShields_Clear"}, {0x00458360, (void *)FighterShields_Init, "FighterShields_Init"},
  {0x004583c0, (void *)Shields_Recharge, "Shields_Recharge"}, {0x004584a0, (void *)FighterShields_IsUp, "FighterShields_IsUp"},
  {0x004585a0, (void *)Shields_Hit, "Shields_Hit"}, {0x004588c0, (void *)FighterShields_Kind, "FighterShields_Kind"},
  {0x004588d0, (void *)FighterShields_dtor, "FighterShields_dtor"},
  {0x0041dc00, (void *)CapitalShieldData_Load, "CapitalShieldData_Load"}, {0x0041dc40, (void *)CapitalShieldsFactory_dtor, "CapitalShieldsFactory_dtor"},
  {0x0041dc50, (void *)CapitalShieldsFactory_DeletingDtor, "CapitalShieldsFactory_DeletingDtor"}, {0x0041dc70, (void *)CapitalShieldsFactory_Kind, "CapitalShieldsFactory_Kind"},
  {0x0041dc80, (void *)CapitalShieldsFactory_Create, "CapitalShieldsFactory_Create"}, {0x0041dcf0, (void *)CapitalShields_DeletingDtor, "CapitalShields_DeletingDtor"},
  {0x0041dd10, (void *)CapitalShields_InitFields, "CapitalShields_InitFields"}, {0x0041dd30, (void *)CapitalShields_Init, "CapitalShields_Init"},
  {0x0041dd80, (void *)CapitalShields_Recharge, "CapitalShields_Recharge"}, {0x0041de00, (void *)CapitalShields_IsUp, "CapitalShields_IsUp"},
  {0x0041df00, (void *)CapitalShields_Hit, "CapitalShields_Hit"}, {0x0041e070, (void *)CapitalShields_Kind, "CapitalShields_Kind"},
  {0x0041e080, (void *)CapitalShields_dtor, "CapitalShields_dtor"},
  {0x00434f20, (void *)ShieldFxType_Load, "ShieldFxType_Load"}, {0x00434f40, (void *)ShieldFxType_Create, "ShieldFxType_Create"},
  {0x00434fd0, (void *)ShieldFx_DeletingDtor, "ShieldFx_DeletingDtor"}, {0x00434ff0, (void *)ShieldFxType_ClassId, "ShieldFxType_ClassId"},
  {0x00435000, (void *)ShieldFxType_dtor, "ShieldFxType_dtor"}, {0x00435010, (void *)ShieldFxType_DeletingDtor, "ShieldFxType_DeletingDtor"},
  {0x00435030, (void *)ShieldFx_Update, "ShieldFx_Update"}, {0x004350f0, (void *)ShieldFx_TargetClass, "ShieldFx_TargetClass"},
  {0x00435100, (void *)ShieldFx_dtor, "ShieldFx_dtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: against the original with recorded callees; the vector
   and angle math runs for real */
#define Matrix3_ApplyRoll ORIG(0x0046e360, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_ApplyPitch ORIG(0x0046e1b0, void(__thiscall *)(u8 *, const s32 *))
typedef struct {
  u8 pad[0x20], s[0x60], fac[0x40], ship[0x100], ctl[0x20], pw[0x10], sp[2][0x100], t[0x60], appr[0x20], o[0x100];
  u8 file[0xa0], dir[0x10], heap[0x100];
} HSide;
static HSide g_hs[2];
static int g_hsd;
static u32 g_hlog[2][128], g_hln[2], g_hheap[2], g_hstream[32], g_hpos[2], g_hspawn[2];
static void hlog(u32 v) { if (g_hln[g_hsd] < 128) g_hlog[g_hsd][g_hln[g_hsd]] = v; g_hln[g_hsd]++; }
static u32 hoff(const void *p) {
  const u8 *b = (const u8 *)&g_hs[g_hsd];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(HSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 hnext(void) { return g_hstream[g_hpos[g_hsd]++ & 31]; }
static u8 *__cdecl hr_new(u32 n) {
  hlog(0x600); hlog(n);
  if (!(hnext() & 15)) return 0;
  u32 at = (g_hheap[g_hsd] + 3) & ~3u;
  if (at + n > sizeof g_hs[0].heap) return 0;
  g_hheap[g_hsd] = at + n;
  return g_hs[g_hsd].heap + at;
}
static void __cdecl hr_delete(void *p) { hlog(0x601); hlog(hoff(p)); }
static s32 __cdecl hr_rand(void) { hlog(0x602); return (s32)(hnext() & 0x7fff); }
static int __cdecl hr_sprintf(char *o, const char *f, u32 a) { hlog(0x603); hlog(hoff(o)); hlog((u32)f); hlog(hoff((void *)a)); return 0; }
static void __cdecl hr_fatal(const char *f) { hlog(0x604); hlog(hoff(f)); }
static u32 __thiscall hr_read(u8 *f, u8 *b, u32 n) {
  hlog(0x605); hlog(hoff(f)); hlog(hoff(b)); hlog(n);
  for (u32 i = 0; i < n; i++) b[i] = (u8)hnext();
  return n;
}
static u8 *__cdecl hr_spawn(const char *n) { hlog(0x606); hlog(hoff(n)); return g_hs[g_hsd].sp[g_hspawn[g_hsd]++ & 1]; }
static void __thiscall hr_debris(u8 *t, u8 *o, s32 k, s32 z) { hlog(0x607); hlog(hoff(t)); hlog(hoff(o)); hlog((u32)k); hlog((u32)z); }
static void __thiscall hr_refset(u8 *r, u8 *o) { hlog(0x608); hlog(hoff(r)); hlog(hoff(o)); PTR(r, 0) = o; }
static void __thiscall hr_add(u8 *l, u8 *o) { hlog(0x609); hlog(hoff(l)); hlog(hoff(o)); }
static void __thiscall hr_play(u8 *b, u32 id, s32 x, s32 y, s32 z) { hlog(0x60a); hlog(hoff(b)); hlog(id); hlog((u32)x); hlog((u32)y); hlog((u32)z); }
static void __thiscall hr_play3d(u8 *b, u32 id, s32 x, s32 y, s32 z) { hlog(0x60b); hlog(hoff(b)); hlog(id); hlog((u32)x); hlog((u32)y); hlog((u32)z); }
static void __thiscall hr_m2a(u8 *a, u8 *b) { hlog(0x60c); hlog(hoff(a)); hlog(hoff(b)); }
static void __thiscall hr_m2b(u8 *a, u8 *b) { hlog(0x60d); hlog(hoff(a)); hlog(hoff(b)); }
static void __thiscall hr_inittype(u8 *m, u8 *t) { hlog(0x60e); hlog(hoff(m)); hlog(hoff(t)); PTR(m, 0x24) = t; }
static void __fastcall hr_m1a(u8 *a) { hlog(0x60f); hlog(hoff(a)); }
static void __fastcall hr_m1b(u8 *a) { hlog(0x610); hlog(hoff(a)); }
static void __fastcall hr_m1c(u8 *a) { hlog(0x611); hlog(hoff(a)); }
static void __fastcall hr_m1d(u8 *a) { hlog(0x612); hlog(hoff(a)); }
static void __fastcall hr_m1e(u8 *a) { hlog(0x613); hlog(hoff(a)); }
static void __fastcall hr_m1f(u8 *a) { hlog(0x614); hlog(hoff(a)); }
static u8 __fastcall hv_anim(u8 *a) { hlog(0x620); hlog(hoff(a)); return (u8)(hnext() & 1); }
static void *g_havt[5] = {0, 0, 0, 0, (void *)hv_anim};
static s32 hrnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void h_build(HSide *S) {
  rng_fill(S, sizeof(HSide));
  u8 *s = S->s, *sh = S->ship;
  PTR(s, 4) = sh; PTR(s, 8) = S->fac;
  I32(S->fac, 4) = hrnd(0, 0x400);
  for (int k = 0; k < 4; k++) {
    I32(s, 0x20 + 4 * k) = hrnd(0, 3) ? hrnd(0, 0x200) : 0;
    I32(s, 0x30 + 4 * k) = hrnd(0, 2) ? hrnd(0, 0x200) : 0;
    I32(s, 0x40 + 4 * k) = hrnd(0, 3) ? hrnd(0, 0x200) : 0;
  }
  I32(s, 0x10) = hrnd(0, 0x300); I32(s, 0x14) = hrnd(0, 0x40); I32(s, 0x18) = hrnd(0, 0x1ff);
  PTR(sh, 0x24) = S->t; PTR(sh, 0xa4) = S->ctl; PTR(S->ctl, 0x1c) = S->pw; U8(S->pw, 1) = (u8)hrnd(0, 100);
  for (int k = 0; k < 3; k++) I32(sh, 0x28 + 4 * k) = hrnd(-0x100000, 0x100000);
  for (int i = 0; i < 9; i++) I32(sh, 0x34 + 4 * i) = i % 4 == 0 ? 0x100 : 0;
  { s32 a = hrnd(0, 0x167ff), b = hrnd(0, 0x167ff); Matrix3_ApplyRoll(sh + 0x34, &a); Matrix3_ApplyPitch(sh + 0x34, &b); }
  for (int k = 0; k < 3; k++) I32(sh, 0x58 + 4 * k) = hrnd(-0x4000, 0x4000);
  U8(sh, 0x78) = (u8)hrnd(0, 1);
  do { for (int k = 0; k < 3; k++) I32(S->dir, 4 * k) = hrnd(-0x400, 0x400); } while (!I32(S->dir, 0) && !I32(S->dir, 4) && !I32(S->dir, 8));
  if (!hrnd(0, 3)) for (int k = 0; k < 3; k++) I32(S->dir, 4 * k) = I32(sh, 0x40 + 4 * k) * hrnd(-2, 2) + hrnd(-8, 8);
  u8 *o = S->o;
  PTR(o, 0x20) = hrnd(0, 3) ? S->appr : 0; *(void *P32 *P32 *)S->appr = g_havt;
  PTR(o, 0x74) = hrnd(0, 3) ? sh : 0;
  for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) = hrnd(-0x100000, 0x100000);
}
#define HNOP 41
static u32 h_op(int op, int s, HSide *S, u32 a) {
#define H1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define HV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  typedef u8 *(__thiscall *DD)(u8 *, u8);
  typedef void(__fastcall *F1)(u8 *);
  typedef void(__thiscall *F2)(u8 *, u8 *);
  typedef u8 *(__thiscall *CR)(u8 *, u8 *);
  typedef u32(__cdecl *K)(void);
  u8 *sv = S->s, *f = S->fac;
  s32 dmg = (s32)(a % 0x300);
  switch (op) {
    case 0: HV(0x00458120, F1, ShieldsFactory_dtor, f); return 0;
    case 1: return hoff((void *)H1(0x00458130, DD, ShieldsFactory_DeletingDtor, f, (u8)a));
    case 2: { u8 *r = (u8 *)H1(0x00458180, CR, ShieldsFactory_Create, f, S->ship); return hoff(r); }
    case 3: HV(0x004581d0, F2, Shields_Init, sv, f); return 0;
    case 4: HV(0x00458220, F1, Shields_dtor, sv); return 0;
    case 5: return hoff((void *)H1(0x0041dcd0, DD, Shields_DeletingDtor, sv, (u8)a));
    case 6: HV(0x00458230, F2, FighterShieldData_Load, f, S->file); return 0;
    case 7: HV(0x00458270, F1, FighterShieldsFactory_dtor, f); return 0;
    case 8: return hoff((void *)H1(0x00458280, DD, FighterShieldsFactory_DeletingDtor, f, (u8)a));
    case 9: return H1(0x004582a0, K, FighterShieldsFactory_Kind);
    case 10: return hoff((void *)H1(0x004582b0, CR, FighterShieldsFactory_Create, f, S->ship));
    case 11: return hoff((void *)H1(0x00458300, DD, FighterShields_DeletingDtor, sv, (u8)a));
    case 12: HV(0x00458320, F1, FighterShields_Clear, sv); return 0;
    case 13: HV(0x00458360, F2, FighterShields_Init, sv, f); return 0;
    case 14: return 0xff & H1(0x004583c0, u8(__fastcall *)(u8 *), Shields_Recharge, sv);
    case 15: return 0xff & H1(0x004584a0, u8(__thiscall *)(u8 *, const s32 *), FighterShields_IsUp, sv, (s32 *)S->dir);
    case 16: return H1(0x004585a0, s32(__thiscall *)(u8 *, const s32 *, s32), Shields_Hit, sv, (s32 *)S->dir, dmg);
    case 17: return H1(0x004588c0, K, FighterShields_Kind);
    case 18: HV(0x004588d0, F1, FighterShields_dtor, sv); return 0;
    case 19: HV(0x0041dc00, F2, CapitalShieldData_Load, f, S->file); return 0;
    case 20: HV(0x0041dc40, F1, CapitalShieldsFactory_dtor, f); return 0;
    case 21: return hoff((void *)H1(0x0041dc50, DD, CapitalShieldsFactory_DeletingDtor, f, (u8)a));
    case 22: return H1(0x0041dc70, K, CapitalShieldsFactory_Kind);
    case 23: return hoff((void *)H1(0x0041dc80, CR, CapitalShieldsFactory_Create, f, S->ship));
    case 24: return hoff((void *)H1(0x0041dcf0, DD, CapitalShields_DeletingDtor, sv, (u8)a));
    case 25: HV(0x0041dd10, F1, CapitalShields_InitFields, sv); return 0;
    case 26: HV(0x0041dd30, F2, CapitalShields_Init, sv, f); return 0;
    case 27: return 0xff & H1(0x0041dd80, u8(__fastcall *)(u8 *), CapitalShields_Recharge, sv);
    case 28: return 0xff & H1(0x0041de00, u8(__thiscall *)(u8 *, const s32 *), CapitalShields_IsUp, sv, (s32 *)S->dir);
    case 29: return H1(0x0041df00, s32(__thiscall *)(u8 *, const s32 *, s32), CapitalShields_Hit, sv, (s32 *)S->dir, dmg);
    case 30: return H1(0x0041e070, K, CapitalShields_Kind);
    case 31: HV(0x0041e080, F1, CapitalShields_dtor, sv); return 0;
    case 32: HV(0x00434f20, F2, ShieldFxType_Load, S->t, S->file); return 0;
    case 33: return hoff((void *)H1(0x00434f40, u8 *(__thiscall *)(u8 *), ShieldFxType_Create, S->t));
    case 34: return hoff((void *)H1(0x00434fd0, DD, ShieldFx_DeletingDtor, S->o, (u8)a));
    case 35: return H1(0x00434ff0, K, ShieldFxType_ClassId);
    case 36: HV(0x00435000, F1, ShieldFxType_dtor, S->t); return 0;
    case 37: return hoff((void *)H1(0x00435010, DD, ShieldFxType_DeletingDtor, S->t, (u8)a));
    case 38: return 0xff & H1(0x00435030, u8(__fastcall *)(u8 *), ShieldFx_Update, S->o);
    case 39: return H1(0x004350f0, K, ShieldFx_TargetClass);
    case 40: HV(0x00435100, F1, ShieldFx_dtor, S->o); return 0;
  }
  return 0;
}
static int t_shields(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)hr_new}, {0x490810, (void *)hr_delete}, {0x491050, (void *)hr_rand}, {0x490820, (void *)hr_sprintf},
    {0x4702b0, (void *)hr_fatal}, {0x483c50, (void *)hr_read}, {0x434ec0, (void *)hr_spawn}, {0x46ccf0, (void *)hr_debris},
    {0x48cb40, (void *)hr_refset}, {0x4867b0, (void *)hr_add}, {0x438f60, (void *)hr_play}, {0x438d20, (void *)hr_play3d},
    {0x46c9e0, (void *)hr_m2a}, {0x46c970, (void *)hr_m2b}, {0x45dd40, (void *)hr_inittype}, {0x46c910, (void *)hr_m1a},
    {0x486f10, (void *)hr_m1b}, {0x46e0c0, (void *)hr_m1c}, {0x48c880, (void *)hr_m1d}, {0x45dd10, (void *)hr_m1e},
    {0x45dd60, (void *)hr_m1f}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  static const u32 gl[] = {0x004ab280, 0x004ab3c0, 0x004a41c8, 0x004b1808, 0x004b180c, 0x004b1810, 0x004b1814, 0x004b1818,
    0x004b181c, 0x004b1820, 0x004b1824};
  enum { NG = sizeof gl / sizeof gl[0] };
  u32 gsave[NG], gres[2][NG];
  u8 vsave = g_SavedShieldsValid, vres[2];
  for (int i = 0; i < NG; i++) gsave[i] = GLOBAL(gl[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 24000; it++) {
    static const u8 extra[9] = {14, 15, 16, 16, 16, 27, 29, 29, 18};
    int op = it % (HNOP + 9);
    if (op >= HNOP) op = extra[op - HNOP];
    h_build(&g_hs[0]);
    for (int i = 0; i < 32; i++) g_hstream[i] = rng_next();
    if (op == 2 || op == 10 || op == 23 || op == 33) g_hstream[0] |= 1;   /* the Create functions do not check the allocation */
    u32 a = rng_next(), r[2], gv[NG];
    for (int i = 0; i < NG; i++) gv[i] = rng_scrub(rng_next());
    gv[0] = (u32)hrnd(1, 0x40); gv[2] = (u32)hrnd(7, 11);
    int pl = hrnd(0, 1);
    u8 vs = (u8)rng_next();
    const u8 *A = (const u8 *)&g_hs[0]; u8 *B = (u8 *)&g_hs[1];
    for (u32 i = 0; i + 4 <= sizeof(HSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(HSide)) v = v - (u32)A + (u32)B;
      *(u32 *)(B + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      g_hsd = s; g_hln[s] = 0; g_hheap[s] = 0; g_hpos[s] = 0; g_hspawn[s] = 0;
      gv[1] = pl ? (u32)g_hs[s].ship : 0x1234;
      for (int i = 0; i < NG; i++) GLOBAL(gl[i], u32) = gv[i];
      g_SavedShieldsValid = vs;
      r[s] = h_op(op, s, &g_hs[s], a);
      for (int i = 0; i < NG; i++) gres[s][i] = hoff((void *)GLOBAL(gl[i], u32));
      vres[s] = g_SavedShieldsValid;
    }
    int ld = g_hln[0] != g_hln[1];
    for (u32 i = 0; !ld && i < g_hln[0] && i < 128; i++) ld = g_hlog[0][i] != g_hlog[1][i];
    int gd = vres[0] != vres[1] ? 0x100 : 0;
    for (int i = 0; i < NG; i++) if (gres[0][i] != gres[1][i]) gd = i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(HSide); i++) {
      if (A[i] == B[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(HSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(B + j);
        if (p >= (u32)A && p < (u32)A + sizeof(HSide) && p - (u32)A == q - (u32)B) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int d = ld || gd || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %x mem %x ret %x/%x\n", op, it, ld, g_hln[0], g_hln[1], gd, md ? md - 1 : 0, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (int i = 0; i < NG; i++) GLOBAL(gl[i], u32) = gsave[i];
  g_SavedShieldsValid = vsave;
  return bad;
}
const Test shields_tests[] = {{"shields", t_shields}, {0}};
#else
const Test shields_tests[] = {{0}};
#endif
