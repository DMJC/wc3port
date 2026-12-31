/* The campaign's game data classes: the 12 wingmen (status: 0 removed,
   +-(level + 1), negative while unavailable; kills, ace kills), the
   player's kills and callsign, the game flags (a FlagSet at 4a9ad0),
   the loadout ships with their hardpoints and the armory items, and the
   Cargo space object. Ported from the assembly (WC3W.EXE 4077e0-407d70,
   4085a0-408746, 460940-460e2b, 46c730-46c8f3). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))

#define STATUS ((s32 *)0x004a9b38)
#define KILLS ((s32 *)0x004a9aa0)
#define ACES ((s32 *)0x004a9ae8)
#define PLAYER_KILLS GLOBAL(0x004a9b34, s32)
#define PLAYER_ACES GLOBAL(0x004a9a98, s32)
#define SHIP_COUNT GLOBAL(0x004a9ae0, s32)
#define SHIPS GLOBAL(0x004a9ae4, u8 *P32)
#define ARMORY_COUNT GLOBAL(0x004a9adc, s32)
#define ARMORY GLOBAL(0x004a9b30, u8 *P32)
#define SCENE_NO GLOBAL(0x004a3584, s32)
#define FLAGS_OBJ ((u8 *)0x004a9ad0)
#define SRC_GD ((const char *)0x0049faec)
#define E_PILOT ((const char *)0x0049fe14)

#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_Pitch ORIG(0x0046e6c0, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_Yaw ORIG(0x0046e6f0, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_Roll ORIG(0x0046e720, void(__thiscall *)(u8 *, const u8 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, u32(__cdecl *)(s32 *, const u8 *))
#define SpaceObject_dtor ORIG(0x0045dd60, void(__fastcall *)(u8 *))
#define Hardpoint_dtor ORIG(0x00460970, void(__fastcall *)(u8 *))
/* the hooks, through their original addresses */
#define X_GetLevel ORIG(0x004078e0, s32(__cdecl *)(s32))
#define X_FlagSetBit ORIG(0x0046c7e0, void(__thiscall *)(u8 *, s32, s32))
#define X_FlagGetBit ORIG(0x0046c850, s32(__thiscall *)(u8 *, s32))
#define X_FlagSetAll ORIG(0x0046c8b0, void(__thiscall *)(u8 *, s32))
#define X_FlagAlloc ORIG(0x0046c750, void(__thiscall *)(u8 *, s32))
#define X_CargoReset ORIG(0x004085e0, void(__fastcall *)(u8 *))
#define X_CargoDtor ORIG(0x00408740, void(__fastcall *)(u8 *))
#define X_HardpointCtor ORIG(0x00460940, u8 *(__fastcall *)(u8 *))
#define X_ShipFree ORIG(0x00460af0, void(__fastcall *)(u8 *))
#define X_ItemFree ORIG(0x00460d00, void(__fastcall *)(u8 *))

static void check_pilot(s32 i, s32 line) { if (i < 0 || i >= 12) FatalError(E_PILOT, SRC_GD, line); }
static s32 iabs(s32 v) { return v < 0 ? -v : v; }
static u32 cstrlen(const char *s) { u32 n = 0; while (s[n]) n++; return n; }

/* ---- wingmen */
/* 004077e0: the level moved by d (0-15), the availability kept */
void __cdecl Pilot_AdjustLevel(s32 i, s32 d) {
  check_pilot(i, 0x1ff);
  s32 v = STATUS[i];
  if (!v) return;
  s32 l = d + iabs(v) - 1;
  if (l < 0) l = 0;
  else if (l > 15) l = 15;
  l++;
  STATUS[i] = v < 0 ? -l : l;
}
/* 00407850 */
void __cdecl Pilot_Remove(s32 i) { check_pilot(i, 0x22a); STATUS[i] = 0; }
/* 00407890: (available) */
void __cdecl Pilot_SetLevel(s32 i, s32 l) {
  check_pilot(i, 0x237);
  if (l < 0) l = 0;
  else if (l > 15) l = 15;
  STATUS[i] = l + 1;
}
/* 004078e0: -1 when removed */
s32 __cdecl Pilot_GetLevel(s32 i) {
  check_pilot(i, 0x253);
  s32 v = STATUS[i];
  return v ? iabs(v) - 1 : -1;
}
/* 00407920 */
void __cdecl Pilot_SetUnavailable(s32 i) { check_pilot(i, 0x268); if (STATUS[i] > 0) STATUS[i] = -STATUS[i]; }
/* 00407960 */
void __cdecl Pilot_SetAvailable(s32 i) { check_pilot(i, 0x279); if (STATUS[i] < 0) STATUS[i] = -STATUS[i]; }
/* 004079a0: (removed counts as unavailable) */
s32 __cdecl Pilot_IsUnavailable(s32 i) { check_pilot(i, 0x28a); return STATUS[i] <= 0; }
/* 004079e0 */
s32 *__cdecl Pilots_GetStatusArray(void) { return STATUS; }
/* 004079f0 */
void __cdecl Pilot_AddKills(s32 i, s32 k, s32 a) {
  check_pilot(i, 0x2bf);
  if (k > 0) KILLS[i] += k;
  if (a > 0) ACES[i] += a;
}
/* (s32)(n * the float at c), as the original's x87 code and _ftol */
static s32 ftol_mul(s32 n, u32 c) {
  s32 r;
#if defined(__x86_64__)   /* (the same x87 operations; fisttp truncates as _ftol) */
  s64 q;
  __asm__ volatile("fildl %1\n\tfmuls (%2)\n\tfisttpll %0" : "=m"(q) : "m"(n), "r"((u8 *)(u64)c) : "memory");
  r = (s32)q;
#else
  __asm__ volatile("fildl %1\n\tfmuls (%2)\n\tcalll *%3" : "=a"(r) : "m"(n), "r"(c), "r"(0x00491110) : "edx", "memory", "cc");
#endif
  return r;
}
/* 00407a40: the wingmen's share of the kills (not pilot `except`, nor the
   absent ones), scaled by a random factor and their level */
