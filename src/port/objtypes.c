/* Simple space objects and their types: the Mobile base (velocity +0x58,
   spin +0x64, a reference +0x74), explosions, dummies, ejected pilots,
   debris and distant scenery. Ported from the assembly.

   Type: +0x38 the type's own data (explosion size, debris lifetime,
   ejected pilot DATA block of 0x18 bytes). Object: +0x18 owner side,
   +0x1c flags, +0x20 appearance, +0x24 type, +0x28 position, +0x34
   orientation. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, i) (((void *P32 *)PTR(o, 0))[i])
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Random_Int ORIG(0x0046fc30, s32(__cdecl *)(s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_ReadShort ORIG(0x00483e50, u16(__fastcall *)(u8 *))
#define Resource_ctor ORIG(0x00486f10, void(__fastcall *)(u8 *))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define Matrix3_RotatePRY ORIG(0x0046e750, void(__thiscall *)(u8 *, const s32 *, const s32 *, const s32 *))
#define Object_ctor ORIG(0x0048c880, void(__fastcall *)(u8 *))
#define Object_InitWithType ORIG(0x0048c8e0, void(__thiscall *)(u8 *, u8 *))
#define Object_dtor ORIG(0x0048c960, void(__fastcall *)(u8 *))
#define Object_RotatePRY ORIG(0x00424ff0, void(__thiscall *)(u8 *, s32, s32, s32))
#define SpaceObject_Update ORIG(0x0048c920, u8(__fastcall *)(u8 *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define TypeRegistry_Release ORIG(0x00456220, void(__thiscall *)(u8 *, u8 *))
#define ObjectType_InitInstance ORIG(0x0046c970, void(__thiscall *)(u8 *, u8 *))
#define ObjectType_dtor ORIG(0x0046c910, void(__fastcall *)(u8 *))
#define ObjectType_LoadBase ORIG(0x0046c9e0, u32(__thiscall *)(u8 *, u8 *))
#define Mobile_ctor_ ORIG(0x0045dd10, void(__fastcall *)(u8 *))
#define Mobile_InitType_ ORIG(0x0045dd40, void(__thiscall *)(u8 *, u8 *))
#define Mobile_dtor_ ORIG(0x0045dd60, void(__fastcall *)(u8 *))
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Terrain GLOBAL(0x004a2708, u8 *P32)
#define g_ErrBuf ((char *)0x004aa2a8)
#define TAG(a, b, c, d) ((u32)(d) << 24 | (u32)(c) << 16 | (u32)(b) << 8 | (u32)(a))

/* ---- Mobile */
void __fastcall Mobile_ctor(u8 *o) {                                                               /* 0045dd10 */
  I32(o, 0x60) = 0; I32(o, 0x5c) = 0; I32(o, 0x58) = 0; I32(o, 0x6c) = 0; I32(o, 0x68) = 0; I32(o, 0x64) = 0; I32(o, 0x70) = 0;
  ObjRef_Set(o + 0x74, 0);
  U8(o, 0x78) = 0;
}
void __thiscall Mobile_InitType(u8 *o, u8 *t) { Mobile_ctor_(o); Object_InitWithType(o, t); U8(o, 0x1c) |= 0x10; }   /* 0045dd40 */
void __fastcall Mobile_dtor(u8 *o) {                                                               /* 0045dd60 */
  U32(o, 0) = 0x0049b430;
  u8 *a = PTR(o, 0x20);
  if (a) { ((void(__thiscall *)(u8 *, s32))VT(a, 0))(a, 1); PTR(o, 0x20) = 0; }
  TypeRegistry_Release((u8 *)0x004ab360, PTR(o, 0x24));
  ObjRef_Clear(o + 0x74);
  Object_dtor(o);
}
u32 __fastcall Mobile_TargetClass(u8 *o) { (void)o; return 5; }                                   /* 0045dda0 */
u32 __thiscall Mobile_ImpactDamage(u8 *o, u8 *x) { (void)o; (void)x; return 0; }                  /* 0045ddb0 */
u32 __thiscall Mobile_SetCommand(u8 *o, s32 a, s32 b, s32 c, s32 d) { return 0; }                 /* 0045ddc0 */
s32 *__thiscall Mobile_GetVelocity(u8 *o, s32 *v) { v[0] = I32(o, 0x58); v[1] = I32(o, 0x5c); v[2] = I32(o, 0x60); return v; }   /* 0045ddd0 */

