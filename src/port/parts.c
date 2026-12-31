/* Weapon parts: the Weapons base class and its factory, the gun (one
   barrel of a fighter), the missile rail, and the gun shot object type.
   Ported from the assembly.

   Gun (0x40): +0 name, +9 sound, +0xc mount position, +0x18 group, +0x1c
   shot type, +0x20 selected, +0x24 ship, +0x28 damage, +0x2c energy, +0x30
   shot speed, +0x34 refire time, +0x38 refire left, +0x3c weapons.
   MissileRail (0x30): +0 name, +9 weapon id, +0xc group, +0x10 count,
   +0x14 mount position, +0x20 selected, +0x24 weapons, +0x28 ship, +0x2c
   missile waiting on the rail.
   GunType data: +0x38 DATA chunk (0x23 bytes: +0x47 damage, +0x4b speed,
   +0x4f range time, +0x53 refire, +0x57 energy).
   GunShot (0x88): Mobile; +0x7c time left, +0x80 damage, +0x84 skip
   the next move (set when spawned). */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define SHL(x, n) ((s32)((u32)(x) << (n)))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjectList_Add ORIG(0x004867b0, u32(__thiscall *)(u8 *, u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, void(__fastcall *)(u8 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const u8 *))
#define Vec3_Normalize ORIG(0x0046dc80, s32 *(__fastcall *)(s32 *))
#define Angle_Cos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define SoundBank_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define SoundBank_Play3D ORIG(0x00438d20, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define CameraManager_OnMissileLaunch ORIG(0x0045b600, void(__thiscall *)(u8 *, u8 *, u8 *, s32))
#define ObjectType_dtor ORIG(0x0046c910, void(__fastcall *)(u8 *))
#define ObjectType_InitInstance ORIG(0x0046c970, void(__thiscall *)(u8 *, u8 *))
#define ObjectType_LoadBase ORIG(0x0046c9e0, void(__thiscall *)(u8 *, u8 *))
#define Resource_ctor ORIG(0x00486f10, void(__fastcall *)(u8 *))
#define Object_ctor ORIG(0x0048c880, void(__fastcall *)(u8 *))
#define Mobile_ctor ORIG(0x0045dd10, void(__fastcall *)(u8 *))
#define Mobile_InitType ORIG(0x0045dd40, void(__thiscall *)(u8 *, u8 *))
#define Mobile_dtor ORIG(0x0045dd60, void(__fastcall *)(u8 *))
#define SpaceObject_Update ORIG(0x0048c920, u8(__fastcall *)(u8 *))
#define WeaponsFactory_dtor_ ORIG(0x0044b7a0, void(__fastcall *)(u8 *))
#define WeaponsFactory_Adopt ORIG(0x0044b7d0, void(__thiscall *)(u8 *, u8 *))
#define Weapons_Init ORIG(0x0044b850, void(__thiscall *)(u8 *, u8 *))
#define GunType_InitInstance_ ORIG(0x00467010, void(__thiscall *)(u8 *, u8 *))
#define GunType_ClearData_ ORIG(0x00467030, void(__fastcall *)(u8 *))
#define GunShot_Clear_ ORIG(0x004671b0, void(__fastcall *)(u8 *))
#define GunShot_Init_ ORIG(0x004671d0, void(__thiscall *)(u8 *, u8 *))
#define GunShot_dtor_ ORIG(0x004672e0, void(__fastcall *)(u8 *))

#define g_ObjectList ((u8 *)0x004b2540)
#define g_SoundBank ((u8 *)0x004a9580)
#define g_CameraManager ((u8 *)0x004b1830)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_AutoAim GLOBAL(0x004a2ca0, u8)       /* wide aiming cone for every ship (15 degrees, else 5 for the player's own) */
#define g_SoundVolume GLOBAL(0x004a3a84, s32)
#define g_PanLeft GLOBAL(0x004a3a78, s32)
#define g_PanRight GLOBAL(0x004a3a7c, s32)
#define g_LastLauncher GLOBAL(0x004b09bc, u8 *P32)
#define VT_WEAPF 0x0049cea0
#define VT_WEAP 0x0049b538
#define VT_GUNTYPE 0x0049cf98
#define VT_RESOBJ 0x0049b460
#define VT_MOBILE 0x0049b430
#define VT_GUNSHOT 0x0049d508

static void scpy(char *d, const char *s) { int i = 0; do d[i] = s[i]; while (s[i++]); }
static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }

/* ---- the Weapons base and its factory */
void __fastcall WeaponsFactory_dtor(u8 *f) { *(u32 *)f = VT_WEAPF; }                               /* 0044b7a0 */
u8 *__thiscall WeaponsFactory_DeletingDtor(u8 *f, u8 flags) {                                     /* 0044b7b0 */
  WeaponsFactory_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
u8 *__thiscall WeaponsFactory_Create(u8 *f, u8 *ship) {                                           /* 0044b800 */
  u8 *w = op_new(8);
  if (w) {
    *(u32 *)w = VT_WEAP;
    Weapons_Init(w, f);
  }
  WeaponsFactory_Adopt(f, w);
  PTR(w, 4) = ship;
  return w;
}
void __fastcall Weapons_dtor(u8 *w) { *(u32 *)w = VT_WEAP; }                                       /* 0044b880 */

/* ---- the gun */
void __fastcall Gun_ctor(u8 *g) { U8(g, 0x20) = 0; I32(g, 0x28) = 0; I32(g, 0x2c) = 0; I32(g, 0x38) = 0; }   /* 004430d0 */

/* 004430f0 */
void __thiscall Gun_InitFromMount(u8 *g, u8 *m) {
  scpy((char *)g, (const char *)m);
  U8(g, 9) = m[9];
  cp3((s32 *)(g + 0xc), (s32 *)(m + 0xa));
  I32(g, 0x18) = I32(m, 0x16);
  u8 *t = PTR(m, 0x1a);
  PTR(g, 0x1c) = t;
  I32(g, 0x28) = I32(t, 0x47);
  I32(g, 0x2c) = I32(t, 0x57);
  I32(g, 0x30) = I32(t, 0x4b);
  I32(g, 0x34) = I32(t, 0x53);
  I32(g, 0x38) = 0;
  U8(g, 0x20) = I32(m, 0x16) == 0;
  I32(g, 0x3c) = 0;
}

/* 00443190: counts down while not negative */
void __fastcall Gun_TickRefire(u8 *g) { if (I32(g, 0x38) >= 0) I32(g, 0x38) -= g_FrameTime; }

/* 004431b0: a shot from the barrel along the ship's nose, or toward the
   aim point (weapons +0x78) when it is inside the aiming cone */
void __fastcall Gun_Fire(u8 *g) {
  u8 *shot = Object_Spawn((const char *)g), *wp = PTR(g, 0x3c), *ship;
  int aimed = 0;
  if (I32(wp, 0x84) && (U8(wp, 0x74) || !g_AutoAim)) {
    s32 dot, len, ang, c;
    ship = PTR(g, 0x24);
    Vec3_DotTo(&dot, (s32 *)(wp + 0x78), ship + 0x40);
    if (dot >= 0) {
      Vec3_Length((s32 *)(PTR(g, 0x3c) + 0x78), &len);
      ang = SHL((g_AutoAim || U8(PTR(g, 0x3c), 0x74)) ? 0xf : 5, 8);
      s32 cs = *Angle_Cos(&c, &ang);
      if (FM(cs, len) <= dot) {
        s32 v[3];
        cp3(v, (s32 *)(PTR(g, 0x3c) + 0x78));
        cp3((s32 *)(shot + 0x40), Vec3_Normalize(v));
        Matrix3_Orthonormalize(shot + 0x34);
        aimed = 1;
      }
    }
  }
  if (!aimed) Matrix3_Copy(shot + 0x34, PTR(g, 0x24) + 0x34);
  ship = PTR(g, 0x24);
  s32 len;
  s32 sp = *Vec3_Length((s32 *)(ship + 0x58), &len) >> 8;
  cp3((s32 *)(shot + 0x58), (s32 *)(shot + 0x40));
  I32(shot, 0x58) *= I32(g, 0x30) + sp;
  I32(shot, 0x5c) *= I32(g, 0x30) + sp;
  I32(shot, 0x60) *= I32(g, 0x30) + sp;
  cp3((s32 *)(shot + 0x28), (s32 *)(g + 0xc));
  Vec3_MulMatrixT((s32 *)(shot + 0x28), PTR(g, 0x24) + 0x34);
  ship = PTR(g, 0x24);
  I32(shot, 0x28) += I32(ship, 0x28); I32(shot, 0x2c) += I32(ship, 0x2c); I32(shot, 0x30) += I32(ship, 0x30);
  ObjRef_Set(shot + 0x74, PTR(g, 0x24));
  I32(shot, 0x70) = I32(PTR(g, 0x24), 0x70);
  ObjectList_Add(g_ObjectList, shot);
  I32(g, 0x38) = I32(g, 0x34);
  u32 snd = (u32)U8(g, 9) + 0xdeaf0016u;
  ship = PTR(g, 0x24);
  if (g_Player == ship) SoundBank_Play(g_SoundBank, snd, 0x8000, g_SoundVolume, 0);
  else SoundBank_Play3D(g_SoundBank, snd, I32(ship, 0x28), I32(ship, 0x2c), I32(ship, 0x30));
}

/* ---- the missile rail */
void __fastcall MissileRail_ctor(u8 *r) { U8(r, 0x20) = 0; PTR(r, 0x2c) = 0; PTR(r, 0x28) = 0; I32(r, 0x10) = 0; }   /* 0045db20 */

/* 0045db30: a missile is spawned onto the rail while it has any */
void __thiscall MissileRail_InitFromMount(u8 *r, u8 *m) {
  scpy((char *)r, (const char *)m);
  U8(r, 9) = m[9];
  cp3((s32 *)(r + 0x14), (s32 *)(m + 0x12));
  I32(r, 0xc) = I32(m, 0xa);
  I32(r, 0x10) = I32(m, 0xe);
  U8(r, 0x20) = 0;
  PTR(r, 0x2c) = 0;
  if (!I32(m, 0xe)) return;
  u8 *ms = Object_Spawn((const char *)r);
  PTR(r, 0x2c) = ms;
  ObjRef_Set(ms + 0x74, PTR(r, 0x28));
  PTR(PTR(r, 0x2c), 0x80) = PTR(r, 0x24);
  I32(PTR(r, 0x2c), 0x70) = I32(PTR(r, 0x28), 0x70);
  I32(PTR(r, 0x2c), 0xa4) = U8(r, 9);
}

/* 0045dbe0: the waiting missile leaves, the next is loaded; the launch
   sound pans to the rail's side */
void __fastcall MissileRail_Fire(u8 *r) {
  u8 *ms = PTR(r, 0x2c);
  Matrix3_Copy(ms + 0x34, PTR(r, 0x28) + 0x34);
  cp3((s32 *)(PTR(r, 0x2c) + 0x28), (s32 *)(r + 0x14));
  Vec3_MulMatrixT((s32 *)(PTR(r, 0x2c) + 0x28), PTR(r, 0x28) + 0x34);
  u8 *sh = PTR(r, 0x28);
  ms = PTR(r, 0x2c);
  I32(ms, 0x28) += I32(sh, 0x28); I32(ms, 0x2c) += I32(sh, 0x2c); I32(ms, 0x30) += I32(sh, 0x30);
  g_LastLauncher = PTR(r, 0x28);
  U8(PTR(r, 0x2c), 0x96) = 1;
  ObjectList_Add(g_ObjectList, PTR(r, 0x2c));
  ms = PTR(r, 0x2c);
  CameraManager_OnMissileLaunch(g_CameraManager, PTR(r, 0x28), ms, I32(ms, 0x8c));
  if (--I32(r, 0x10)) {
    ms = Object_Spawn((const char *)r);
    PTR(r, 0x2c) = ms;
    ObjRef_Set(ms + 0x74, PTR(r, 0x28));
    PTR(PTR(r, 0x2c), 0x80) = PTR(r, 0x24);
    I32(PTR(r, 0x2c), 0x70) = I32(PTR(r, 0x28), 0x70);
    I32(PTR(r, 0x2c), 0xa4) = U8(r, 9);
  } else {
    U8(r, 0x20) = 0;
    PTR(r, 0x2c) = 0;
  }
  SoundBank_Play(g_SoundBank, 0xdeaf002c, I32(r, 0x14) < 0 ? g_PanLeft : g_PanRight, g_SoundVolume, 0);
}

/* ---- the gun shot type and object */
void __fastcall GunType_dtor(u8 *t) { *(u32 *)t = VT_GUNTYPE; ObjectType_dtor(t); }                /* 00467000 */
void __thiscall GunType_InitInstance(u8 *t, u8 *o) { ObjectType_InitInstance(t, o); U8(o, 0x84) = 1; }   /* 00467010 */
void __fastcall GunType_ClearData(u8 *t) {                                                         /* 00467030 */
  U8(t, 0x38) = 0;
  I32(t, 0x47) = 0; I32(t, 0x4b) = 0; I32(t, 0x4f) = 0; I32(t, 0x53) = 0; I32(t, 0x57) = 0;
}
void __thiscall GunType_LoadData(u8 *t, u8 *iff) {                                                /* 00467050 */
  GLOBAL(0x004a2c90, u8) = 0;
  GunType_ClearData_(t);
  ObjectType_LoadBase(t, iff);
  if (!IffFile_FindChunk(iff, 0x41544144, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2bb4, iff); FatalError(g_ErrorMsg); return; }
  if (I32(iff, 0x90) == 0x23) { File_Read(iff, t + 0x38, 0x23); return; }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a55b4, iff);
  FatalError(g_ErrorMsg);
}
u32 __cdecl GunType_ClassId(void) { return 0xa; }                                                  /* 004670f0 */
u8 *__thiscall GunType_Create(u8 *t) {                                                            /* 00467100 */
  u8 *o = op_new(0x88);
  if (o) {
    Resource_ctor(o);
    Matrix3_ctor(o + 0x34);
    *(u32 *)o = VT_RESOBJ;
    Object_ctor(o);
    PTR(o, 0x74) = 0;
    *(u32 *)o = VT_MOBILE;
    Mobile_ctor(o);
    *(u32 *)o = VT_GUNSHOT;
    GunShot_Init_(o, t);
  }
  GunType_InitInstance_(t, o);
  return o;
}
u8 *__thiscall GunShot_DeletingDtor(u8 *o, u8 flags) {                                            /* 00467170 */
  GunShot_dtor_(o);
  if (flags & 1) op_delete(o);
  return o;
}
/* 00467190: a hit counts unless the other is a gun shot too */
u8 __thiscall GunType_OnHit(u8 *t, u8 *self, u8 *other, u32 unused) {
  (void)t; (void)self; (void)unused;
  GLOBAL(0x004a57fc, u8) = 0;
  return U8(other, 0x1c) != 0xde;
}
void __fastcall GunShot_Clear(u8 *o) { I32(o, 0x7c) = 0; I32(o, 0x80) = 0; }                       /* 004671b0 */
void __thiscall GunShot_Init(u8 *o, u8 *t) {                                                      /* 004671d0 */
  GunShot_Clear_(o);
  Mobile_InitType(o, t);
  I32(o, 0x7c) = I32(t, 0x4f);
  I32(o, 0x80) = I32(t, 0x47);
  U8(o, 0x1c) |= 0x20 | 1 | 2 | 0x10 | 8;
}
/* 00467220: moves until its time runs out (not the frame it is fired) */
u8 __fastcall GunShot_Update(u8 *o) {
  if (!U8(o, 0x84)) {
    I32(o, 0x7c) -= g_FrameTime;
    if (I32(o, 0x7c) <= 0) return 0;
    s32 v[3];
    cp3(v, (s32 *)(o + 0x58));
    s32 dx = FM(v[0], g_FrameTime), dy = FM(v[1], g_FrameTime), dz = FM(v[2], g_FrameTime);
    I32(o, 0x28) += dx; I32(o, 0x2c) += dy; I32(o, 0x30) += dz;
  } else U8(o, 0x84) = 0;
  return SpaceObject_Update(o);
}
s32 __thiscall GunShot_ImpactDamage(u8 *o, u8 *other) { (void)other; return I32(o, 0x80); }        /* 004672c0 */
u32 __cdecl GunShot_TargetClass(void) { return 0xa; }                                              /* 004672d0 */
void __fastcall GunShot_dtor(u8 *o) { *(u32 *)o = VT_GUNSHOT; Mobile_dtor(o); }                    /* 004672e0 */