void __cdecl Pilots_ShareKills(s32 kills, s32 except) {
  for (s32 i = 0; i < 12; i++) {
    s32 lvl = X_GetLevel(i);
    s32 scene = SCENE_NO;
    if (KILLS[i] == -1 || except == i || lvl == -1) continue;
    if (i == 6 && GLOBAL(0x004abc7c, s32) == 1) continue;
    if (i == 4 && (scene < 0xd || GLOBAL(0x004abc78, s32) == 1)) continue;
    if (i == 9 && GLOBAL(0x004abae0, s32) != 0) continue;
    if (i == 2 && GLOBAL(0x004abc9c, s32) != 0) continue;
    s32 n = ftol_mul(crt_rand() % 10 + 1, 0x0049b408) * kills;
    if (lvl < 5) n = (1 - ftol_mul(crt_rand() % 10 + 1, 0x0049b40c)) * n;
    else if (lvl > 10) n = (ftol_mul(crt_rand() % 10 + 1, 0x0049b40c) + 1) * n;
    KILLS[i] += n;
  }
}
/* 00407b70 */
s32 __cdecl Pilot_GetKills(s32 i) { check_pilot(i, 0x30f); return KILLS[i]; }
/* 00407ba0 */
s32 __cdecl Pilot_GetAceKills(s32 i) { check_pilot(i, 0x31c); return ACES[i]; }
/* 00407bd0 */
s32 *__cdecl Pilots_GetKillsArray(void) { return KILLS; }
/* 00407be0 */
s32 *__cdecl Pilots_GetAceKillsArray(void) { return ACES; }

/* ---- the player */
/* 00407bf0 */
void __cdecl Player_SetKills(s32 k, s32 a) {
  PLAYER_KILLS = k;
  if (k <= 0) PLAYER_KILLS = 0;
  PLAYER_ACES = a > 0 ? a : 0;
}
/* 00407c20 */
void __cdecl Player_AddKills(s32 k, s32 a) {
  if (k > 0) PLAYER_KILLS += k;
  if (a > 0) PLAYER_ACES += a;
}
/* 00407c40 */
s32 __cdecl Player_GetKills(void) { return PLAYER_KILLS; }
/* 00407c50 */
s32 __cdecl Player_GetAceKills(void) { return PLAYER_ACES; }
/* 00407cd0 */
char *__cdecl Player_GetCallsign(void) { return (char *)0x004a9b20; }

/* ---- the game flags and tables */
/* 00407ce0 */
void __cdecl GameFlags_Set(s32 i, s32 v) { X_FlagSetBit(FLAGS_OBJ, i, v); }
/* 00407d00 */
s32 __cdecl GameFlags_Get(s32 i) { return X_FlagGetBit(FLAGS_OBJ, i); }
/* 00407d10 */
void __cdecl GameFlags_Fill(s32 v) { X_FlagSetAll(FLAGS_OBJ, v); }
/* 00407d20 */
u8 *__cdecl GameShips_Get(s32 i) { return i >= 0 && i < SHIP_COUNT ? SHIPS + i * 0x2c : 0; }
/* 00407d50 */
u8 *__cdecl Armory_GetEntry(s32 i) { return i >= 0 && i < ARMORY_COUNT ? ARMORY + i * 0x24 : 0; }