/* the allocation and constructors every type's Create starts with */
static u8 *new_mobile(u32 size) {
  u8 *d = op_new(size);
  if (!d) return 0;
  Resource_ctor(d);
  Matrix3_ctor(d + 0x34);
  U32(d, 0) = 0x0049b460;
  Object_ctor(d);
  PTR(d, 0x74) = 0;
  U32(d, 0) = 0x0049b430;
  Mobile_ctor_(d);
  return d;
}
static void move(u8 *o) {   /* position += velocity * frame time */
  s32 x = FM(I32(o, 0x58), g_FrameTime), y = FM(I32(o, 0x5c), g_FrameTime), z = FM(I32(o, 0x60), g_FrameTime);
  I32(o, 0x28) += x; I32(o, 0x2c) += y; I32(o, 0x30) += z;
}
static void spin(u8 *o) {   /* orientation turned by spin * frame time */
  s32 r[3];
  r[0] = FM(I32(o, 0x64), g_FrameTime); r[1] = FM(I32(o, 0x68), g_FrameTime); r[2] = FM(I32(o, 0x6c), g_FrameTime);
  u8 *a = PTR(o, 0x20);
  if (a) ((void(__fastcall *)(u8 *))VT(a, 5))(a);
  Matrix3_RotatePRY(o + 0x34, &r[0], &r[1], &r[2]);
}
static void fall(u8 *o) {   /* on a planet: gravity, to a terminal -0xfa00 */
  if (g_Terrain && I32(o, 0x60) > -0xfa00) I32(o, 0x60) -= g_FrameTime * 10;
}
static u8 *deleting(u8 *o, u8 flags, void(__fastcall *dtor)(u8 *)) { dtor(o); if (flags & 1) op_delete(o); return o; }

/* ---- explosion: a blast that weakens as it ages */
#define Explosion_Init_ ORIG(0x00424920, void(__thiscall *)(u8 *, u8 *))
#define ExplosionType_InitInstance_ ORIG(0x00424800, void(__thiscall *)(u8 *, u8 *))
void __fastcall ExplosionType_dtor(u8 *t) { U32(t, 0) = 0x0049be58; ObjectType_dtor(t); }          /* 004247d0 */
u8 *__thiscall ExplosionType_DeletingDtor(u8 *t, u8 f) { return deleting(t, f, ORIG(0x004247d0, void(__fastcall *)(u8 *))); }   /* 004247e0 */
void __thiscall ExplosionType_InitInstance(u8 *t, u8 *o) { ObjectType_InitInstance(t, o); }      /* 00424800 */
void __fastcall ExplosionType_Clear(u8 *t) { I32(t, 0x38) = 0; }                                  /* 00424810 */
u32 __thiscall ExplosionType_Load(u8 *t, u8 *iff) {                                                 /* 00424820 */
  GLOBAL(0x004a2c90, u8) = 0;
  ORIG(0x00424810, void(__fastcall *)(u8 *))(t);
  if (IffFile_FindChunk(iff, TAG('I', 'N', 'F', 'O'), 0)) I32(t, 0x38) = File_ReadLong(iff);
  return ObjectType_LoadBase(t, iff);
}
u32 __cdecl ExplosionType_ClassId(void) { return 0x14; }                                            /* 00424860 */
u8 *__thiscall ExplosionType_Create(u8 *t) {                                                       /* 00424870 */
  u8 *d = new_mobile(0x8c);
  if (d) { U32(d, 0) = 0x0049be70; Explosion_Init_(d, t); }
  ExplosionType_InitInstance_(t, d);
  return d;
}
u8 *__thiscall Explosion_DeletingDtor(u8 *o, u8 f) { return deleting(o, f, ORIG(0x00424a40, void(__fastcall *)(u8 *))); }   /* 004248e0 */
u8 __thiscall ExplosionType_OnHit(u8 *t, s32 a, s32 b, s32 c) { return 0; }                       /* 00424900 */
void __fastcall Explosion_Clear(u8 *o) { I32(o, 0x7c) = 0; }                                      /* 00424910 */
void __thiscall Explosion_Init(u8 *o, u8 *t) {                                                      /* 00424920 */
  ORIG(0x00424910, void(__fastcall *)(u8 *))(o);
  Mobile_InitType_(o, t);
  I32(o, 0x18) = 1;
  I32(o, 0x88) = 0x32;
  I32(o, 0x7c) = I32(t, 0x38);
  I32(o, 0x60) = 0; I32(o, 0x5c) = 0; I32(o, 0x58) = 0; I32(o, 0x84) = 0;
  U8(o, 0x1c) |= 0x13;
}
/* 00424980: the damage (+0x88) decays with age (+0x84) */
u8 __fastcall Explosion_Update(u8 *o) {
  u8 r = SpaceObject_Update(o);
  s32 d = I32(o, 0x88);
  if (d) { I32(o, 0x88) = d - ((I32(o, 0x84) * d) >> 8); I32(o, 0x84) += g_FrameTime; }
  move(o);
  return r;
}
u32 __fastcall Explosion_TargetClass(u8 *o) { (void)o; return 0x14; }                             /* 00424a30 */
void __fastcall Explosion_dtor(u8 *o) { U32(o, 0) = 0x0049be70; Mobile_dtor_(o); }                 /* 00424a40 */
s32 __thiscall Explosion_ImpactDamage(u8 *o, u8 *x) { (void)x; return I32(o, 0x88); }             /* 00424a50 */

