/* Fighter weapons: the per-type data (GUNS, MISL, DECY, TURT chunks),
   the instance (guns, missile rails, decoys, turrets, energy), target
   selection and the loadout from the gameflow. Ported from the assembly.

   FighterWeaponData (0x44): +4 guns, +8 rails, +0xc decoys, +0x10 decoy
   name, +0x1c energy, +0x20 recharge, +0x24/+0x28 gun/missile groups,
   +0x2c guns flag (doubles the shot cost), +0x30 missile refire, +0x34 gun
   mounts (0x1e: name, +9 byte, +0xa pos, +0x16 group, +0x1a type), +0x38
   rail mounts (0x1e: name, +9 weapon, +0xa group, +0xe count, +0x12 pos),
   +0x3c turret mounts (0x2b: turret, +9 gun, +0x12 byte, +0x13, +0x17 cone
   angle, +0x1b pos, +0x27), +0x40 turrets.
   FighterWeapons (0x8c): vt 0049b520, +4 ship, +8 data, +0xc input, +0x10
   last decoy, +0x14 guns (0x40 each: +0x18 group, +0x20 selected, +0x24
   ship, +0x2c energy, +0x38 refire, +0x3c weapons), +0x18 rails (0x30: +9
   weapon, +0x10 count, +0x20 selected, +0x24 weapons, +0x28 ship, +0x2c
   missile), +0x1c ammo[weapon - 11], +0x40 cone cosine, +0x44/+0x48
   status, +0x4c energy, +0x50 energy used, +0x54 recharge fraction, +0x58
   gun group, +0x5c decoys, +0x60 missile timer, +0x64 alternate, +0x65
   sync fire, +0x68 target, +0x6c subtarget, +0x70 target in view, +0x71
   subtarget in view, +0x72 locked, +0x73 enemies first, +0x74 shot cost
   shift, +0x84, +0x88 turret objects.
   Space objects: +4 name, +0x10 next in bucket, +0x1c kind (& 0x7f: 0x5e
   ship), +0x28 position, +0x34 orientation, +0x70 side, +0x7d, +0xc5
   cloaked; slot 3 targetable, slot 7 class (0x32 missile, 0x28 fighter). */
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
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadByte ORIG(0x00483e30, u8(__fastcall *)(u8 *))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define Cache_Preload ORIG(0x00456100, void(__thiscall *)(u8 *, const char *))
#define ObjectType_Load ORIG(0x004555d0, u8 *(__thiscall *)(u8 *, const char *, s32))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define ObjectList_Add ORIG(0x004867b0, u32(__thiscall *)(u8 *, u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define Ship_GetInput ORIG(0x0046c1d0, u8 *(__fastcall *)(u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const u8 *))
#define Angle_Cos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define SoundBank_Play3D ORIG(0x00438d20, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Mission_CountActiveEnemies ORIG(0x00450c20, s32(__cdecl *)(void))
#define GameShips_Get ORIG(0x00407d20, u8 *(__cdecl *)(s32))
#define Weapons_InitFields ORIG(0x0044b840, void(__fastcall *)(u8 *))
#define Weapons_dtor ORIG(0x0044b880, void(__fastcall *)(u8 *))
#define WeaponsFactory_dtor ORIG(0x0044b7a0, void(__fastcall *)(u8 *))
#define Gun_ctor ORIG(0x004430d0, void(__fastcall *)(u8 *))
#define Gun_InitFromMount ORIG(0x004430f0, void(__thiscall *)(u8 *, u8 *))
#define Gun_TickRefire ORIG(0x00443190, void(__fastcall *)(u8 *))
#define Gun_Fire ORIG(0x004431b0, void(__fastcall *)(u8 *))
#define Gun_dtor ORIG(0x004433c0, void(__fastcall *)(u8 *))
#define Rail_ctor ORIG(0x0045db20, void(__fastcall *)(u8 *))
#define Rail_InitFromMount ORIG(0x0045db30, void(__thiscall *)(u8 *, u8 *))
#define Rail_Fire ORIG(0x0045dbe0, void(__fastcall *)(u8 *))
#define Rail_dtor ORIG(0x0045dd00, void(__fastcall *)(u8 *))
#define Missile_Seek ORIG(0x0043ad50, void(__fastcall *)(u8 *))
#define MissileType_GetFileName_ ORIG(0x0040b600, void(__cdecl *)(char *, s32))
#define FWeapons_Init_ ORIG(0x0040c2c0, void(__thiscall *)(u8 *, u8 *))
#define FWeapons_dtor_ ORIG(0x0040d080, void(__fastcall *)(u8 *))
#define FWFactory_dtor_ ORIG(0x0040b810, void(__fastcall *)(u8 *))
#define FWFactory_Adopt ORIG(0x0040c220, void(__thiscall *)(u8 *, u8 *))
#define GunRail_GroupOf_ ORIG(0x0040c230, s32(__stdcall *)(char *, const char *, s32))
#define FWeapons_UpdateTarget_ ORIG(0x0040c800, void(__fastcall *)(u8 *))
#define FWeapons_NextTarget_ ORIG(0x0040c930, u8 *(__thiscall *)(u8 *, u8 *))
#define FWeapons_NewTarget_ ORIG(0x0040cb90, u8 *(__fastcall *)(u8 *))
#define FWeapons_InTargetCone_ ORIG(0x0040ce20, u8(__thiscall *)(u8 *, u8 *))
#define Gun_ctor_thunk ORIG(0x0040c1f0, u8 *(__fastcall *)(u8 *))
#define Rail_ctor_thunk ORIG(0x0040c1e0, u8 *(__fastcall *)(u8 *))

#define g_ObjectList ((u8 *)0x004b2540)
#define g_TypeRegistry ((u8 *)0x004ab360)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_ControlsDamaged GLOBAL(0x004abb64, s32)
#define g_MissionResult GLOBAL(0x004a41c8, s32)
#define REG(i) GLOBAL(0x004ab840 + 4 * (i), s32)   /* gameflow registers */
#define VT_FWEAP 0x0049b520
#define VT_WEAP 0x0049b538
#define VT_FWFACT 0x0049b510

/* 0040b600: missile object name and weapon id for a loadout hardpoint type */
void __cdecl MissileType_GetFileName(char *out, s32 type) {
  static const u32 name[9] = {0x004a0848, 0x004a0894, 0x004a088c, 0x004a0884, 0x004a087c, 0x004a0870, 0x004a0864, 0x004a0858, 0x004a084c};
  static const u8 id[9] = {0, 0xf, 0xc, 0xb, 0xd, 0x10, 0xe, 0x12, 0x13};
  u32 k = (u32)(type + 1);
  if (k > 9) { crt_sprintf(g_ErrorMsg, (const char *)0x004a0810, type); FatalError(g_ErrorMsg); return; }
  if (k == 9) return;
  const char *s = (const char *)name[k];
  int i = 0;
  do out[i] = s[i]; while (s[i++]);
  out[9] = (char)id[k];
}

/* 0040c230: index of name in a table of 9-byte names (n used); appended if
   new. Called with ecx set, but it is __stdcall (ret 0xc). */
s32 __stdcall GunRail_GroupOf(char *table, const char *name, s32 n) {
  s32 i = 0;
  for (; i < n; i++) {
    const char *a = table + 9 * i, *b = name;
    while (*a == *b && *a) a++, b++;
    if (*a == *b) return i;
  }
  char *d = table + 9 * i;
  int k = 0;
  do d[k] = name[k]; while (name[k++]);
  return i;
}

/* ---- the type data */
void __fastcall FWFactory_dtor(u8 *f) {                                                            /* 0040b810 */
  *(u32 *)f = VT_FWFACT;
  op_delete(PTR(f, 0x34)); op_delete(PTR(f, 0x38)); op_delete(PTR(f, 0x3c));
  WeaponsFactory_dtor(f);
}
u8 *__thiscall FWFactory_DeletingDtor(u8 *f, u8 flags) {                                          /* 0040b850 */
  FWFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}