/* ---- FlagSet: +0 bits, +4 bytes, +8 the bytes */
/* 0046c750 */
void __thiscall FlagSet_Alloc(u8 *f, s32 n) {
  if (*(u8 *P32 *)(f + 8)) { Mem_Free(*(u8 *P32 *)(f + 8)); *(u8 *P32 *)(f + 8) = 0; }
  I32(f, 0) = n;
  I32(f, 4) = n % 8 > 0 ? n / 8 + 1 : n / 8;
  *(u8 *P32 *)(f + 8) = Mem_Alloc((u32)I32(f, 4));
  X_FlagSetAll(f, 0);
}
/* 0046c730 */
u8 *__thiscall FlagSet_ctor(u8 *f, s32 n) {
  *(u8 *P32 *)(f + 8) = 0;
  X_FlagAlloc(f, n);
  return f;
}
/* 0046c7e0: (clearing a bit clears its whole byte, as the original) */
void __thiscall FlagSet_SetBit(u8 *f, s32 i, s32 v) {
  if (i < 0 || I32(f, 0) <= i) FatalError((const char *)0x004a5954, (const char *)0x004a5988, 0x52);
  u8 *b = *(u8 *P32 *)(f + 8) + i / 8;
  u32 sh = (u32)(i % 8) & 31;
  if (v) *b |= (u8)(1u << sh);
  else *b &= (u8)(0u << sh);
}
/* 0046c850: the bit's value in place (not 0 / 1) */
s32 __thiscall FlagSet_GetBit(u8 *f, s32 i) {
  if (i < 0 || I32(f, 0) <= i) FatalError((const char *)0x004a59a8, (const char *)0x004a5988, 0x68);
  s32 c = (s8)(*(u8 *P32 *)(f + 8))[i / 8];
  return c & (s32)(1u << ((u32)(i % 8) & 31));
}
/* 0046c8b0 */
void __thiscall FlagSet_SetAll(u8 *f, s32 v) {
  for (s32 i = 0; i < I32(f, 4); i++) (*(u8 *P32 *)(f + 8))[i] = v ? 0xff : 0;
}

/* ---- Hardpoint (0x20): +4 capacity, +8 weapon (-1 none), +c count,
   +1c fixed */
/* 00460940 */
u8 *__fastcall Hardpoint_ctor(u8 *h) {
  I32(h, 0) = 0x5f;
  I32(h, 8) = -1;
  I32(h, 0xc) = 0;
  I32(h, 0x18) = -1;
  I32(h, 0x14) = -1;
  I32(h, 0x10) = -1;
  I32(h, 0x1c) = 0;
  I32(h, 4) = 1;
  return h;
}
/* 00460980 */
void __thiscall Hardpoint_SetWeapon(u8 *h, s32 w, s32 n) {
  if (I32(h, 0x1c)) return;
  I32(h, 8) = w;
  if (n >= 0 && I32(h, 4) >= n) I32(h, 0xc) = n;
}
/* 004609a0 */
void __thiscall Hardpoint_AddCount(u8 *h, s32 n) {
  if (I32(h, 0x1c) || I32(h, 8) == -1) return;
  I32(h, 0xc) += n;
  if (I32(h, 4) < I32(h, 0xc)) I32(h, 0xc) = I32(h, 4);
}
/* 004609d0 */
void __thiscall Hardpoint_RemoveCount(u8 *h, s32 n) {
  if (I32(h, 0x1c)) return;
  I32(h, 0xc) -= n;
  if (I32(h, 0xc) < 0) I32(h, 0xc) = 0;
}
/* 004609f0 */
void __fastcall Hardpoint_Clear(u8 *h) { I32(h, 8) = -1; I32(h, 0xc) = 0; }

/* ---- LoadoutShip (0x2c): +0 available, +4 hardpoints, +8 their array,
   +c decoys, +10 name length, +14 sub lines, +18 name, +1c lines,
   +20 object name (9) */
/* 00460a00 */
u8 *__fastcall LoadoutShip_ctor(u8 *s) {
  I32(s, 0) = 1;
  I32(s, 0xc) = 0; I32(s, 4) = 0; I32(s, 8) = 0; I32(s, 0x18) = 0; I32(s, 0x1c) = 0;
  U8(s, 0x20) = 0;
  return s;
}
/* 00460af0: (the pointers are left as they are) */
void __fastcall LoadoutShip_Free(u8 *s) {
  u8 *hp = *(u8 *P32 *)(s + 8);
  if (hp) {
    s32 n = *(s32 *)(hp - 4);
    for (s32 i = n - 1; i >= 0; i--) Hardpoint_dtor(hp + i * 0x20);
    op_delete(hp - 4);
  }
  if (*(u8 *P32 *)(s + 0x18)) Mem_Free(*(u8 *P32 *)(s + 0x18));
  if (*(u8 *P32 *)(s + 0x1c)) Mem_Free(*(u8 *P32 *)(s + 0x1c));
}
/* 00460a30 */
void __thiscall LoadoutShip_Init(u8 *s, s32 nhp, s32 len, s32 nsub) {
  X_ShipFree(s);
  I32(s, 4) = nhp;
  u8 *a = op_new((u32)(nhp << 5) + 4);
  if (a) {
    *(s32 *)a = nhp;
    for (s32 k = 0; k < nhp; k++) X_HardpointCtor(a + 4 + k * 0x20);
    *(u8 *P32 *)(s + 8) = a + 4;
  } else *(u8 *P32 *)(s + 8) = 0;
  if (len <= 0) {
    I32(s, 0x1c) = 0; I32(s, 0x10) = 0; I32(s, 0x14) = 0; I32(s, 0x18) = 0;
  } else {
    I32(s, 0x10) = len + 1;
    I32(s, 0x14) = nsub;
    *(u8 *P32 *)(s + 0x18) = Mem_Alloc((u32)len + 1);
    *(u8 *P32 *)(s + 0x1c) = Mem_Alloc((u32)(I32(s, 0x14) * I32(s, 0x10)));
  }
  for (s32 i = 0; i < I32(s, 0x14); i++) (*(u8 *P32 *)(s + 0x1c))[I32(s, 0x10) * i] = 0;
}
static u32 clamp_len(const char *t, s32 max) { u32 n = cstrlen(t) + 1; return (s32)n > max ? (u32)max : n; }
/* 00460b50 */
void __thiscall LoadoutShip_SetName(u8 *s, const char *t) { crt_strncpy(*(char *P32 *)(s + 0x18), t, clamp_len(t, I32(s, 0x10))); }
/* 00460b90 */
void __thiscall LoadoutShip_SetSubLine(u8 *s, s32 k, const char *t) {
  if (k < 0 || I32(s, 0x14) <= k) return;
  u32 n = clamp_len(t, I32(s, 0x10));
  crt_strncpy(*(char *P32 *)(s + 0x1c) + k * I32(s, 0x10), t, n);
}
/* the 9-byte object name */
static void set_object(u8 *dst, const char *t) {
  u32 n = cstrlen(t) + 1;
  if ((s32)n > 9) { crt_strncpy((char *)dst, t, 8); dst[8] = 0; }
  else crt_strncpy((char *)dst, t, n);
}
/* 00460be0 */
void __thiscall LoadoutShip_SetObject(u8 *s, const char *t) { set_object(s + 0x20, t); }
/* 00460c30 */
char *__thiscall LoadoutShip_GetSubLine(u8 *s, s32 k) {
  return k >= 0 && I32(s, 0x14) > k ? *(char *P32 *)(s + 0x1c) + I32(s, 0x10) * k : 0;
}

