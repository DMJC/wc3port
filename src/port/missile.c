/* Missiles: the gun lead point, the missile type (DATA, DYNM, AFTB
   afterburner flame, CLOK cloak), the missile object (seeker, lock,
   decoys, cloak cycle, flame) and its dynamics (accelerate, turn toward
   the target in the shared matrix 0x4b0998). Ported from the assembly.

   MissileType DATA (0x23 at +0x38): +0x48 seeker, +0x49 reacquires,
   +0x4a rear aspect only, +0x4b damage, +0x4f seeker cone (deg), +0x53
   lock time, +0x57 life time; +0x5c dynamics factory (DYNM: 0x10, +4 turn
   rate, +8 speed, +0xc acceleration), +0x60 has a flame (AFTB: +0x64
   frames, +0x68 offset, +0x74 flame type name), +0x80..+0x94 cloak (CLOK:
   first frame, last frame, cloaked frame, ?, frame time, period).
   Missile (0xe4): Mobile; +0x7c life, +0x80 launcher's weapons, +0x84
   dynamics, +0x88 skip the first think, +0x8c target ref, +0x90 lock
   timer, +0x94 locked, +0x95 tracking, +0x96 launched, +0x97 hit, +0x98
   decoyed, +0x9c seeker cone cosine, +0xa0 lock range, +0xa4 weapon id,
   +0xa8 has flame, +0xac flame time, +0xb0 flame frame, +0xb4 flame
   object, +0xb8 flame offset, +0xc4 cloaks, +0xc5 cloaked, +0xc6 changing,
   +0xc8 cloak frame, +0xcc frame timer, +0xd0 period timer, +0xd4
   commanded, +0xd8 commanded point. Ship +0x82: a missile is locked on.
   MissileDynamics (0x1c): +4 data, +8 missile, +0xc velocity, +0x18 at
   full speed, +0x19 started (from the launcher's velocity). */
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
#define FD ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_ExitForm ORIG(0x00483950, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define Cache_Preload ORIG(0x00456100, void(__thiscall *)(u8 *, const char *))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define ObjectList_Count ORIG(0x004868a0, s32(__fastcall *)(u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define Ship_GetInput ORIG(0x0046c1d0, u8 *(__fastcall *)(u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define Matrix3_ApplyRoll ORIG(0x0046e360, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_ApplyPitch ORIG(0x0046e1b0, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, void(__fastcall *)(u8 *))
#define Matrix3_OrthonormalizeKeepRow0 ORIG(0x0046e780, void(__fastcall *)(u8 *))
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Angle_Cos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define Angle_AtanRatio ORIG(0x0046fb40, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define ObjectType_dtor ORIG(0x0046c910, void(__fastcall *)(u8 *))
#define ObjectType_InitInstance ORIG(0x0046c970, void(__thiscall *)(u8 *, u8 *))
#define ObjectType_LoadBase ORIG(0x0046c9e0, void(__thiscall *)(u8 *, u8 *))
#define Resource_ctor ORIG(0x00486f10, void(__fastcall *)(u8 *))
#define Object_ctor ORIG(0x0048c880, void(__fastcall *)(u8 *))
#define Mobile_ctor ORIG(0x0045dd10, void(__fastcall *)(u8 *))
#define Mobile_InitType ORIG(0x0045dd40, void(__thiscall *)(u8 *, u8 *))
#define Mobile_dtor ORIG(0x0045dd60, void(__fastcall *)(u8 *))
#define SpaceObject_Update ORIG(0x0048c920, u8(__fastcall *)(u8 *))
#define DynamicsFactory_dtor ORIG(0x00426a30, void(__fastcall *)(u8 *))
#define DynamicsFactory_InitFields ORIG(0x00426a70, void(__fastcall *)(u8 *))
#define Dynamics_InitFields ORIG(0x00426b00, void(__fastcall *)(u8 *))
#define Dynamics_Init ORIG(0x00426b10, void(__thiscall *)(u8 *, u8 *))
#define Dynamics_dtor ORIG(0x00426b80, void(__fastcall *)(u8 *))
#define MissileType_InitInstance_ ORIG(0x00439dc0, void(__thiscall *)(u8 *, u8 *))
#define MissileType_Clear_ ORIG(0x00439e70, void(__fastcall *)(u8 *))
#define MissileType_dtor_ ORIG(0x0043a1f0, void(__fastcall *)(u8 *))
#define Missile_Clear_ ORIG(0x0043a260, void(__fastcall *)(u8 *))
#define Missile_Init_ ORIG(0x0043a320, void(__thiscall *)(u8 *, u8 *))
#define Missile_dtor_ ORIG(0x0043ace0, void(__fastcall *)(u8 *))
#define Missile_Seek_ ORIG(0x0043ad50, void(__fastcall *)(u8 *))
#define Missile_Reacquire_ ORIG(0x0043b050, u8 *(__fastcall *)(u8 *))
#define Missile_InSeekerCone_ ORIG(0x0043b160, u8(__thiscall *)(u8 *, u8 *))
#define MDynData_Clear_ ORIG(0x0043a7c0, void(__fastcall *)(u8 *))
#define MDynData_Load_ ORIG(0x0043a7e0, void(__thiscall *)(u8 *, u8 *))
#define MDynFactory_Adopt ORIG(0x0043a830, void(__thiscall *)(u8 *, u8 *))
#define MDyn_Clear_ ORIG(0x0043a8c0, void(__fastcall *)(u8 *))
#define MDyn_Init_ ORIG(0x0043a8e0, void(__thiscall *)(u8 *, u8 *))
#define MDyn_Reset_ ORIG(0x0043a910, void(__fastcall *)(u8 *))
#define MDyn_Accelerate_ ORIG(0x0043a920, void(__fastcall *)(u8 *))
#define MDyn_TurnToTarget_ ORIG(0x0043a9e0, void(__fastcall *)(u8 *))
#define MDyn_SetFullSpeed_ ORIG(0x0043ab80, void(__fastcall *)(u8 *))
#define Vec3_ctor ORIG(0x00406030, s32 *(__fastcall *)(s32 *))

#define g_ObjectList ((u8 *)0x004b2540)
#define g_TypeRegistry ((u8 *)0x004ab360)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_MissileMatrix ((u8 *)0x004b0998)
#define g_MissilePos ((s32 *)0x004b0988)
#define g_MissileTargetPos ((s32 *)0x004b0978)
#define g_MissileLauncher GLOBAL(0x004b09bc, u8 *P32)
#define g_MissileTarget GLOBAL(0x004b09c0, u8 *P32)
#define g_RearAspectCos GLOBAL(0x004b0994, s32)
#define VT_DYNF 0x0049c050
#define VT_MDYNF 0x0049c938
#define VT_RESOBJ 0x0049b460
#define VT_MOBILE 0x0049b430
#define VT_MISSILE 0x0049c948
#define VT_MISSILETYPE 0x0049c978
#define VT_DYN 0x0049c060
#define VT_MDYN 0x0049c990

static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
typedef void(__thiscall *DelFn)(u8 *, u32);
#define DELETE_OBJ(o) ((DelFn)VT(o)[0])(o, 1)
typedef s32(__fastcall *ObjFn)(u8 *);
#define OBJ_TARGETABLE(o) ((ObjFn)VT(o)[3])(o)
#define OBJ_CLASS(o) ((ObjFn)VT(o)[7])(o)

/* 00439a60: where to aim a gun at tgt: step the target along its
   velocity until a shot (gun speed plus the shooter's) reaches it, then
   bisect iters times; the target's position if its range runs out */
s32 *__cdecl Gun_LeadPoint(s32 *out, u8 *tgt, u8 *sh, s32 iters) {
  u8 *wp = PTR(sh, 0x9c);
  s32 d[3] = {I32(tgt, 0x28) - I32(sh, 0x28), I32(tgt, 0x2c) - I32(sh, 0x2c), I32(tgt, 0x30) - I32(sh, 0x30)};
  s32 dc[3], p[3], prev[3] = {0, 0, 0}, res[3], len;   /* (prev[1..2] are stale in the original if the first step stops) */
  cp3(dc, d);
  u8 *gt = PTR(PTR(wp, 0x14) + SHL(I32(wp, 0x58), 6), 0x1c);
  s32 spd = SHL(I32(gt, 0x4b), 8);
  s32 step = *Vec3_Length((s32 *)(sh + 0x58), &len) + spd;
  s32 range = I32(gt, 0x4f) >> 8;
  s32 dist = *Vec3_Length(dc, &len);
  cp3(p, (s32 *)(tgt + 0x28));
  s32 t = 0;
  int ranout = 0;
  while (dist > t) {
    t += step;
    cp3(prev, p);
    p[0] += I32(tgt, 0x58); p[1] += I32(tgt, 0x5c); p[2] += I32(tgt, 0x60);
    d[0] = p[0] - I32(sh, 0x28); d[1] = p[1] - I32(sh, 0x2c); d[2] = p[2] - I32(sh, 0x30);
    cp3(dc, d);
    dist = *Vec3_Length(dc, &len);
    if (--range < 0) { ranout = 1; break; }
  }
  t -= step;
  if (ranout) {
    if (tgt) cp3(res, (s32 *)(tgt + 0x28));
    else cp3(res, (s32 *)(g_Player + 0x28));
  } else {
    for (s32 n = iters; n; n--) {
      s32 mid[3];
      step >>= 1;
      mid[0] = (prev[0] + p[0]) >> 1; mid[1] = (prev[1] + p[1]) >> 1; mid[2] = (prev[2] + p[2]) >> 1;
      t += step;
      Vec3_ctor(d);
      d[0] = mid[0] - I32(sh, 0x28); d[1] = mid[1] - I32(sh, 0x2c); d[2] = mid[2] - I32(sh, 0x30);
      cp3(dc, d);
      dist = *Vec3_Length(dc, &len);
      if (dist > t) cp3(prev, mid);
      else { cp3(p, mid); t -= step; }
    }
    res[0] = (prev[0] + p[0]) >> 1; res[1] = (prev[1] + p[1]) >> 1; res[2] = (prev[2] + p[2]) >> 1;
  }
  cp3(out, res);
  return out;
}

/* ---- the missile type */

/* 00439dc0 */
void __thiscall MissileType_InitInstance(u8 *t, u8 *m) {
  ObjectType_InitInstance(t, m);
  U8(m, 0xa8) = U8(t, 0x60);
  I32(m, 0xac) = 0; I32(m, 0xb0) = 0;
  cp3((s32 *)(m + 0xb8), (s32 *)(t + 0x68));
  if (!U8(t, 0x60)) PTR(m, 0xb4) = 0;
  else PTR(m, 0xb4) = Object_Spawn((const char *)t + 0x74);
  U8(m, 0xc4) = I32(t, 0x80) != 0;
  U8(m, 0xc5) = 0; U8(m, 0xc6) = 0;
  I32(m, 0xc8) = 0; I32(m, 0xcc) = 0;
  I32(m, 0xd0) = I32(t, 0x94);
}
/* 00439e70 */
void __fastcall MissileType_Clear(u8 *t) {
  U8(t, 0x38) = 0; U8(t, 0x48) = 0; U8(t, 0x49) = 0;
  I32(t, 0x4f) = 0; I32(t, 0x4b) = 0; I32(t, 0x53) = 0; I32(t, 0x57) = 0;
  U8(t, 0x60) = 0;
  for (int o = 0x64; o <= 0x70; o += 4) I32(t, o) = 0;
  for (int o = 0x80; o <= 0x94; o += 4) I32(t, o) = 0;
}
/* 00439ed0 */
void __thiscall MissileType_Load(u8 *t, u8 *iff) {
  char buf[12];
  MissileType_Clear_(t);
  ObjectType_LoadBase(t, iff);
  if (!IffFile_FindChunk(iff, 0x41544144, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2bb4, iff); FatalError(g_ErrorMsg); }
  else if (I32(iff, 0x90) == 0x23) File_Read(iff, t + 0x38, 0x23);
  else { crt_sprintf(g_ErrorMsg, (const char *)0x004a3b7c, iff); FatalError(g_ErrorMsg); }
  if (!IffFile_FindChunk(iff, 0x4d4e5944, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a3b50, iff); FatalError(g_ErrorMsg); }
  else {
    u8 *f = op_new(0x10);
    if (f) {
      *(u32 *)f = VT_DYNF;
      DynamicsFactory_InitFields(f);
      *(u32 *)f = VT_MDYNF;
      MDynData_Load_(f, iff);
      PTR(t, 0x5c) = f;
    } else PTR(t, 0x5c) = 0;
  }
  if (IffFile_FindForm(iff, 0x42544641, 0)) {
    if (!IffFile_FindChunk(iff, 0x41544144, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a3b14, iff); FatalError(g_ErrorMsg); }
    else {
      I32(t, 0x64) = File_ReadLong(iff);
      File_Read(iff, buf, 9);
      crt_strncpy((char *)t + 0x74, buf, 8);
      U8(t, 0x7c) = 0;
      I32(t, 0x68) = File_ReadLong(iff);
      I32(t, 0x6c) = File_ReadLong(iff);
      I32(t, 0x70) = File_ReadLong(iff);
    }
    IffFile_ExitForm(iff);
    U8(t, 0x60) = 1;
    Cache_Preload(g_TypeRegistry, (const char *)t + 0x74);
  }
  if (!IffFile_FindForm(iff, 0x4b4f4c43, 0)) {
    for (int o = 0x80; o <= 0x94; o += 4) I32(t, o) = 0;
    return;
  }
  if (IffFile_FindChunk(iff, 0x41544144, 0))
    for (int o = 0x80; o <= 0x94; o += 4) I32(t, o) = File_ReadLong(iff);
  IffFile_ExitForm(iff);
}
u8 *__thiscall MDynFactory_DeletingDtor(u8 *f, u8 flags) {                                        /* 0043a110 */
  DynamicsFactory_dtor(f);
  if (flags & 1) op_delete(f);
  return f;
}
/* 0043a130 */
u8 *__thiscall MissileType_Create(u8 *t) {
  u8 *m = op_new(0xe4);
  if (m) {
    Resource_ctor(m);
    Matrix3_ctor(m + 0x34);
    *(u32 *)m = VT_RESOBJ;
    Object_ctor(m);
    PTR(m, 0x74) = 0;
    *(u32 *)m = VT_MOBILE;
    Mobile_ctor(m);
    PTR(m, 0x8c) = 0;
    *(u32 *)m = VT_MISSILE;
    Missile_Init_(m, t);
  }
  MissileType_InitInstance_(t, m);
  u8 *f = PTR(t, 0x5c);
  u8 *dyn = ((u8 * (__thiscall *)(u8 *, u8 *)) VT(f)[1])(f, m);
  PTR(m, 0x84) = dyn;
  MDyn_Reset_(dyn);
  return m;
}
u8 *__thiscall Missile_DeletingDtor(u8 *m, u8 flags) {                                            /* 0043a1c0 */
  Missile_dtor_(m);
  if (flags & 1) op_delete(m);
  return m;
}
u32 __cdecl MissileType_ClassId(void) { return 0x32; }                                             /* 0043a1e0 */
void __fastcall MissileType_dtor(u8 *t) {                                                          /* 0043a1f0 */
  *(u32 *)t = VT_MISSILETYPE;
  u8 *f = PTR(t, 0x5c);
  if (f) DELETE_OBJ(f);
  PTR(t, 0x5c) = 0;
  ObjectType_dtor(t);
}
u8 *__thiscall MissileType_DeletingDtor(u8 *t, u8 flags) {                                        /* 0043a220 */
  MissileType_dtor_(t);
  if (flags & 1) op_delete(t);
  return t;
}
u8 __thiscall MissileType_OnHit(u8 *t, u8 *self, u8 *other, u32 unused) {                        /* 0043a240 */
  (void)t; (void)self; (void)unused;
  return U8(other, 0x1c) != 0xde;
}

/* ---- the missile */

/* 0043a260 */
void __fastcall Missile_Clear(u8 *m) {
  I32(m, 0x80) = 0; I32(m, 0x84) = 0;
  U8(m, 0x88) = 1;
  ObjRef_Set(m + 0x8c, 0);
  I32(m, 0x7c) = 0; I32(m, 0x90) = 0; I32(m, 0x9c) = 0; I32(m, 0xa0) = 0;
  for (int o = 0x94; o <= 0x98; o++) U8(m, o) = 0;
  U8(m, 0xa8) = 0; I32(m, 0xb4) = 0;
  U8(m, 0xc4) = 0; U8(m, 0xc5) = 0; U8(m, 0xc6) = 0;
  I32(m, 0xc8) = 0; I32(m, 0xcc) = 0; I32(m, 0xd0) = 0;
  U8(m, 0xd4) = 0;
  I32(m, 0xd8) = 0; I32(m, 0xdc) = 0; I32(m, 0xe0) = 0;
}
static int eq8(const u8 *a, const char *b) { return I32(a, 0) == I32(b, 0) && I32(a, 4) == I32(b, 4); }
/* 0043a320: CAPMISS and SKIPMISS are not marked as targetable */
void __thiscall Missile_Init(u8 *m, u8 *t) {
  char cap[12], skip[12];
  Mobile_InitType(m, t);
  Missile_Clear_(m);
  u8 *ty = PTR(m, 0x24);
  I32(m, 0x90) = I32(ty, 0x53);
  I32(m, 0x7c) = I32(t, 0x57);
  if (!U8(ty, 0x48)) U8(m, 0x94) = 1;
  s32 a = SHL(I32(ty, 0x4f), 8), c;
  I32(m, 0x9c) = *Angle_Cos(&c, &a);
  crt_strncpy(cap, (const char *)0x004a0988, 8); cap[8] = 0;
  crt_strncpy(skip, (const char *)0x004a0990, 8); skip[8] = 0;
  ty = PTR(m, 0x24);
  if (!eq8(ty + 0x2d, cap) && !eq8(ty + 0x2d, skip)) U8(m, 0x1c) |= 0x20;
  I32(m, 0xa0) = FM(I32(m, 0x7c), I32(PTR(t, 0x5c), 8));
  U8(m, 0x1c) |= 0x10 | 4 | 8 | 0x40;
}
u32 __cdecl Missile_TargetClass(void) { return 0x32; }                                             /* 0043a420 */

/* 0043a430: life, seeker, dynamics, the cloak cycle and the flame */
u8 __fastcall Missile_Think(u8 *m) {
  if (U8(m, 0x88)) { U8(m, 0x88) = 0; return 1; }
  I32(m, 0x7c) -= g_FrameTime;
  if (I32(m, 0x7c) <= 0) {
    u8 *ty = PTR(m, 0x24);
    ((void(__thiscall *)(u8 *, u8 *, u32))VT(ty)[3])(ty, m, 0);
    return 0;
  }
  u8 keep = SpaceObject_Update(m);
  if (!U8(m, 0xd4)) Missile_Seek_(m);
  u8 *dyn = PTR(m, 0x84);
  ((void(__fastcall *)(u8 *))VT(dyn)[1])(dyn);
  if (U8(m, 0xc4)) {
    u8 *ty;
    if (!U8(m, 0xc6)) I32(m, 0xd0) -= g_FrameTime;
    if (I32(m, 0xd0) < 0) {
      U8(m, 0xc6) = 1;
      if (!U8(m, 0xc5)) I32(m, 0xc8) = 1;
      I32(m, 0xcc) = 0;
      I32(m, 0xd0) = I32(PTR(m, 0x24), 0x94);
    }
    if (U8(m, 0xc5) && U8(m, 0xc6)) {   /* uncloaking: frames count toward 0 */
      I32(m, 0xcc) -= g_FrameTime;
      if (I32(m, 0xcc) <= 0) {
        ty = PTR(m, 0x24);
        I32(m, 0xcc) = I32(ty, 0x90);
        s32 f = I32(m, 0xc8);
        if (f < 0) { if (I32(ty, 0x84) <= f) I32(m, 0xc8) = I32(ty, 0x80); else I32(m, 0xc8) = f + 1; }
        else if (f == 0) {
          U8(m, 0xc5) = 0; U8(m, 0xc6) = 0;
          if (PTR(m, 0x20)) I32(PTR(m, 0x20), 0x10) = 0;
        } else I32(m, 0xc8) = f - 1;
      }
    }
    if (!U8(m, 0xc5) && U8(m, 0xc6)) {  /* cloaking */
      I32(m, 0xcc) -= g_FrameTime;
      if (I32(m, 0xcc) <= 0) {
        ty = PTR(m, 0x24);
        I32(m, 0xcc) = I32(ty, 0x90);
        s32 f = I32(m, 0xc8);
        if (I32(ty, 0x80) <= f) I32(m, 0xc8) = I32(ty, 0x84);
        else if (f < 0 && I32(ty, 0x88) <= f) { U8(m, 0xc5) = 1; U8(m, 0xc6) = 0; }
        else I32(m, 0xc8) = f + 1;
      }
    }
    if (PTR(m, 0x20) && U8(m, 0xc6)) I32(PTR(m, 0x20), 0x10) = I32(m, 0xc8);
  }
  if (U8(m, 0xa8)) {
    u8 *fl = PTR(m, 0xb4);
    cp3((s32 *)(fl + 0x28), (s32 *)(m + 0x28));
    s32 v[3];
    cp3(v, (s32 *)(m + 0xb8));
    Vec3_MulMatrixT(v, m + 0x34);
    fl = PTR(m, 0xb4);
    I32(fl, 0x28) += v[0]; I32(fl, 0x2c) += v[1]; I32(fl, 0x30) += v[2];
    Matrix3_Copy(PTR(m, 0xb4) + 0x34, m + 0x34);
    fl = PTR(m, 0xb4);
    ((u8(__fastcall *)(u8 *))VT(fl)[2])(fl);
    s32 full = SHL(I32(PTR(m, 0x24), 0x64), 8), step = full >> 3;
    if (full == I32(m, 0xac)) I32(m, 0xb0) = 7;
    else {
      I32(m, 0xac) += g_FrameTime;
      I32(m, 0xb0) = FD(I32(m, 0xac), step) >> 8;
      if (I32(m, 0xac) > full) { I32(m, 0xb0) = 6; I32(m, 0xac) = full; }
    }
  }
  return keep;
}
/* 0043a740 */
s32 __thiscall Missile_ImpactDamage(u8 *m, u8 *other) {
  if (other) U8(m, 0x97) = 1;
  return I32(PTR(m, 0x24), 0x4b);
}
/* 0043a760 Missile_Draw is frame.c's */

/* ---- the missile dynamics */
void __fastcall MDynData_Clear(u8 *d) { I32(d, 0xc) = 0; I32(d, 8) = 0; I32(d, 4) = 0; }           /* 0043a7c0 */
void __thiscall MDynData_Load(u8 *d, u8 *iff) {                                                   /* 0043a7e0 */
  MDynData_Clear_(d);
  if (I32(iff, 0x90) == 0xc) { File_Read(iff, d + 4, 0xc); return; }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a3bb0, iff);
  FatalError(g_ErrorMsg);
}
u8 *__thiscall MDynFactory_Create(u8 *f, u8 *m) {                                                 /* 0043a840 */
  u8 *d = op_new(0x1c);
  if (d) {
    *(u32 *)d = VT_DYN;
    Dynamics_InitFields(d);
    *(u32 *)d = VT_MDYN;
    MDyn_Init_(d, f);
  }
  PTR(d, 8) = m;
  MDynFactory_Adopt(f, d);
  return d;
}
u8 *__thiscall MDyn_DeletingDtor(u8 *d, u8 flags) {                                               /* 0043a890 */
  Dynamics_dtor(d);
  if (flags & 1) op_delete(d);
  return d;
}
u32 __cdecl MDynFactory_Kind(void) { return 0x32; }                                                /* 0043a8b0 */
void __fastcall MDyn_Clear(u8 *d) {                                                                /* 0043a8c0 */
  I32(d, 0x14) = 0; I32(d, 0x10) = 0; I32(d, 0xc) = 0;
  g_MissileLauncher = 0; g_MissileTarget = 0;
  I32(d, 8) = 0;
}
void __thiscall MDyn_Init(u8 *d, u8 *f) { MDyn_Clear_(d); Dynamics_Init(d, f); }                  /* 0043a8e0 */
u32 __cdecl MDyn_Kind(void) { return 0x32; }                                                       /* 0043a900 */
void __fastcall MDyn_Reset(u8 *d) { U8(d, 0x18) = 0; U8(d, 0x19) = 0; }                            /* 0043a910 */