/* ---- dummy: an invisible spinning marker */
u8 *__fastcall Triple_ctor(u8 *p) { I32(p, 0) = 0; I32(p, 4) = 0; U8(p, 8) = 0; return p; }      /* 00424e50 */
u32 __thiscall DummyType_Load(u8 *t, u8 *iff) { return ObjectType_LoadBase(t, iff); }             /* 00424e70 */
u8 *__thiscall DummyType_Create(u8 *t) {                                                           /* 00424e90: the allocation unchecked */
  u8 *d = new_mobile(0x88);
  if (d) {
    U32(d, 0) = 0x0049bec8;
    I32(d, 0x84) = 0; I32(d, 0x80) = 0; I32(d, 0x7c) = 0;
    Mobile_InitType_(d, t);
    U8(d, 0x1c) |= 0x11;
  }
  ObjectType_InitInstance(t, d);
  I32(d, 0x18) = 0;
  return d;
}
u8 *__thiscall Dummy_DeletingDtor(u8 *o, u8 f) { return deleting(o, f, ORIG(0x00425030, void(__fastcall *)(u8 *))); }   /* 00424f20 */
u32 __cdecl DummyType_ClassId(void) { return 0x28; }                                                /* 00424f40 */
void __fastcall DummyType_dtor(u8 *t) { U32(t, 0) = 0x0049bef8; ObjectType_dtor(t); }               /* 00424f50 */
u8 *__thiscall DummyType_DeletingDtor(u8 *t, u8 f) { return deleting(t, f, ORIG(0x00424f50, void(__fastcall *)(u8 *))); }   /* 00424f60 */
u8 __fastcall Dummy_Update(u8 *o) {                                                                 /* 00424f80 */
  SpaceObject_Update(o);
  Object_RotatePRY(o, I32(o, 0x7c) << 8, I32(o, 0x80) << 8, I32(o, 0x84) << 8);
  return 1;
}
u32 __fastcall Dummy_TargetClass(u8 *o) { (void)o; return 0x28; }                                 /* 00425020 */
void __fastcall Dummy_dtor(u8 *o) { U32(o, 0) = 0x0049bec8; Mobile_dtor_(o); }                     /* 00425030 */

/* ---- ejected pilot: tumbles away, falls on a planet */
#define EjectedPilot_Clear_ ORIG(0x0042ef50, void(__fastcall *)(u8 *))
#define EjectedPilot_Init_ ORIG(0x0042ef80, void(__thiscall *)(u8 *, u8 *))
/* 0042edf0: the result is whatever the last call left, as in the original */
u32 __thiscall EjectedPilotType_LoadData(u8 *t, u8 *iff) {
  ObjectType_LoadBase(t, iff);
  if (IffFile_FindChunk(iff, TAG('D', 'A', 'T', 'A'), 0)) {
    if (I32(iff, 0x90) == 0x18) return File_Read(iff, t + 0x38, 0x18);
    crt_sprintf(g_ErrBuf, (const char *)0x004a3114, iff);
  } else crt_sprintf(g_ErrBuf, (const char *)0x004a2bb4, iff);
  FatalErrorF(g_ErrBuf);
  return 0;
}
u8 *__thiscall EjectedPilotType_Create(u8 *t) {                                                    /* 0042ee80 */
  u8 *d = new_mobile(0x84);
  if (d) { U32(d, 0) = 0x0049c6b8; EjectedPilot_Init_(d, t); }
  ObjectType_InitInstance(t, d);
  return d;
}
u8 *__thiscall EjectedPilot_DeletingDtor(u8 *o, u8 f) { return deleting(o, f, ORIG(0x0042f1b0, void(__fastcall *)(u8 *))); }   /* 0042eef0 */
u32 __cdecl EjectedPilotType_ClassId(void) { return 0x82; }                                         /* 0042ef10 */
void __fastcall EjectedPilotType_dtor(u8 *t) { U32(t, 0) = 0x0049c6e8; ObjectType_dtor(t); }        /* 0042ef20 */
u8 *__thiscall EjectedPilotType_DeletingDtor(u8 *t, u8 f) { return deleting(t, f, ORIG(0x0042ef20, void(__fastcall *)(u8 *))); }   /* 0042ef30 */
void __fastcall EjectedPilot_Clear(u8 *o) {                                                         /* 0042ef50 */
  I32(o, 0x64) = 0; I32(o, 0x68) = 0; I32(o, 0x6c) = 0; I32(o, 0x58) = 0; I32(o, 0x5c) = 0; I32(o, 0x60) = 0;
  I32(o, 0x7c) = 0; I32(o, 0x80) = 0;
}
void __thiscall EjectedPilot_Init(u8 *o, u8 *t) {                                                  /* 0042ef80: a random spin of +-32 */
  Mobile_InitType_(o, t);
  EjectedPilot_Clear_(o);
  I32(o, 0x64) = (crt_rand() % 64 - 32) << 8;
  I32(o, 0x68) = (crt_rand() % 64 - 32) << 8;
  I32(o, 0x6c) = (crt_rand() % 64 - 32) << 8;
  I32(o, 0x7c) = I32(t, 0x48);
  I32(o, 0x80) = I32(t, 0x4c);
  U8(o, 0x1c) |= 0x1c;
}
u32 __fastcall EjectedPilot_TargetClass(u8 *o) { (void)o; return 0x82; }                          /* 0042f010 */
/* 0042f020: while rising, the drag (+0x80) slows all three axes alike */
u8 __fastcall EjectedPilot_Update(u8 *o) {
  u8 r = SpaceObject_Update(o);
  fall(o);
  spin(o);
  if (I32(o, 0x60) >= 0) {
    s32 x = FM(I32(o, 0x58), g_FrameTime), y = FM(I32(o, 0x5c), g_FrameTime), z = FM(I32(o, 0x60), g_FrameTime);
    s32 d = FM(I32(o, 0x80), g_FrameTime);
    I32(o, 0x28) += x; I32(o, 0x2c) += y; I32(o, 0x30) += z;
    I32(o, 0x58) -= d; I32(o, 0x5c) -= d; I32(o, 0x60) -= d;
  }
  return r;
}
u32 __thiscall EjectedPilot_ImpactDamage(u8 *o, u8 *x) { (void)o; (void)x; return 0; }            /* 0042f1a0 */
void __fastcall EjectedPilot_dtor(u8 *o) { U32(o, 0) = 0x0049c6b8; Mobile_dtor_(o); }             /* 0042f1b0 */

