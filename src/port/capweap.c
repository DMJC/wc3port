/* Capital-ship weapons: the factory (TURT turret mounts, CRGO cargo
   mounts, MISL missile type), the weapons system that spawns a Turret
   with its TurretGun per mount and a cargo pod per cargo mount, cycles
   the turrets' targeting one per frame, and sweeps a projectile against
   the turrets and cargo pods. Ported from the assembly.

   Factory: +4 turret mounts, +8 cargo mounts, +0xc turret hit points,
   +0x10 turret mounts (0x34: +0 turret type, +9 gun type, +0x12 shot
   type, +0x1b offset, +0x27/+0x2b turret +0x98/+0x9c, +0x2f aiming cone
   (deg), +0x33 fires bolts), +0x14 cargo mounts (0x25: +0 type, +9/+0xd/
   +0x11 pod +0x7c..+0x84, +0x15 pod +0x88 hit points, +0x19 offset),
   +0x18 missile type (MISL 0x19 bytes, +0x21 count).
   CapitalWeapons (0x20): Weapons; +4 ship, +8 factory, +0x10 turret
   bucket, +0x14 cargo bucket, +0x18 the turret aiming this frame, +0x1c
   missiles. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define SHL(x, n) ((s32)((u32)(x) << (n)))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FD ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define FixedMul_To ORIG(0x00427dd0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define Cache_Preload ORIG(0x00456100, void(__thiscall *)(u8 *, const char *))
#define ObjectType_Load ORIG(0x004555d0, u8 *(__thiscall *)(u8 *, const char *, s32))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define ObjectList_dtor ORIG(0x00486b20, void(__fastcall *)(u8 *))
#define ObjectBucket_Append ORIG(0x00486b30, void(__thiscall *)(u8 *, u8 *))
#define ObjectBucket_RemoveAndDelete ORIG(0x00486c00, void(__thiscall *)(u8 *, u8 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_AngleBetween ORIG(0x0046dda0, s32 *(__thiscall *)(const s32 *, s32 *, const s32 *))
#define Angle_Cos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define Angle_Sin ORIG(0x0046f970, s32 *(__cdecl *)(s32 *, const s32 *))
#define WeaponsFactory_dtor ORIG(0x0044b7a0, void(__fastcall *)(u8 *))
#define Weapons_InitFields ORIG(0x0044b840, void(__fastcall *)(u8 *))
#define Weapons_dtor ORIG(0x0044b880, void(__fastcall *)(u8 *))
#define Turret_SelectTarget ORIG(0x0042f630, void(__fastcall *)(u8 *))
#define CapWFactory_dtor_ ORIG(0x00441db0, void(__fastcall *)(u8 *))
#define CapW_InitInstance_ ORIG(0x004424e0, void(__thiscall *)(u8 *, u8 *))
#define CapW_InitFields_ ORIG(0x004424f0, void(__fastcall *)(u8 *))
#define CapW_SetData_ ORIG(0x00442510, void(__thiscall *)(u8 *, u8 *))
#define CapW_dtor_ ORIG(0x004425a0, void(__fastcall *)(u8 *))
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_TypeCache ((u8 *)0x004ab360)
#define VT_CAPWFACTORY 0x0049cd38
#define VT_WEAPONS 0x0049b538
#define VT_CAPW 0x0049cd48
static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }

void __fastcall CapitalWeaponsFactory_dtor(u8 *f) {                                               /* 00441db0 */
  *(u32 *)f = VT_CAPWFACTORY;
  op_delete(PTR(f, 0x10));
  PTR(f, 0x10) = 0;
  op_delete(PTR(f, 0x14));
  PTR(f, 0x14) = 0;
  WeaponsFactory_dtor(f);
}
u8 *__thiscall CapitalWeaponsFactory_DeletingDtor(u8 *f, u8 flags) {                              /* 00441df0 */
  CapWFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
/* 00441e10: TURT (a long, then 0x34 per mount), CRGO (0x25 per mount),
   MISL; the mount constructors do nothing */
void __thiscall CapitalWeaponData_Load(u8 *f, u8 *iff) {
  if (IffFile_FindChunk(iff, 0x54525554, 0)) {
    I32(f, 4) = 0;
    if (I32(iff, 0x90)) I32(f, 4) = (s32)(((u32)I32(iff, 0x90) - 4) / 0x34);
    if (I32(f, 4)) {
      if (((u32)I32(iff, 0x90) - 4) % 0x34) { crt_sprintf(g_ErrorMsg, (const char *)0x004a3ea0, iff); FatalError(g_ErrorMsg); }
      PTR(f, 0x10) = op_new((u32)I32(f, 4) * 0x34);
      I32(f, 0xc) = File_ReadLong(iff);
    } else { PTR(f, 0x10) = 0; I32(f, 0xc) = 0; }
    for (s32 i = 0; i < I32(f, 4); i++) {
      File_Read(iff, PTR(f, 0x10) + i * 0x34, 0x34);
      Cache_Preload(g_TypeCache, (const char *)(PTR(f, 0x10) + i * 0x34));
      Cache_Preload(g_TypeCache, (const char *)(PTR(f, 0x10) + i * 0x34 + 9));
      Cache_Preload(g_TypeCache, (const char *)(PTR(f, 0x10) + i * 0x34 + 0x12));
    }
  } else { crt_sprintf(g_ErrorMsg, (const char *)0x004a3e78, iff); FatalError(g_ErrorMsg); }
  if (IffFile_FindChunk(iff, 0x4f475243, 0)) {
    I32(f, 8) = (s32)((u32)I32(iff, 0x90) / 0x25);
    PTR(f, 0x14) = 0;
    if (I32(f, 8)) {
      if ((u32)I32(iff, 0x90) % 0x25) { crt_sprintf(g_ErrorMsg, (const char *)0x004a3e4c, iff); FatalError(g_ErrorMsg); }
      PTR(f, 0x14) = op_new((u32)I32(f, 8) * 0x25);
    }
    for (s32 i = 0; i < I32(f, 8); i++) {
      File_Read(iff, PTR(f, 0x14) + i * 0x25, 0x25);
      Cache_Preload(g_TypeCache, (const char *)(PTR(f, 0x14) + i * 0x25));
    }
  } else { PTR(f, 0x14) = 0; I32(f, 8) = 0; }
  if (IffFile_FindChunk(iff, 0x4c53494d, 0)) {
    File_Read(iff, f + 0x18, 0x19);
    Cache_Preload(g_TypeCache, (const char *)(f + 0x18));
  } else I32(f, 0x21) = 0;
}
u32 __cdecl CapitalWeaponsFactory_Kind(void) { return 2; }                                         /* 004420a0 */
static u8 *cap_bucket(const char *name) {
  u8 *l = op_new(0x18);
  if (l) {
    I32(l, 0) = 0; I32(l, 4) = 0; U8(l, 8) = 0;
    crt_strncpy((char *)l, name, 8);
    U8(l, 8) = 0;
    I32(l, 0xc) = 0; I32(l, 0x14) = 0; I32(l, 0x10) = 0;
  }
  return l;
}
/* 004420b0: the weapons with every turret (and its gun) and cargo pod */
u8 *__thiscall CapitalWeapons_BuildTurrets(u8 *f, u8 *ship) {
  u8 *w = op_new(0x20);
  if (w) {
    *(u32 *)w = VT_WEAPONS;
    Weapons_InitFields(w);
    PTR(w, 0x18) = 0;
    *(u32 *)w = VT_CAPW;
    CapW_InitFields_(w);
  } else w = 0;
  CapW_InitInstance_(f, w);
  PTR(w, 4) = ship;
  CapW_SetData_(w, f);
  PTR(w, 0x10) = cap_bucket((const char *)0x004a3edc);
  for (s32 i = 0; I32(f, 4) && i < I32(f, 4); i++) {
    u8 *rec = PTR(f, 0x10) + i * 0x34;
    u8 *t = Object_Spawn((const char *)rec);
    ObjRef_Set(t + 0x74, ship);
    cp3((s32 *)(t + 0xb8), (s32 *)(PTR(f, 0x10) + i * 0x34 + 0x1b));
    I32(t, 0xa4) = I32(f, 0xc);
    crt_strncpy((char *)(t + 4), (const char *)0x004a2c20, 8);
    U8(t, 0xc) = 0;
    PTR(t, 0x90) = (u8 *)i;
    u8 *g = Object_Spawn((const char *)(PTR(f, 0x10) + i * 0x34 + 9));
    ObjRef_Set(g + 0x74, t);
    crt_strncpy((char *)(g + 4), (const char *)0x004a2c18, 8);
    U8(g, 0xc) = 0;
    PTR(t, 0x94) = g;
    u8 bolts = U8(PTR(f, 0x10) + i * 0x34, 0x33);
    U8(g, 0xb6) = bolts ? 1 : 0;
    u8 *st = ObjectType_Load(g_TypeCache, (const char *)(PTR(f, 0x10) + i * 0x34 + 0x12), 1);
    crt_strncpy((char *)(g + 0x9c), (const char *)(PTR(f, 0x10) + i * 0x34 + 0x12), 8);
    U8(g, 0xa4) = 0;
    if (bolts) {
      I32(g, 0xa8) = I32(st, 0x4b);
      I32(g, 0xb0) = I32(st, 0x53);
      I32(g, 0xac) = I32(st, 0x53);
      I32(t, 0xa8) = SHL(I32(st, 0x4b), 8);
      I32(t, 0xac) = I32(st, 0x4f) >> 8;
    } else {
      I32(g, 0xb0) = 0x400; I32(g, 0xac) = 0x400;
      I32(t, 0xa8) = 0x7d000; I32(t, 0xac) = 5;
    }
    rec = PTR(f, 0x10) + i * 0x34;
    I32(t, 0x98) = I32(rec, 0x27);
    I32(t, 0x9c) = I32(PTR(f, 0x10) + i * 0x34, 0x2b);
    I32(t, 0xa0) = 0;
    s32 ang = SHL(I32(PTR(f, 0x10) + i * 0x34, 0x2f), 8), c;
    I32(t, 0xc4) = *Angle_Cos(&c, &ang);
    ObjectBucket_Append(PTR(w, 0x10), t);
  }
  PTR(w, 0x14) = cap_bucket((const char *)0x004a3ed4);
  for (s32 i = 0; I32(f, 8) && i < I32(f, 8); i++) {
    u8 *c = Object_Spawn((const char *)(PTR(f, 0x14) + i * 0x25));
    ObjRef_Set(c + 0x74, ship);
    u8 *rec = PTR(f, 0x14) + i * 0x25;
    cp3((s32 *)(c + 0x8c), (s32 *)(rec + 0x19));
    I32(c, 0x88) = I32(PTR(f, 0x14) + i * 0x25, 0x15);
    crt_strncpy((char *)(c + 4), (const char *)0x004a3ecc, 8);
    U8(c, 0xc) = 0;
    I32(c, 0x98) = i;
    I32(c, 0x7c) = I32(PTR(f, 0x14) + i * 0x25, 9);
    I32(c, 0x80) = I32(PTR(f, 0x14) + i * 0x25, 0xd);
    I32(c, 0x84) = I32(PTR(f, 0x14) + i * 0x25, 0x11);
    ObjectBucket_Append(PTR(w, 0x14), c);
  }
  I32(w, 0x1c) = I32(f, 0x21);
  return w;
}
u8 *__thiscall CapitalWeapons_DeletingDtor(u8 *w, u8 flags) {                                     /* 004424c0 */
  CapW_dtor_(w);
  if (flags & 1) op_delete(w);
  return w;
}
void __fastcall CapitalWeapons_InitFields(u8 *w) {                                                /* 004424f0 */
  I32(w, 8) = 0; I32(w, 0xc) = 0; I32(w, 0x10) = 0; I32(w, 0x14) = 0;
  ObjRef_Set(w + 0x18, 0);
}
void __thiscall CapitalWeapons_SetData(u8 *w, u8 *f) { PTR(w, 8) = f; ObjRef_Set(w + 0x18, 0); }   /* 00442510 */
/* 00442530: the next turret re-picks its target */
u8 __fastcall CapitalWeapons_Update(u8 *w) {
  u8 *cur = PTR(w, 0x18);
  u8 *nx = cur ? PTR(cur, 0x10) : PTR(PTR(w, 0x10), 0x10);
  ObjRef_Set(w + 0x18, nx);
  u8 *t = PTR(w, 0x18);
  if (t && PTR(t, 0x80)) Turret_SelectTarget(t);
  return 1;
}
u32 __cdecl CapitalWeapons_Kind(void) { return 2; }                                                /* 00442590 */
void __fastcall CapitalWeapons_dtor(u8 *w) {                                                      /* 004425a0 */
  *(u32 *)w = VT_CAPW;
  u8 *l = PTR(w, 0x10);
  if (l) { ObjectList_dtor(l); op_delete(l); }
  PTR(w, 0x10) = 0;
  l = PTR(w, 0x14);
  if (l) { ObjectList_dtor(l); op_delete(l); }
  PTR(w, 0x14) = 0;
  ObjRef_Clear(w + 0x18);
  Weapons_dtor(w);
}
/* 00442600 */
u8 *__thiscall CapitalWeapons_NextSubTarget(u8 *w, u8 *cur) { return cur ? PTR(cur, 0x10) : PTR(PTR(w, 0x10), 0x10); }
/* 00442630 / 004429a0: the projectile against each turret (or pod): hit
   when already within the summed radii, or when its closest approach
   this frame (both moving on for at most a frame) is; damage through the
   projectile, and a destroyed one goes through its type */
static u8 cap_hit(u8 *w, u8 *p, int lo, int hpo) {
  for (u8 *t = PTR(PTR(w, lo), 0x10); t; t = PTR(t, 0x10)) {
    s32 r = I32(PTR(PTR(t, 0x24), 0x28), 0x10) + I32(PTR(PTR(p, 0x24), 0x28), 0x10);
    u8 hit = 0;
    s32 A[3], B[3], D[3], V[3], E[3], len, ang, spd, tmp;
    cp3(A, (s32 *)(t + 0x28));
    cp3(B, (s32 *)(p + 0x28));
    for (int k = 0; k < 3; k++) D[k] = A[k] - B[k];
    Vec3_Length(D, &len);
    for (int k = 0; k < 3; k++) V[k] = I32(p, 0x58 + 4 * k) - I32(t, 0x58 + 4 * k);
    Vec3_AngleBetween(V, &ang, D);
    if (r > len) hit = 1;
    else {
      Vec3_Length(V, &spd);
      if (spd > 0 && ang < 0x5a00 && (FM(len, *Angle_Sin(&tmp, &ang)) >> 8) < r) {
        s32 along = FM(len, *Angle_Cos(&tmp, &ang));
        s32 step = FM(g_FrameTime, spd);
        if (step < along) along = step;
        s32 tt = FD(along, spd);
        A[0] += FM(I32(t, 0x58), tt);
        A[1] += FM(I32(t, 0x5c), tt);
        A[2] += *FixedMul_To(&tmp, (s32 *)(t + 0x60), &tt);
        for (int k = 0; k < 3; k++) B[k] += *FixedMul_To(&tmp, (s32 *)(p + 0x58 + 4 * k), &tt);
        for (int k = 0; k < 3; k++) E[k] = A[k] - B[k];
        s32 el;
        Vec3_Length(E, &el);
        if (r > el) hit = 1;
      }
    }
    if (!hit) continue;
    I32(t, hpo) -= ((s32(__thiscall *)(u8 *, u8 *))VT(p)[9])(p, t);
    if (I32(t, hpo) > 0) continue;
    u8 *ty = ((u8 *(__fastcall *)(u8 *))VT(t)[3])(t);
    if (((u8(__thiscall *)(u8 *, u8 *, u8 *))VT(ty)[3])(ty, t, p)) ObjectBucket_RemoveAndDelete(PTR(w, lo), t);
    return 1;
  }
  return 0;
}
u8 __thiscall CapitalWeapons_CheckTurretHit(u8 *w, u8 *p) { return cap_hit(w, p, 0x10, 0xa4); }    /* 00442630 */
u8 __thiscall CapitalWeapons_CheckCargoHit(u8 *w, u8 *p) { return cap_hit(w, p, 0x14, 0x88); }     /* 004429a0 */

const Hook capweap_hooks[] = {
  {0x00441db0, (void *)CapitalWeaponsFactory_dtor, "CapitalWeaponsFactory_dtor"}, {0x00441df0, (void *)CapitalWeaponsFactory_DeletingDtor, "CapitalWeaponsFactory_DeletingDtor"},
  {0x00441e10, (void *)CapitalWeaponData_Load, "CapitalWeaponData_Load"}, {0x004420a0, (void *)CapitalWeaponsFactory_Kind, "CapitalWeaponsFactory_Kind"},
  {0x004420b0, (void *)CapitalWeapons_BuildTurrets, "CapitalWeapons_BuildTurrets"}, {0x004424c0, (void *)CapitalWeapons_DeletingDtor, "CapitalWeapons_DeletingDtor"},
  {0x004424f0, (void *)CapitalWeapons_InitFields, "CapitalWeapons_InitFields"}, {0x00442510, (void *)CapitalWeapons_SetData, "CapitalWeapons_SetData"},
  {0x00442530, (void *)CapitalWeapons_Update, "CapitalWeapons_Update"}, {0x00442590, (void *)CapitalWeapons_Kind, "CapitalWeapons_Kind"},
  {0x004425a0, (void *)CapitalWeapons_dtor, "CapitalWeapons_dtor"}, {0x00442600, (void *)CapitalWeapons_NextSubTarget, "CapitalWeapons_NextSubTarget"},
  {0x00442630, (void *)CapitalWeapons_CheckTurretHit, "CapitalWeapons_CheckTurretHit"}, {0x004429a0, (void *)CapitalWeapons_CheckCargoHit, "CapitalWeapons_CheckCargoHit"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: against the original with recorded callees; the math
   and strncpy run for real */
typedef struct {
  u8 pad[0x20], fac[0x40], trec[0xd0], crec[0x98], w[0x40], ship[0x40], sp[8][0x100], lst[2][0x20];
  u8 p[0x100], ptype[0x40], pappr[0x20], ttype[0x40], tappr[0x20], dtype[0x20], st[0x60], file[0xa0];
  u8 heap[0x400];
} CSide;
static CSide g_cs[2];
static int g_csd;
static u32 g_clog[2][512], g_cln[2], g_cheap[2], g_cstream[64], g_cpos[2], g_cspawn[2];
static void clog(u32 v) { if (g_cln[g_csd] < 512) g_clog[g_csd][g_cln[g_csd]] = v; g_cln[g_csd]++; }
static u32 coff(const void *p) {
  const u8 *b = (const u8 *)&g_cs[g_csd];
  u8 here;
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(CSide)) return 0x80000000u | (u32)((const u8 *)p - b);
  if ((const u8 *)p - &here < 0x10000u) return 0x5;
  return (u32)p;
}
static u32 cnext(void) { return g_cstream[g_cpos[g_csd]++ & 63]; }
static u8 *__cdecl cr_new(u32 n) {
  clog(0x500); clog(n);
  if (n != 0x20 && !(cnext() & 7)) return 0;
  u32 at = (g_cheap[g_csd] + 3) & ~3u;
  if (at + n > sizeof g_cs[0].heap) return 0;
  g_cheap[g_csd] = at + n;
  return g_cs[g_csd].heap + at;
}
static void __cdecl cr_delete(void *p) { clog(0x501); clog(coff(p)); }
static int __cdecl cr_sprintf(char *o, const char *f, u32 a) { clog(0x502); clog(coff(o)); clog((u32)f); clog(coff((void *)a)); return 0; }
static void __cdecl cr_fatal(const char *f) { clog(0x503); clog(coff(f)); }
static s32 __thiscall cr_find(u8 *f, u32 id, s32 z) {
  clog(0x504); clog(coff(f)); clog(id); clog((u32)z);
  u32 r = cnext(), k = (r >> 4) % 5;
  s32 sz = id == 0x54525554 ? (k ? 4 + 0x34 * (s32)k : 0) : id == 0x4f475243 ? 0x25 * (s32)k : 0x19;
  if (k && !((r >> 8) & 7)) sz += (s32)((r >> 12) % 0x20) + 1;
  if (id == 0x54525554 && sz > 4 + 0x34 * 4) sz = 4 + 0x34 * 4;
  if (id == 0x4f475243 && sz > 0x25 * 4) sz = 0x25 * 4;
  I32(f, 0x90) = sz;
  return (r & 7) != 0;
}
static u32 __thiscall cr_read(u8 *f, u8 *b, u32 n) {
  clog(0x505); clog(coff(f)); clog(coff(b)); clog(n);
  if ((u32)b >= 0x10000) for (u32 i = 0; i < n; i++) b[i] = (u8)cnext();
  return n;
}
static s32 __fastcall cr_long(u8 *f) { clog(0x506); clog(coff(f)); return (s32)(cnext() & 0xffff); }
static void __thiscall cr_preload(u8 *c, const char *n) { clog(0x507); clog(coff(c)); clog(coff(n)); }
static u8 *__thiscall cr_typeload(u8 *c, const char *n, s32 k) { clog(0x508); clog(coff(c)); clog(coff(n)); clog((u32)k); return g_cs[g_csd].st; }
static u8 *__cdecl cr_spawn(const char *n) { clog(0x509); clog(coff(n)); return g_cs[g_csd].sp[g_cspawn[g_csd]++ & 7]; }
static void __thiscall cr_refset(u8 *r, u8 *o) { clog(0x50a); clog(coff(r)); clog(coff(o)); PTR(r, 0) = o; }
static void __fastcall cr_refclear(u8 *r) { clog(0x50b); clog(coff(r)); PTR(r, 0) = 0; }
static void __fastcall cr_m1a(u8 *a) { clog(0x50c); clog(coff(a)); }
static void __fastcall cr_m1b(u8 *a) { clog(0x50d); clog(coff(a)); }
static void __fastcall cr_m1c(u8 *a) { clog(0x50e); clog(coff(a)); }
static void __fastcall cr_m1d(u8 *a) { clog(0x50f); clog(coff(a)); }
static void __fastcall cr_m1e(u8 *a) { clog(0x510); clog(coff(a)); }
static void __thiscall cr_append(u8 *l, u8 *o) { clog(0x511); clog(coff(l)); clog(coff(o)); }
static void __thiscall cr_remove(u8 *l, u8 *o) { clog(0x512); clog(coff(l)); clog(coff(o)); }
static void __fastcall cr_select(u8 *t) { clog(0x513); clog(coff(t)); }
static s32 __thiscall cv_damage(u8 *p, u8 *t) { clog(0x520); clog(coff(p)); clog(coff(t)); return (s32)(cnext() % 0x60); }
static u8 *__fastcall cv_type(u8 *t) { clog(0x521); clog(coff(t)); return g_cs[g_csd].dtype; }
static u8 __thiscall cv_destroy(u8 *ty, u8 *t, u8 *p) { clog(0x522); clog(coff(ty)); clog(coff(t)); clog(coff(p)); return (u8)(cnext() & 1); }
static void *g_cvt[10] = {0, 0, 0, (void *)cv_type, 0, 0, 0, 0, 0, (void *)cv_damage};
static void *g_cdvt[4] = {0, 0, 0, (void *)cv_destroy};
static s32 crnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void c_build(CSide *S) {
  rng_fill(S, sizeof(CSide));
  u8 *f = S->fac, *w = S->w;
  PTR(f, 0x10) = S->trec; PTR(f, 0x14) = S->crec; I32(f, 4) = crnd(0, 4); I32(f, 8) = crnd(0, 4);
  if (!crnd(0, 5)) I32(f, 4) = crnd(-2, -1);
  for (int i = 0; i < 4; i++) S->trec[i * 0x34 + 0x33] = (u8)crnd(0, 1);
  PTR(w, 0x10) = S->lst[0]; PTR(w, 0x14) = crnd(0, 4) ? S->lst[1] : 0;
  if (!crnd(0, 5)) PTR(w, 0x10) = 0;
  PTR(w, 0x18) = crnd(0, 1) ? S->sp[rng_next() & 7] : 0;
  s32 c[3];
  for (int k = 0; k < 3; k++) c[k] = crnd(-0x100000, 0x100000);
  int sc = crnd(8, 16);
  for (int i = 0; i < 8; i++) {
    u8 *t = S->sp[i];
    *(void *P32 *P32 *)t = g_cvt;
    PTR(t, 0x10) = (i == 3 || i == 7 || !crnd(0, 5)) ? 0 : S->sp[i + 1];
    PTR(t, 0x24) = S->ttype;
    for (int k = 0; k < 3; k++) I32(t, 0x28 + 4 * k) = c[k] + crnd(-(1 << sc), 1 << sc);
    for (int k = 0; k < 3; k++) I32(t, 0x58 + 4 * k) = crnd(-0x400, 0x400);
    PTR(t, 0x80) = crnd(0, 1) ? S->sp[0] : 0;
    I32(t, 0xa4) = crnd(-4, 0x80); I32(t, 0x88) = crnd(-4, 0x80);
  }
  PTR(S->lst[0], 0x10) = crnd(0, 5) ? S->sp[0] : 0; PTR(S->lst[1], 0x10) = crnd(0, 5) ? S->sp[4] : 0;
  PTR(S->ttype, 0x28) = S->tappr; I32(S->tappr, 0x10) = crnd(0, 1 << (sc - 1));
  u8 *p = S->p;
  *(void *P32 *P32 *)p = g_cvt;
  PTR(p, 0x24) = S->ptype; PTR(S->ptype, 0x28) = S->pappr; I32(S->pappr, 0x10) = crnd(0, 1 << (sc - 2));
  for (int k = 0; k < 3; k++) I32(p, 0x28 + 4 * k) = c[k] + crnd(-(1 << sc), 1 << sc);
  for (int k = 0; k < 3; k++) I32(p, 0x58 + 4 * k) = crnd(-1 << (sc - 2), 1 << (sc - 2));
  if (!crnd(0, 5)) for (int k = 0; k < 3; k++) I32(p, 0x58 + 4 * k) = 0;
  *(void *P32 *P32 *)S->dtype = g_cdvt;
  I32(S->st, 0x4b) = crnd(-0x40, 0x100); I32(S->st, 0x4f) = crnd(0, 0x40000); I32(S->st, 0x53) = crnd(0, 0x100);
}
#define CNOP 14
static u32 c_op(int op, int s, CSide *S, u32 a) {
#define C1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define CV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  switch (op) {
    case 0: CV(0x00441db0, void(__fastcall *)(u8 *), CapitalWeaponsFactory_dtor, S->fac); return 0;
    case 1: return coff((void *)C1(0x00441df0, u8 *(__thiscall *)(u8 *, u8), CapitalWeaponsFactory_DeletingDtor, S->fac, (u8)a));
    case 2: CV(0x00441e10, void(__thiscall *)(u8 *, u8 *), CapitalWeaponData_Load, S->fac, S->file); return 0;
    case 3: return C1(0x004420a0, u32(__cdecl *)(void), CapitalWeaponsFactory_Kind);
    case 4:
      return coff((void *)C1(0x004420b0, u8 *(__thiscall *)(u8 *, u8 *), CapitalWeapons_BuildTurrets, S->fac, S->ship));
    case 5: return coff((void *)C1(0x004424c0, u8 *(__thiscall *)(u8 *, u8), CapitalWeapons_DeletingDtor, S->w, (u8)a));
    case 6: CV(0x004424f0, void(__fastcall *)(u8 *), CapitalWeapons_InitFields, S->w); return 0;
    case 7: CV(0x00442510, void(__thiscall *)(u8 *, u8 *), CapitalWeapons_SetData, S->w, S->fac); return 0;
    case 8:
      if (!PTR(S->w, 0x10)) PTR(S->w, 0x10) = S->lst[0];
      return 0xff & C1(0x00442530, u8(__fastcall *)(u8 *), CapitalWeapons_Update, S->w);
    case 9: return C1(0x00442590, u32(__cdecl *)(void), CapitalWeapons_Kind);
    case 10: CV(0x004425a0, void(__fastcall *)(u8 *), CapitalWeapons_dtor, S->w); return 0;
    case 11:
      if (!PTR(S->w, 0x10)) PTR(S->w, 0x10) = S->lst[0];
      return coff((void *)C1(0x00442600, u8 *(__thiscall *)(u8 *, u8 *), CapitalWeapons_NextSubTarget, S->w, (a & 1) ? S->sp[(a >> 1) & 7] : 0));
    case 12:
      if (!PTR(S->w, 0x10)) PTR(S->w, 0x10) = S->lst[0];
      return 0xff & C1(0x00442630, u8(__thiscall *)(u8 *, u8 *), CapitalWeapons_CheckTurretHit, S->w, S->p);
    case 13:
      if (!PTR(S->w, 0x14)) PTR(S->w, 0x14) = S->lst[1];
      return 0xff & C1(0x004429a0, u8(__thiscall *)(u8 *, u8 *), CapitalWeapons_CheckCargoHit, S->w, S->p);
  }
  return 0;
}
static int t_capweap(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)cr_new}, {0x490810, (void *)cr_delete}, {0x490820, (void *)cr_sprintf}, {0x4702b0, (void *)cr_fatal},
    {0x483830, (void *)cr_find}, {0x483c50, (void *)cr_read}, {0x483e70, (void *)cr_long}, {0x456100, (void *)cr_preload},
    {0x4555d0, (void *)cr_typeload}, {0x434ec0, (void *)cr_spawn}, {0x48cb40, (void *)cr_refset}, {0x48cb20, (void *)cr_refclear},
    {0x44b7a0, (void *)cr_m1a}, {0x44b840, (void *)cr_m1b}, {0x44b880, (void *)cr_m1c}, {0x486b20, (void *)cr_m1d},
    {0x486b30, (void *)cr_append}, {0x486c00, (void *)cr_remove}, {0x42f630, (void *)cr_select}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  (void)cr_m1e;
  s32 ftsave = g_FrameTime;
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    static const u8 extra[10] = {12, 12, 12, 12, 13, 13, 13, 4, 2, 8};
    int op = it % (CNOP + 10);
    if (op >= CNOP) op = extra[op - CNOP];
    c_build(&g_cs[0]);
    for (int i = 0; i < 64; i++) g_cstream[i] = rng_next();
    u32 a = rng_next(), r[2];
    s32 ft = crnd(1, 0x40);
    const u8 *A = (const u8 *)&g_cs[0]; u8 *B = (u8 *)&g_cs[1];
    for (u32 i = 0; i + 4 <= sizeof(CSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(CSide)) v = v - (u32)A + (u32)B;
      *(u32 *)(B + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      g_csd = s; g_cln[s] = 0; g_cheap[s] = 0; g_cpos[s] = 0; g_cspawn[s] = 0;
      g_FrameTime = ft;
      r[s] = c_op(op, s, &g_cs[s], a);
      if (r[s] >= (u32)&g_cs[s] && r[s] < (u32)&g_cs[s] + sizeof(CSide)) r[s] = coff((void *)r[s]);
    }
    int ld = g_cln[0] != g_cln[1];
    for (u32 i = 0; !ld && i < g_cln[0] && i < 512; i++) ld = g_clog[0][i] != g_clog[1][i];
    int md = 0;
    for (u32 i = 0; i < sizeof(CSide); i++) {
      if (A[i] == B[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(CSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(B + j);
        if (p >= (u32)A && p < (u32)A + sizeof(CSide) && p - (u32)A == q - (u32)B) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int d = ld || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) mem %x ret %x/%x\n", op, it, ld, g_cln[0], g_cln[1], md ? md - 1 : 0, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  g_FrameTime = ftsave;
  return bad;
}
const Test capweap_tests[] = {{"capital weapons", t_capweap}, {0}};
#else
const Test capweap_tests[] = {{0}};
#endif