/* 0043a920: from the launcher's velocity, speed up along the nose */
void __fastcall MDyn_Accelerate(u8 *d) {
  s32 *v = (s32 *)(d + 0xc);
  if (!U8(d, 0x19)) {
    if (g_MissileLauncher) cp3(v, (s32 *)(g_MissileLauncher + 0x58));
    U8(d, 0x19) = 1;
  }
  if (I32(PTR(d, 4), 8) > Vec3_ApproxLength(v[0], v[1], v[2])) {
    Vec3_MulMatrix(v, g_MissileMatrix);
    v[0] = 0;
    I32(d, 0x10) += FM(g_FrameTime, I32(PTR(d, 4), 0xc));
    v[2] = 0;
    Vec3_MulMatrixT(v, g_MissileMatrix);
    return;
  }
  MDyn_SetFullSpeed_(d);
  U8(d, 0x18) = 1;
}
/* 0043a9e0: roll toward the target, then pitch at most the turn rate */
void __fastcall MDyn_TurnToTarget(u8 *d) {
  s32 dv[3] = {g_MissileTargetPos[0] - g_MissilePos[0], g_MissileTargetPos[1] - g_MissilePos[1], g_MissileTargetPos[2] - g_MissilePos[2]};
  s32 dc[3], loc[3], out, r, *ang;
  cp3(dc, dv);
  cp3(loc, dv);
  Vec3_MulMatrix(loc, g_MissileMatrix);
  r = *Angle_AtanRatio(&out, &loc[0], &loc[2]);
  s32 alt;
  if (loc[2] > 0) ang = &r;
  else if (loc[0] > 0) { alt = r + 0xb400; ang = &alt; }
  else { alt = r - 0xb400; ang = &alt; }
  Matrix3_ApplyRoll(g_MissileMatrix, ang);
  Matrix3_Orthonormalize(g_MissileMatrix);
  Vec3_MulMatrix(dc, g_MissileMatrix);
  s32 p = *Angle_AtanRatio(&out, &dc[2], &dc[1]);
  s32 mx = FM(I32(PTR(d, 4), 4), g_FrameTime);
  if (dc[1] < 0) { s32 a = p < 0 ? -p : p; p = 0xb400 - a; }   /* behind: [esp+0x2c] is dc[1] */
  if (p > mx) p = p < 0 ? -mx : mx;
  Matrix3_ApplyPitch(g_MissileMatrix, &p);
  Matrix3_OrthonormalizeKeepRow0(g_MissileMatrix);
  Matrix3_Copy(PTR(d, 8) + 0x34, g_MissileMatrix);
}
/* 0043ab80 */
void __fastcall MDyn_SetFullSpeed(u8 *d) {
  s32 *v = (s32 *)(d + 0xc);
  v[0] = 0; v[1] = I32(PTR(d, 4), 8); v[2] = 0;
  Vec3_MulMatrixT(v, g_MissileMatrix);
}
/* 0043abb0 */
u8 __fastcall MDyn_Update(u8 *d) {
  u8 *m = PTR(d, 8);
  g_MissileTarget = PTR(m, 0x8c);
  g_MissileLauncher = PTR(PTR(d, 8), 0x74);
  cp3(g_MissilePos, (s32 *)(PTR(d, 8) + 0x28));
  Matrix3_Copy(g_MissileMatrix, PTR(d, 8) + 0x34);
  if (g_MissileTarget) {
    cp3(g_MissileTargetPos, (s32 *)(g_MissileTarget + 0x28));
    if (g_MissileTarget && U8(PTR(d, 8), 0x94)) MDyn_TurnToTarget_(d);
  }
  if (!U8(d, 0x18)) MDyn_Accelerate_(d);
  else MDyn_SetFullSpeed_(d);
  cp3((s32 *)(PTR(d, 8) + 0x58), (s32 *)(d + 0xc));
  s32 v[3];
  cp3(v, (s32 *)(d + 0xc));
  s32 dx = FM(v[0], g_FrameTime), dy = FM(v[1], g_FrameTime), dz = FM(v[2], g_FrameTime);
  m = PTR(d, 8);
  I32(m, 0x28) += dx; I32(m, 0x2c) += dy; I32(m, 0x30) += dz;
  return 1;
}
/* 0043ace0 */
void __fastcall Missile_dtor(u8 *m) {
  *(u32 *)m = VT_MISSILE;
  u8 *t = PTR(m, 0x8c);
  if (t && !U8(m, 0x98)) U8(t, 0x82) = 0;
  if (PTR(m, 0x84)) DELETE_OBJ(PTR(m, 0x84));
  PTR(m, 0x84) = 0;
  if (PTR(m, 0xb4)) DELETE_OBJ(PTR(m, 0xb4));
  PTR(m, 0xb4) = 0;
  ObjRef_Clear(m + 0x8c);
  Mobile_dtor(m);
}