/* ---- debris: lives for a random time (none: forever), skips its first frame */
void __fastcall DebrisType_Clear(u8 *t) { I32(t, 0x38) = 0x14; }                                  /* 00442d30 */
u32 __thiscall DebrisType_Load(u8 *t, u8 *iff) {                                                    /* 00442d40 */
  ORIG(0x00442d30, void(__fastcall *)(u8 *))(t);
  if (IffFile_FindChunk(iff, TAG('I', 'N', 'F', 'O'), 0)) {
    I32(t, 0x38) = File_ReadShort(iff);
    I32(iff, 0x60) = ((I32(iff, 0x90) + 1) & ~1) + I32(iff, 0x94) + 8;
  }
  return ObjectType_LoadBase(t, iff);
}
u8 *__thiscall DebrisType_Create(u8 *t) {                                                          /* 00442d90: the allocation unchecked */
  u8 *d = new_mobile(0x84);
  if (d) {
    U32(d, 0) = 0x0049cd60;
    I32(d, 0x7c) = 0;
    Mobile_InitType_(d, t);
    U8(d, 0x81) = 0;
    if (I32(t, 0x38) > 0) I32(d, 0x7c) = Random_Int(I32(t, 0x38)) << 8;
    else U8(d, 0x81) = 1;
    U8(d, 0x80) = 1;
    if (U8(d, 0x81)) U8(d, 0x1c) |= 2;
    U8(d, 0x1c) |= 0x11;
  }
  ObjectType_InitInstance(t, d);
  I32(d, 0x18) = 0;
  return d;
}
u8 *__thiscall Debris_DeletingDtor(u8 *o, u8 f) { return deleting(o, f, ORIG(0x00443060, void(__fastcall *)(u8 *))); }   /* 00442e60 */
u32 __cdecl DebrisType_ClassId(void) { return 0x1e; }                                               /* 00442e80 */
void __fastcall DebrisType_dtor(u8 *t) { U32(t, 0) = 0x0049cd90; ObjectType_dtor(t); }              /* 00442e90 */
u8 *__thiscall DebrisType_DeletingDtor(u8 *t, u8 f) { return deleting(t, f, ORIG(0x00442e90, void(__fastcall *)(u8 *))); }   /* 00442ea0 */
/* 00442ec0: removed when its time is up or its appearance has finished */
u8 __fastcall Debris_Update(u8 *o) {
  if (U8(o, 0x80)) { U8(o, 0x80) = 0; return 1; }
  SpaceObject_Update(o);
  if (I32(o, 0x7c) > 0) I32(o, 0x7c) -= g_FrameTime;
  if (!U8(o, 0x81) && (I32(o, 0x7c) <= 0 || !U8(PTR(o, 0x20), 0xc))) {
    u8 *t = PTR(o, 0x24);
    ((void(__thiscall *)(u8 *, u8 *, s32))VT(t, 3))(t, o, 0);
    return 0;
  }
  fall(o);
  move(o);
  spin(o);
  return 1;
}
u32 __fastcall Debris_TargetClass(u8 *o) { (void)o; return 0x1e; }                                /* 00443050 */
void __fastcall Debris_dtor(u8 *o) { U32(o, 0) = 0x0049cd60; Mobile_dtor_(o); }                    /* 00443060 */