/* 0040b870 */
void __thiscall FWFactory_Load(u8 *f, u8 *iff) {
  char groups[0x1c4];
  I32(f, 0x24) = 0; I32(f, 0x28) = 0;
  if (!IffFile_FindChunk(iff, 0x534e5547, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a0924, iff); FatalError(g_ErrorMsg); }
  else {
    U8(f, 0x2c) = File_ReadByte(iff);
    I32(f, 0x1c) = File_ReadLong(iff);
    I32(f, 0x20) = File_ReadLong(iff);
    I32(f, 4) = 0;
    if (!I32(iff, 0x90)) FatalError((const char *)0x004a094c, (const char *)0x004a0968, 0x12a);
    else I32(f, 4) = (I32(iff, 0x90) - 9) / 0x15;
    u8 *m = op_new(I32(f, 4) * 0x1e);
    PTR(f, 0x34) = m;   /* (the mount constructors do nothing) */
    for (s32 i = 0; i < I32(f, 4); i++) {
      u8 *g = PTR(f, 0x34) + i * 0x1e;
      File_Read(iff, g, 8);
      g[8] = 0;
      g[9] = File_ReadByte(iff);
      I32(g, 0xa) = File_ReadLong(iff); I32(g, 0xe) = File_ReadLong(iff); I32(g, 0x12) = File_ReadLong(iff);
      I32(g, 0x16) = GunRail_GroupOf_(groups, (char *)g, I32(f, 0x24));
      if (I32(PTR(f, 0x34) + i * 0x1e, 0x16) >= I32(f, 0x24)) I32(f, 0x24)++;
      Cache_Preload(g_TypeRegistry, (char *)PTR(f, 0x34) + i * 0x1e);
      g = PTR(f, 0x34) + i * 0x1e;
      PTR(g, 0x1a) = ObjectType_Load(g_TypeRegistry, (char *)g, 0);
    }
  }
  if (!IffFile_FindChunk(iff, 0x4c53494d, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a08fc, iff); FatalError(g_ErrorMsg); }
  else {
    u8 *counts;
    I32(f, 8) = 0;
    if (I32(iff, 0x90)) I32(f, 8) = (I32(iff, 0x90) - 4) / 0x19;
    if (!I32(f, 8)) { PTR(f, 0x38) = 0; counts = 0; }
    else {
      PTR(f, 0x38) = op_new(I32(f, 8) * 0x1e);
      counts = op_new(I32(f, 8));
    }
    I32(f, 0x30) = File_ReadLong(iff);
    for (s32 i = 0; i < I32(f, 8); i++) {
      counts[i] = 0;
      u8 *r = PTR(f, 0x38) + i * 0x1e;
      File_Read(iff, r, 8);
      r[8] = 0;
      PTR(f, 0x38)[i * 0x1e + 9] = File_ReadByte(iff);
      r = PTR(f, 0x38) + i * 0x1e;
      I32(r, 0xe) = File_ReadLong(iff); I32(PTR(f, 0x38) + i * 0x1e, 0x12) = File_ReadLong(iff);
      I32(PTR(f, 0x38) + i * 0x1e, 0x16) = File_ReadLong(iff); I32(PTR(f, 0x38) + i * 0x1e, 0x1a) = File_ReadLong(iff);
      r = PTR(f, 0x38) + i * 0x1e;
      I32(r, 0xa) = GunRail_GroupOf_(groups, (char *)r, I32(f, 0x28));
      r = PTR(f, 0x38) + i * 0x1e;
      counts[I32(r, 0xa)] += (u8)I32(r, 0xe);   /* per-group counts, never used */
      if (I32(PTR(f, 0x38) + i * 0x1e, 0xa) >= I32(f, 0x28)) I32(f, 0x28)++;
      Cache_Preload(g_TypeRegistry, (char *)PTR(f, 0x38) + i * 0x1e);
    }
    op_delete(counts);
  }
  if (!IffFile_FindChunk(iff, 0x59434544, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a08d4, iff); FatalError(g_ErrorMsg); }
  else {
    I32(f, 0xc) = 0;
    if (I32(iff, 0x90)) I32(f, 0xc) = File_ReadLong(iff);
    if (I32(f, 0xc)) {
      File_Read(iff, f + 0x10, 8);
      U8(f, 0x18) = 0;
      Cache_Preload(g_TypeRegistry, (char *)f + 0x10);
    }
  }
  if (!IffFile_FindChunk(iff, 0x54525554, 0)) { I32(f, 0x40) = 0; PTR(f, 0x3c) = 0; return; }
  I32(f, 0x40) = (s32)((u32)I32(iff, 0x90) / 0x2b);
  if (I32(f, 0x40)) {
    if ((u32)I32(iff, 0x90) % 0x2b) { crt_sprintf(g_ErrorMsg, (const char *)0x004a089c, iff); FatalError(g_ErrorMsg); }
    PTR(f, 0x3c) = op_new(I32(f, 0x40) * 0x2b);
  } else PTR(f, 0x3c) = 0;
  for (s32 i = 0; i < I32(f, 0x40); i++) {
    File_Read(iff, PTR(f, 0x3c) + i * 0x2b, 0x2b);
    Cache_Preload(g_TypeRegistry, (char *)PTR(f, 0x3c) + i * 0x2b);
    Cache_Preload(g_TypeRegistry, (char *)PTR(f, 0x3c) + i * 0x2b + 9);
  }
}

/* 0040bdf0 */
u8 *__thiscall FWFactory_Create(u8 *f, u8 *ship) {
  u8 *w = op_new(0x8c);
  if (w) {
    *(u32 *)w = VT_WEAP;
    Weapons_InitFields(w);
    PTR(w, 0x68) = 0; PTR(w, 0x6c) = 0;
    *(u32 *)w = VT_FWEAP;
    FWeapons_Init_(w, f);
  }
  FWFactory_Adopt(f, w);
  PTR(w, 4) = ship;
  s32 n = I32(f, 4);
  u8 *a = op_new(n * 0x40 + 4);
  if (a) {
    I32(a, 0) = n;
    for (s32 i = 0; i < n; i++) Gun_ctor_thunk(a + 4 + i * 0x40);
    PTR(w, 0x14) = a + 4;
  } else PTR(w, 0x14) = 0;
  n = I32(f, 8);
  a = op_new(n * 0x30 + 4);
  if (a) {
    I32(a, 0) = n;
    for (s32 i = 0; i < n; i++) Rail_ctor_thunk(a + 4 + i * 0x30);
    PTR(w, 0x18) = a + 4;
  } else PTR(w, 0x18) = 0;
  for (s32 i = 0; i < I32(f, 4); i++) {
    Gun_InitFromMount(PTR(w, 0x14) + i * 0x40, PTR(f, 0x34) + i * 0x1e);
    PTR(PTR(w, 0x14) + i * 0x40, 0x24) = ship;
    PTR(PTR(w, 0x14) + i * 0x40, 0x3c) = w;
  }
  int first = 1;
  for (s32 i = 0; i < I32(f, 8); i++) {
    u8 *r = PTR(w, 0x18) + i * 0x30, *m = PTR(f, 0x38) + i * 0x1e;
    PTR(r, 0x24) = w;
    PTR(r, 0x28) = ship;
    Rail_InitFromMount(r, m);
    m = PTR(f, 0x38) + i * 0x1e;
    I32(w, 0x1c + 4 * (m[9] - 0xb)) += I32(m, 0xe);
    if (first && I32(PTR(f, 0x38) + i * 0x1e, 0xe)) { first = 0; U8(PTR(w, 0x18) + i * 0x30, 0x20) = 1; }
  }
  I32(w, 0x5c) = I32(f, 0xc);
  if (I32(f, 0x40)) {
    PTR(w, 0x88) = op_new(SHL(I32(f, 0x40), 2));
    for (s32 i = 0; i < I32(f, 0x40); i++) {
      u8 *m = PTR(f, 0x3c) + i * 0x2b;
      u8 *type = ObjectType_Load(g_TypeRegistry, (char *)m + 9, 0);
      u8 *P32 *slot = (u8 *P32 *)PTR(w, 0x88) + i;
      *slot = Object_Spawn((char *)PTR(f, 0x3c) + i * 0x2b);
      ObjRef_Set(*slot + 0x74, ship);
      char *gn = (char *)*slot + 0xcc;
      crt_strncpy(gn, (char *)PTR(f, 0x3c) + i * 0x2b + 9, 8);
      gn[8] = 0;
      m = PTR(f, 0x3c) + i * 0x2b;
      I32(*slot, 0xb4) = I32(m, 0x13);
      I32(*slot, 0xb8) = I32(PTR(f, 0x3c) + i * 0x2b, 0x13);
      m = PTR(f, 0x3c) + i * 0x2b;
      for (int k = 0; k < 3; k++) I32(*slot, 0xe4 + 4 * k) = I32(m, 0x1b + 4 * k);
      I32(*slot, 0xdc) = I32(PTR(f, 0x3c) + i * 0x2b, 0x17);
      U8(*slot, 0xe0) = U8(PTR(f, 0x3c) + i * 0x2b, 0x12);
      s32 ang = SHL(I32(PTR(f, 0x3c) + i * 0x2b, 0x17), 8), c;
      I32(*slot, 0xbc) = *Angle_Cos(&c, &ang);
      I32(*slot, 0xc4) = I32(type, 0x4b);
      I32(*slot, 0xa8) = 0;
      I32(*slot, 0xac) = 0;
      I32(*slot, 0xb0) = SHL(I32(PTR(f, 0x3c) + i * 0x2b, 0x27), 8);
      I32(*slot, 0xc0) = (I32(type, 0x4f) >> 8) * I32(type, 0x4b);
      u8 *in = Ship_GetInput(ship);
      I32(((u8 *P32 *)PTR(w, 0x88))[i], 0xd8) = (s32)in;
    }
  }
  return w;
}