/* 0043ad50: on the rail, take the launcher's target when it is a fighter
   (a capital ship for weapon 0xe) and track it inside the lock range; in
   flight, follow it inside the seeker cone (a decoy the target drops can
   take over), else reacquire if the type allows. Lock after the lock time
   of continuous tracking. */
void __fastcall Missile_Seek(u8 *m) {
  U8(m, 0x95) = 0;
  if (!U8(m, 0x96)) {
    if (!U8(PTR(m, 0x24), 0x48) || !PTR(m, 0x80)) return;
    u8 *wt = PTR(PTR(m, 0x80), 0x68);
    if (PTR(m, 0x8c) != wt) {
      if (wt && OBJ_CLASS(wt) == 0x28 && (I32(m, 0xa4) != 0xe || I32(PTR(PTR(m, 0x80), 0x68), 0xd0) == (s32)0xbeef0003)) {
        ObjRef_Set(m + 0x8c, PTR(PTR(m, 0x80), 0x68));
        U8(m, 0x94) = 0;
        I32(m, 0x90) = I32(PTR(m, 0x24), 0x53);
      } else {
        U8(m, 0x95) = 0;
        ObjRef_Set(m + 0x8c, 0);
      }
    }
    u8 *t = PTR(m, 0x8c), *w = PTR(m, 0x80);
    if (t && (U8(w, 0x70) || U8(w, 0x72))) {
      int ok = 1;
      if (U8(PTR(m, 0x24), 0x4a)) {
        s32 dot;
        ok = *Vec3_DotTo(&dot, (s32 *)(PTR(w, 4) + 0x40), (s32 *)(t + 0x40)) > g_RearAspectCos;
      }
      if (ok) {
        u8 *sh = PTR(PTR(m, 0x80), 4);
        t = PTR(m, 0x8c);
        s32 dx = I32(t, 0x28) - I32(sh, 0x28), dy = I32(t, 0x2c) - I32(sh, 0x2c), dz = I32(t, 0x30) - I32(sh, 0x30);
        if (I32(m, 0xa0) >= Vec3_ApproxLength(dx, dy, dz)) U8(m, 0x95) = 1;
      }
    }
  } else if (Missile_InSeekerCone_(m, PTR(m, 0x8c))) {
    U8(m, 0x95) = 1;
    if (!U8(m, 0x98)) {
      u8 *t = PTR(m, 0x8c);
      if (I32(m, 0xa4) != 0x12) U8(t, 0x82) = 1;
      if (I32(t, 0xd0) != (s32)0xbeef0003 && (U8(Ship_GetInput(t), 5) & 1)) {
        s32 chance = SHL(5, U8(PTR(t, 0x94), 0x635) & 31) + 0x1e;
        if (I32(t, 0x70) == 1) chance = 0x46;
        if (U8(t, 0x87)) chance = 0x32;
        if (PTR(m, 0x74) && U8(PTR(m, 0x74), 0x87)) chance = 0x32;
        if (crt_rand() % 100 < chance) {
          U8(PTR(m, 0x8c), 0x82) = 0;
          ObjRef_Set(m + 0x8c, PTR(PTR(t, 0x9c), 0x10));
          U8(m, 0x98) = 1;
        }
      }
    }
  } else {
    u8 *t = PTR(m, 0x8c);
    if (t && !U8(m, 0x98)) U8(t, 0x82) = 0;
    if (U8(PTR(m, 0x24), 0x49)) {
      ObjRef_Set(m + 0x8c, Missile_Reacquire_(m));
      U8(m, 0x98) = 0;
      if (PTR(m, 0x8c)) U8(m, 0x95) = 1;
      U8(m, 0x94) = 0;
      I32(m, 0x90) = I32(PTR(m, 0x24), 0x53);
    }
  }
  if (U8(m, 0x95)) {
    if (!U8(m, 0x94)) {
      I32(m, 0x90) -= g_FrameTime;
      if (I32(m, 0x90) <= 0) U8(m, 0x94) = 1;
    }
  } else {
    U8(m, 0x94) = 0;
    I32(m, 0x90) = I32(PTR(m, 0x24), 0x53);
  }
}
/* 0043b050: the nearest enemy fighter in the seeker cone (a capital ship
   for weapon 0xe), not the launcher */
