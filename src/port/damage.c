/* Damage: the base damage system, fighter damage (per-system damage in
   four classes, repaired over time from a pool) and capital-ship damage
   (hit points only), and the damage code helpers. Ported from the
   assembly.

   FighterDamageData (0xc at +4): +4 repair rate, +8 spread chance, +0xc
   threshold fraction; +0x10 systems per class (3, 3, 3, 2), +0x20 their
   capacity (100 each), +0x30 total. FighterDamage (0x50): +4 ship, +8
   data, +0x10/+0x14 (0x40), +0x18 per class the systems' damage (bytes,
   100 = destroyed), +0x28 per class the total, +0x38 repair fraction,
   +0x3c destroyed at this hull damage, +0x40 hull damage, +0x44 to
   repair, +0x48/+0x4c the system being repaired. Class 1 system 2 is
   the power setting (percent diverted from repair); class 2 systems 1
   and 2 destroy the ship when gone, and class 2 system 1 regrows while
   the ship's +0x86 is set. CapitalDamage (0x28): +4 ship, +8 data (+4
   hit points), +0x10 per class, +0x20 hit points, +0x24 damage. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define SHL(x, n) ((s32)((u32)(x) << (n)))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define DamageFactory_dtor_ ORIG(0x0045b6b0, void(__fastcall *)(u8 *))
#define DamageFactory_InitInstance ORIG(0x0045b6e0, void(__thiscall *)(u8 *, u8 *))
#define Damage_InitFields_ ORIG(0x0045b750, void(__fastcall *)(u8 *))
#define Damage_Init_ ORIG(0x0045b760, void(__thiscall *)(u8 *, u8 *))
#define Damage_dtor_ ORIG(0x0045b7c0, void(__fastcall *)(u8 *))
#define FDamageFactory_dtor_ ORIG(0x0045b7d0, void(__fastcall *)(u8 *))
#define FDamageFactory_InitInstance ORIG(0x0045b900, void(__thiscall *)(u8 *, u8 *))
#define FDamage_Clear_ ORIG(0x0045b910, void(__fastcall *)(u8 *))
#define FDamage_Init_ ORIG(0x0045b950, void(__thiscall *)(u8 *, u8 *))
#define FDamage_dtor_ ORIG(0x0045bc70, void(__fastcall *)(u8 *))
#define CDamageFactory_dtor_ ORIG(0x004245f0, void(__fastcall *)(u8 *))
#define CDamageFactory_InitInstance ORIG(0x00424710, void(__thiscall *)(u8 *, u8 *))
#define CDamage_Init_ ORIG(0x00424720, void(__thiscall *)(u8 *, u8 *))
#define CDamage_dtor_ ORIG(0x004247c0, void(__fastcall *)(u8 *))
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_GameMode GLOBAL(0x004a41c8, s32)
#define g_SavedSystems ((u8 *)0x004b1848)
#define g_SavedRepair GLOBAL(0x004b1854, s32)
#define g_SavedHull GLOBAL(0x004b1858, s32)
#define VT_DAMAGEFACTORY 0x0049d1e8
#define VT_FDAMAGEFACTORY 0x0049d1f8
#define VT_CDAMAGEFACTORY 0x0049be18
#define VT_DAMAGE 0x0049be40
#define VT_FDAMAGE 0x0049d208
#define VT_CDAMAGE 0x0049be28

/* 004199c0 / 004199f0: a damage code byte is class << 4 | system */
void __cdecl DamageCode_Split(s32 *hi, s32 *lo, u8 code) { *hi = code >> 4; *lo = (code & 0xf) << 4; }
void __cdecl DamageId_Pack(s32 hi, s32 lo, u8 *out) { *out = (u8)((u8)(hi << 4) + (u8)lo); }