/* ---- the instance */
u8 *__thiscall Weapons_DeletingDtor(u8 *w, u8 flags) {                                            /* 0040c1c0 */
  Weapons_dtor(w);
  if (flags & 1) op_delete(w);
  return w;
}
u8 *__fastcall Rail_ctor_th(u8 *r) { Rail_ctor(r); return r; }                                     /* 0040c1e0 */
u8 *__fastcall Gun_ctor_th(u8 *g) { Gun_ctor(g); return g; }                                       /* 0040c1f0 */
u8 *__thiscall FWeapons_DeletingDtor(u8 *w, u8 flags) {                                           /* 0040c200 */
  FWeapons_dtor_(w);
  if (flags & 1) op_delete(w);
  return w;
}

/* 0040c2c0 */
void __thiscall FWeapons_Init(u8 *w, u8 *f) {
  PTR(w, 8) = f;
  PTR(w, 0x14) = 0; PTR(w, 0x18) = 0; PTR(w, 0xc) = 0;
  I32(w, 0x44) = I32(w, 0x48) = 0x40;
  I32(w, 0x4c) = I32(f, 0x1c);
  I32(w, 0x50) = 0;
  s32 a = 0x1e00, c;
  I32(w, 0x40) = *Angle_Cos(&c, &a);
  I32(w, 0x54) = 0; I32(w, 0x58) = 0; I32(w, 0x60) = 0;
  U8(w, 0x64) = 0; U8(w, 0x65) = 0;
  ObjRef_Set(w + 0x68, 0);
  ObjRef_Set(w + 0x6c, 0);
  U8(w, 0x72) = 0; U8(w, 0x71) = 0; U8(w, 0x70) = 0;
  U8(w, 0x73) = 1;
  U8(w, 0x74) = 0;
  if (U8(PTR(w, 8), 0x2c)) U8(w, 0x74) = 1;
  I32(w, 0x84) = 0; I32(w, 0x88) = 0;
  for (int i = 0; i < 9; i++) I32(w, 0x1c + 4 * i) = 0;
}

/* 0040ce20: in the forward targeting cone */
u8 __thiscall FWeapons_InTargetCone(u8 *w, u8 *o) {
  if (!o) return 0;
  u8 *ship = PTR(w, 4);
  s32 d[3] = {I32(o, 0x28) - I32(ship, 0x28), I32(o, 0x2c) - I32(ship, 0x2c), I32(o, 0x30) - I32(ship, 0x30)};
  s32 dc[3] = {d[0], d[1], d[2]}, dot;
  Vec3_DotTo(&dot, dc, ship + 0x40);
  if (dot < 0) return 0;
  Vec3_Length(dc, &d[0]);
  return FM(d[0], I32(w, 0x40)) <= dot;
}

static int str_eq(const char *a, const char *b) { while (*a == *b && *a) a++, b++; return *a == *b; }
typedef s32(__thiscall *ObjFn)(u8 *);
#define OBJ_TARGETABLE(o) ((ObjFn)VT(o)[3])(o)
#define OBJ_CLASS(o) ((ObjFn)VT(o)[7])(o)

/* candidate filter shared by the target pickers: targetable, not us, a
   ship (visible) or a SKIPMISS/CAPMISS missile (uncloaked) */
static int target_ok(u8 *w, u8 *o) {
  if (!OBJ_TARGETABLE(o)) return 0;
  if (PTR(w, 4) == o) return 0;
  if ((U8(o, 0x1c) & 0x7f) != 0x5e && OBJ_CLASS(o) != 0x32) return 0;
  if ((U8(o, 0x1c) & 0x7f) == 0x5e && (U8(o, 0xc5) || U8(o, 0x7d))) return 0;
  if (OBJ_CLASS(o) == 0x32) {
    if (!str_eq((char *)o + 4, (const char *)0x004a0990) && !str_eq((char *)o + 4, (const char *)0x004a0988)) return 0;
    if (U8(o, 0xc5)) return 0;
  }
  return 1;
}
static u8 *list_next(u8 *cur) {   /* the next object, walking buckets then the list */
  u8 *P32 c = cur;
  if (cur && PTR(cur, 0x10)) return PTR(cur, 0x10);
  return ObjectList_Next(g_ObjectList, &c);
}
static s32 dist_to(u8 *w, u8 *o) {
  u8 *ship = PTR(w, 4);
  s32 d[3] = {I32(o, 0x28) - I32(ship, 0x28), I32(o, 0x2c) - I32(ship, 0x2c), I32(o, 0x30) - I32(ship, 0x30)}, len;
  return *Vec3_Length(d, &len);
}

/* 0040c930: the next acceptable target after o, wrapping once */
u8 *__thiscall FWeapons_NextTarget(u8 *w, u8 *o) {
  u8 done = 0, incone = 0, first = 1;
  s32 enemies = Mission_CountActiveEnemies();
  for (;;) {
    u8 *c = list_next(o);
    o = c;
    if (!c) {
      done = 1;
      if (first) { first = 0; done = 0; }
    } else if (target_ok(w, c)) {
      incone = FWeapons_InTargetCone_(w, c);
      if ((incone || U8(w, 0x72)) && (s32)(dist_to(w, c) & 0xffffff00) <= 0x1388000 &&
          (!enemies || !U8(w, 0x73) || OBJ_CLASS(c) == 0x32 || !(I32(PTR(w, 4), 0x70) + I32(c, 0x70))))
        done = 1;
    }
    if (done) { U8(w, 0x70) = incone; return c; }
  }
}

/* 0040cb90: the nearest acceptable target in the cone (80000); matching
   a fighter's speed on request */
u8 *__fastcall FWeapons_NewTarget(u8 *w) {
  u8 *best = 0, *o = 0, bestcone = 0;
  u32 bestd = 80000;
  for (;;) {
    u8 *c = list_next(o);
    o = c;
    if (!c) break;
    if (!target_ok(w, c)) continue;
    s32 len = dist_to(w, c);
    u32 dd = (u32)(len >> 8);
    if (dd >= bestd) continue;
    if (U8(w, 0x73) && OBJ_CLASS(c) != 0x32 && I32(PTR(w, 4), 0x70) + I32(c, 0x70)) continue;
    u8 in = FWeapons_InTargetCone_(w, c);
    if (in) { bestcone = in; bestd = (u32)(len >> 8); best = c; }
  }
  U8(w, 0x70) = 0;
  if (best) {
    U8(w, 0x70) = bestcone;
    if (bestcone && OBJ_CLASS(best) == 0x28 && (U8(PTR(w, 0xc), 4) & 0x80)) {
      u8 *bi = Ship_GetInput(best);
      s32 t = SHL(I32(bi, 8), 8) / 100 * I32(PTR(PTR(best, 0x98), 4), 0x10) / I32(PTR(PTR(PTR(w, 4), 0x98), 4), 0x10) * 100;
      if (t > 0x6400) t = 0x6400;
      I32(PTR(w, 0xc), 8) = t >> 8;
    }
  }
  return best;
}

/* 0040cb20: the next subtarget of the target's components (slot 3 of its
   +0x9c object) that is in the cone */
u8 *__thiscall FWeapons_NextSubTarget(u8 *w, u8 *p) {
  u8 *grp = PTR(PTR(w, 0x68), 0x9c), got = 0, done = 0;
  u8 *(__thiscall *next)(u8 *, u8 *) = (u8 * (__thiscall *)(u8 *, u8 *)) VT(grp)[3];
  do {
    p = next(grp, p);
    if (!p) done = 1;
    if (FWeapons_InTargetCone_(w, p)) { got = 1; done = 1; }
  } while (!done);
  U8(w, 0x71) = got;
  return p;
}