u8 *__fastcall Missile_Reacquire(u8 *m) {
  u8 *best = 0, *o = 0;
  s32 bd = 0x3ffffffb;
  for (s32 n = ObjectList_Count(g_ObjectList); n > 0; n--) {
    u8 *P32 c = o;
    if (o && PTR(o, 0x10)) c = PTR(o, 0x10);
    else c = ObjectList_Next(g_ObjectList, &c);
    o = c;
    if (!OBJ_TARGETABLE(o) || OBJ_CLASS(o) != 0x28 || PTR(m, 0x74) == o || !Missile_InSeekerCone_(m, o) || I32(o, 0x70) + I32(m, 0x70)) continue;
    if (U8(PTR(m, 0x24), 0x4a)) {
      s32 dot;
      if (*Vec3_DotTo(&dot, (s32 *)(m + 0x40), (s32 *)(o + 0x40)) <= g_RearAspectCos) continue;
    }
    if (I32(m, 0xa4) == 0xe && I32(o, 0xd0) != (s32)0xbeef0003) continue;
    s32 dd = Vec3_ApproxLength(I32(o, 0x28) - I32(m, 0x28), I32(o, 0x2c) - I32(m, 0x2c), I32(o, 0x30) - I32(m, 0x30)) >> 8;
    if (bd > dd) { bd = dd; best = o; }
  }
  return best;
}
/* 0043b160 */
u8 __thiscall Missile_InSeekerCone(u8 *m, u8 *o) {
  if (!o) return 0;
  s32 d[3] = {I32(o, 0x28) - I32(m, 0x28), I32(o, 0x2c) - I32(m, 0x2c), I32(o, 0x30) - I32(m, 0x30)};
  s32 dc[3], dot;
  cp3(dc, d);
  Vec3_DotTo(&dot, dc, (s32 *)(m + 0x40));
  Vec3_Length(dc, &d[0]);
  return FM(d[0], I32(m, 0x9c)) <= dot && !U8(o, 0xc5);
}
/* 0043b210: commands fly to a point (a4..a7) or at an object (a8) */
u32 __thiscall Missile_SetCommand(u8 *m, s32 cmd, u8 *obj, const s32 *pt, u32 unused) {
  (void)unused;
  if (cmd < (s32)0xfeed00a4) return 1;
  if (cmd <= (s32)0xfeed00a7) { U8(m, 0xd4) = 1; cp3((s32 *)(m + 0xd8), pt); return 1; }
  if (cmd == (s32)0xfeed00a8) { U8(m, 0xd4) = 1; ObjRef_Set(m + 0x8c, obj); U8(m, 0x94) = 1; }
  return 1;
}