/* ---- the base system */
void __fastcall DamageFactory_dtor(u8 *f) { *(u32 *)f = VT_DAMAGEFACTORY; }                          /* 0045b6b0 */
u8 *__thiscall DamageFactory_DeletingDtor(u8 *f, u8 flags) {                                      /* 0045b6c0 */
  DamageFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
u8 *__thiscall DamageFactory_Create(u8 *f, u8 *ship) {                                            /* 0045b710 */
  u8 *d = op_new(8);
  if (d) { *(u32 *)d = VT_DAMAGE; Damage_Init_(d, f); }
  DamageFactory_InitInstance(f, d);
  PTR(d, 4) = ship;
  return d;
}
void __thiscall Damage_Init(u8 *d, u8 *f) { (void)f; Damage_InitFields_(d); }                      /* 0045b760 */
s32 __thiscall Damage_Hit(u8 *d, s32 c, s32 n) { (void)d; (void)c; (void)n; return 0; }            /* 0045b780 */
void __fastcall Damage_dtor(u8 *d) { *(u32 *)d = VT_DAMAGE; }                                       /* 0045b7c0 */
u8 *__thiscall Damage_DeletingDtor(u8 *d, u8 flags) {                                             /* 004246d0 */
  Damage_dtor_(d);
  if (flags & 1) op_delete(d);
  return d;
}

/* ---- fighter damage */
void __fastcall FighterDamageFactory_dtor(u8 *f) { *(u32 *)f = VT_FDAMAGEFACTORY; DamageFactory_dtor_(f); }  /* 0045b7d0 */
u8 *__thiscall FighterDamageFactory_DeletingDtor(u8 *f, u8 flags) {                               /* 0045b7e0 */
  FDamageFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
void __thiscall FighterDamageData_Load(u8 *f, u8 *iff) {                                          /* 0045b800 */
  if (I32(iff, 0x90) == 0xc) File_Read(iff, f + 4, 0xc);
  else { crt_sprintf(g_ErrorMsg, (const char *)0x004a2c68, iff); FatalError(g_ErrorMsg); }
  I32(f, 0x10) = 3; I32(f, 0x14) = 3; I32(f, 0x18) = 3; I32(f, 0x1c) = 2;
  I32(f, 0x30) = 0;
  for (int k = 0; k < 4; k++) { I32(f, 0x20 + 4 * k) = I32(f, 0x10 + 4 * k) * 100; I32(f, 0x30) += I32(f, 0x20 + 4 * k); }
}
u32 __cdecl FighterDamageFactory_Kind(void) { return 1; }                                          /* 0045b880 */
u8 *__thiscall FighterDamageFactory_Create(u8 *f, u8 *ship) {                                     /* 0045b890 */
  u8 *d = op_new(0x50);
  if (d) {
    *(u32 *)d = VT_DAMAGE;
    Damage_InitFields_(d);
    *(u32 *)d = VT_FDAMAGE;
    FDamage_Init_(d, f);
  }
  FDamageFactory_InitInstance(f, d);
  PTR(d, 4) = ship;
  return d;
}
u8 *__thiscall FighterDamage_DeletingDtor(u8 *d, u8 flags) {                                      /* 0045b8e0 */
  FDamage_dtor_(d);
  if (flags & 1) op_delete(d);
  return d;
}
/* 0045b910: only the first class's array and total are cleared, as in the original */
void __fastcall FighterDamage_Clear(u8 *d) {
  I32(d, 8) = 0; I32(d, 0xc) = 0; I32(d, 0x18) = 0; I32(d, 0x28) = 0; I32(d, 0x38) = 0;
  I32(d, 0x10) = 0; I32(d, 0x14) = 0; I32(d, 0x3c) = 0; I32(d, 0x40) = 0; I32(d, 0x44) = 0;
  I32(d, 0x48) = 1; I32(d, 0x4c) = 0;
}
void __thiscall FighterDamage_Init(u8 *d, u8 *f) {                                                /* 0045b950 */
  FDamage_Clear_(d);
  PTR(d, 8) = f;
  I32(d, 0x3c) = (I32(f, 0xc) * I32(f, 0x30)) >> 8;
  for (int k = 0; k < 4; k++) {
    I32(d, 0x28 + 4 * k) = 0;
    s32 n = I32(PTR(d, 8), 0x10 + 4 * k);
    PTR(d, 0x18 + 4 * k) = op_new((u32)n);
    for (s32 i = 0; i < n; i++) PTR(d, 0x18 + 4 * k)[i] = 0;
  }
  I32(d, 0x10) = 0x40; I32(d, 0x38) = 0; I32(d, 0x14) = 0x40;
}
/* 0045b9d0: repairs the current system (else the first damaged one from
   class 1 on) by the repair rate less the power diverted */
u8 __fastcall FighterDamage_Repair(u8 *d) {
  if (U8(PTR(d, 4), 0x86)) { u8 *b = PTR(d, 0x20); if (b[1] < 100) b[1]++; }
  if (!I32(d, 0x44)) return 1;
  u8 v = PTR(d, 0x18 + 4 * I32(d, 0x48))[I32(d, 0x4c)];
  if (!v || v >= 100) {
    for (s32 c = 1; c < 4; c++) {
      u8 found = 0;
      if (I32(d, 0x28 + 4 * c)) {
        I32(d, 0x48) = c;
        s32 n = I32(PTR(d, 8), 0x10 + 4 * c);
        for (s32 j = 0; j < n; j++) {
          u8 b = PTR(d, 0x18 + 4 * c)[j];
          if (b && b < 100) { found = 1; I32(d, 0x4c) = j; break; }
        }
      }
      if (found) break;
    }
  }
  s32 cur = PTR(d, 0x18 + 4 * I32(d, 0x48))[I32(d, 0x4c)];
  if (cur >= 100) return 1;
  s32 x = I32(PTR(d, 8), 4) * I32(d, 0x14);
  s32 pct = SHL(PTR(d, 0x1c)[2], 8) / 100;
  s32 y = FM(x, pct);
  s32 z = FM(x - y, g_FrameTime);
  s32 n = z >> 8, acc = I32(d, 0x38) + (z & 0xff);
  I32(d, 0x38) = acc;
  if (acc > 0xff) { I32(d, 0x38) = acc & 0xff; n += acc >> 8; }
  s32 amt = cur < n ? cur : n;
  PTR(d, 0x18 + 4 * I32(d, 0x48))[I32(d, 0x4c)] -= (u8)amt;
  I32(d, 0x28 + 4 * I32(d, 0x48)) -= amt;
  I32(d, 0x40) -= amt;
  I32(d, 0x44) -= amt;
  return 1;
}
/* 0045bb30: a third of hits damage systems of the class (from a random
   one, unless the spread roll fails), at most twice round; the rest is
   hull damage. Returns 1 when the ship is destroyed. */
u32 __thiscall FighterDamage_Hit(u8 *d, s32 c, s32 dmg) {
  u8 *f = PTR(d, 8);
  s32 n = I32(f, 0x10 + 4 * c), max = I32(f, 0x20 + 4 * c), tot = I32(d, 0x28 + 4 * c);
  s32 tries = 0, idx = 0;
  if (crt_rand() % 3 == 0) {
    if (crt_rand() % 10 > I32(PTR(d, 8), 8)) idx = crt_rand() % n;   /* n of 0 faults, as in the original */
    if (tot < max) {
      while (dmg && tries < 2) {
        u8 *p = PTR(d, 0x18 + 4 * c) + idx;
        s32 room = 100 - *p;
        if (room) {
          s32 amt = dmg < room ? dmg : room;
          dmg -= amt;
          *p += (u8)amt;
          I32(d, 0x40) += amt;
          tot += amt;
          I32(d, 0x44) += amt;
        }
        if (++idx == n) { idx = 0; tries++; }
        if (tot >= max) break;
      }
    }
  }
  I32(d, 0x40) += dmg;
  I32(d, 0x28 + 4 * c) = tot;
  if (I32(d, 0x3c) > I32(d, 0x40) && PTR(d, 0x20)[2] != 100 && PTR(d, 0x20)[1] != 100) return 0;
  return 1;
}
u32 __cdecl FighterDamage_Kind(void) { return 1; }                                                 /* 0045bc40 */
s32 __fastcall FighterDamage_MaxHp(u8 *d) { return I32(PTR(d, 8), 0x30); }                         /* 0045bc50 */
/* 0045bc70: the player's damage carries over in modes 8-10 */
void __fastcall FighterDamage_dtor(u8 *d) {
  *(u32 *)d = VT_FDAMAGE;
  if (PTR(d, 4) == g_Player && (g_GameMode == 9 || g_GameMode == 10 || g_GameMode == 8)) {
    g_SavedHull = I32(d, 0x40);
    g_SavedRepair = I32(d, 0x44);
    for (int k = 0; k < 4; k++) {
      s32 n = I32(PTR(d, 8), 0x10 + 4 * k);
      for (s32 j = 0; j < n; j++) g_SavedSystems[3 * k + j] = PTR(d, 0x18 + 4 * k)[j];
    }
  }
  for (int k = 0; k < 4; k++) op_delete(PTR(d, 0x18 + 4 * k));
  Damage_dtor_(d);
}

/* ---- capital-ship damage */
void __fastcall CapitalDamageFactory_dtor(u8 *f) { *(u32 *)f = VT_CDAMAGEFACTORY; DamageFactory_dtor_(f); }  /* 004245f0 */
u8 *__thiscall CapitalDamageFactory_DeletingDtor(u8 *f, u8 flags) {                               /* 00424600 */
  CDamageFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
void __thiscall CapitalDamageData_Load(u8 *f, u8 *iff) {                                          /* 00424620 */
  if (I32(iff, 0x90) == 4) File_Read(iff, f + 4, 4);
  else { crt_sprintf(g_ErrorMsg, (const char *)0x004a2c68, iff); FatalError(g_ErrorMsg); }
  I32(f, 8) = I32(f, 4) >> 2;
}
u32 __cdecl CapitalDamageFactory_Kind(void) { return 2; }                                          /* 00424670 */
u8 *__thiscall CapitalDamageFactory_Create(u8 *f, u8 *ship) {                                     /* 00424680 */
  u8 *d = op_new(0x28);
  if (d) {
    *(u32 *)d = VT_DAMAGE;
    Damage_InitFields_(d);
    *(u32 *)d = VT_CDAMAGE;
    CDamage_Init_(d, f);
  }
  CDamageFactory_InitInstance(f, d);
  PTR(d, 4) = ship;
  return d;
}
u8 *__thiscall CapitalDamage_DeletingDtor(u8 *d, u8 flags) {                                      /* 004246f0 */
  CDamage_dtor_(d);
  if (flags & 1) op_delete(d);
  return d;
}
void __thiscall CapitalDamage_Init(u8 *d, u8 *f) {                                                /* 00424720 */
  PTR(d, 8) = f;
  I32(d, 0x10) = 0; I32(d, 0x14) = 0; I32(d, 0x18) = 0; I32(d, 0x1c) = 0;
  I32(d, 0x20) = I32(f, 4);
  I32(d, 0x24) = 0;
}
u32 __thiscall CapitalDamage_Hit(u8 *d, s32 c, s32 dmg) {                                          /* 00424760 */
  I32(d, 0x24) += dmg;
  I32(d, 0x10 + 4 * c) += dmg;
  return I32(d, 0x20) <= I32(d, 0x24);
}
u32 __cdecl CapitalDamage_Kind(void) { return 2; }                                                 /* 00424790 */
s32 __fastcall CapitalDamage_MaxHp(u8 *d) { return I32(PTR(d, 8), 4); }                            /* 004247a0 */
void __fastcall CapitalDamage_dtor(u8 *d) { *(u32 *)d = VT_CDAMAGE; Damage_dtor_(d); }              /* 004247c0 */

const Hook damage_hooks[] = {
  {0x004199c0, (void *)DamageCode_Split, "DamageCode_Split"}, {0x004199f0, (void *)DamageId_Pack, "DamageId_Pack"},
  {0x0045b6b0, (void *)DamageFactory_dtor, "DamageFactory_dtor"}, {0x0045b6c0, (void *)DamageFactory_DeletingDtor, "DamageFactory_DeletingDtor"},
  {0x0045b710, (void *)DamageFactory_Create, "DamageFactory_Create"}, {0x0045b760, (void *)Damage_Init, "Damage_Init"},
  {0x0045b780, (void *)Damage_Hit, "Damage_Hit"}, {0x0045b7c0, (void *)Damage_dtor, "Damage_dtor"},
  {0x004246d0, (void *)Damage_DeletingDtor, "Damage_DeletingDtor"},
  {0x0045b7d0, (void *)FighterDamageFactory_dtor, "FighterDamageFactory_dtor"}, {0x0045b7e0, (void *)FighterDamageFactory_DeletingDtor, "FighterDamageFactory_DeletingDtor"},
  {0x0045b800, (void *)FighterDamageData_Load, "FighterDamageData_Load"}, {0x0045b880, (void *)FighterDamageFactory_Kind, "FighterDamageFactory_Kind"},
  {0x0045b890, (void *)FighterDamageFactory_Create, "FighterDamageFactory_Create"}, {0x0045b8e0, (void *)FighterDamage_DeletingDtor, "FighterDamage_DeletingDtor"},
  {0x0045b910, (void *)FighterDamage_Clear, "FighterDamage_Clear"}, {0x0045b950, (void *)FighterDamage_Init, "FighterDamage_Init"},
  {0x0045b9d0, (void *)FighterDamage_Repair, "FighterDamage_Repair"}, {0x0045bb30, (void *)FighterDamage_Hit, "FighterDamage_Hit"},
  {0x0045bc40, (void *)FighterDamage_Kind, "FighterDamage_Kind"}, {0x0045bc50, (void *)FighterDamage_MaxHp, "FighterDamage_MaxHp"},
  {0x0045bc70, (void *)FighterDamage_dtor, "FighterDamage_dtor"},
  {0x004245f0, (void *)CapitalDamageFactory_dtor, "CapitalDamageFactory_dtor"}, {0x00424600, (void *)CapitalDamageFactory_DeletingDtor, "CapitalDamageFactory_DeletingDtor"},
  {0x00424620, (void *)CapitalDamageData_Load, "CapitalDamageData_Load"}, {0x00424670, (void *)CapitalDamageFactory_Kind, "CapitalDamageFactory_Kind"},
  {0x00424680, (void *)CapitalDamageFactory_Create, "CapitalDamageFactory_Create"}, {0x004246f0, (void *)CapitalDamage_DeletingDtor, "CapitalDamage_DeletingDtor"},
  {0x00424720, (void *)CapitalDamage_Init, "CapitalDamage_Init"}, {0x00424760, (void *)CapitalDamage_Hit, "CapitalDamage_Hit"},
  {0x00424790, (void *)CapitalDamage_Kind, "CapitalDamage_Kind"}, {0x004247a0, (void *)CapitalDamage_MaxHp, "CapitalDamage_MaxHp"},
  {0x004247c0, (void *)CapitalDamage_dtor, "CapitalDamage_dtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: against the original with recorded callees */
typedef struct {
  u8 pad[0x20], d[0x60], fac[0x40], ship[0x100], sys[4][4], file[0xa0], heap[0x100];
} DSide;
static DSide g_ds[2];
static int g_dsd;
static u32 g_dlog[2][96], g_dln[2], g_dheap[2], g_dstream[32], g_dpos[2];
static void dlog(u32 v) { if (g_dln[g_dsd] < 96) g_dlog[g_dsd][g_dln[g_dsd]] = v; g_dln[g_dsd]++; }
static u32 doff(const void *p) {
  const u8 *b = (const u8 *)&g_ds[g_dsd];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(DSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 dnext(void) { return g_dstream[g_dpos[g_dsd]++ & 31]; }
static int g_dfail;
static u8 *__cdecl dr_new(u32 n) {
  dlog(0x700); dlog(n);
  if (g_dfail && !(dnext() & 7)) return 0;
  u32 at = (g_dheap[g_dsd] + 3) & ~3u;
  if (at + n > sizeof g_ds[0].heap) return 0;
  g_dheap[g_dsd] = at + n;
  return g_ds[g_dsd].heap + at;
}
static void __cdecl dr_delete(void *p) { dlog(0x701); dlog(doff(p)); }
static s32 __cdecl dr_rand(void) { dlog(0x702); return (s32)(dnext() & 0x7fff); }
static int __cdecl dr_sprintf(char *o, const char *f, u32 a) { dlog(0x703); dlog(doff(o)); dlog((u32)f); dlog(doff((void *)a)); return 0; }
static void __cdecl dr_fatal(const char *f) { dlog(0x704); dlog(doff(f)); }
static u32 __thiscall dr_read(u8 *f, u8 *b, u32 n) {
  dlog(0x705); dlog(doff(f)); dlog(doff(b)); dlog(n);
  for (u32 i = 0; i < n; i++) b[i] = (u8)dnext();
  return n;
}
static s32 drnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void d_build(DSide *S) {
  rng_fill(S, sizeof(DSide));
  u8 *d = S->d, *f = S->fac;
  PTR(d, 4) = S->ship; PTR(d, 8) = f;
  I32(f, 4) = drnd(0, 0x400); I32(f, 8) = drnd(-1, 10); I32(f, 0xc) = drnd(0, 0x100);
  I32(f, 0x30) = drnd(0, 0x500);
  for (int k = 0; k < 4; k++) {
    s32 n = drnd(1, 3), tot = 0;
    I32(f, 0x10 + 4 * k) = n; I32(f, 0x20 + 4 * k) = n * 100 - (drnd(0, 3) ? 0 : drnd(0, 150));
    PTR(d, 0x18 + 4 * k) = S->sys[k];
    for (int j = 0; j < 4; j++) { u8 v = (u8)(drnd(0, 2) ? 0 : drnd(0, 3) ? drnd(1, 99) : 100); S->sys[k][j] = v; if (j < n) tot += v; }
    I32(d, 0x28 + 4 * k) = drnd(0, 3) ? tot : drnd(0, 300);
  }
  I32(d, 0x10) = drnd(0, 0x40); I32(d, 0x14) = drnd(0, 0x40); I32(d, 0x38) = drnd(0, 0x1ff);
  I32(d, 0x3c) = drnd(0, 0x400); I32(d, 0x40) = drnd(0, 0x400); I32(d, 0x44) = drnd(0, 3) ? drnd(0, 0x200) : 0;
  I32(d, 0x48) = drnd(0, 3); I32(d, 0x4c) = drnd(0, I32(f, 0x10 + 4 * I32(d, 0x48)) - 1);
  U8(S->ship, 0x86) = (u8)drnd(0, 1);
  U8(S->sys[1], 2) = (u8)drnd(0, 100);
  if (!drnd(0, 3)) U8(S->sys[2], 1) = (u8)drnd(98, 100);
}
#define DNOP 34
static u32 d_op(int op, int s, DSide *S, u32 a) {
#define D1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define DV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  typedef u8 *(__thiscall *DD)(u8 *, u8);
  typedef void(__fastcall *F1)(u8 *);
  typedef void(__thiscall *F2)(u8 *, u8 *);
  typedef u8 *(__thiscall *CR)(u8 *, u8 *);
  typedef u32(__cdecl *K)(void);
  typedef s32(__fastcall *G)(u8 *);
  u8 *d = S->d, *f = S->fac;
  s32 c = (s32)(a & 3), n = (s32)((a >> 2) % 0x180);
  switch (op) {
    case 0: { s32 r[2] = {0, 0}; DV(0x004199c0, void(__cdecl *)(s32 *, s32 *, u8), DamageCode_Split, &r[0], &r[1], (u8)a); return (u32)(r[0] * 0x10000 + r[1]); }
    case 1: { u8 o = 0; DV(0x004199f0, void(__cdecl *)(s32, s32, u8 *), DamageId_Pack, (s32)(a & 0xff), (s32)((a >> 8) & 0xff), &o); return o; }
    case 2: DV(0x0045b6b0, F1, DamageFactory_dtor, f); return 0;
    case 3: return doff((void *)D1(0x0045b6c0, DD, DamageFactory_DeletingDtor, f, (u8)a));
    case 4: return doff((void *)D1(0x0045b710, CR, DamageFactory_Create, f, S->ship));
    case 5: DV(0x0045b760, F2, Damage_Init, d, f); return 0;
    case 6: return D1(0x0045b780, s32(__thiscall *)(u8 *, s32, s32), Damage_Hit, d, c, n);
    case 7: DV(0x0045b7c0, F1, Damage_dtor, d); return 0;
    case 8: return doff((void *)D1(0x004246d0, DD, Damage_DeletingDtor, d, (u8)a));
    case 9: DV(0x0045b7d0, F1, FighterDamageFactory_dtor, f); return 0;
    case 10: return doff((void *)D1(0x0045b7e0, DD, FighterDamageFactory_DeletingDtor, f, (u8)a));
    case 11: DV(0x0045b800, F2, FighterDamageData_Load, f, S->file); return 0;
    case 12: return D1(0x0045b880, K, FighterDamageFactory_Kind);
    case 13: return doff((void *)D1(0x0045b890, CR, FighterDamageFactory_Create, f, S->ship));
    case 14: return doff((void *)D1(0x0045b8e0, DD, FighterDamage_DeletingDtor, d, (u8)a));
    case 15: DV(0x0045b910, F1, FighterDamage_Clear, d); return 0;
    case 16: DV(0x0045b950, F2, FighterDamage_Init, d, f); return 0;
    case 17: return 0xff & D1(0x0045b9d0, u8(__fastcall *)(u8 *), FighterDamage_Repair, d);
    case 18: return D1(0x0045bb30, u32(__thiscall *)(u8 *, s32, s32), FighterDamage_Hit, d, c, n);
    case 19: return D1(0x0045bc40, K, FighterDamage_Kind);
    case 20: return D1(0x0045bc50, G, FighterDamage_MaxHp, d);
    case 21: DV(0x0045bc70, F1, FighterDamage_dtor, d); return 0;
    case 22: DV(0x004245f0, F1, CapitalDamageFactory_dtor, f); return 0;
    case 23: return doff((void *)D1(0x00424600, DD, CapitalDamageFactory_DeletingDtor, f, (u8)a));
    case 24: DV(0x00424620, F2, CapitalDamageData_Load, f, S->file); return 0;
    case 25: return D1(0x00424670, K, CapitalDamageFactory_Kind);
    case 26: return doff((void *)D1(0x00424680, CR, CapitalDamageFactory_Create, f, S->ship));
    case 27: return doff((void *)D1(0x004246f0, DD, CapitalDamage_DeletingDtor, d, (u8)a));
    case 28: DV(0x00424720, F2, CapitalDamage_Init, d, f); return 0;
    case 29: return D1(0x00424760, u32(__thiscall *)(u8 *, s32, s32), CapitalDamage_Hit, d, c, n);
    case 30: return D1(0x00424790, K, CapitalDamage_Kind);
    case 31: return D1(0x004247a0, G, CapitalDamage_MaxHp, d);
    case 32: DV(0x004247c0, F1, CapitalDamage_dtor, d); return 0;
    case 33: return D1(0x0045bc60, G, ORIG(0x0045bc60, G), d);   /* HullDamage: 4 bytes, not hooked */
  }
  return 0;
}
static int t_damage(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)dr_new}, {0x490810, (void *)dr_delete}, {0x491050, (void *)dr_rand}, {0x490820, (void *)dr_sprintf},
    {0x4702b0, (void *)dr_fatal}, {0x483c50, (void *)dr_read}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  static const u32 gl[] = {0x004ab280, 0x004ab3c0, 0x004a41c8, 0x004b1848, 0x004b184c, 0x004b1850, 0x004b1854, 0x004b1858};
  enum { NG = sizeof gl / sizeof gl[0] };
  u32 gsave[NG], gres[2][NG];
  for (int i = 0; i < NG; i++) gsave[i] = GLOBAL(gl[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 24000; it++) {
    static const u8 extra[8] = {17, 17, 17, 18, 18, 18, 18, 21};
    int op = it % (DNOP + 8);
    if (op >= DNOP) op = extra[op - DNOP];
    d_build(&g_ds[0]);
    for (int i = 0; i < 32; i++) g_dstream[i] = rng_next();
    g_dfail = !(op == 4 || op == 13 || op == 16 || op == 26);   /* these write to the allocation unchecked */
    u32 a = rng_next(), r[2], gv[NG];
    for (int i = 0; i < NG; i++) gv[i] = rng_next();
    gv[0] = (u32)drnd(1, 0x40); gv[2] = (u32)drnd(7, 11);
    if (op >= 28 && op <= 32) { I32(g_ds[0].d, 0x20) = drnd(0, 0x800); I32(g_ds[0].d, 0x24) = drnd(0, 0x800); }   /* the capital layout */
    if (op == 11 || op == 24) I32(g_ds[0].file, 0x90) = drnd(0, 3) ? (op == 11 ? 0xc : 4) : drnd(0, 0x30);
    int pl = drnd(0, 1);
    const u8 *A = (const u8 *)&g_ds[0]; u8 *B = (u8 *)&g_ds[1];
    for (u32 i = 0; i + 4 <= sizeof(DSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(DSide)) v = v - (u32)A + (u32)B;
      *(u32 *)(B + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      g_dsd = s; g_dln[s] = 0; g_dheap[s] = 0; g_dpos[s] = 0;
      gv[1] = pl ? (u32)g_ds[s].ship : 0x1234;
      for (int i = 0; i < NG; i++) GLOBAL(gl[i], u32) = gv[i];
      r[s] = d_op(op, s, &g_ds[s], a);
      for (int i = 0; i < NG; i++) gres[s][i] = doff((void *)GLOBAL(gl[i], u32));
    }
    int ld = g_dln[0] != g_dln[1];
    for (u32 i = 0; !ld && i < g_dln[0] && i < 96; i++) ld = g_dlog[0][i] != g_dlog[1][i];
    int gd = 0;
    for (int i = 0; i < NG; i++) if (gres[0][i] != gres[1][i]) gd = i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(DSide); i++) {
      if (A[i] == B[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(DSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(B + j);
        if (p >= (u32)A && p < (u32)A + sizeof(DSide) && p - (u32)A == q - (u32)B) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %x mem %x ret %x/%x\n", op, it, ld, g_dln[0], g_dln[1], gd, md ? md - 1 : 0, r[0], r[1]);
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (int i = 0; i < NG; i++) GLOBAL(gl[i], u32) = gsave[i];
  return bad;
}
const Test damage_tests[] = {{"damage", t_damage}, {0}};
#else
const Test damage_tests[] = {{0}};
#endif