static void clear_targets(u8 *w) { ObjRef_Set(w + 0x68, 0); ObjRef_Set(w + 0x6c, 0); }

/* 0040c800 */
void __fastcall FWeapons_UpdateTarget(u8 *w) {
  if (U8(PTR(w, 0xc), 4) & 0x10) U8(w, 0x72) ^= 1;
  u8 *t = PTR(w, 0x68);
  int pick = 1;
  if (t) {
    if (Mission_CountActiveEnemies() && I32(PTR(w, 4), 0x70) + I32(PTR(w, 0x68), 0x70) && OBJ_CLASS(PTR(w, 0x68)) != 0x32) clear_targets(w);
    U8(w, 0x70) = FWeapons_InTargetCone_(w, PTR(w, 0x68));
    if (!U8(w, 0x70) && !U8(w, 0x72)) clear_targets(w);
    t = PTR(w, 0x68);
    if (t && (U8(t, 0x1c) & 0x7f) == 0x5e && (U8(t, 0xc5) || U8(t, 0x7d))) clear_targets(w);
    t = PTR(w, 0x68);
    if (t && OBJ_CLASS(t) == 0x32 && U8(PTR(w, 0x68), 0xc5)) ObjRef_Set(w + 0x68, 0);
    pick = !PTR(w, 0x68) || (U8(PTR(w, 0xc), 4) & 0x80);
  }
  if (pick) { ObjRef_Set(w + 0x68, FWeapons_NewTarget_(w)); ObjRef_Set(w + 0x6c, 0); }
  if (!PTR(w, 0x68) || (U8(PTR(w, 0xc), 4) & 0x40)) {
    ObjRef_Set(w + 0x68, FWeapons_NextTarget_(w, PTR(w, 0x68)));
    ObjRef_Set(w + 0x6c, 0);
  }
  if (!PTR(w, 0x68)) { U8(w, 0x72) = 0; U8(w, 0x70) = 0; }
}

/* 0040c370: per frame: target, energy recharge, gun group and missile
   selection, decoys, guns (alternating unless synced), missiles; mines
   when turning is off */
u8 __fastcall FWeapons_Update(u8 *w) {
  u8 *gun = PTR(w, 0x14), *ship = PTR(w, 4);
  if (I32(ship, 0xd0) == (s32)0xbeef0002) {
    ObjRef_Set(w + 0x68, PTR(PTR(ship, 0x94), 0x7ac));
    U8(w, 0x72) = 1;
  } else {
    U8(w, 0x70) = 0;
    FWeapons_UpdateTarget_(w);
    u8 *t = PTR(w, 0x68);
    if (t && I32(t, 0xd0) == (s32)0xbeef0003 && ((U8(PTR(w, 0xc), 4) & 0x20) || !PTR(w, 0x6c)))
      ObjRef_Set(w + 0x6c, ((u8 * (__thiscall *)(u8 *, u8 *)) VT(w)[3])(w, PTR(w, 0x6c)));
    if (g_ControlsDamaged) {
      s32 r = crt_rand();
      if (!(r < 0 ? -((-r) & 1) : r & 1)) { U8(PTR(w, 0xc), 4) &= 0xfe; U8(PTR(w, 0xc), 4) &= 0xfb; }
    }
  }
  s32 e = I32(PTR(w, 8), 0x20) * I32(w, 0x48);
  s32 lost = FM(e, (PTR(PTR(PTR(w, 4), 0xa4), 0x24)[1] << 8) / 100);
  s32 r = FM(e - lost, g_FrameTime);
  s32 add = r >> 8;
  I32(w, 0x54) += r & 0xff;
  if (I32(w, 0x54) > 0xff) { s32 fr = I32(w, 0x54); I32(w, 0x54) = fr & 0xff; add += fr >> 8; }
  s32 used = I32(w, 0x50);
  if (add >= used) add = used;
  I32(w, 0x4c) += add;
  I32(w, 0x50) = used - add;
  if (I32(w, 0x60) > 0) I32(w, 0x60) -= g_FrameTime;
  if (U8(PTR(w, 4), 0xe8)) {   /* mines only */
    if ((U8(PTR(w, 0xc), 4) & 4) && I32(w, 0x38) && I32(w, 0x60) <= 0) {
      u8 *rl = PTR(w, 0x18);
      for (s32 i = 0; i < I32(PTR(w, 8), 8); i++, rl += 0x30)
        if (U8(rl, 9) == 0x12 && I32(rl, 0x10)) {
          Rail_Fire(rl);
          I32(w, 0x38)--;
          I32(w, 0x60) = I32(PTR(w, 8), 0x30);
          break;
        }
    }
    return 1;
  }
  u8 *in = PTR(w, 0xc);
  if (U8(in, 4) & 2) {
    if (I32(PTR(w, 8), 0x24) < ++I32(w, 0x58)) I32(w, 0x58) = 0;
  } else if (U8(in, 5) & 4) I32(w, 0x58) = I32(PTR(w, 8), 0x24);
  if (U8(in, 5) & 8)
    for (s32 i = 0; i < I32(PTR(w, 8), 8); i++) {
      u8 *rl = PTR(w, 0x18) + i * 0x30;
      if (I32(rl, 0x10) && U8(rl, 9) != 0x12) U8(rl, 0x20) = 1;
    }
  if ((U8(PTR(w, 0xc), 5) & 1) && I32(w, 0x5c)) {   /* a decoy, behind the afterburner flame */
    I32(w, 0x5c)--;
    u8 *d = Object_Spawn((char *)PTR(w, 8) + 0x10);
    PTR(w, 0x10) = d;
    ObjRef_Set(d + 0x74, PTR(w, 4));
    Matrix3_Copy(PTR(w, 0x10) + 0x34, PTR(w, 4) + 0x34);
    for (int k = 0; k < 3; k++) I32(PTR(w, 0x10), 0x28 + 4 * k) = I32(PTR(w, 4), 0x28 + 4 * k);
    u8 *s = PTR(w, 4);
    if (U8(s, 0xa8)) {
      s32 v[3] = {0, I32(PTR(s, 0xbc), 4), 0};
      Vec3_MulMatrixT(v, s + 0x34);
      for (int k = 0; k < 3; k++) I32(PTR(w, 0x10), 0x28 + 4 * k) += v[k];
    }
    ObjectList_Add(g_ObjectList, PTR(w, 0x10));
    s = PTR(w, 4);
    SoundBank_Play3D((u8 *)0x004a9580, 0xdeaf0003, I32(s, 0x28), I32(s, 0x2c), I32(s, 0x30));
  }
  for (s32 i = 0; i < I32(PTR(w, 8), 4); i++, gun += 0x40) {
    Gun_TickRefire(gun);
    U8(gun, 0x20) = I32(gun, 0x18) == I32(w, 0x58) || I32(PTR(w, 8), 0x24) == I32(w, 0x58);
    if ((U8(PTR(w, 0xc), 4) & 1) && U8(gun, 0x20) && I32(gun, 0x38) <= 0 && I32(gun, 0x2c) <= I32(w, 0x4c) &&
        (U8(w, 0x65) || U8(w, 0x64) != (u32)(i & 1))) {
      Gun_Fire(gun);
      s32 c = SHL(I32(gun, 0x2c), U8(w, 0x74) & 31);
      I32(w, 0x4c) -= c;
      I32(w, 0x50) += c;
    }
  }
  if (U8(PTR(w, 0xc), 4) & 1) U8(w, 0x64) ^= 1;
  u8 *rl = PTR(w, 0x18), fired = 0;
  s32 left = 0, spare = -1;
  for (s32 i = 0; i < I32(PTR(w, 8), 8); i++, rl += 0x30) {
    if (PTR(w, 4) != g_Player && I32(rl, 0x10)) Missile_Seek(PTR(rl, 0x2c));
    if (!U8(rl, 0x20)) {
      if (spare < 0 && I32(rl, 0x10)) spare = i;
      continue;
    }
    if (PTR(w, 4) == g_Player) Missile_Seek(PTR(rl, 0x2c));
    if ((U8(PTR(w, 0xc), 4) & 4) && I32(w, 0x60) <= 0 && U8(PTR(rl, 0x2c), 0x94)) {
      Rail_Fire(rl);
      left += I32(rl, 0x10);
      fired = 1;
      I32(w, 0x1c + 4 * (U8(rl, 9) - 0xb))--;
      if (PTR(w, 4) == g_Player) GLOBAL(0x004a2d7c, u8) = 1;
    }
  }
  if (fired) {
    if (!left && spare >= 0) U8(PTR(w, 0x18) + spare * 0x30, 0x20) = 1;
    I32(w, 0x60) = I32(PTR(w, 8), 0x30);
  }
  return 1;
}