/* ---- ArmoryItem (0x24): +0 mask, +4 available, +8 name length,
   +c sub lines, +10 name, +14 lines, +18 object name */
/* 00460c50 */
u8 *__fastcall ArmoryItem_ctor(u8 *a) {
  I32(a, 4) = 1;
  I32(a, 0) = 0; I32(a, 0x10) = 0; I32(a, 0x14) = 0;
  U8(a, 0x18) = 0;
  return a;
}
/* 00460d00 */
void __fastcall ArmoryItem_Free(u8 *a) {
  if (*(u8 *P32 *)(a + 0x10)) Mem_Free(*(u8 *P32 *)(a + 0x10));
  if (*(u8 *P32 *)(a + 0x14)) Mem_Free(*(u8 *P32 *)(a + 0x14));
}
/* 00460c80 */
void __thiscall ArmoryItem_Init(u8 *a, s32 len, s32 nsub) {
  X_ItemFree(a);
  if (len <= 0) {
    I32(a, 0x14) = 0; I32(a, 8) = 0; I32(a, 0xc) = 0; I32(a, 0x10) = 0;
  } else {
    I32(a, 8) = len + 1;
    I32(a, 0xc) = nsub;
    *(u8 *P32 *)(a + 0x10) = Mem_Alloc((u32)len + 1);
    *(u8 *P32 *)(a + 0x14) = Mem_Alloc((u32)(I32(a, 8) * I32(a, 0xc)));
  }
  for (s32 i = 0; i < I32(a, 0xc); i++) (*(u8 *P32 *)(a + 0x14))[I32(a, 8) * i] = 0;
}
/* 00460d30 */
void __thiscall ArmoryItem_SetName(u8 *a, const char *t) { crt_strncpy(*(char *P32 *)(a + 0x10), t, clamp_len(t, I32(a, 8))); }
/* 00460d70 */
void __thiscall ArmoryItem_SetSubLine(u8 *a, s32 k, const char *t) {
  if (k < 0 || I32(a, 0xc) <= k) return;
  u32 n = clamp_len(t, I32(a, 8));
  crt_strncpy(*(char *P32 *)(a + 0x14) + k * I32(a, 8), t, n);
}
/* 00460dc0 */
void __thiscall ArmoryItem_SetObject(u8 *a, const char *t) { set_object(a + 0x18, t); }
/* 00460e10 */
char *__thiscall ArmoryItem_GetSubLine(u8 *a, s32 k) {
  return k >= 0 && I32(a, 0xc) > k ? *(char *P32 *)(a + 0x14) + I32(a, 8) * k : 0;
}

/* ---- Cargo: a space object riding on another (+74, an ObjRef) with an
   offset (+8c) in its frame and its own pitch / yaw / roll (+7c-+84) */