/* ---- distant: far scenery */
u32 __thiscall DistantType_Load(u8 *t, u8 *iff) { return ObjectType_LoadBase(t, iff); }           /* 00443a80 */
u8 *__thiscall DistantType_Create(u8 *t) {                                                         /* 00443aa0: the allocation unchecked */
  u8 *d = new_mobile(0x80);
  if (d) {
    U32(d, 0) = 0x0049cdd0;
    I32(d, 0x7c) = 0x6400;
    Mobile_InitType_(d, t);
    U8(d, 0x1c) |= 0x80;
  }
  ObjectType_InitInstance(t, d);
  I32(d, 0x18) = 0;
  return d;
}
u8 *__thiscall Distant_DeletingDtor(u8 *o, u8 f) { return deleting(o, f, ORIG(0x00443bc0, void(__fastcall *)(u8 *))); }   /* 00443b30 */
u32 __cdecl DistantType_ClassId(void) { return 0x46; }                                              /* 00443b50 */
void __fastcall DistantType_dtor(u8 *t) { U32(t, 0) = 0x0049ce00; ObjectType_dtor(t); }             /* 00443b60 */
u8 *__thiscall DistantType_DeletingDtor(u8 *t, u8 f) { return deleting(t, f, ORIG(0x00443b60, void(__fastcall *)(u8 *))); }   /* 00443b70 */
/* 00443b90: the appearance's update; with none the original returns a stale stack byte */
u8 __fastcall Distant_Update(u8 *o) {
  u8 *a = PTR(o, 0x20);
  return a ? ((u8(__fastcall *)(u8 *))VT(a, 4))(a) : 0;
}
u32 __fastcall Distant_TargetClass(u8 *o) { (void)o; return 0x46; }                               /* 00443bb0 */
void __fastcall Distant_dtor(u8 *o) { U32(o, 0) = 0x0049cdd0; Mobile_dtor_(o); }                   /* 00443bc0 */