u32 __cdecl FWeapons_Kind(void) { return 1; }                                                      /* 0040ced0 */

/* 0040cee0: missiles and decoys from the gameflow's loadout */
void __fastcall FWeapons_ApplyLoadout(u8 *w) {
  char groups[0x1c4];
  u8 m[0x20] = {0};   /* the original leaves the unset bytes stale (m[9] for type 8) */
  if (REG(0x2e)) return;
  if (PTR(w, 4) != g_Player && REG(0x16) != REG(0x18)) return;
  I32(PTR(w, 8), 0x28) = 0;
  u8 *ls = GameShips_Get(REG(0x16));
  if (!ls) return;
  int first = 1;
  for (int i = 0; i < 9; i++) I32(w, 0x1c + 4 * i) = 0;
  for (s32 i = 0; i < I32(PTR(w, 8), 8); i++) {
    u8 *mm = PTR(PTR(w, 8), 0x38) + i * 0x1e;
    for (int k = 0; k < 3; k++) I32(m, 0x12 + 4 * k) = I32(mm, 0x12 + 4 * k);
    u8 *rl = PTR(w, 0x18) + i * 0x30;
    PTR(rl, 0x24) = w;
    PTR(PTR(w, 0x18) + i * 0x30, 0x28) = PTR(w, 4);
    MissileType_GetFileName_((char *)m, I32(PTR(ls, 8) + i * 0x20, 8));
    I32(m, 0xe) = I32(PTR(ls, 8) + i * 0x20, 0xc);
    I32(m, 0xa) = GunRail_GroupOf_(groups, (char *)m, I32(PTR(w, 8), 0x28));
    if (I32(m, 0xa) >= I32(PTR(w, 8), 0x28)) I32(PTR(w, 8), 0x28)++;
    if (I32(m, 0xe)) Cache_Preload(g_TypeRegistry, (char *)m);
    u8 *ms = PTR(PTR(w, 0x18) + i * 0x30, 0x2c);
    if (ms) ((void(__thiscall *)(u8 *, u32))VT(ms)[0])(ms, 1);
    PTR(PTR(w, 0x18) + i * 0x30, 0x2c) = 0;
    Rail_InitFromMount(PTR(w, 0x18) + i * 0x30, m);
    I32(w, 0x1c + 4 * (m[9] - 0xb)) += I32(m, 0xe);
    if (first && I32(m, 0xe)) { first = 0; U8(PTR(w, 0x18) + i * 0x30, 0x20) = 1; }
  }
  I32(w, 0x5c) = I32(ls, 0xc);
}

/* 0040d080: the player's missiles, fuel and decoys go back to the
   gameflow when the mission ends in a landing */
void __fastcall FWeapons_dtor(u8 *w) {
  *(u32 *)w = VT_FWEAP;
  if (g_Player == PTR(w, 4)) {
    if (g_MissionResult == 9 || g_MissionResult == 10 || g_MissionResult == 8) {
      u8 *ls = GameShips_Get(REG(0x16));
      if (ls)
        for (s32 i = 0; i < I32(PTR(w, 8), 8); i++) I32(PTR(ls, 8) + i * 0x20, 0xc) = I32(PTR(w, 0x18) + i * 0x30, 0x10);
      GLOBAL(0x004a2c9c, s32) = I32(PTR(w, 4), 0xc0) >> 8;
      GLOBAL(0x004a080c, u8) = 1;
      GLOBAL(0x004a9b9c, s32) = I32(w, 0x5c);
    } else {
      GLOBAL(0x004a080c, u8) = 0;
      GLOBAL(0x004a2c9c, s32) = I32(PTR(PTR(w, 4), 0x24), 0x68);
    }
  }
  for (s32 i = 0; i < I32(PTR(w, 8), 8); i++) {
    u8 *ms = PTR(PTR(w, 0x18) + i * 0x30, 0x2c);
    if (ms) ((void(__thiscall *)(u8 *, u32))VT(ms)[0])(ms, 1);
  }
  if (PTR(w, 0x14)) {
    u8 *base = PTR(w, 0x14) - 4;
    for (s32 k = I32(base, 0) - 1; k >= 0; k--) Gun_dtor(PTR(w, 0x14) + k * 0x40);
    op_delete(base);
  }
  if (PTR(w, 0x18)) {
    u8 *base = PTR(w, 0x18) - 4;
    for (s32 k = I32(base, 0) - 1; k >= 0; k--) Rail_dtor(PTR(w, 0x18) + k * 0x30);
    op_delete(base);
  }
  if (PTR(w, 0x88)) {
    for (s32 i = 0; i < I32(PTR(w, 8), 0x40); i++) {
      u8 *t = ((u8 *P32 *)PTR(w, 0x88))[i];
      if (t) ((void(__thiscall *)(u8 *, u32))VT(t)[0])(t, 1);
    }
    op_delete(PTR(w, 0x88));
    PTR(w, 0x88) = 0;
  }
  ObjRef_Clear(w + 0x6c);
  ObjRef_Clear(w + 0x68);
  Weapons_dtor(w);
}