/* 004085e0 */
void __fastcall Cargo_Reset(u8 *c) {
  I32(c, 0x24) = 0;
  ObjRef_Set(c + 0x74, 0);
  for (int o = 0x7c; o <= 0x94; o += 4) I32(c, o) = 0;
}
/* 00408630 */
void __thiscall Cargo_Init(u8 *c, s32 kind) { X_CargoReset(c); I32(c, 0x24) = kind; }
/* 00408650: the orientation and position from the carrier's (al = 1) */
u32 __fastcall Cargo_Update(u8 *c) {
  u8 *m = c + 0x34;
  Matrix3_Copy(m, *(u8 *P32 *)(c + 0x74) + 0x34);
  Matrix3_Pitch(m, c + 0x7c);
  Matrix3_Yaw(m, c + 0x80);
  Matrix3_Roll(m, c + 0x84);
  s32 v[3] = {I32(c, 0x8c), I32(c, 0x90), I32(c, 0x94)};
  u32 r = Vec3_MulMatrixT(v, *(u8 *P32 *)(c + 0x74) + 0x34);
  u8 *p = *(u8 *P32 *)(c + 0x74) + 0x28;
  s32 x = I32(p, 0) + v[0], y = I32(p, 4) + v[1], z = I32(p, 8) + v[2];
  I32(c, 0x28) = x; I32(c, 0x2c) = y; I32(c, 0x30) = z;
  return (r & ~0xffu) | 1;
}
/* 00408720 */
s32 __fastcall Cargo_TargetClass(u8 *c) { return 0x8c; }
/* 00408730 */
s32 __thiscall Cargo_ImpactDamage(u8 *c, s32 a) { return 0; }
/* 00408740 */
void __fastcall Cargo_dtor(u8 *c) { *(u32 *)c = 0x0049b488; SpaceObject_dtor(c); }
/* 004085a0 */
u8 *__thiscall Cargo_DeletingDtor(u8 *c, u32 flags) {
  X_CargoDtor(c);
  if (flags & 1) op_delete(c);
  return c;
}