const Hook objtypes_hooks[] = {
  {0x0045dd10, (void *)Mobile_ctor, "Mobile_ctor"}, {0x0045dd40, (void *)Mobile_InitType, "Mobile_InitType"},
  {0x0045dd60, (void *)Mobile_dtor, "Mobile_dtor"}, {0x0045dda0, (void *)Mobile_TargetClass, "Mobile_TargetClass"},
  {0x0045ddb0, (void *)Mobile_ImpactDamage, "Mobile_ImpactDamage"}, {0x0045ddc0, (void *)Mobile_SetCommand, "Mobile_SetCommand"},
  {0x0045ddd0, (void *)Mobile_GetVelocity, "Mobile_GetVelocity"},
  {0x004247d0, (void *)ExplosionType_dtor, "ExplosionType_dtor"}, {0x004247e0, (void *)ExplosionType_DeletingDtor, "ExplosionType_DeletingDtor"},
  {0x00424800, (void *)ExplosionType_InitInstance, "ExplosionType_InitInstance"}, {0x00424810, (void *)ExplosionType_Clear, "ExplosionType_Clear"},
  {0x00424820, (void *)ExplosionType_Load, "ExplosionType_Load"}, {0x00424860, (void *)ExplosionType_ClassId, "ExplosionType_ClassId"},
  {0x00424870, (void *)ExplosionType_Create, "ExplosionType_Create"}, {0x004248e0, (void *)Explosion_DeletingDtor, "Explosion_DeletingDtor"},
  {0x00424900, (void *)ExplosionType_OnHit, "ExplosionType_OnHit"}, {0x00424910, (void *)Explosion_Clear, "Explosion_Clear"},
  {0x00424920, (void *)Explosion_Init, "Explosion_Init"}, {0x00424980, (void *)Explosion_Update, "Explosion_Update"},
  {0x00424a30, (void *)Explosion_TargetClass, "Explosion_TargetClass"}, {0x00424a40, (void *)Explosion_dtor, "Explosion_dtor"},
  {0x00424a50, (void *)Explosion_ImpactDamage, "Explosion_ImpactDamage"},
  {0x00424e50, (void *)Triple_ctor, "Triple_ctor"}, {0x00424e70, (void *)DummyType_Load, "DummyType_Load"},
  {0x00424e90, (void *)DummyType_Create, "DummyType_Create"}, {0x00424f20, (void *)Dummy_DeletingDtor, "Dummy_DeletingDtor"},
  {0x00424f40, (void *)DummyType_ClassId, "DummyType_ClassId"}, {0x00424f50, (void *)DummyType_dtor, "DummyType_dtor"},
  {0x00424f60, (void *)DummyType_DeletingDtor, "DummyType_DeletingDtor"}, {0x00424f80, (void *)Dummy_Update, "Dummy_Update"},
  {0x00425020, (void *)Dummy_TargetClass, "Dummy_TargetClass"}, {0x00425030, (void *)Dummy_dtor, "Dummy_dtor"},
  {0x0042edf0, (void *)EjectedPilotType_LoadData, "EjectedPilotType_LoadData"}, {0x0042ee80, (void *)EjectedPilotType_Create, "EjectedPilotType_Create"},
  {0x0042eef0, (void *)EjectedPilot_DeletingDtor, "EjectedPilot_DeletingDtor"}, {0x0042ef10, (void *)EjectedPilotType_ClassId, "EjectedPilotType_ClassId"},
  {0x0042ef20, (void *)EjectedPilotType_dtor, "EjectedPilotType_dtor"}, {0x0042ef30, (void *)EjectedPilotType_DeletingDtor, "EjectedPilotType_DeletingDtor"},
  {0x0042ef50, (void *)EjectedPilot_Clear, "EjectedPilot_Clear"}, {0x0042ef80, (void *)EjectedPilot_Init, "EjectedPilot_Init"},
  {0x0042f010, (void *)EjectedPilot_TargetClass, "EjectedPilot_TargetClass"}, {0x0042f020, (void *)EjectedPilot_Update, "EjectedPilot_Update"},
  {0x0042f1a0, (void *)EjectedPilot_ImpactDamage, "EjectedPilot_ImpactDamage"}, {0x0042f1b0, (void *)EjectedPilot_dtor, "EjectedPilot_dtor"},
  {0x00442d30, (void *)DebrisType_Clear, "DebrisType_Clear"}, {0x00442d40, (void *)DebrisType_Load, "DebrisType_Load"},
  {0x00442d90, (void *)DebrisType_Create, "DebrisType_Create"}, {0x00442e60, (void *)Debris_DeletingDtor, "Debris_DeletingDtor"},
  {0x00442e80, (void *)DebrisType_ClassId, "DebrisType_ClassId"}, {0x00442e90, (void *)DebrisType_dtor, "DebrisType_dtor"},
  {0x00442ea0, (void *)DebrisType_DeletingDtor, "DebrisType_DeletingDtor"}, {0x00442ec0, (void *)Debris_Update, "Debris_Update"},
  {0x00443050, (void *)Debris_TargetClass, "Debris_TargetClass"}, {0x00443060, (void *)Debris_dtor, "Debris_dtor"},
  {0x00443a80, (void *)DistantType_Load, "DistantType_Load"}, {0x00443aa0, (void *)DistantType_Create, "DistantType_Create"},
  {0x00443b30, (void *)Distant_DeletingDtor, "Distant_DeletingDtor"}, {0x00443b50, (void *)DistantType_ClassId, "DistantType_ClassId"},
  {0x00443b60, (void *)DistantType_dtor, "DistantType_dtor"}, {0x00443b70, (void *)DistantType_DeletingDtor, "DistantType_DeletingDtor"},
  {0x00443b90, (void *)Distant_Update, "Distant_Update"}, {0x00443bb0, (void *)Distant_TargetClass, "Distant_TargetClass"},
  {0x00443bc0, (void *)Distant_dtor, "Distant_dtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test */
typedef struct {
  u8 pad[0x10], obj[0x100], type[0x100], iff[0xa8], app[0x20], heap[0x100];
  void *P32 appvt[8], *P32 typevt[8];
} OSide;
static OSide g_os[2];
static int g_osd;
static u32 g_olog[2][128], g_oln[2], g_ostream[32], g_opos[2], g_ostk;
static void olog(u32 v) { if (g_oln[g_osd] < 128) g_olog[g_osd][g_oln[g_osd]] = v; g_oln[g_osd]++; }
static u32 ooff(const void *p) {
  const u8 *b = (const u8 *)&g_os[g_osd];
  if ((u32)p < g_ostk && (u32)p > g_ostk - 0x20000) return 0x57ac0000u;
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(OSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 onext(void) { return g_ostream[g_opos[g_osd]++ & 31]; }
static u8 *__cdecl or_new(u32 n) { olog(0x400); olog(n); return n == 0x8c && onext() % 5 == 0 ? 0 : g_os[g_osd].heap; }
static void __cdecl or_delete(void *p) { olog(0x401); olog(ooff(p)); }
static void __fastcall or_c1(u8 *p) { olog(0x402); olog(ooff(p)); }
static void __fastcall or_c2(u8 *p) { olog(0x403); olog(ooff(p)); }
static void __fastcall or_c3(u8 *p) { olog(0x404); olog(ooff(p)); I32(p, 0x18) = 7; }
static void __thiscall or_inittype(u8 *o, u8 *t) { olog(0x405); olog(ooff(o)); olog(ooff(t)); }
static void __fastcall or_odtor(u8 *p) { olog(0x406); olog(ooff(p)); }
static u8 __fastcall or_update(u8 *p) { olog(0x407); olog(ooff(p)); return (u8)onext(); }
static void __thiscall or_refset(u8 *r, u8 *o) { olog(0x408); olog(ooff(r)); olog(ooff(o)); }
static void __fastcall or_refclr(u8 *r) { olog(0x409); olog(ooff(r)); }
static void __thiscall or_release(u8 *reg, u8 *t) { olog(0x40a); olog((u32)reg); olog(ooff(t)); }
static void __thiscall or_initinst(u8 *t, u8 *o) { olog(0x40b); olog(ooff(t)); olog(ooff(o)); }
static void __fastcall or_tdtor(u8 *t) { olog(0x40c); olog(ooff(t)); }
static u32 __thiscall or_loadbase(u8 *t, u8 *f) { olog(0x40d); olog(ooff(t)); olog(ooff(f)); return onext(); }
static void __thiscall or_rot(u8 *m, const s32 *a, const s32 *b, const s32 *c) { olog(0x40e); olog(ooff(m)); olog((u32)*a); olog((u32)*b); olog((u32)*c); }
static s32 __cdecl or_randint(s32 n) { olog(0x40f); olog((u32)n); return (s32)(onext() % 0x100); }
static s32 __cdecl or_rand(void) { olog(0x410); return (s32)(onext() & 0x7fff); }
static s32 __thiscall or_chunk(u8 *f, u32 tag, s32 n) {
  olog(0x411); olog(ooff(f)); olog(tag);
  if (onext() % 3 == 0) return 0;
  I32(f, 0x90) = onext() % 3 ? 0x18 : (s32)(onext() % 0x30);
  return 1;
}
static u32 __thiscall or_read(u8 *f, void *d, u32 n) { olog(0x412); olog(ooff(f)); olog(ooff(d)); olog(n); for (u32 i = 0; i < n && i < 0x40; i++) ((u8 *)d)[i] = (u8)onext(); return n; }
static s32 __fastcall or_long(u8 *f) { olog(0x413); olog(ooff(f)); return (s32)onext(); }
static u16 __fastcall or_short(u8 *f) { olog(0x414); olog(ooff(f)); return (u16)onext(); }
static int __cdecl or_sprintf(char *d, const char *f, const u8 *a) { olog(0x415); olog((u32)d); olog((u32)f); olog(ooff(a)); return 0; }
static void __cdecl or_fatal(const char *f) { olog(0x416); olog((u32)f); }
static void __thiscall or_appdel(u8 *a, s32 f) { olog(0x420); olog(ooff(a)); olog((u32)f); }
static u8 __fastcall or_appupd(u8 *a) { olog(0x421); olog(ooff(a)); return (u8)onext(); }
static void __fastcall or_appprep(u8 *a) { olog(0x422); olog(ooff(a)); }
static void __thiscall or_kill(u8 *t, u8 *o, s32 n) { olog(0x423); olog(ooff(t)); olog(ooff(o)); olog((u32)n); }
static s32 orr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void o_build(OSide *S) {
  rng_fill(S, sizeof(OSide));
  for (int i = 0; i < 8; i++) { S->appvt[i] = 0; S->typevt[i] = 0; }
  S->appvt[0] = (void *)or_appdel; S->appvt[4] = (void *)or_appupd; S->appvt[5] = (void *)or_appprep;
  S->typevt[3] = (void *)or_kill;
  PTR(S->app, 0) = (u8 *)S->appvt;
  PTR(S->type, 0) = (u8 *)S->typevt;
  PTR(S->obj, 0x20) = orr(0, 4) ? S->app : 0;
  PTR(S->obj, 0x24) = S->type;
  U8(S->app, 0xc) = (u8)orr(0, 1);
  for (int k = 0x58; k <= 0x6c; k += 4) I32(S->obj, k) = orr(-0x20000, 0x20000);
  I32(S->obj, 0x60) = orr(0, 3) ? orr(-0x10000, 0x10000) : (orr(0, 2) ? (orr(0, 1) ? -0xfa00 : -0xf9ff) : 0);
  I32(S->obj, 0x7c) = orr(0, 3) ? orr(-0x100, 0x1000) : 0;
  I32(S->obj, 0x80) = orr(-0x1000, 0x1000);
  I32(S->obj, 0x84) = orr(-0x100, 0x400);
  I32(S->obj, 0x88) = orr(0, 3) ? orr(0, 0x100) : 0;
  U8(S->obj, 0x80) = (u8)orr(0, 1); U8(S->obj, 0x81) = (u8)orr(0, 1);
  I32(S->type, 0x38) = orr(0, 2) ? orr(1, 0x40) : orr(-2, 0);
}
static int t_objtypes(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)or_new}, {0x490810, (void *)or_delete}, {0x486f10, (void *)or_c1}, {0x46e0c0, (void *)or_c2},
    {0x48c880, (void *)or_c3}, {0x48c8e0, (void *)or_inittype}, {0x48c960, (void *)or_odtor}, {0x48c920, (void *)or_update},
    {0x48cb40, (void *)or_refset}, {0x48cb20, (void *)or_refclr}, {0x456220, (void *)or_release}, {0x46c970, (void *)or_initinst},
    {0x46c910, (void *)or_tdtor}, {0x46c9e0, (void *)or_loadbase}, {0x46e750, (void *)or_rot}, {0x46fc30, (void *)or_randint},
    {0x491050, (void *)or_rand}, {0x483830, (void *)or_chunk}, {0x483c50, (void *)or_read}, {0x483e70, (void *)or_long},
    {0x483e50, (void *)or_short}, {0x490820, (void *)or_sprintf}, {0x4702b0, (void *)or_fatal}};
  enum { NR = sizeof R / sizeof R[0], NH = sizeof objtypes_hooks / sizeof objtypes_hooks[0] - 1 };
  static u8 sv[NR][5];
  static const u32 ga[3] = {0x004ab280, 0x004a2708, 0x004a2c90};
  u32 gsave[3], gres[2][3];
  for (int i = 0; i < 3; i++) gsave[i] = GLOBAL(ga[i], u32);
  u8 here; g_ostk = (u32)&here + 0x1000;
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 20000; it++) {
    int h = it % NH;
    const Hook *hk = &objtypes_hooks[h];
    o_build(&g_os[0]);
    for (int i = 0; i < 32; i++) g_ostream[i] = rng_next();
    u32 gv[3] = {(u32)orr(1, 0x80), (u32)(orr(0, 1) ? 0x1000 : 0), rng_next()};
    u32 a = rng_next(), r[2];
    const u8 *A = (const u8 *)&g_os[0]; u8 *Bp = (u8 *)&g_os[1];
    for (u32 i = 0; i + 4 <= sizeof(OSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v - (u32)A < sizeof(OSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      OSide *S = &g_os[s];
      g_osd = s; g_oln[s] = 0; g_opos[s] = 0;
      for (int i = 0; i < 3; i++) GLOBAL(ga[i], u32) = gv[i];
      void *fn = s ? hk->fn : (void *)hk->addr;
      u8 *o = S->obj, *t = S->type;
      u32 x = hk->addr;
      if (x == 0x00443b90 && !PTR(o, 0x20)) PTR(o, 0x20) = S->app;                       /* stale stack byte otherwise */
      if (x == 0x00442ec0 && !PTR(o, 0x20)) PTR(o, 0x20) = S->app;                       /* the original takes it for granted */
      switch (x) {
        /* (type or object): no argument */
        case 0x0045dd10: case 0x0045dd60: case 0x004247d0: case 0x00424810: case 0x00424910: case 0x00424a40: case 0x00424f50:
        case 0x00425030: case 0x0042ef20: case 0x0042ef50: case 0x0042f1b0: case 0x00442d30: case 0x00442e90: case 0x00443060:
        case 0x00443b60: case 0x00443bc0:
          ((void(__fastcall *)(u8 *))fn)(x == 0x004247d0 || x == 0x00424810 || x == 0x00424f50 || x == 0x0042ef20 || x == 0x00442d30 ||
                                         x == 0x00442e90 || x == 0x00443b60 ? t : o);
          r[s] = 0; break;
        case 0x0045dda0: case 0x00424a30: case 0x00425020: case 0x0042f010: case 0x00443050: case 0x00443bb0:
          r[s] = ((u32(__fastcall *)(u8 *))fn)(o); break;
        case 0x00424860: case 0x00424f40: case 0x0042ef10: case 0x00442e80: case 0x00443b50:
          r[s] = ((u32(__cdecl *)(void))fn)(); break;
        case 0x00424980: case 0x00424f80: case 0x0042f020: case 0x00442ec0: case 0x00443b90:
          r[s] = ((u8(__fastcall *)(u8 *))fn)(o); break;
        case 0x0045ddb0: case 0x00424a50: case 0x0042f1a0: r[s] = ((u32(__thiscall *)(u8 *, u8 *))fn)(o, t); break;
        case 0x0045ddc0: r[s] = ((u32(__thiscall *)(u8 *, s32, s32, s32, s32))fn)(o, 1, 2, 3, 4); break;
        case 0x00424900: r[s] = ((u8(__thiscall *)(u8 *, s32, s32, s32))fn)(t, 1, 2, 3); break;
        case 0x0045ddd0: r[s] = ooff(((s32 *(__thiscall *)(u8 *, s32 *))fn)(o, (s32 *)(S->heap + 0x40))); break;
        case 0x00424e50: r[s] = ooff(((u8 *(__fastcall *)(u8 *))fn)(S->heap + 0x20)); break;
        case 0x0045dd40: case 0x00424800: case 0x00424920: case 0x0042ef80:
          ((void(__thiscall *)(u8 *, u8 *))fn)(x == 0x00424800 ? t : o, x == 0x00424800 ? o : t); r[s] = 0; break;
        case 0x00424820: case 0x00424e70: case 0x0042edf0: case 0x00442d40: case 0x00443a80:
          r[s] = ((u32(__thiscall *)(u8 *, u8 *))fn)(t, S->iff); break;
        case 0x00424870: case 0x00424e90: case 0x0042ee80: case 0x00442d90: case 0x00443aa0:
          r[s] = ooff(((u8 *(__thiscall *)(u8 *))fn)(t)); break;
        default:   /* the deleting destructors */
          r[s] = ooff(((u8 *(__thiscall *)(u8 *, u8))fn)((x == 0x004247e0 || x == 0x00424f60 || x == 0x0042ef30 || x == 0x00442ea0 || x == 0x00443b70) ? t : o, (u8)a));
          break;
      }
      for (int i = 0; i < 3; i++) gres[s][i] = GLOBAL(ga[i], u32);
    }
    int ld = g_oln[0] != g_oln[1];
    for (u32 i = 0; !ld && i < g_oln[0] && i < 128; i++) ld = g_olog[0][i] != g_olog[1][i];
    int gd = 0;
    for (int i = 0; i < 3; i++) if (gres[0][i] != gres[1][i]) gd = i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(OSide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(OSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(Bp + j);
        if (p - (u32)A < sizeof(OSide) && p - (u32)A == q - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10) log_fmt("  %s step %d: log %d (%u/%u) globals %d mem %x ret %x/%x\n", hk->name, it, ld, g_oln[0], g_oln[1], gd, md ? md - 1 : 0, r[0], r[1]);
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (int i = 0; i < 3; i++) GLOBAL(ga[i], u32) = gsave[i];
  return bad;
}
const Test objtypes_tests[] = {{"object types", t_objtypes}, {0}};
#else
const Test objtypes_tests[] = {{0}};
#endif