const Hook weapons_hooks[] = {
  {0x0040b600, (void *)MissileType_GetFileName, "MissileType_GetFileName"}, {0x0040b810, (void *)FWFactory_dtor, "FighterWeaponsFactory_dtor"},
  {0x0040b850, (void *)FWFactory_DeletingDtor, "FighterWeaponsFactory_DeletingDtor"}, {0x0040b870, (void *)FWFactory_Load, "FighterWeaponsFactory_Load"},
  {0x0040bdf0, (void *)FWFactory_Create, "FighterWeaponsFactory_Create"}, {0x0040c1c0, (void *)Weapons_DeletingDtor, "Weapons_DeletingDtor"},
  {0x0040c1e0, (void *)Rail_ctor_th, "MissileRail_ctor_thunk"}, {0x0040c1f0, (void *)Gun_ctor_th, "Gun_ctor_thunk"},
  {0x0040c200, (void *)FWeapons_DeletingDtor, "FighterWeapons_DeletingDtor"}, {0x0040c230, (void *)GunRail_GroupOf, "GunRail_GroupOf"},
  {0x0040c2c0, (void *)FWeapons_Init, "FighterWeapons_Init"}, {0x0040c370, (void *)FWeapons_Update, "FighterWeapons_Update"},
  {0x0040c800, (void *)FWeapons_UpdateTarget, "FighterWeapons_UpdateTarget"}, {0x0040c930, (void *)FWeapons_NextTarget, "FighterWeapons_NextTarget"},
  {0x0040cb20, (void *)FWeapons_NextSubTarget, "FighterWeapons_NextSubTarget"}, {0x0040cb90, (void *)FWeapons_NewTarget, "FighterWeapons_NewTarget"},
  {0x0040ce20, (void *)FWeapons_InTargetCone, "FighterWeapons_InTargetCone"}, {0x0040ced0, (void *)FWeapons_Kind, "FighterWeapons_Kind"},
  {0x0040cee0, (void *)FWeapons_ApplyLoadout, "FighterWeapons_ApplyLoadout"}, {0x0040d080, (void *)FWeapons_dtor, "FighterWeapons_dtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: every routine against the original on random weapon
   sets, with recorders for the callees (allocation, file reads, the type
   cache, spawning, object refs, the gun and rail methods, sounds), a pool
   of fake objects for the object list and target picking */
typedef struct {
  u8 pad[0x20], w[0x90], data[0x48], ship[0x100], input[0x10], ctrl[0x7b0];
  u8 guns[4 + 4 * 0x40], rails[4 + 4 * 0x30], gm[4 * 0x1e], rm[4 * 0x1e], tm[3 * 0x2b + 3], tptr[0x10];
  u8 obj[8][0x100], spawn[4][0x100], miss[4][0xa0];
  u8 grp[8], tin[0x10], otype[0x60], styp[0x20], ostyp[0x20], dmg[0x28], dmgb[4], flame[12], shipdat[0x70];
  u8 ls[0x10], lsent[4 * 0x20], file[0xa0], buf[0x20], table[0x50], name[0x10];
  u8 heap[0x600];
} WSide;
static WSide g_ws[2];
static int g_wsd;
static u32 g_wlog[2][512], g_wln[2], g_wheap[2], g_wstream[64], g_wpos[2], g_wspawn[2];
static void wlog(u32 v) { if (g_wln[g_wsd] < 512) g_wlog[g_wsd][g_wln[g_wsd]] = v; g_wln[g_wsd]++; }
static u32 woff(const void *p) {
  const u8 *b = (const u8 *)&g_ws[g_wsd];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(WSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 wnext(void) { return g_wstream[g_wpos[g_wsd]++ & 63]; }
static u32 whash(const char *s) { u32 h = 0; for (int i = 0; i < 16 && s[i]; i++) h = h * 31 + (u8)s[i]; return h; }
static u8 *__cdecl wr_new(u32 n) {
  wlog(0x100); wlog(n);
  u32 at = (g_wheap[g_wsd] + 3) & ~3u;
  if (at + n > sizeof g_ws[0].heap) return 0;
  g_wheap[g_wsd] = at + n;
  return g_ws[g_wsd].heap + at;
}
static void __cdecl wr_delete(void *p) { wlog(0x101); wlog(woff(p)); }
static s32 __cdecl wr_rand(void) { wlog(0x102); return (s32)(wnext() & 0x7fff); }
static int __cdecl wr_sprintf(char *o, const char *f, u32 a) { wlog(0x103); wlog(woff(o)); wlog((u32)f); wlog(woff((void *)a)); return 0; }
static void __cdecl wr_fatal(const char *f) { wlog(0x104); wlog(woff(f)); }
static s32 __thiscall wr_find(u8 *f, u32 id, s32 z) {
  wlog(0x105); wlog(woff(f)); wlog(id); wlog((u32)z);
  u32 r = wnext(), n = (r >> 4) % 5, sz;
  switch (id) {
    case 0x534e5547: sz = 9 + 0x15 * n; break;
    case 0x4c53494d: sz = 4 + 0x19 * n; break;
    case 0x59434544: sz = 4; break;
    default: sz = 0x2b * (n % 4) + ((r >> 8) % 6 == 0); break;
  }
  if ((r >> 12) % 8 == 0) sz = 0;
  I32(f, 0x90) = (s32)sz;
  return (r & 7) != 0;
}
static u32 __thiscall wr_read(u8 *f, u8 *b, u32 n) {
  wlog(0x106); wlog(woff(f)); wlog(woff(b)); wlog(n);
  for (u32 i = 0; i < n; i++) { u32 v = wnext() % 4; b[i] = v == 0 ? 0 : (u8)('A' + v); }
  if (n == 0x2b) { b[8] = 0; b[0x11] = 0; }
  return n;
}
static u8 __fastcall wr_byte(u8 *f) { wlog(0x107); wlog(woff(f)); return (u8)(0xb + wnext() % 9); }
static s32 __fastcall wr_long(u8 *f) { wlog(0x108); wlog(woff(f)); return (s32)(wnext() % 9); }
static void __thiscall wr_preload(u8 *c, const char *n) { wlog(0x109); wlog(woff(c)); wlog(whash(n)); }
static u8 *__thiscall wr_otload(u8 *c, const char *n, s32 z) { wlog(0x10a); wlog(woff(c)); wlog(whash(n)); wlog((u32)z); return g_ws[g_wsd].otype; }
static u8 *__cdecl wr_spawn(const char *n) {
  wlog(0x10b); wlog(whash(n));
  return g_ws[g_wsd].spawn[g_wspawn[g_wsd]++ & 3];
}
static void __thiscall wr_refset(u8 *r, u8 *o) { wlog(0x10c); wlog(woff(r)); wlog(woff(o)); PTR(r, 0) = o; }
static void __fastcall wr_refclear(u8 *r) { wlog(0x10d); wlog(woff(r)); PTR(r, 0) = 0; }
static u32 __thiscall wr_listadd(u8 *l, u8 *o) { wlog(0x10e); wlog(woff(l)); wlog(woff(o)); return 1; }
static u8 *__thiscall wr_listnext(u8 *l, u8 **cur) {
  WSide *S = &g_ws[g_wsd];
  wlog(0x10f); wlog(woff(l)); wlog(woff(*cur));
  u8 *r;
  if (!*cur) r = S->obj[0];
  else { u32 k = (u32)(*cur - S->obj[0]) / 0x100; r = k + 1 < 8 ? S->obj[k + 1] : 0; }
  *cur = r;
  return r;
}
static u8 *__fastcall wr_input(u8 *s) { wlog(0x110); wlog(woff(s)); return g_ws[g_wsd].tin; }
static void __thiscall wr_sound(u8 *b, u32 id, s32 x, s32 y, s32 z) { wlog(0x111); wlog(woff(b)); wlog(id); wlog((u32)x); wlog((u32)y); wlog((u32)z); }
static s32 __cdecl wr_enemies(void) { wlog(0x112); return (s32)(wnext() % 3); }
static u8 *__cdecl wr_gameship(s32 id) { wlog(0x113); wlog((u32)id); return wnext() % 6 ? g_ws[g_wsd].ls : 0; }
static void __fastcall wr_m1(u8 *x) { wlog(0x114); wlog(woff(x)); }   /* one-pointer methods: logged by address */
static void __fastcall wr_m2(u8 *x) { wlog(0x115); wlog(woff(x)); }
static void __fastcall wr_m3(u8 *x) { wlog(0x116); wlog(woff(x)); }
static void __fastcall wr_m4(u8 *x) { wlog(0x117); wlog(woff(x)); }
static void __fastcall wr_m5(u8 *x) { wlog(0x118); wlog(woff(x)); }
static void __fastcall wr_m6(u8 *x) { wlog(0x119); wlog(woff(x)); }
static void __fastcall wr_m7(u8 *x) { wlog(0x11a); wlog(woff(x)); }
static void __fastcall wr_m8(u8 *x) { wlog(0x11b); wlog(woff(x)); }
static void __fastcall wr_m9(u8 *x) { wlog(0x11c); wlog(woff(x)); }
static void __fastcall wr_m10(u8 *x) { wlog(0x11d); wlog(woff(x)); }
static void __fastcall wr_railfire(u8 *r) { wlog(0x11e); wlog(woff(r)); if (I32(r, 0x10) > 0) I32(r, 0x10)--; }
static void __thiscall wr_mount(u8 *x, u8 *m) {   /* the rail mount may be on the stack: log its contents */
  wlog(0x11f); wlog(woff(x)); wlog(whash((char *)m)); wlog(m[9]);
  for (int o = 0xa; o < 0x1e; o += 4) wlog((u32)I32(m, o));
}
static void __thiscall wr_gmount(u8 *x, u8 *m) { wlog(0x120); wlog(woff(x)); wlog(woff(m)); }
static u8 *__thiscall wr_odel(u8 *o, u32 f) { wlog(0x121); wlog(woff(o)); wlog(f); return o; }
static s32 __fastcall wr_targetable(u8 *o) { wlog(0x122); wlog(woff(o)); return I32(o, 0xf0); }
static s32 __fastcall wr_class(u8 *o) { wlog(0x123); wlog(woff(o)); return I32(o, 0xf4); }
static u8 *__thiscall wr_comp(u8 *g, u8 *p) {
  WSide *S = &g_ws[g_wsd];
  wlog(0x124); wlog(woff(g)); wlog(woff(p));
  if (!p) return S->obj[I32(g, 4) & 7];
  u32 k = (u32)(p - S->obj[0]) / 0x100;
  return k + 1 < 8 ? S->obj[k + 1] : 0;
}
static u8 *__thiscall wr_subnext(u8 *w, u8 *p) { wlog(0x125); wlog(woff(w)); wlog(woff(p)); return wnext() % 3 ? g_ws[g_wsd].obj[wnext() & 7] : 0; }
static void *g_wobjvt[8] = {(void *)wr_odel, 0, 0, (void *)wr_targetable, 0, 0, 0, (void *)wr_class};
static void *g_wgrpvt[4] = {0, 0, 0, (void *)wr_comp};
static void *g_wwvt[4] = {0, 0, 0, (void *)wr_subnext};
static s32 wrnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u8 g_wother[0x100];

static void w_name(char *d) {
  static const char *const nm[4] = {(const char *)0x004a0990, (const char *)0x004a0988, "ZAP", "SKIPMISSX"};
  const char *s = nm[rng_next() & 3];
  int i = 0;
  do d[i] = s[i]; while (s[i++]);
}
static void w_build(WSide *S) {
  rng_fill(S, sizeof(WSide));
  u8 *w = S->w, *f = S->data, *sh = S->ship, *in = S->input;
  s32 ng = wrnd(0, 4), nr = wrnd(0, 4), nt = wrnd(0, 3);
  PTR(w, 0) = (u8 *)g_wwvt; PTR(w, 4) = sh; PTR(w, 8) = f; PTR(w, 0xc) = in;
  PTR(w, 0x10) = 0; PTR(w, 0x14) = S->guns + 4; PTR(w, 0x18) = S->rails + 4;
  I32(S->guns, 0) = ng; I32(S->rails, 0) = nr;
  for (int i = 0; i < 9; i++) I32(w, 0x1c + 4 * i) = wrnd(0, 6);
  I32(w, 0x40) = wrnd(0, 0x100); I32(w, 0x44) = wrnd(0, 0x40); I32(w, 0x48) = wrnd(0, 0x40);
  I32(w, 0x4c) = wrnd(0, 2000); I32(w, 0x50) = wrnd(0, 2000); I32(w, 0x54) = wrnd(0, 0xff);
  I32(w, 0x58) = wrnd(0, 4); I32(w, 0x5c) = wrnd(0, 3); I32(w, 0x60) = wrnd(-0x100, 0x200);
  for (int o = 0x64; o <= 0x65; o++) U8(w, o) = (u8)wrnd(0, 1);
  PTR(w, 0x68) = wrnd(0, 3) ? S->obj[rng_next() & 7] : 0;
  PTR(w, 0x6c) = wrnd(0, 2) ? S->obj[rng_next() & 7] : 0;
  for (int o = 0x70; o <= 0x73; o++) U8(w, o) = (u8)wrnd(0, 1);
  U8(w, 0x74) = (u8)wrnd(0, 1);
  PTR(w, 0x88) = nt ? S->tptr : 0;
  for (int i = 0; i < 4; i++) PTR(S->tptr, 4 * i) = wrnd(0, 4) ? S->spawn[i] : 0;
  I32(f, 4) = ng; I32(f, 8) = nr; I32(f, 0xc) = wrnd(0, 2);
  w_name((char *)f + 0x10);
  I32(f, 0x1c) = wrnd(0, 3000); I32(f, 0x20) = wrnd(0, 0x400); I32(f, 0x24) = wrnd(0, 3); I32(f, 0x28) = wrnd(0, 3);
  U8(f, 0x2c) = (u8)wrnd(0, 1); I32(f, 0x30) = wrnd(0, 0x400);
  PTR(f, 0x34) = S->gm; PTR(f, 0x38) = S->rm; PTR(f, 0x3c) = S->tm; I32(f, 0x40) = nt;
  for (int i = 0; i < 4; i++) {
    u8 *g = S->guns + 4 + i * 0x40, *r = S->rails + 4 + i * 0x30, *m = S->rm + i * 0x1e;
    I32(g, 0x18) = wrnd(0, 3); U8(g, 0x20) = (u8)wrnd(0, 1); I32(g, 0x2c) = wrnd(0, 300); I32(g, 0x38) = wrnd(-5, 5);
    U8(r, 9) = (u8)wrnd(0xb, 0x13); I32(r, 0x10) = wrnd(0, 3) ? wrnd(0, 4) : 0; U8(r, 0x20) = (u8)wrnd(0, 1);
    PTR(r, 0x2c) = wrnd(0, 5) ? S->miss[i] : 0;
    PTR(S->miss[i], 0) = (u8 *)g_wobjvt; U8(S->miss[i], 0x94) = (u8)wrnd(0, 1);
    w_name((char *)S->gm + i * 0x1e);
    w_name((char *)m); m[9] = (u8)wrnd(0xb, 0x13); I32(m, 0xe) = wrnd(0, 3) ? wrnd(1, 4) : 0;
  }
  for (int i = 0; i < 3; i++) {
    u8 *t = S->tm + i * 0x2b;
    w_name((char *)t); w_name((char *)t + 9);
    I32(t, 0x17) = wrnd(0, 180);
  }
  PTR(in, 0) = sh; U8(in, 4) = (u8)rng_next(); U8(in, 5) = (u8)rng_next(); I32(in, 8) = wrnd(0, 100);
  I32(S->tin, 8) = wrnd(0, 100);
  I32(sh, 0xd0) = (s32)(0xbeef0000u + (u32)wrnd(1, 4));
  for (int k = 0; k < 3; k++) I32(sh, 0x28 + 4 * k) = wrnd(-0x200000, 0x200000);
  for (int o = 0x34; o < 0x58; o += 4) I32(sh, o) = wrnd(-0x100, 0x100);
  I32(sh, 0x70) = wrnd(-1, 1);
  PTR(sh, 0x94) = S->ctrl; PTR(S->ctrl, 0x7ac) = wrnd(0, 3) ? S->obj[rng_next() & 7] : 0;
  PTR(sh, 0x98) = S->styp; PTR(S->styp, 4) = S->styp + 8; I32(S->styp, 0x18) = wrnd(1, 1500);
  PTR(sh, 0xa4) = S->dmg; PTR(S->dmg, 0x24) = S->dmgb; S->dmgb[1] = (u8)wrnd(0, 100);
  U8(sh, 0xa8) = (u8)wrnd(0, 1); PTR(sh, 0xbc) = S->flame;
  I32(sh, 0xc0) = wrnd(0, 0x10000); U8(sh, 0xe8) = (u8)!wrnd(0, 4);
  PTR(sh, 0x24) = S->shipdat;
  PTR(S->ostyp, 4) = S->ostyp + 8; I32(S->ostyp, 0x18) = wrnd(1, 1500);
  PTR(S->grp, 0) = (u8 *)g_wgrpvt;
  for (int i = 0; i < 8; i++) {
    u8 *o = S->obj[i];
    PTR(o, 0) = (u8 *)g_wobjvt;
    w_name((char *)o + 4);
    PTR(o, 0x10) = i < 6 && !wrnd(0, 3) ? S->obj[i + wrnd(1, 2)] : 0;
    static const u8 kinds[4] = {0x5e, 0xde, 0x20, 0x5e};
    U8(o, 0x1c) = kinds[rng_next() & 3];
    s32 sc = wrnd(8, 22);
    for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) = I32(sh, 0x28 + 4 * k) + wrnd(-(1 << sc), 1 << sc);
    I32(o, 0x70) = wrnd(-1, 1); U8(o, 0x7d) = (u8)!wrnd(0, 5); U8(o, 0xc5) = (u8)!wrnd(0, 5);
    PTR(o, 0x98) = S->ostyp; PTR(o, 0x9c) = S->grp;
    I32(o, 0xd0) = (s32)(0xbeef0000u + (u32)wrnd(1, 4));
    I32(o, 0xf0) = wrnd(0, 4) != 0;
    static const s32 cls[4] = {0x32, 0x28, 0x14, 0x28};
    I32(o, 0xf4) = cls[rng_next() & 3];
  }
  for (int i = 0; i < 4; i++) PTR(S->spawn[i], 0) = (u8 *)g_wobjvt;
  I32(S->otype, 0x4b) = wrnd(0, 0x1000); I32(S->otype, 0x4f) = wrnd(0, 0x10000);
  PTR(S->ls, 8) = S->lsent; I32(S->ls, 0xc) = wrnd(0, 4);
  for (int i = 0; i < 4; i++) {
    s32 ty = wrnd(-1, 7);
    I32(S->lsent + i * 0x20, 8) = ty; I32(S->lsent + i * 0x20, 0xc) = ty < 0 ? 0 : wrnd(0, 4);
  }
  for (int i = 0; i < 8; i++) { char *t = (char *)S->table + 9 * i; t[0] = (char)('A' + wrnd(0, 2)); t[1] = (char)(wrnd(0, 1) ? 'A' + wrnd(0, 2) : 0); t[2] = 0; }
  S->name[0] = (char)('A' + wrnd(0, 2)); S->name[1] = (char)(wrnd(0, 1) ? 'A' + wrnd(0, 2) : 0); S->name[2] = 0;
}

#define WNOP 20
static u32 w_op(int op, int s, WSide *S, u32 a) {
#define W1(ad, Ty, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define WV(ad, Ty, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  u8 *w = S->w, *o = (a >> 8) % 3 ? S->obj[(a >> 4) & 7] : 0;
  switch (op) {
    case 0: WV(0x0040b600, void(__cdecl *)(char *, s32), MissileType_GetFileName, (char *)S->buf, (s32)(a % 12) - 1); return 0;
    case 1: return W1(0x0040c230, s32(__stdcall *)(char *, const char *, s32), GunRail_GroupOf, (char *)S->table, (char *)S->name, (s32)(a % 9));
    case 2: WV(0x0040b810, void(__fastcall *)(u8 *), FWFactory_dtor, S->data); return 0;
    case 3: return woff((void *)W1(0x0040b850, u8 *(__thiscall *)(u8 *, u8), FWFactory_DeletingDtor, S->data, (u8)a));
    case 4: WV(0x0040b870, void(__thiscall *)(u8 *, u8 *), FWFactory_Load, S->data, S->file); return 0;
    case 5: return woff((void *)W1(0x0040bdf0, u8 *(__thiscall *)(u8 *, u8 *), FWFactory_Create, S->data, S->ship));
    case 6: return woff((void *)W1(0x0040c1c0, u8 *(__thiscall *)(u8 *, u8), Weapons_DeletingDtor, w, (u8)a));
    case 7: return woff((void *)W1(0x0040c1e0, u8 *(__fastcall *)(u8 *), Rail_ctor_th, S->rails + 4));
    case 8: return woff((void *)W1(0x0040c1f0, u8 *(__fastcall *)(u8 *), Gun_ctor_th, S->guns + 4));
    case 9: return woff((void *)W1(0x0040c200, u8 *(__thiscall *)(u8 *, u8), FWeapons_DeletingDtor, w, (u8)a));
    case 10: WV(0x0040c2c0, void(__thiscall *)(u8 *, u8 *), FWeapons_Init, w, S->data); return 0;
    case 11:
      for (int i = 0; i < 4; i++)   /* the original reads a selected rail's missile unchecked */
        if (!PTR(S->rails + 4 + i * 0x30, 0x2c)) PTR(S->rails + 4 + i * 0x30, 0x2c) = S->miss[i];
      return 0xff & W1(0x0040c370, u8(__fastcall *)(u8 *), FWeapons_Update, w);
    case 12: WV(0x0040c800, void(__fastcall *)(u8 *), FWeapons_UpdateTarget, w); return 0;
    case 13: return woff((void *)W1(0x0040c930, u8 *(__thiscall *)(u8 *, u8 *), FWeapons_NextTarget, w, o));
    case 14:
      if (!PTR(w, 0x68)) return 0;   /* the original reads the target's components unchecked */
      return woff((void *)W1(0x0040cb20, u8 *(__thiscall *)(u8 *, u8 *), FWeapons_NextSubTarget, w, o));
    case 15: return woff((void *)W1(0x0040cb90, u8 *(__fastcall *)(u8 *), FWeapons_NewTarget, w));
    case 16: return 0xff & W1(0x0040ce20, u8(__thiscall *)(u8 *, u8 *), FWeapons_InTargetCone, w, o);
    case 17: return W1(0x0040ced0, u32(__cdecl *)(void), FWeapons_Kind);
    case 18: WV(0x0040cee0, void(__fastcall *)(u8 *), FWeapons_ApplyLoadout, w); return 0;
    case 19: WV(0x0040d080, void(__fastcall *)(u8 *), FWeapons_dtor, w); return 0;
  }
  return 0;
}
static const u32 g_wglob[][2] = {{0x004ab280, 4}, {0x004ab3c0, 4}, {0x004abb64, 4}, {0x004a2d7c, 1}, {0x004ab8f8, 4}, {0x004ab898, 4},
                                 {0x004ab8a0, 4}, {0x004a41c8, 4}, {0x004a2c9c, 4}, {0x004a080c, 1}, {0x004a9b9c, 4}};
#define WG_N (sizeof g_wglob / sizeof g_wglob[0])
static int t_weapons(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)wr_new}, {0x490810, (void *)wr_delete}, {0x491050, (void *)wr_rand}, {0x490820, (void *)wr_sprintf},
    {0x4702b0, (void *)wr_fatal}, {0x483830, (void *)wr_find}, {0x483c50, (void *)wr_read}, {0x483e30, (void *)wr_byte},
    {0x483e70, (void *)wr_long}, {0x456100, (void *)wr_preload}, {0x4555d0, (void *)wr_otload}, {0x434ec0, (void *)wr_spawn},
    {0x48cb40, (void *)wr_refset}, {0x48cb20, (void *)wr_refclear}, {0x4867b0, (void *)wr_listadd}, {0x486a40, (void *)wr_listnext},
    {0x46c1d0, (void *)wr_input}, {0x438d20, (void *)wr_sound}, {0x450c20, (void *)wr_enemies}, {0x407d20, (void *)wr_gameship},
    {0x44b840, (void *)wr_m1}, {0x44b880, (void *)wr_m2}, {0x44b7a0, (void *)wr_m3}, {0x4430d0, (void *)wr_m4},
    {0x443190, (void *)wr_m5}, {0x4431b0, (void *)wr_m6}, {0x4433c0, (void *)wr_m7}, {0x45db20, (void *)wr_m8},
    {0x45dd00, (void *)wr_m9}, {0x43ad50, (void *)wr_m10}, {0x45dbe0, (void *)wr_railfire}, {0x45db30, (void *)wr_mount},
    {0x4430f0, (void *)wr_gmount}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u32 gsave[WG_N], gres[2][WG_N];
  for (u32 i = 0; i < WG_N; i++) gsave[i] = g_wglob[i][1] == 4 ? GLOBAL(g_wglob[i][0], u32) : GLOBAL(g_wglob[i][0], u8);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    static const u8 extra[6] = {11, 11, 12, 13, 15, 18};
    int op = it % (WNOP + 6);
    if (op >= WNOP) op = extra[op - WNOP];
    w_build(&g_ws[0]);
    for (int i = 0; i < 64; i++) g_wstream[i] = rng_next();
    u32 a = rng_next(), r[2];
    u32 gv[WG_N];
    int pl = wrnd(0, 2) == 0;
    gv[0] = (u32)wrnd(1, 0x40); gv[2] = (u32)!wrnd(0, 3); gv[3] = 0; gv[4] = (u32)!wrnd(0, 5);
    gv[5] = (u32)wrnd(0, 2); gv[6] = (u32)wrnd(0, 2); gv[7] = (u32)wrnd(7, 11); gv[8] = 0x1234; gv[9] = 0x55; gv[10] = 0x777;
    const u8 *A = (const u8 *)&g_ws[0]; u8 *B = (u8 *)&g_ws[1];
    for (u32 i = 0; i + 4 <= sizeof(WSide); i += 4) {
      u32 x = *(const u32 *)(A + i);
      if (x >= (u32)A && x < (u32)A + sizeof(WSide)) x = x - (u32)A + (u32)B;
      *(u32 *)(B + i) = x;
    }
    for (int s = 0; s < 2; s++) {
      WSide *S = &g_ws[s];
      g_wsd = s; g_wln[s] = 0; g_wheap[s] = 0; g_wpos[s] = 0; g_wspawn[s] = 0;
      gv[1] = (u32)(pl ? S->ship : g_wother);
      for (u32 i = 0; i < WG_N; i++) { if (g_wglob[i][1] == 4) GLOBAL(g_wglob[i][0], u32) = gv[i]; else GLOBAL(g_wglob[i][0], u8) = (u8)gv[i]; }
      r[s] = w_op(op, s, S, a);
      for (u32 i = 0; i < WG_N; i++) gres[s][i] = g_wglob[i][1] == 4 ? woff((void *)GLOBAL(g_wglob[i][0], u32)) : GLOBAL(g_wglob[i][0], u8);
    }
    int ld = g_wln[0] != g_wln[1];
    for (u32 i = 0; !ld && i < g_wln[0] && i < 512; i++) ld = g_wlog[0][i] != g_wlog[1][i];
    int gd = 0;
    for (u32 i = 0; i < WG_N; i++) if (gres[0][i] != gres[1][i]) gd = (int)i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(WSide); i++) {
      if (A[i] == B[i]) continue;
      int ok = 0;   /* a relocated pointer covering this byte (the mounts hold some unaligned) */
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(WSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(B + j);
        if (p >= (u32)A && p < (u32)A + sizeof(WSide) && p - (u32)A == q - (u32)B) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int d = ld || gd || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %d mem %x ret %x/%x\n", op, it, ld, g_wln[0], g_wln[1], gd, md ? md - 1 : 0, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (u32 i = 0; i < WG_N; i++) { if (g_wglob[i][1] == 4) GLOBAL(g_wglob[i][0], u32) = gsave[i]; else GLOBAL(g_wglob[i][0], u8) = (u8)gsave[i]; }
  return bad;
}
const Test weapons_tests[] = {{"weapons", t_weapons}, {0}};
#else
const Test weapons_tests[] = {{0}};
#endif