const Hook gamedata_hooks[] = {
  {0x004077e0, (void *)Pilot_AdjustLevel, "Pilot_AdjustLevel"},
  {0x00407850, (void *)Pilot_Remove, "Pilot_Remove"},
  {0x00407890, (void *)Pilot_SetLevel, "Pilot_SetLevel"},
  {0x004078e0, (void *)Pilot_GetLevel, "Pilot_GetLevel"},
  {0x00407920, (void *)Pilot_SetUnavailable, "Pilot_SetUnavailable"},
  {0x00407960, (void *)Pilot_SetAvailable, "Pilot_SetAvailable"},
  {0x004079a0, (void *)Pilot_IsUnavailable, "Pilot_IsUnavailable"},
  {0x004079e0, (void *)Pilots_GetStatusArray, "Pilots_GetStatusArray"},
  {0x004079f0, (void *)Pilot_AddKills, "Pilot_AddKills"},
  {0x00407a40, (void *)Pilots_ShareKills, "Pilots_ShareKills"},
  {0x00407b70, (void *)Pilot_GetKills, "Pilot_GetKills"},
  {0x00407ba0, (void *)Pilot_GetAceKills, "Pilot_GetAceKills"},
  {0x00407bd0, (void *)Pilots_GetKillsArray, "Pilots_GetKillsArray"},
  {0x00407be0, (void *)Pilots_GetAceKillsArray, "Pilots_GetAceKillsArray"},
  {0x00407bf0, (void *)Player_SetKills, "Player_SetKills"},
  {0x00407c20, (void *)Player_AddKills, "Player_AddKills"},
  {0x00407c40, (void *)Player_GetKills, "Player_GetKills"},
  {0x00407c50, (void *)Player_GetAceKills, "Player_GetAceKills"},
  {0x00407cd0, (void *)Player_GetCallsign, "Player_GetCallsign"},
  {0x00407ce0, (void *)GameFlags_Set, "GameFlags_Set"},
  {0x00407d00, (void *)GameFlags_Get, "GameFlags_Get"},
  {0x00407d10, (void *)GameFlags_Fill, "GameFlags_Fill"},
  {0x00407d20, (void *)GameShips_Get, "GameShips_Get"},
  {0x00407d50, (void *)Armory_GetEntry, "Armory_GetEntry"},
  {0x0046c730, (void *)FlagSet_ctor, "FlagSet_ctor"},
  {0x0046c750, (void *)FlagSet_Alloc, "FlagSet_Alloc"},
  {0x0046c7e0, (void *)FlagSet_SetBit, "FlagSet_SetBit"},
  {0x0046c850, (void *)FlagSet_GetBit, "FlagSet_GetBit"},
  {0x0046c8b0, (void *)FlagSet_SetAll, "FlagSet_SetAll"},
  {0x00460940, (void *)Hardpoint_ctor, "Hardpoint_ctor"},
  {0x00460980, (void *)Hardpoint_SetWeapon, "Hardpoint_SetWeapon"},
  {0x004609a0, (void *)Hardpoint_AddCount, "Hardpoint_AddCount"},
  {0x004609d0, (void *)Hardpoint_RemoveCount, "Hardpoint_RemoveCount"},
  {0x004609f0, (void *)Hardpoint_Clear, "Hardpoint_Clear"},
  {0x00460a00, (void *)LoadoutShip_ctor, "LoadoutShip_ctor"},
  {0x00460a30, (void *)LoadoutShip_Init, "LoadoutShip_Init"},
  {0x00460af0, (void *)LoadoutShip_Free, "LoadoutShip_Free"},
  {0x00460b50, (void *)LoadoutShip_SetName, "LoadoutShip_SetName"},
  {0x00460b90, (void *)LoadoutShip_SetSubLine, "LoadoutShip_SetSubLine"},
  {0x00460be0, (void *)LoadoutShip_SetObject, "LoadoutShip_SetObject"},
  {0x00460c30, (void *)LoadoutShip_GetSubLine, "LoadoutShip_GetSubLine"},
  {0x00460c50, (void *)ArmoryItem_ctor, "ArmoryItem_ctor"},
  {0x00460c80, (void *)ArmoryItem_Init, "ArmoryItem_Init"},
  {0x00460d00, (void *)ArmoryItem_Free, "ArmoryItem_Free"},
  {0x00460d30, (void *)ArmoryItem_SetName, "ArmoryItem_SetName"},
  {0x00460d70, (void *)ArmoryItem_SetSubLine, "ArmoryItem_SetSubLine"},
  {0x00460dc0, (void *)ArmoryItem_SetObject, "ArmoryItem_SetObject"},
  {0x00460e10, (void *)ArmoryItem_GetSubLine, "ArmoryItem_GetSubLine"},
  {0x004085a0, (void *)Cargo_DeletingDtor, "Cargo_DeletingDtor"},
  {0x004085e0, (void *)Cargo_Reset, "Cargo_Reset"},
  {0x00408630, (void *)Cargo_Init, "Cargo_Init"},
  {0x00408650, (void *)Cargo_Update, "Cargo_Update"},
  {0x00408720, (void *)Cargo_TargetClass, "Cargo_TargetClass"},
  {0x00408730, (void *)Cargo_ImpactDamage, "Cargo_ImpactDamage"},
  {0x00408740, (void *)Cargo_dtor, "Cargo_dtor"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_gd_seed, g_gd_fold, g_gd_npool;
static u8 g_gd_pool[10][0x200], g_gd_obj[0x100], g_gd_par[0x60];
static char g_gd_str[0x40];
static u32 gd_rand(void) { g_gd_seed = g_gd_seed * 1103515245u + 12345u; return g_gd_seed >> 8; }
static s32 gd_r(s32 lo, s32 hi) { return lo + (s32)(gd_rand() % (u32)(hi - lo + 1)); }
static u32 gd_word(void) { return ((gd_rand() << 8) ^ gd_rand()) | 0x10000000u; }
static u32 gd_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void gd_mix(u32 v) { g_gd_fold = g_gd_fold * 31 + v; }
static u8 *gd_take(void) { return g_gd_pool[g_gd_npool++ % 10]; }
static s32 gd_fatal(u32 ecx, const u32 *a) { gd_mix(a[0] + 3 * a[1] + 5 * a[2]); return 0; }
static s32 gd_rnd(u32 ecx, const u32 *a) { return (s32)(gd_rand() & 0x7fff); }
static s32 gd_alloc(u32 ecx, const u32 *a) { gd_mix(a[0]); return (s32)gd_take(); }
static s32 gd_fold1(u32 ecx, const u32 *a) { gd_mix(gd_canon(a[0])); return 0; }
static s32 gd_fold1t(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx) + 3 * gd_canon(a[0])); return 0; }
static s32 gd_fold2t(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx) + 3 * a[0] + 5 * a[1]); return gd_rand() & 1 ? 0 : (s32)gd_word(); }
static s32 gd_fold1v(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx) + 3 * a[0]); return gd_rand() & 1 ? 0 : (s32)gd_word(); }
static s32 gd_fold0t(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx)); return 0; }
static s32 gd_reset(u32 ecx, const u32 *a) { gd_mix(gd_canon(ecx)); I32(ecx, 0x24) = (s32)gd_word(); return 0; }
static s32 gd_lvl(u32 ecx, const u32 *a) { gd_mix(a[0]); return gd_r(-1, 15); }
static s32 gd_vec(u32 ecx, const u32 *a) {   /* Vec3_MulMatrixT: the vector changed in place */
  gd_mix(3 * gd_canon(a[1]));
  s32 *v = (s32 *)a[0];
  for (int k = 0; k < 3; k++) { gd_mix((u32)v[k]); v[k] = v[k] / 2 + gd_r(-1000, 1000); }
  return (s32)gd_word();
}
static const u32 g_gd_gl[] = {0x4a3584, 0x4abc7c, 0x4abc78, 0x4abae0, 0x4abc9c};
static u32 g_gd_keep[0x40 + 5];
static u32 gd_state(void) {
  u32 h = 0;
  for (int i = 0; i < 0x38; i++) h = h * 31 + ((u32 *)0x004a9a90)[i];
  for (u32 i = 0; i < sizeof g_gd_obj / 4; i++) h = h * 31 + ((u32 *)g_gd_obj)[i];
  for (u32 i = 0; i < sizeof g_gd_par / 4; i++) h = h * 31 + ((u32 *)g_gd_par)[i];
  for (int k = 0; k < 10; k++) for (int i = 0; i < 0x80; i++) h = h * 31 + ((u32 *)g_gd_pool[k])[i];
  return h;
}
/* the object each hook works on: 1 flagset, 2 hardpoint, 3 ship, 4 item, 5 cargo */
static int gd_kind(u32 x) {
  if (x >= 0x46c730 && x < 0x46c900) return 1;
  if (x >= 0x460940 && x < 0x460a00) return 2;
  if (x >= 0x460a00 && x < 0x460c50) return 3;
  if (x >= 0x460c50 && x < 0x460e30) return 4;
  if (x >= 0x4085a0 && x < 0x408750) return 5;
  return 0;
}
static void gd_object(int kind) {
  u8 *o = g_gd_obj;
  for (u32 i = 0; i < sizeof g_gd_obj; i += 4) *(u32 *)(o + i) = gd_rand() & 1 ? (u32)gd_r(-3, 12) : gd_word();
  for (int k = 0; k < 10; k++) for (int i = 0; i < 0x200; i++) g_gd_pool[k][i] = (u8)(gd_rand() & 3 ? 'a' + gd_r(0, 25) : 0);
  if (kind == 1) { I32(o, 0) = gd_r(0, 80); I32(o, 4) = gd_r(0, 12); *(u8 *P32 *)(o + 8) = g_gd_pool[9]; }
  else if (kind == 2) { I32(o, 4) = gd_r(0, 8); I32(o, 8) = gd_rand() & 3 ? gd_r(0, 9) : -1; I32(o, 0xc) = gd_r(-1, 9); I32(o, 0x1c) = !(gd_rand() & 3); }
  else if (kind == 3) {
    *(u8 *P32 *)(o + 8) = gd_rand() & 3 ? g_gd_pool[8] + 4 : 0; *(s32 *)g_gd_pool[8] = gd_r(0, 6);
    I32(o, 0x10) = gd_r(0, 40); I32(o, 0x14) = gd_r(0, 8);
    *(u8 *P32 *)(o + 0x18) = gd_rand() & 3 ? g_gd_pool[7] : 0; *(u8 *P32 *)(o + 0x1c) = gd_rand() & 3 ? g_gd_pool[6] : 0;
    if (!*(u8 *P32 *)(o + 0x18)) I32(o, 0x10) = 0;
    if (!*(u8 *P32 *)(o + 0x1c)) I32(o, 0x14) = 0;
  } else if (kind == 4) {
    I32(o, 8) = gd_r(0, 40); I32(o, 0xc) = gd_r(0, 8);
    *(u8 *P32 *)(o + 0x10) = gd_rand() & 3 ? g_gd_pool[7] : 0; *(u8 *P32 *)(o + 0x14) = gd_rand() & 3 ? g_gd_pool[6] : 0;
    if (!*(u8 *P32 *)(o + 0x10)) I32(o, 8) = 0;
    if (!*(u8 *P32 *)(o + 0x14)) I32(o, 0xc) = 0;
  } else if (kind == 5) {
    *(u8 *P32 *)(o + 0x74) = g_gd_par;
    for (int i = 0; i < 0x60; i += 4) *(s32 *)(g_gd_par + i) = gd_r(-100000, 100000);
  }
  int n = gd_r(0, 30);
  for (int i = 0; i < n; i++) g_gd_str[i] = (char)('A' + gd_r(0, 25));
  g_gd_str[n] = 0;
  g_gd_npool = 0;
}
/* the hooks returning nothing (eax left over) */
static int gd_void(u32 x) {
  static const u32 v[] = {0x4077e0, 0x407850, 0x407890, 0x407920, 0x407960, 0x4079f0, 0x407a40, 0x407bf0, 0x407c20, 0x407ce0, 0x407d10,
                          0x46c750, 0x46c7e0, 0x46c8b0, 0x460980, 0x4609a0, 0x4609d0, 0x4609f0, 0x460a30, 0x460af0, 0x460b50, 0x460b90,
                          0x460be0, 0x460c80, 0x460d00, 0x460d30, 0x460d70, 0x460dc0, 0x4085e0, 0x408630, 0x408740};
  for (u32 i = 0; i < sizeof v / sizeof v[0]; i++) if (v[i] == x) return 1;
  return 0;
}
static int t_gamedata(void) {
  static const TraceDef defs[] = {
    {0x004702b0, 3, 0, 1, 0, 0, gd_fatal}, {0x00491050, 0, 0, 1, 0, 0, gd_rnd}, {0x00491080, 1, 0, 1, 0, 0, gd_alloc},
    {0x00480b0b, 1, 0, 1, 0, 0, gd_alloc}, {0x00490810, 1, 0, 1, 0, 0, gd_fold1}, {0x00480c92, 1, 0, 1, 0, 0, gd_fold1},
    {0x0048cb40, 1, 1, 0, 0, 0, gd_fold1t}, {0x0046e130, 1, 1, 0, 0, 0, gd_fold1t}, {0x0046e6c0, 1, 1, 0, 0, 0, gd_fold1t},
    {0x0046e6f0, 1, 1, 0, 0, 0, gd_fold1t}, {0x0046e720, 1, 1, 0, 0, 0, gd_fold1t}, {0x0046f717, 2, 0, 1, 0, 0, gd_vec},
    {0x0045dd60, 0, 1, 0, 0, 0, gd_fold0t}, {0x00460970, 0, 1, 0, 0, 0, gd_fold0t}, {0x004078e0, 1, 0, 1, 0, 0, gd_lvl},
    {0x0046c7e0, 2, 1, 0, 0, 0, gd_fold2t}, {0x0046c850, 1, 1, 0, 0, 0, gd_fold1v}, {0x0046c8b0, 1, 1, 0, 0, 0, gd_fold1v},
    {0x0046c750, 1, 1, 0, 0, 0, gd_fold1v}, {0x004085e0, 0, 1, 0, 0, 0, gd_reset}, {0x00408740, 0, 1, 0, 0, 0, gd_fold0t},
    {0x00460940, 0, 1, 0, 0, 0, gd_fold0t}, {0x00460af0, 0, 1, 0, 0, 0, gd_fold0t}, {0x00460d00, 0, 1, 0, 0, 0, gd_fold0t},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof gamedata_hooks / sizeof gamedata_hooks[0] - 1 };
  static TraceDef wd[ND];
  for (int i = 0; i < 0x38; i++) g_gd_keep[i] = ((u32 *)0x004a9a90)[i];
  for (int i = 0; i < 5; i++) g_gd_keep[0x40 + i] = *(u32 *)g_gd_gl[i];
  int bad = 0;
  for (int it = 0; it < 6000; it++) {
    const Hook *hk = &gamedata_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    int kind = gd_kind(x);
    for (int s = 0; s < 2; s++) {
      g_gd_seed = seed; g_gd_fold = 0;
      for (int i = 0; i < 0x38; i++) ((u32 *)0x004a9a90)[i] = gd_rand() & 3 ? (u32)gd_r(-17, 17) : gd_word();
      for (int i = 0; i < 12; i++) if (!(gd_rand() & 7)) KILLS[i] = -1;
      SCENE_NO = gd_r(0, 30);
      if (gd_rand() & 1) { SHIP_COUNT = gd_r(0, 12); ARMORY_COUNT = gd_r(0, 12); }
      for (int i = 1; i < 5; i++) *(u32 *)g_gd_gl[i] = (u32)gd_r(0, 2);
      gd_object(kind);
      u32 a0 = (u32)gd_r(-1, 12), a1 = (u32)gd_r(-20, 20), a2 = (u32)gd_r(-5, 40), a3 = (u32)gd_r(-2, 9);
      if (kind == 0 && (s32)a0 >= 0 && a0 < 12 && !(gd_rand() & 3)) STATUS[a0] = 0;
      if (kind == 1) { a0 = (u32)gd_r(-7, 90); a1 = gd_rand() & 1 ? (u32)gd_r(0, 1) : gd_word(); }
      for (int k = 0; k < ND; k++) { wd[k] = defs[k]; if (wd[k].addr == x) wd[k].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u8 *o = g_gd_obj;
      u32 r = 0;
      switch (kind) {
        case 0:
          if (x == 0x00407a40) a0 = (u32)gd_r(0, 5);
          r = ((u32(__cdecl *)(u32, u32, u32, u32))fn)(a0, a1, a2, a3);
          break;
        case 1:
          if (x == 0x0046c730 || x == 0x0046c750) { a0 = (u32)gd_r(-9, 90); if (!(gd_rand() & 3)) *(u8 *P32 *)(o + 8) = 0; }
          if (x == 0x0046c7e0) ((void(__thiscall *)(u8 *, u32, u32))fn)(o, a0, a1);
          else r = ((u32(__thiscall *)(u8 *, u32))fn)(o, a0);
          break;
        case 2: case 3: case 4: case 5:
          switch (x) {
            case 0x00460980: case 0x00460b90: case 0x00460c80: case 0x00460d70:
              if (x == 0x00460b90 || x == 0x00460d70) a1 = (u32)g_gd_str;
              else if (x == 0x00460c80) { a0 = (u32)gd_r(-1, 40); a1 = (u32)gd_r(0, 8); }
              else a1 = (u32)gd_r(-2, 10);
              r = ((u32(__thiscall *)(u8 *, u32, u32))fn)(o, a0, a1);
              break;
            case 0x00460a30: r = ((u32(__thiscall *)(u8 *, u32, u32, u32))fn)(o, (u32)gd_r(0, 8), (u32)gd_r(-1, 40), (u32)gd_r(0, 8)); break;
            case 0x004609a0: case 0x004609d0: case 0x00460c30: case 0x00460e10: case 0x004085a0: case 0x00408630: case 0x00408730:
              r = ((u32(__thiscall *)(u8 *, u32))fn)(o, a0);
              break;
            case 0x00460b50: case 0x00460be0: case 0x00460d30: case 0x00460dc0: r = ((u32(__thiscall *)(u8 *, const char *))fn)(o, g_gd_str); break;
            default: r = ((u32(__fastcall *)(u8 *))fn)(o); break;
          }
          break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = gd_state(); rv[s] = r; fo[s] = g_gd_fold;
    }
    if (gd_void(x)) rv[0] = rv[1] = 0;
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = 0; i < 0x38; i++) ((u32 *)0x004a9a90)[i] = g_gd_keep[i];
  for (int i = 0; i < 5; i++) *(u32 *)g_gd_gl[i] = g_gd_keep[0x40 + i];
  return bad;
}
const Test gamedata_tests[] = {{"game data", t_gamedata}, {0}};
#else
const Test gamedata_tests[] = {{0}};
#endif