const Hook missile_hooks[] = {
  {0x00439a60, (void *)Gun_LeadPoint, "Gun_LeadPoint"},
  {0x00439dc0, (void *)MissileType_InitInstance, "MissileType_InitInstance"}, {0x00439e70, (void *)MissileType_Clear, "MissileType_Clear"},
  {0x00439ed0, (void *)MissileType_Load, "MissileType_Load"}, {0x0043a110, (void *)MDynFactory_DeletingDtor, "MissileDynamicsFactory_DeletingDtor"},
  {0x0043a130, (void *)MissileType_Create, "MissileType_Create"}, {0x0043a1c0, (void *)Missile_DeletingDtor, "Missile_DeletingDtor"},
  {0x0043a1e0, (void *)MissileType_ClassId, "MissileType_ClassId"}, {0x0043a1f0, (void *)MissileType_dtor, "MissileType_dtor"},
  {0x0043a220, (void *)MissileType_DeletingDtor, "MissileType_DeletingDtor"}, {0x0043a240, (void *)MissileType_OnHit, "MissileType_OnHit"},
  {0x0043a260, (void *)Missile_Clear, "Missile_Clear"}, {0x0043a320, (void *)Missile_Init, "Missile_Init"},
  {0x0043a420, (void *)Missile_TargetClass, "Missile_TargetClass"}, {0x0043a430, (void *)Missile_Think, "Missile_Think"},
  {0x0043a740, (void *)Missile_ImpactDamage, "Missile_ImpactDamage"}, 
  {0x0043a7c0, (void *)MDynData_Clear, "MissileDynamicsData_Clear"}, {0x0043a7e0, (void *)MDynData_Load, "MissileDynamicsData_Load"},
  {0x0043a840, (void *)MDynFactory_Create, "MissileDynamicsFactory_Create"}, {0x0043a890, (void *)MDyn_DeletingDtor, "MissileDynamics_DeletingDtor"},
  {0x0043a8b0, (void *)MDynFactory_Kind, "MissileDynamicsFactory_Kind"}, {0x0043a8c0, (void *)MDyn_Clear, "MissileDynamics_Clear"},
  {0x0043a8e0, (void *)MDyn_Init, "MissileDynamics_Init"}, {0x0043a900, (void *)MDyn_Kind, "MissileDynamics_Kind"},
  {0x0043a920, (void *)MDyn_Accelerate, "MissileDynamics_Accelerate"},
  {0x0043a9e0, (void *)MDyn_TurnToTarget, "Missile_TurnToTarget"}, {0x0043ab80, (void *)MDyn_SetFullSpeed, "MissileDynamics_SetFullSpeed"},
  {0x0043abb0, (void *)MDyn_Update, "MissileDynamics_Update"}, {0x0043ace0, (void *)Missile_dtor, "Missile_dtor"},
  {0x0043ad50, (void *)Missile_Seek, "Missile_Seek"}, {0x0043b050, (void *)Missile_Reacquire, "Missile_Reacquire"},
  {0x0043b160, (void *)Missile_InSeekerCone, "Missile_InSeekerCone"}, {0x0043b210, (void *)Missile_SetCommand, "Missile_SetCommand"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: every routine against the original on random missiles,
   targets and launchers; the matrix / vector math runs for real, the
   rest is recorded */
typedef struct {
  u8 pad[0x20], m[0x100], t[0xa0], f[0x20], d[0x20], w[0x80], ship[0x100], gwp[0x60], guns[0x80], gtype[0x60];
  u8 obj[8][0x100], ctrl[0x640], twp[0x20], tin[0x10], appr[0x20], file[0xa0], out[0x10], pt[0x10];
  u8 heap[0x200];
} MSide;
static MSide g_ms[2];
static int g_msd;
static u32 g_mlog[2][384], g_mln[2], g_mheap[2], g_mstream[64], g_mpos[2], g_mspawn[2];
static void mlog(u32 v) { if (g_mln[g_msd] < 384) g_mlog[g_msd][g_mln[g_msd]] = v; g_mln[g_msd]++; }
static u32 moff(const void *p) {
  const u8 *b = (const u8 *)&g_ms[g_msd];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(MSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 mnext(void) { return g_mstream[g_mpos[g_msd]++ & 63]; }
static u32 mhash(const char *s) { u32 h = 0; for (int i = 0; i < 16 && s[i]; i++) h = h * 31 + (u8)s[i]; return h; }
static u8 *__cdecl mr_new(u32 n) {
  mlog(0x300); mlog(n);
  u32 at = (g_mheap[g_msd] + 3) & ~3u;
  if (at + n > sizeof g_ms[0].heap) return 0;
  g_mheap[g_msd] = at + n;
  return g_ms[g_msd].heap + at;
}
static void __cdecl mr_delete(void *p) { mlog(0x301); mlog(moff(p)); }
static s32 __cdecl mr_rand(void) { mlog(0x302); return (s32)(mnext() & 0x7fff); }
static int __cdecl mr_sprintf(char *o, const char *f, u32 a) { mlog(0x303); mlog(moff(o)); mlog((u32)f); mlog(moff((void *)a)); return 0; }
static void __cdecl mr_fatal(const char *f) { mlog(0x304); mlog(moff(f)); }
static s32 __thiscall mr_find(u8 *f, u32 id, s32 z) {
  mlog(0x305); mlog(moff(f)); mlog(id); mlog((u32)z);
  u32 r = mnext();
  I32(f, 0x90) = (r & 0x30) ? (id == 0x4d4e5944 ? 0xc : 0x23) : (s32)((r >> 8) % 0x30);
  return (r & 7) != 0;
}
static s32 __thiscall mr_form(u8 *f, u32 id, s32 z) { mlog(0x306); mlog(moff(f)); mlog(id); mlog((u32)z); return (mnext() & 3) != 0; }
static void __fastcall mr_exitform(u8 *f) { mlog(0x307); mlog(moff(f)); }
static u32 __thiscall mr_read(u8 *f, u8 *b, u32 n) {
  mlog(0x308); mlog(moff(f)); mlog(n);   /* (b may be on the stack) */
  for (u32 i = 0; i < n; i++) b[i] = (u8)mnext();
  return n;
}
static s32 __fastcall mr_long(u8 *f) { mlog(0x309); mlog(moff(f)); return (s32)(mnext() % 33) - 16; }
static void __thiscall mr_preload(u8 *c, const char *n) { mlog(0x30a); mlog(moff(c)); mlog(mhash(n)); }
static u8 *__cdecl mr_spawn(const char *n) { mlog(0x30b); mlog(moff(n)); return g_ms[g_msd].obj[4 + (g_mspawn[g_msd]++ & 3)]; }
static void __thiscall mr_refset(u8 *r, u8 *o) { mlog(0x30c); mlog(moff(r)); mlog(moff(o)); PTR(r, 0) = o; }
static void __fastcall mr_refclear(u8 *r) { mlog(0x30d); mlog(moff(r)); PTR(r, 0) = 0; }
static s32 __fastcall mr_count(u8 *l) { mlog(0x30e); mlog(moff(l)); return (s32)(mnext() % 9); }
static u8 *__thiscall mr_listnext(u8 *l, u8 **cur) {
  MSide *S = &g_ms[g_msd];
  mlog(0x30f); mlog(moff(l)); mlog(moff(*cur));
  u8 *r = !*cur ? S->obj[0] : S->obj[((u32)(*cur - S->obj[0]) / 0x100 + 1) & 7];
  *cur = r;
  return r;
}
static u8 *__fastcall mr_input(u8 *s) { mlog(0x310); mlog(moff(s)); return g_ms[g_msd].tin; }
static void __thiscall mr_inittype(u8 *m, u8 *t) { mlog(0x311); mlog(moff(m)); mlog(moff(t)); PTR(m, 0x24) = t; }
static void __thiscall mr_dyninit(u8 *d, u8 *f) { mlog(0x312); mlog(moff(d)); mlog(moff(f)); PTR(d, 4) = f; }
static void __thiscall mr_m2a(u8 *a, u8 *b) { mlog(0x313); mlog(moff(a)); mlog(moff(b)); }
static void __thiscall mr_m2b(u8 *a, u8 *b) { mlog(0x314); mlog(moff(a)); mlog(moff(b)); }
static void __thiscall mr_frame(u8 *a, s32 k) { mlog(0x315); mlog(moff(a)); mlog((u32)k); }
static void __fastcall mr_m1a(u8 *a) { mlog(0x316); mlog(moff(a)); }
static void __fastcall mr_m1b(u8 *a) { mlog(0x317); mlog(moff(a)); }
static void __fastcall mr_m1c(u8 *a) { mlog(0x318); mlog(moff(a)); }
static void __fastcall mr_m1d(u8 *a) { mlog(0x319); mlog(moff(a)); }
static void __fastcall mr_m1e(u8 *a) { mlog(0x31a); mlog(moff(a)); }
static void __fastcall mr_m1f(u8 *a) { mlog(0x31b); mlog(moff(a)); }
static void __fastcall mr_m1g(u8 *a) { mlog(0x31c); mlog(moff(a)); }
static void __fastcall mr_m1h(u8 *a) { mlog(0x31d); mlog(moff(a)); }
static void __fastcall mr_m1i(u8 *a) { mlog(0x31e); mlog(moff(a)); }
static u8 __fastcall mr_soupdate(u8 *a) { mlog(0x31f); mlog(moff(a)); return (u8)mnext(); }
/* the fake vtables */
static u8 *__thiscall mv_del(u8 *o, u32 f) { mlog(0x320); mlog(moff(o)); mlog(f); return o; }
static u8 *__thiscall mv_fcreate(u8 *f, u8 *m) { mlog(0x321); mlog(moff(f)); mlog(moff(m)); return g_ms[g_msd].d; }
static void __fastcall mv_dupdate(u8 *d) { mlog(0x322); mlog(moff(d)); }
static void __fastcall mv_draw(u8 *a) { mlog(0x323); mlog(moff(a)); }
static u8 __fastcall mv_oupdate(u8 *o) { mlog(0x324); mlog(moff(o)); return 1; }
static s32 __fastcall mv_targetable(u8 *o) { mlog(0x325); mlog(moff(o)); return I32(o, 0xf0); }
static s32 __fastcall mv_class(u8 *o) { mlog(0x326); mlog(moff(o)); return I32(o, 0xf4); }
static void __thiscall mv_destroy(u8 *t, u8 *m, u32 k) { mlog(0x327); mlog(moff(t)); mlog(moff(m)); mlog(k); }
static void *g_mfvt[2] = {(void *)mv_del, (void *)mv_fcreate};
static void *g_mdvt[2] = {(void *)mv_del, (void *)mv_dupdate};
static void *g_mavt[2] = {(void *)mv_del, (void *)mv_draw};
static void *g_movt[8] = {(void *)mv_del, 0, (void *)mv_oupdate, (void *)mv_targetable, 0, 0, 0, (void *)mv_class};
static void *g_mtvt[4] = {(void *)mv_del, 0, 0, (void *)mv_destroy};
static s32 mrnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u8 g_mother[0x100];
static void m_rot(u8 *x) {
  for (int i = 0; i < 9; i++) I32(x, 4 * i) = i % 4 == 0 ? 0x100 : 0;
  s32 a = mrnd(0, 0x167ff), b = mrnd(0, 0x167ff);
  Matrix3_ApplyRoll(x, &a); Matrix3_ApplyPitch(x, &b);
}
static void m_pos(u8 *o, const u8 *near, s32 sc) { for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) = I32(near, 0x28 + 4 * k) + mrnd(-(1 << sc), 1 << sc); }

static void m_build(MSide *S) {
  rng_fill(S, sizeof(MSide));
  u8 *m = S->m, *t = S->t, *f = S->f, *d = S->d, *w = S->w, *sh = S->ship;
  *(void *P32 *P32 *)m = g_movt;
  for (int k = 0; k < 3; k++) I32(sh, 0x28 + 4 * k) = mrnd(-0x100000, 0x100000);
  m_rot(sh + 0x34);
  for (int o = 0x58; o < 0x64; o += 4) I32(sh, o) = mrnd(-0x4000, 0x4000);
  m_pos(m, sh, mrnd(8, 18)); m_rot(m + 0x34);
  for (int o = 0x58; o < 0x64; o += 4) I32(m, o) = mrnd(-0x4000, 0x4000);
  U8(m, 0x1c) = (u8)rng_next();
  PTR(m, 0x20) = S->appr; *(void *P32 *P32 *)S->appr = g_mavt; U8(S->appr, 0xc) = (u8)mrnd(0, 1);
  PTR(m, 0x24) = t; I32(m, 0x70) = mrnd(-1, 1); PTR(m, 0x74) = mrnd(0, 3) ? sh : 0;
  I32(m, 0x7c) = mrnd(-0x10, 0x400); PTR(m, 0x80) = mrnd(0, 5) ? w : 0; PTR(m, 0x84) = d; U8(m, 0x88) = (u8)!mrnd(0, 5);
  PTR(m, 0x8c) = mrnd(0, 3) ? S->obj[rng_next() & 7] : 0;
  I32(m, 0x90) = mrnd(-0x40, 0x200);
  for (int o = 0x94; o <= 0x98; o++) U8(m, o) = (u8)mrnd(0, 1);
  I32(m, 0x9c) = mrnd(0, 0x100); I32(m, 0xa0) = mrnd(0, 0x400000);
  static const u8 ids[4] = {0xb, 0xe, 0x12, 0xf};
  I32(m, 0xa4) = ids[rng_next() & 3];
  U8(m, 0xa8) = (u8)mrnd(0, 1); I32(m, 0xac) = mrnd(0, 0x800); I32(m, 0xb0) = mrnd(-1, 7);
  PTR(m, 0xb4) = mrnd(0, 4) ? S->obj[7] : 0;
  if (U8(m, 0xa8)) PTR(m, 0xb4) = S->obj[7];
  for (int k = 0; k < 3; k++) I32(m, 0xb8 + 4 * k) = mrnd(-0x800, 0x800);
  U8(m, 0xc4) = (u8)mrnd(0, 1); U8(m, 0xc5) = (u8)mrnd(0, 1); U8(m, 0xc6) = (u8)mrnd(0, 1);
  I32(m, 0xc8) = mrnd(-4, 4); I32(m, 0xcc) = mrnd(-0x20, 0x40); I32(m, 0xd0) = mrnd(-0x20, 0x40);
  U8(m, 0xd4) = (u8)mrnd(0, 1);
  /* the type */
  *(void *P32 *P32 *)t = g_mtvt;
  for (int i = 0; i < 8; i++) t[0x2d + i] = 0;
  { static const char *const nm[3] = {"CAPMISS", "SKIPMISS", "HEATSEEK"}; const char *s = nm[rng_next() % 3]; for (int i = 0; s[i] && i < 8; i++) t[0x2d + i] = (u8)s[i]; }
  U8(t, 0x48) = (u8)mrnd(0, 3) != 0; U8(t, 0x49) = (u8)mrnd(0, 1); U8(t, 0x4a) = (u8)mrnd(0, 1);
  I32(t, 0x4b) = mrnd(0, 500); I32(t, 0x4f) = mrnd(0, 90); I32(t, 0x53) = mrnd(0, 0x100); I32(t, 0x57) = mrnd(1, 0x2000);
  PTR(t, 0x5c) = f; U8(t, 0x60) = (u8)mrnd(0, 1); I32(t, 0x64) = mrnd(1, 16);
  for (int k = 0; k < 3; k++) I32(t, 0x68 + 4 * k) = mrnd(-0x400, 0x400);
  t[0x74] = 'F'; t[0x75] = 0;
  I32(t, 0x80) = mrnd(0, 3) ? mrnd(-4, 4) : 0; I32(t, 0x84) = mrnd(-4, 4); I32(t, 0x88) = mrnd(-4, 4);
  I32(t, 0x8c) = mrnd(0, 4); I32(t, 0x90) = mrnd(1, 0x40); I32(t, 0x94) = mrnd(1, 0x100);
  /* dynamics */
  *(void *P32 *P32 *)f = g_mfvt; I32(f, 4) = mrnd(0, 0x40000); I32(f, 8) = mrnd(1, 0x40000); I32(f, 0xc) = mrnd(0, 0x40000);
  *(void *P32 *P32 *)d = g_mdvt; PTR(d, 4) = f; PTR(d, 8) = m;
  for (int k = 0; k < 3; k++) I32(d, 0xc + 4 * k) = mrnd(-0x40000, 0x40000);
  U8(d, 0x18) = (u8)mrnd(0, 1); U8(d, 0x19) = (u8)mrnd(0, 1);
  /* launcher's weapons and target */
  PTR(w, 4) = sh; PTR(w, 0x68) = mrnd(0, 4) ? S->obj[rng_next() & 7] : 0; U8(w, 0x70) = (u8)mrnd(0, 1); U8(w, 0x72) = (u8)mrnd(0, 1);
  U8(sh, 0x87) = (u8)!mrnd(0, 3);
  for (int i = 0; i < 8; i++) {
    u8 *o = S->obj[i];
    *(void *P32 *P32 *)o = g_movt;
    PTR(o, 0x10) = i < 6 && !mrnd(0, 3) ? S->obj[i + 1] : 0;
    m_pos(o, m, mrnd(8, 22)); m_rot(o + 0x34);
    for (int q = 0x58; q < 0x64; q += 4) I32(o, q) = mrnd(-0x2000, 0x2000);
    I32(o, 0x70) = mrnd(-1, 1); U8(o, 0x82) = (u8)mrnd(0, 1); U8(o, 0x87) = (u8)!mrnd(0, 4);
    PTR(o, 0x94) = S->ctrl; PTR(o, 0x9c) = S->twp; U8(o, 0xc5) = (u8)!mrnd(0, 5);
    I32(o, 0xd0) = (s32)(0xbeef0000u + (u32)mrnd(1, 4));
    I32(o, 0xf0) = mrnd(0, 4) != 0; I32(o, 0xf4) = mrnd(0, 2) ? 0x28 : 0x32;
  }
  U8(S->ctrl, 0x635) = (u8)mrnd(0, 3); PTR(S->twp, 0x10) = mrnd(0, 3) ? S->obj[6] : 0;
  /* the gun lead */
  PTR(sh, 0x9c) = S->gwp; PTR(S->gwp, 0x14) = S->guns; I32(S->gwp, 0x58) = mrnd(0, 1);
  PTR(S->guns, 0x1c) = S->gtype; PTR(S->guns + 0x40, 0x1c) = S->gtype;
  I32(S->gtype, 0x4b) = mrnd(1, 0x60); I32(S->gtype, 0x4f) = mrnd(0, 0x2000);
  for (int k = 0; k < 3; k++) I32(S->pt, 4 * k) = mrnd(-0x100000, 0x100000);
  /* the lock range sometimes right at the target's distance */
  if (PTR(m, 0x8c) && !mrnd(0, 2)) {
    u8 *tg = PTR(m, 0x8c);
    I32(m, 0xa0) = Vec3_ApproxLength(I32(tg, 0x28) - I32(sh, 0x28), I32(tg, 0x2c) - I32(sh, 0x2c), I32(tg, 0x30) - I32(sh, 0x30)) + mrnd(-2, 2);
  }
}
#define MNOP 35
static u32 m_op(int op, int s, MSide *S, u32 a) {
#define M1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define MV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  u8 *m = S->m, *t = S->t, *o = (a >> 8) % 4 ? S->obj[(a >> 4) & 7] : 0;
  switch (op) {
    case 0: return moff((void *)M1(0x00439a60, s32 *(__cdecl *)(s32 *, u8 *, u8 *, s32), Gun_LeadPoint, (s32 *)S->out, S->obj[a & 7], S->ship, (s32)((a >> 12) % 7)));
    case 1: MV(0x00439dc0, void(__thiscall *)(u8 *, u8 *), MissileType_InitInstance, t, m); return 0;
    case 2: MV(0x00439e70, void(__fastcall *)(u8 *), MissileType_Clear, t); return 0;
    case 3: MV(0x00439ed0, void(__thiscall *)(u8 *, u8 *), MissileType_Load, t, S->file); return 0;
    case 4: return moff((void *)M1(0x0043a110, u8 *(__thiscall *)(u8 *, u8), MDynFactory_DeletingDtor, S->f, (u8)a));
    case 5: return moff((void *)M1(0x0043a130, u8 *(__thiscall *)(u8 *), MissileType_Create, t));
    case 6: return moff((void *)M1(0x0043a1c0, u8 *(__thiscall *)(u8 *, u8), Missile_DeletingDtor, m, (u8)a));
    case 7: return M1(0x0043a1e0, u32(__cdecl *)(void), MissileType_ClassId);
    case 8: MV(0x0043a1f0, void(__fastcall *)(u8 *), MissileType_dtor, t); return 0;
    case 9: return moff((void *)M1(0x0043a220, u8 *(__thiscall *)(u8 *, u8), MissileType_DeletingDtor, t, (u8)a));
    case 10: return 0xff & M1(0x0043a240, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), MissileType_OnHit, t, m, S->obj[a & 7], a);
    case 11: MV(0x0043a260, void(__fastcall *)(u8 *), Missile_Clear, m); return 0;
    case 12: MV(0x0043a320, void(__thiscall *)(u8 *, u8 *), Missile_Init, m, t); return 0;
    case 13: return M1(0x0043a420, u32(__cdecl *)(void), Missile_TargetClass);
    case 14: return 0xff & M1(0x0043a430, u8(__fastcall *)(u8 *), Missile_Think, m);
    case 15: return M1(0x0043a740, s32(__thiscall *)(u8 *, u8 *), Missile_ImpactDamage, m, o);
    case 16: return 0;   /* 0043a760 is frame.c's */
    case 17: MV(0x0043a7c0, void(__fastcall *)(u8 *), MDynData_Clear, S->f); return 0;
    case 18: MV(0x0043a7e0, void(__thiscall *)(u8 *, u8 *), MDynData_Load, S->f, S->file); return 0;
    case 19: return moff((void *)M1(0x0043a840, u8 *(__thiscall *)(u8 *, u8 *), MDynFactory_Create, S->f, m));
    case 20: return moff((void *)M1(0x0043a890, u8 *(__thiscall *)(u8 *, u8), MDyn_DeletingDtor, S->d, (u8)a));
    case 21: return M1(0x0043a8b0, u32(__cdecl *)(void), MDynFactory_Kind);
    case 22: MV(0x0043a8c0, void(__fastcall *)(u8 *), MDyn_Clear, S->d); return 0;
    case 23: MV(0x0043a8e0, void(__thiscall *)(u8 *, u8 *), MDyn_Init, S->d, S->f); return 0;
    case 24: return M1(0x0043a900, u32(__cdecl *)(void), MDyn_Kind);
    case 25: MV(0x0043a910, void(__fastcall *)(u8 *), MDyn_Reset, S->d); return 0;
    case 26: MV(0x0043a920, void(__fastcall *)(u8 *), MDyn_Accelerate, S->d); return 0;
    case 27: MV(0x0043a9e0, void(__fastcall *)(u8 *), MDyn_TurnToTarget, S->d); return 0;
    case 28: MV(0x0043ab80, void(__fastcall *)(u8 *), MDyn_SetFullSpeed, S->d); return 0;
    case 29: return 0xff & M1(0x0043abb0, u8(__fastcall *)(u8 *), MDyn_Update, S->d);
    case 30: MV(0x0043ace0, void(__fastcall *)(u8 *), Missile_dtor, m); return 0;
    case 31: MV(0x0043ad50, void(__fastcall *)(u8 *), Missile_Seek, m); return 0;
    case 32: return moff((void *)M1(0x0043b050, u8 *(__fastcall *)(u8 *), Missile_Reacquire, m));
    case 33: return 0xff & M1(0x0043b160, u8(__thiscall *)(u8 *, u8 *), Missile_InSeekerCone, m, o);
    case 34: {
      static const s32 cmds[6] = {(s32)0xfeed00a3, (s32)0xfeed00a4, (s32)0xfeed00a7, (s32)0xfeed00a8, (s32)0xfeed00a9, 5};
      return M1(0x0043b210, u32(__thiscall *)(u8 *, s32, u8 *, const s32 *, u32), Missile_SetCommand, m, cmds[a % 6], o, (s32 *)S->pt, a);
    }
  }
  return 0;
}
/* the shared missile state 0x4b0978-0x4b09c3 is compared dword by dword */
static const u32 g_mglob[][2] = {{0x004ab280, 4}, {0x004ab3c0, 4}};
#define MG_N (sizeof g_mglob / sizeof g_mglob[0])
#define MBLK 0x004b0978
#define MBLK_N 19
static int t_missile(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)mr_new}, {0x490810, (void *)mr_delete}, {0x491050, (void *)mr_rand}, {0x490820, (void *)mr_sprintf},
    {0x4702b0, (void *)mr_fatal}, {0x483830, (void *)mr_find}, {0x4835b0, (void *)mr_form}, {0x483950, (void *)mr_exitform},
    {0x483c50, (void *)mr_read}, {0x483e70, (void *)mr_long}, {0x456100, (void *)mr_preload}, {0x434ec0, (void *)mr_spawn},
    {0x48cb40, (void *)mr_refset}, {0x48cb20, (void *)mr_refclear}, {0x4868a0, (void *)mr_count}, {0x486a40, (void *)mr_listnext},
    {0x46c1d0, (void *)mr_input}, {0x45dd40, (void *)mr_inittype}, {0x426b10, (void *)mr_dyninit},
    {0x46c970, (void *)mr_m2a}, {0x46c9e0, (void *)mr_m2b}, {0x44b8c0, (void *)mr_frame},
    {0x46c910, (void *)mr_m1a}, {0x486f10, (void *)mr_m1b}, {0x46e0c0, (void *)mr_m1c}, {0x48c880, (void *)mr_m1d},
    {0x45dd10, (void *)mr_m1e}, {0x45dd60, (void *)mr_m1f}, {0x426a30, (void *)mr_m1g}, {0x426a70, (void *)mr_m1h},
    {0x426b00, (void *)mr_m1i}, {0x426b80, (void *)mr_m1a}, {0x48c920, (void *)mr_soupdate}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  u32 gsave[MG_N], gres[2][MG_N], bsave[MBLK_N], bres[2][MBLK_N], bseed[MBLK_N];
  for (u32 i = 0; i < MG_N; i++) gsave[i] = GLOBAL(g_mglob[i][0], u32);
  for (int i = 0; i < MBLK_N; i++) bsave[i] = GLOBAL(MBLK + 4 * i, u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    static const u8 extra[7] = {14, 14, 31, 31, 27, 29, 0};
    int op = it % (MNOP + 7);
    if (op >= MNOP) op = extra[op - MNOP];
    m_build(&g_ms[0]);
    for (int i = 0; i < 64; i++) g_mstream[i] = rng_next();
    u32 a = rng_next(), r[2], gv[MG_N];
    int pl = mrnd(0, 2) == 0;
    gv[0] = (u32)mrnd(1, 0x40);
    /* the shared state: a rotation, the missile and target positions, launcher, target, rear-aspect cosine */
    for (int k = 0; k < 8; k++) bseed[k] = rng_scrub(rng_next());   /* 0 target pos, 4 missile pos, 7 rear cosine (set per side) */
    m_rot((u8 *)&bseed[8]);                               /* 8..16 the matrix */
    bseed[17] = 0; bseed[18] = 0;                         /* launcher, target (set per side) */
    const u8 *A = (const u8 *)&g_ms[0]; u8 *B = (u8 *)&g_ms[1];
    for (u32 i = 0; i + 4 <= sizeof(MSide); i += 4) {
      u32 x = *(const u32 *)(A + i);
      if (x >= (u32)A && x < (u32)A + sizeof(MSide)) x = x - (u32)A + (u32)B;
      *(u32 *)(B + i) = x;
    }
    for (int s = 0; s < 2; s++) {
      MSide *S = &g_ms[s];
      g_msd = s; g_mln[s] = 0; g_mheap[s] = 0; g_mpos[s] = 0; g_mspawn[s] = 0;
      gv[1] = (u32)(pl ? S->ship : g_mother);
      for (u32 i = 0; i < MG_N; i++) GLOBAL(g_mglob[i][0], u32) = gv[i];
      for (int i = 0; i < MBLK_N; i++) GLOBAL(MBLK + 4 * i, u32) = bseed[i];
      /* target pos (0x4b0978) and missile pos (0x4b0988) near the missile; launcher and target pointers */
      for (int k = 0; k < 3; k++) { GLOBAL(0x004b0978 + 4 * k, s32) = I32(S->obj[a & 7], 0x28 + 4 * k); GLOBAL(0x004b0988 + 4 * k, s32) = I32(S->m, 0x28 + 4 * k); }
      if ((a & 0xc0000) == 0)   /* the target right by the missile */
        for (int k = 0; k < 3; k++) GLOBAL(0x004b0978 + 4 * k, s32) = I32(S->m, 0x28 + 4 * k) + (s32)((g_mstream[40 + k] & 0x3ff) - 0x200);
      GLOBAL(0x004b0994, s32) = (s32)(bseed[0] & 0x1ff) - 0x100;
      GLOBAL(0x004b09bc, u8 *P32) = (a & 0x10000) ? S->ship : 0;
      GLOBAL(0x004b09c0, u8 *P32) = (a & 0x20000) ? S->obj[a & 7] : 0;
      r[s] = m_op(op, s, S, a);
      for (u32 i = 0; i < MG_N; i++) gres[s][i] = moff((void *)GLOBAL(g_mglob[i][0], u32));
      for (int i = 0; i < MBLK_N; i++) bres[s][i] = moff((void *)GLOBAL(MBLK + 4 * i, u32));
    }
    int ld = g_mln[0] != g_mln[1];
    for (u32 i = 0; !ld && i < g_mln[0] && i < 384; i++) ld = g_mlog[0][i] != g_mlog[1][i];
    int gd = 0;
    for (u32 i = 0; i < MG_N; i++) if (gres[0][i] != gres[1][i]) gd = (int)i + 1;
    for (int i = 0; i < MBLK_N; i++) if (bres[0][i] != bres[1][i]) gd = 0x100 + i;
    int md = 0;
    for (u32 i = 0; i < sizeof(MSide); i++) {
      if (A[i] == B[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(MSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(B + j);
        if (p >= (u32)A && p < (u32)A + sizeof(MSide) && p - (u32)A == q - (u32)B) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int d = ld || gd || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %x mem %x ret %x/%x\n", op, it, ld, g_mln[0], g_mln[1], gd, md ? md - 1 : 0, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (u32 i = 0; i < MG_N; i++) GLOBAL(g_mglob[i][0], u32) = gsave[i];
  for (int i = 0; i < MBLK_N; i++) GLOBAL(MBLK + 4 * i, u32) = bsave[i];
  return bad;
}
const Test missile_tests[] = {{"missiles", t_missile}, {0}};
#else
const Test missile_tests[] = {{0}};
#endif