const Hook parts_hooks[] = {
  {0x0044b7a0, (void *)WeaponsFactory_dtor, "WeaponsFactory_dtor"}, {0x0044b7b0, (void *)WeaponsFactory_DeletingDtor, "WeaponsFactory_DeletingDtor"},
  {0x0044b800, (void *)WeaponsFactory_Create, "WeaponsFactory_Create"}, {0x0044b880, (void *)Weapons_dtor, "Weapons_dtor"},
  {0x004430d0, (void *)Gun_ctor, "Gun_ctor"}, {0x004430f0, (void *)Gun_InitFromMount, "Gun_InitFromMount"},
  {0x00443190, (void *)Gun_TickRefire, "Gun_TickRefire"}, {0x004431b0, (void *)Gun_Fire, "Gun_Fire"},
  {0x0045db20, (void *)MissileRail_ctor, "MissileRail_ctor"}, {0x0045db30, (void *)MissileRail_InitFromMount, "MissileRail_InitFromMount"},
  {0x0045dbe0, (void *)MissileRail_Fire, "MissileRail_Fire"},
  {0x00467000, (void *)GunType_dtor, "GunType_dtor"}, {0x00467010, (void *)GunType_InitInstance, "GunType_InitInstance"},
  {0x00467030, (void *)GunType_ClearData, "GunType_ClearData"}, {0x00467050, (void *)GunType_LoadData, "GunType_LoadData"},
  {0x004670f0, (void *)GunType_ClassId, "GunType_ClassId"}, {0x00467100, (void *)GunType_Create, "GunType_Create"},
  {0x00467170, (void *)GunShot_DeletingDtor, "GunShot_DeletingDtor"}, {0x00467190, (void *)GunType_OnHit, "GunType_OnHit"},
  {0x004671b0, (void *)GunShot_Clear, "GunShot_Clear"}, {0x004671d0, (void *)GunShot_Init, "GunShot_Init"},
  {0x00467220, (void *)GunShot_Update, "GunShot_Update"}, {0x004672c0, (void *)GunShot_ImpactDamage, "GunShot_ImpactDamage"},
  {0x004672d0, (void *)GunShot_TargetClass, "GunShot_TargetClass"}, {0x004672e0, (void *)GunShot_dtor, "GunShot_dtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: every routine against the original, with recorders for
   allocation, spawning, object refs, the list, sounds, the camera, the
   base class methods and the file */
typedef struct {
  u8 pad[0x20], f[0x10], w[0x10], ship[0x100], gun[0x40], rail[0x30], mount[0x20], type[0x60], wp[0x90];
  u8 spawn[4][0x100], t[0x60], o[0x90], other[0x20], file[0xa0], heap[0x200];
} PSide;
static PSide g_ps[2];
static int g_psd;
static u32 g_plog[2][256], g_pln[2], g_pheap[2], g_pstream[32], g_ppos[2], g_pspawn[2];
static void plog(u32 v) { if (g_pln[g_psd] < 256) g_plog[g_psd][g_pln[g_psd]] = v; g_pln[g_psd]++; }
static u32 poff(const void *p) {
  const u8 *b = (const u8 *)&g_ps[g_psd];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(PSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 pnext(void) { return g_pstream[g_ppos[g_psd]++ & 31]; }
static u8 *__cdecl pr_new(u32 n) {
  plog(0x200); plog(n);
  u32 at = (g_pheap[g_psd] + 3) & ~3u;
  if (at + n > sizeof g_ps[0].heap) return 0;
  g_pheap[g_psd] = at + n;
  return g_ps[g_psd].heap + at;
}
static void __cdecl pr_delete(void *p) { plog(0x201); plog(poff(p)); }
static int __cdecl pr_sprintf(char *o, const char *f, u32 a) { plog(0x202); plog(poff(o)); plog((u32)f); plog(poff((void *)a)); return 0; }
static void __cdecl pr_fatal(const char *f) { plog(0x203); plog(poff(f)); }
static s32 __thiscall pr_find(u8 *f, u32 id, s32 z) {
  plog(0x204); plog(poff(f)); plog(id); plog((u32)z);
  u32 r = pnext();
  I32(f, 0x90) = r & 0x30 ? 0x23 : (s32)(r >> 8) % 0x40;
  return (r & 7) != 0;
}
static u32 __thiscall pr_read(u8 *f, u8 *b, u32 n) { plog(0x205); plog(poff(f)); plog(poff(b)); plog(n); for (u32 i = 0; i < n; i++) b[i] = (u8)pnext(); return n; }
static u8 *__cdecl pr_spawn(const char *n) { plog(0x206); plog(poff(n)); return g_ps[g_psd].spawn[g_pspawn[g_psd]++ & 3]; }
static void __thiscall pr_refset(u8 *r, u8 *o) { plog(0x207); plog(poff(r)); plog(poff(o)); PTR(r, 0) = o; }
static u32 __thiscall pr_listadd(u8 *l, u8 *o) { plog(0x208); plog(poff(l)); plog(poff(o)); return 1; }
static void __thiscall pr_snd(u8 *b, u32 id, s32 x, s32 y, s32 z) { plog(0x209); plog(poff(b)); plog(id); plog((u32)x); plog((u32)y); plog((u32)z); }
static void __thiscall pr_snd3(u8 *b, u32 id, s32 x, s32 y, s32 z) { plog(0x20a); plog(poff(b)); plog(id); plog((u32)x); plog((u32)y); plog((u32)z); }
static void __thiscall pr_cam(u8 *c, u8 *s, u8 *m, s32 k) { plog(0x20b); plog(poff(c)); plog(poff(s)); plog(poff(m)); plog((u32)k); }
static void __thiscall pr_m2a(u8 *a, u8 *b) { plog(0x20c); plog(poff(a)); plog(poff(b)); }
static void __thiscall pr_m2b(u8 *a, u8 *b) { plog(0x20d); plog(poff(a)); plog(poff(b)); }
static void __thiscall pr_m2c(u8 *a, u8 *b) { plog(0x20e); plog(poff(a)); plog(poff(b)); }
static void __fastcall pr_m1a(u8 *a) { plog(0x210); plog(poff(a)); }
static void __fastcall pr_m1b(u8 *a) { plog(0x211); plog(poff(a)); }
static void __fastcall pr_m1c(u8 *a) { plog(0x212); plog(poff(a)); }
static void __fastcall pr_m1d(u8 *a) { plog(0x213); plog(poff(a)); }
static void __fastcall pr_m1e(u8 *a) { plog(0x214); plog(poff(a)); }
static void __fastcall pr_m1f(u8 *a) { plog(0x215); plog(poff(a)); }
static u8 __fastcall pr_soupdate(u8 *a) { plog(0x216); plog(poff(a)); return (u8)pnext(); }
static s32 prnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u8 g_pother[0x80];

static void p_build(PSide *S) {
  rng_fill(S, sizeof(PSide));
  u8 *g = S->gun, *r = S->rail, *m = S->mount, *sh = S->ship;
  for (int k = 0; k < 3; k++) I32(sh, 0x28 + 4 * k) = prnd(-0x100000, 0x100000);
  for (int o = 0x34; o < 0x58; o += 4) I32(sh, o) = prnd(-0x100, 0x100);
  for (int o = 0x58; o < 0x64; o += 4) I32(sh, o) = prnd(-0x8000, 0x8000);
  I32(sh, 0x70) = prnd(-1, 1);
  m[0] = 'G'; m[1] = (u8)(prnd(0, 1) ? 'A' : 0); m[2] = 0; m[9] = (u8)rng_next();
  I32(m, 0x16) = prnd(0, 2); PTR(m, 0x1a) = S->type;
  g[0] = 'L'; g[1] = 0; I32(g, 0x30) = prnd(0, 0x200); I32(g, 0x38) = prnd(-0x40, 0x40);
  PTR(g, 0x24) = sh; PTR(g, 0x3c) = S->wp;
  r[0] = 'M'; r[1] = 0; I32(r, 0x10) = prnd(1, 4); for (int k = 0; k < 3; k++) I32(r, 0x14 + 4 * k) = prnd(-0x400, 0x400);
  PTR(r, 0x24) = S->w; PTR(r, 0x28) = sh; PTR(r, 0x2c) = S->spawn[3];
  U8(S->wp, 0x74) = (u8)prnd(0, 1); I32(S->wp, 0x84) = prnd(0, 3) != 0;
  for (int k = 0; k < 3; k++) I32(S->wp, 0x78 + 4 * k) = prnd(-0x8000, 0x8000);
  if (!prnd(0, 2)) for (int k = 0; k < 3; k++) I32(S->wp, 0x78 + 4 * k) = FM(I32(sh, 0x40 + 4 * k), prnd(0x100, 0x8000)) + prnd(-0x80, 0x80);
  I32(S->wp, 0x78) |= 1;
  U8(S->o, 0x84) = (u8)prnd(0, 1); I32(S->o, 0x7c) = prnd(-0x40, 0x400);
  for (int o = 0x58; o < 0x64; o += 4) I32(S->o, o) = prnd(-0x80000, 0x80000);
  U8(S->other, 0x1c) = prnd(0, 1) ? 0xde : (u8)rng_next();
}
#define PNOP 25
static u32 p_op(int op, int s, PSide *S, u32 a) {
#define P1(ad, Ty, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define PV(ad, Ty, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  switch (op) {
    case 0: PV(0x0044b7a0, void(__fastcall *)(u8 *), WeaponsFactory_dtor, S->f); return 0;
    case 1: return poff((void *)P1(0x0044b7b0, u8 *(__thiscall *)(u8 *, u8), WeaponsFactory_DeletingDtor, S->f, (u8)a));
    case 2: return poff((void *)P1(0x0044b800, u8 *(__thiscall *)(u8 *, u8 *), WeaponsFactory_Create, S->f, S->ship));
    case 3: PV(0x0044b880, void(__fastcall *)(u8 *), Weapons_dtor, S->w); return 0;
    case 4: PV(0x004430d0, void(__fastcall *)(u8 *), Gun_ctor, S->gun); return 0;
    case 5: PV(0x004430f0, void(__thiscall *)(u8 *, u8 *), Gun_InitFromMount, S->gun, S->mount); return 0;
    case 6: PV(0x00443190, void(__fastcall *)(u8 *), Gun_TickRefire, S->gun); return 0;
    case 7: PV(0x004431b0, void(__fastcall *)(u8 *), Gun_Fire, S->gun); return 0;
    case 8: PV(0x0045db20, void(__fastcall *)(u8 *), MissileRail_ctor, S->rail); return 0;
    case 9: PV(0x0045db30, void(__thiscall *)(u8 *, u8 *), MissileRail_InitFromMount, S->rail, S->mount); return 0;
    case 10: PV(0x0045dbe0, void(__fastcall *)(u8 *), MissileRail_Fire, S->rail); return 0;
    case 11: PV(0x00467000, void(__fastcall *)(u8 *), GunType_dtor, S->t); return 0;
    case 12: PV(0x00467010, void(__thiscall *)(u8 *, u8 *), GunType_InitInstance, S->t, S->o); return 0;
    case 13: PV(0x00467030, void(__fastcall *)(u8 *), GunType_ClearData, S->t); return 0;
    case 14: PV(0x00467050, void(__thiscall *)(u8 *, u8 *), GunType_LoadData, S->t, S->file); return 0;
    case 15: return P1(0x004670f0, u32(__cdecl *)(void), GunType_ClassId);
    case 16: return poff((void *)P1(0x00467100, u8 *(__thiscall *)(u8 *), GunType_Create, S->t));
    case 17: return poff((void *)P1(0x00467170, u8 *(__thiscall *)(u8 *, u8), GunShot_DeletingDtor, S->o, (u8)a));
    case 18: return 0xff & P1(0x00467190, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), GunType_OnHit, S->t, S->o, S->other, a);
    case 19: PV(0x004671b0, void(__fastcall *)(u8 *), GunShot_Clear, S->o); return 0;
    case 20: PV(0x004671d0, void(__thiscall *)(u8 *, u8 *), GunShot_Init, S->o, S->type); return 0;
    case 21: return 0xff & P1(0x00467220, u8(__fastcall *)(u8 *), GunShot_Update, S->o);
    case 22: return P1(0x004672c0, s32(__thiscall *)(u8 *, u8 *), GunShot_ImpactDamage, S->o, S->other);
    case 23: return P1(0x004672d0, u32(__cdecl *)(void), GunShot_TargetClass);
    case 24: PV(0x004672e0, void(__fastcall *)(u8 *), GunShot_dtor, S->o); return 0;
  }
  return 0;
}
static const u32 g_pglob[][2] = {{0x004ab280, 4}, {0x004ab3c0, 4}, {0x004a2ca0, 1}, {0x004a3a84, 4}, {0x004a3a78, 4}, {0x004a3a7c, 4},
                                 {0x004b09bc, 4}, {0x004a2c90, 1}, {0x004a57fc, 1}};
#define PG_N (sizeof g_pglob / sizeof g_pglob[0])
static int t_parts(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)pr_new}, {0x490810, (void *)pr_delete}, {0x490820, (void *)pr_sprintf}, {0x4702b0, (void *)pr_fatal},
    {0x483830, (void *)pr_find}, {0x483c50, (void *)pr_read}, {0x434ec0, (void *)pr_spawn}, {0x48cb40, (void *)pr_refset},
    {0x4867b0, (void *)pr_listadd}, {0x438f60, (void *)pr_snd}, {0x438d20, (void *)pr_snd3}, {0x45b600, (void *)pr_cam},
    {0x46c970, (void *)pr_m2a}, {0x46c9e0, (void *)pr_m2b}, {0x45dd40, (void *)pr_m2c},
    {0x46c910, (void *)pr_m1a}, {0x486f10, (void *)pr_m1b}, {0x46e0c0, (void *)pr_m1c}, {0x48c880, (void *)pr_m1d},
    {0x45dd10, (void *)pr_m1e}, {0x45dd60, (void *)pr_m1f}, {0x48c920, (void *)pr_soupdate}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u32 gsave[PG_N], gres[2][PG_N];
  for (u32 i = 0; i < PG_N; i++) gsave[i] = g_pglob[i][1] == 4 ? GLOBAL(g_pglob[i][0], u32) : GLOBAL(g_pglob[i][0], u8);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 20000; it++) {
    static const u8 extra[5] = {7, 7, 10, 21, 14};
    int op = it % (PNOP + 5);
    if (op >= PNOP) op = extra[op - PNOP];
    p_build(&g_ps[0]);
    for (int i = 0; i < 32; i++) g_pstream[i] = rng_next();
    u32 a = rng_next(), r[2], gv[PG_N];
    int pl = prnd(0, 2) == 0;
    gv[0] = (u32)prnd(1, 0x40); gv[2] = (u32)prnd(0, 1); gv[3] = 0x77; gv[4] = 0x11; gv[5] = 0x22; gv[6] = 0x333; gv[7] = 0x44; gv[8] = 0x55;
    const u8 *A = (const u8 *)&g_ps[0]; u8 *B = (u8 *)&g_ps[1];
    for (u32 i = 0; i + 4 <= sizeof(PSide); i += 4) {
      u32 x = *(const u32 *)(A + i);
      if (x >= (u32)A && x < (u32)A + sizeof(PSide)) x = x - (u32)A + (u32)B;
      *(u32 *)(B + i) = x;
    }
    for (int s = 0; s < 2; s++) {
      PSide *S = &g_ps[s];
      g_psd = s; g_pln[s] = 0; g_pheap[s] = 0; g_ppos[s] = 0; g_pspawn[s] = 0;
      gv[1] = (u32)(pl ? S->ship : g_pother);
      for (u32 i = 0; i < PG_N; i++) { if (g_pglob[i][1] == 4) GLOBAL(g_pglob[i][0], u32) = gv[i]; else GLOBAL(g_pglob[i][0], u8) = (u8)gv[i]; }
      r[s] = p_op(op, s, S, a);
      for (u32 i = 0; i < PG_N; i++) gres[s][i] = g_pglob[i][1] == 4 ? poff((void *)GLOBAL(g_pglob[i][0], u32)) : GLOBAL(g_pglob[i][0], u8);
    }
    int ld = g_pln[0] != g_pln[1];
    for (u32 i = 0; !ld && i < g_pln[0] && i < 256; i++) ld = g_plog[0][i] != g_plog[1][i];
    int gd = 0;
    for (u32 i = 0; i < PG_N; i++) if (gres[0][i] != gres[1][i]) gd = (int)i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(PSide); i++) {
      if (A[i] == B[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(PSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(B + j);
        if (p >= (u32)A && p < (u32)A + sizeof(PSide) && p - (u32)A == q - (u32)B) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int d = ld || gd || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %d mem %x ret %x/%x\n", op, it, ld, g_pln[0], g_pln[1], gd, md ? md - 1 : 0, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (u32 i = 0; i < PG_N; i++) { if (g_pglob[i][1] == 4) GLOBAL(g_pglob[i][0], u32) = gsave[i]; else GLOBAL(g_pglob[i][0], u8) = (u8)gsave[i]; }
  return bad;
}
const Test parts_tests[] = {{"weapon parts", t_parts}, {0}};
#else
const Test parts_tests[] = {{0}};
#endif
