/* Decoys, capital-ship turrets, fighter gunner turrets and ground turrets. Ported from the assembly.

   Decoy (0x84): Mobile; +0x64 tumble rates, +0x7c life, +0x80 hit.
   DecoyType DATA (0x14 at +0x38): +0x48 life.
   Turret (0xc8): Mobile; +0x74 parent ship ref, +0x7c active, +0x80
   target ref, +0x84 target in turret space, +0x8c range, +0x94 its gun,
   +0x98/+0x9c/+0xa0 pitch/roll/yaw on the parent, +0xa8 shot speed and
   +0xac steps for the lead, +0xb0 out of reach, +0xb4 target distance,
   +0xb8 mount offset, +0xc4 aiming cosine.
   TurretGun (0xb8): Mobile; +0x74 the turret ref, +0x7c/+0x88 the two
   muzzles (from DATA 0x18 at +0x38), +0x94 elevation, +0x9c shot type
   name, +0xa8 shot speed, +0xac refire time, +0xb0 refire timer, +0xb4
   muzzle toggle, +0xb5 fire, +0xb6 fires guided shots. */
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
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define ObjectList_Count ORIG(0x004868a0, s32(__fastcall *)(u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define ObjectList_Add ORIG(0x004867b0, void(__thiscall *)(u8 *, u8 *))
#define SoundBank_Play3D ORIG(0x00438d20, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define Matrix3_Pitch ORIG(0x0046e6c0, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Roll ORIG(0x0046e6f0, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Yaw ORIG(0x0046e720, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_ApplyRoll ORIG(0x0046e360, void(__thiscall *)(u8 *, const s32 *))
#define Matrix3_ApplyPitch ORIG(0x0046e1b0, void(__thiscall *)(u8 *, const s32 *))
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_Pitch ORIG(0x0046d7c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Vec3_ctor ORIG(0x00406030, void(__fastcall *)(s32 *))
#define ObjectType_dtor ORIG(0x0046c910, void(__fastcall *)(u8 *))
#define ObjectType_InitInstance ORIG(0x0046c970, void(__thiscall *)(u8 *, u8 *))
#define ObjectType_LoadBase ORIG(0x0046c9e0, void(__thiscall *)(u8 *, u8 *))
#define Resource_ctor ORIG(0x00486f10, void(__fastcall *)(u8 *))
#define Object_ctor ORIG(0x0048c880, void(__fastcall *)(u8 *))
#define Mobile_ctor ORIG(0x0045dd10, void(__fastcall *)(u8 *))
#define Mobile_InitType ORIG(0x0045dd40, void(__thiscall *)(u8 *, u8 *))
#define Mobile_dtor ORIG(0x0045dd60, void(__fastcall *)(u8 *))
#define SpaceObject_Update ORIG(0x0048c920, u8(__fastcall *)(u8 *))
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_AutoAim GLOBAL(0x004a2ca0, u8)
#define g_MissileLauncher GLOBAL(0x004b09bc, u8 *P32)
#define g_Objects ((u8 *)0x004b2540)
#define g_SoundBank ((u8 *)0x004a9580)
#define VT_RESOBJ 0x0049b460
#define VT_MOBILE 0x0049b430
static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }

/* ---- the decoy: DATA (0x14 at +0x38: +0x48 life); Decoy (0x84):
   Mobile; +0x64 spin rates (random +-32 deg/s per axis), +0x7c life,
   +0x80 hit */
#define Matrix3_RotatePRY ORIG(0x0046e750, void(__thiscall *)(u8 *, const s32 *, const s32 *, const s32 *))
#define Decoy_Init_ ORIG(0x00433c50, void(__thiscall *)(u8 *, u8 *))
#define Decoy_Clear_ ORIG(0x00433c30, void(__fastcall *)(u8 *))
#define Decoy_dtor_ ORIG(0x00433df0, void(__fastcall *)(u8 *))
#define DecoyType_dtor_ ORIG(0x00433bf0, void(__fastcall *)(u8 *))
#define VT_DECOY 0x0049c7c8
#define VT_DECOYTYPE 0x0049c7f8

void __thiscall DecoyType_LoadData(u8 *t, u8 *iff) {                                              /* 00433ac0 */
  ObjectType_LoadBase(t, iff);
  if (!IffFile_FindChunk(iff, 0x41544144, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2bb4, iff); FatalError(g_ErrorMsg); return; }
  if (I32(iff, 0x90) == 0x14) { File_Read(iff, t + 0x38, 0x14); return; }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a34f0, iff);
  FatalError(g_ErrorMsg);
}
u8 *__thiscall DecoyType_Create(u8 *t) {                                                          /* 00433b50 */
  u8 *d = op_new(0x84);
  if (d) {
    Resource_ctor(d);
    Matrix3_ctor(d + 0x34);
    *(u32 *)d = VT_RESOBJ;
    Object_ctor(d);
    PTR(d, 0x74) = 0;
    *(u32 *)d = VT_MOBILE;
    Mobile_ctor(d);
    *(u32 *)d = VT_DECOY;
    Decoy_Init_(d, t);
  }
  ObjectType_InitInstance(t, d);
  return d;
}
u8 *__thiscall Decoy_DeletingDtor(u8 *d, u8 flags) {                                              /* 00433bc0 */
  Decoy_dtor_(d);
  if (flags & 1) op_delete(d);
  return d;
}
u32 __cdecl DecoyType_ClassId(void) { return 0x64; }                                               /* 00433be0 */
void __fastcall DecoyType_dtor(u8 *t) { *(u32 *)t = VT_DECOYTYPE; ObjectType_dtor(t); }            /* 00433bf0 */
u8 *__thiscall DecoyType_DeletingDtor(u8 *t, u8 flags) {                                          /* 00433c00 */
  DecoyType_dtor_(t);
  if (flags & 1) op_delete(t);
  return t;
}
u8 __thiscall DecoyType_OnHit(u8 *t, u8 *a, u8 *b, u32 c) { (void)t; (void)a; (void)b; (void)c; return 1; }   /* 00433c20 */
void __fastcall Decoy_Clear(u8 *d) { I32(d, 0x7c) = 0; U8(d, 0x80) = 0; I32(d, 0x64) = 0; I32(d, 0x68) = 0; I32(d, 0x6c) = 0; }   /* 00433c30 */
/* 00433c50 */
void __thiscall Decoy_Init(u8 *d, u8 *t) {
  Mobile_InitType(d, t);
  Decoy_Clear_(d);
  I32(d, 0x7c) = I32(t, 0x48);
  I32(d, 0x64) = SHL(crt_rand() % 64 - 0x20, 8);
  I32(d, 0x68) = SHL(crt_rand() % 64 - 0x20, 8);
  I32(d, 0x6c) = SHL(crt_rand() % 64 - 0x20, 8);
  U8(d, 0x1c) |= 0x20 | 0x10 | 4 | 8;
}
u32 __cdecl Decoy_TargetClass(void) { return 0x64; }                                               /* 00433ce0 */
/* 00433cf0: tumbles until its life runs out */
u8 __fastcall Decoy_Update(u8 *d) {
  I32(d, 0x7c) -= g_FrameTime;
  if (I32(d, 0x7c) < 0) {
    u8 *ty = PTR(d, 0x24);
    ((void(__thiscall *)(u8 *, u8 *, u32))VT(ty)[3])(ty, d, 0);
    return 0;
  }
  u8 keep = SpaceObject_Update(d);
  s32 v[3];
  cp3(v, (s32 *)(d + 0x64));
  s32 r0 = FM(v[0], g_FrameTime), r1 = FM(v[1], g_FrameTime), r2 = FM(v[2], g_FrameTime);
  u8 *a = PTR(d, 0x20);
  if (a) ((void(__fastcall *)(u8 *))VT(a)[5])(a);
  Matrix3_RotatePRY(d + 0x34, &r0, &r1, &r2);
  return keep;
}
s32 __thiscall Decoy_ImpactDamage(u8 *d, u8 *other) { if (other) U8(d, 0x80) = 1; return 0; }      /* 00433dd0 */
void __fastcall Decoy_dtor(u8 *d) { *(u32 *)d = VT_DECOY; Mobile_dtor(d); }                        /* 00433df0 */

/* ---- the turret */
#define Turret_Clear_ ORIG(0x0042f280, void(__fastcall *)(u8 *))
#define Turret_Init_ ORIG(0x0042f300, void(__thiscall *)(u8 *, u8 *))
#define Turret_SelectTarget_ ORIG(0x0042f630, void(__fastcall *)(u8 *))
#define Turret_LeadPoint_ ORIG(0x0042f7e0, s32 *(__thiscall *)(u8 *, s32 *))
#define Turret_dtor_ ORIG(0x0042fa70, void(__fastcall *)(u8 *))
#define Turret_TurnStep_ ORIG(0x0042ff60, s32(__cdecl *)(s32, s32))
#define TurretGun_Clear_ ORIG(0x0042fc00, void(__fastcall *)(u8 *))
#define TurretGun_Init_ ORIG(0x0042fc70, void(__thiscall *)(u8 *, u8 *))
#define TurretGun_Fire_ ORIG(0x0042fd40, void(__fastcall *)(u8 *))
#define TurretGun_dtor_ ORIG(0x0042ff50, void(__fastcall *)(u8 *))
#define VT_TURRET 0x0049c700
#define VT_TURRETGUN 0x0049c730

void __thiscall TurretType_Load(u8 *t, u8 *iff) { ObjectType_LoadBase(t, iff); }                  /* 0042f1c0 */
u8 *__thiscall TurretType_Create(u8 *t) {                                                         /* 0042f1d0 */
  u8 *o = op_new(0xc8);
  if (!o) return 0;
  Resource_ctor(o);
  Matrix3_ctor(o + 0x34);
  *(u32 *)o = VT_RESOBJ;
  Object_ctor(o);
  PTR(o, 0x74) = 0;
  *(u32 *)o = VT_MOBILE;
  Mobile_ctor(o);
  PTR(o, 0x80) = 0;
  *(u32 *)o = VT_TURRET;
  Turret_Init_(o, t);
  return o;
}
u8 *__thiscall Turret_DeletingDtor(u8 *o, u8 flags) {                                             /* 0042f240 */
  Turret_dtor_(o);
  if (flags & 1) op_delete(o);
  return o;
}
u32 __cdecl TurretType_ClassId(void) { return 0x50; }                                              /* 0042f260 */
u8 __thiscall TurretType_OnHit(u8 *t, u8 *a, u8 *b, u32 c) { (void)t; (void)a; (void)b; (void)c; return 1; }  /* 0042f270 */
void __fastcall Turret_Clear(u8 *o) {                                                             /* 0042f280 */
  PTR(o, 0x24) = 0;
  ObjRef_Set(o + 0x74, 0);
  ObjRef_Set(o + 0x80, 0);
  PTR(o, 0x94) = 0;
  U8(o, 0x7c) = 0;
  I32(o, 0x90) = 0;
  for (int k = 0x98; k <= 0xa4; k += 4) I32(o, k) = 0;
  for (int k = 0xb8; k <= 0xc4; k += 4) I32(o, k) = 0;
  I32(o, 0xa8) = 0; I32(o, 0xac) = 0; I32(o, 0xb4) = 0;
  U8(o, 0xb0) = 0;
}
void __thiscall Turret_Init(u8 *o, u8 *t) { Turret_Clear_(o); U8(o, 0x7c) = 1; PTR(o, 0x24) = t; } /* 0042f300 */
/* 0042f320: rides the parent; yaws toward the target (clamped to 180
   deg/s), elevates the gun and fires when lined up within 5 degrees;
   only the player's target is always fired at, others half the time */
u8 __fastcall Turret_Think(u8 *o) {
  u8 *gun = PTR(o, 0x94), *mat = o + 0x34;
  U8(gun, 0xb5) = 0;
  Matrix3_Copy(mat, PTR(o, 0x74) + 0x34);
  Matrix3_Pitch(mat, (s32 *)(o + 0x98));
  Matrix3_Roll(mat, (s32 *)(o + 0x9c));
  Matrix3_Yaw(mat, (s32 *)(o + 0xa0));
  s32 off[3], v[3], tmp;
  cp3(off, (s32 *)(o + 0xb8));
  Vec3_MulMatrixT(off, PTR(o, 0x74) + 0x34);
  u8 *p = PTR(o, 0x74);
  for (int k = 0; k < 3; k++) v[k] = I32(p, 0x28 + 4 * k) + off[k];
  cp3((s32 *)(o + 0x28), v);
  int sel = 1;
  if (PTR(o, 0x80)) {
    s32 lead[3];
    cp3(lead, Turret_LeadPoint_(o, v));
    for (int k = 0; k < 3; k++) I32(o, 0x84 + 4 * k) = lead[k] - I32(o, 0x28 + 4 * k);
    Vec3_MulMatrix((s32 *)(o + 0x84), mat);
    if (!U8(o, 0xb0) && !U8(PTR(o, 0x80), 0xc5)) {
      sel = 0;
      s32 yaw = SHL(Turret_TurnStep_(I32(o, 0x84) >> 8, I32(o, 0x88) >> 8), 8);
      s32 mx = g_FrameTime * 180;
      if (mx < yaw) yaw = mx;
      if (I32(o, 0x8c) > 0 && I32(o, 0x88) > 0) {
        u8 *g = PTR(o, 0x94);
        s32 pd = *Vec3_Pitch((s32 *)(o + 0x84), &tmp) - I32(g, 0x94);
        if (mx < pd) pd = mx;
        I32(PTR(o, 0x94), 0x94) += pd;
        s32 len = *Vec3_Length((s32 *)(o + 0x84), &tmp);
        I32(o, 0xb4) = len;
        if (I32(o, 0x8c) >= FM(I32(o, 0xc4), len)) {
          s32 ay = yaw < 0 ? -yaw : yaw, ap = pd < 0 ? -pd : pd;
          if (ay <= 0x500 && ap <= 0x500) {
            U8(PTR(o, 0x94), 0xb5) = 1;
            if (PTR(o, 0x80) != g_Player && crt_rand() % 2) U8(PTR(o, 0x94), 0xb5) = 0;
          }
        }
      }
      Matrix3_Yaw(mat, &yaw);
      s32 a = I32(o, 0xa0) + yaw;
      if (a > 0xb400) a -= 0x16800;
      else if (a < -0xb400) a += 0x16800;
      I32(o, 0xa0) = a;
    }
  }
  if (sel) Turret_SelectTarget_(o);
  gun = PTR(o, 0x94);
  ((void(__fastcall *)(u8 *))VT(gun)[2])(gun);
  return 1;
}
/* 0042f610 Turret_Draw is frame.c's */
/* 0042f630: the nearest enemy fighter in the aiming cone, else nothing */
void __fastcall Turret_SelectTarget(u8 *o) {
  u8 *best = 0, *cur = 0;
  s32 bestd = -0x500;
  u8 found = 0;
  for (s32 n = ObjectList_Count(g_Objects); n > 0; n--) {
    u8 *P32 it = cur, *x;
    if (cur && PTR(cur, 0x10)) x = PTR(cur, 0x10);
    else x = ObjectList_Next(g_Objects, &it);
    cur = x;
    if (!((s32(__fastcall *)(u8 *))VT(x)[3])(x)) continue;
    if (((s32(__fastcall *)(u8 *))VT(x)[7])(x) != 0x28) continue;
    s32 side = I32(x, 0x70);
    if (side + I32(PTR(o, 0x74), 0x70) != 0 || !side || U8(x, 0xc5)) continue;
    s32 d[3], tmp;
    for (int k = 0; k < 3; k++) d[k] = I32(x, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k);
    s32 len = *Vec3_Length(d, &tmp);
    s32 dot = *Vec3_DotTo(&tmp, d, (s32 *)(o + 0x4c));
    u8 vis = 0;
    if (dot >= 0 && dot >= FM(len, I32(o, 0xc4)) && !U8(x, 0xc5)) vis = 1;
    if (found != vis) { if (vis == 1) { best = x; found = 1; bestd = len; } }
    else if (bestd > len) { bestd = len; best = x; }
  }
  ObjRef_Set(o + 0x80, best);
}
u32 __cdecl Turret_TargetClass(void) { return 0x50; }                                              /* 0042f7c0 */
s32 __thiscall Turret_ImpactDamage(u8 *o, u8 *x) { (void)o; (void)x; return 0; }                   /* 0042f7d0 */
/* 0042f7e0: steps the target along its velocity until the shot could
   have travelled as far (out of reach after +0xac steps), then bisects
   (twice with the wide aiming cone, else once) */
s32 *__thiscall Turret_LeadPoint(u8 *o, s32 *out) {
  s32 speed = I32(o, 0xa8), iters = I32(o, 0xac), bis = g_AutoAim + 1;
  u8 *t = PTR(o, 0x80);
  s32 d[3], tmp, cur[3], prev[3] = {speed, 0, 0}, mid[3], res[3];
  for (int k = 0; k < 3; k++) d[k] = I32(t, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k);
  U8(o, 0xb0) = 0;
  s32 len = *Vec3_Length(d, &tmp);
  cp3(cur, (s32 *)(t + 0x28));
  s32 trav = 0;
  while (trav < len) {
    trav += speed;
    cp3(prev, cur);
    t = PTR(o, 0x80);
    for (int k = 0; k < 3; k++) cur[k] += I32(t, 0x58 + 4 * k);
    for (int k = 0; k < 3; k++) d[k] = cur[k] - I32(o, 0x28 + 4 * k);
    len = *Vec3_Length(d, &tmp);
    if (--iters < 0) { U8(o, 0xb0) = 1; break; }
  }
  trav -= speed;
  if (U8(o, 0xb0)) { res[0] = res[1] = res[2] = 0; }
  else {
    for (; bis; bis--) {
      speed >>= 1;
      for (int k = 0; k < 3; k++) mid[k] = (prev[k] + cur[k]) >> 1;
      trav += speed;
      for (int k = 0; k < 3; k++) d[k] = mid[k] - I32(o, 0x28 + 4 * k);
      len = *Vec3_Length(d, &tmp);
      if (trav < len) cp3(prev, mid);
      else { cp3(cur, mid); trav -= speed; }
    }
    for (int k = 0; k < 3; k++) res[k] = (prev[k] + cur[k]) >> 1;
  }
  cp3(out, res);
  return out;
}
void __fastcall Turret_dtor(u8 *o) {                                                              /* 0042fa70 */
  *(u32 *)o = VT_TURRET;
  u8 *g = PTR(o, 0x94);
  if (g) ((void(__thiscall *)(u8 *, u32))VT(g)[0])(g, 1);
  PTR(o, 0x94) = 0;
  ObjRef_Clear(o + 0x80);
  Mobile_dtor(o);
}

/* ---- the turret's gun */
void __thiscall TurretGunType_LoadData(u8 *t, u8 *iff) {                                          /* 0042fab0 */
  ObjectType_LoadBase(t, iff);
  if (!IffFile_FindChunk(iff, 0x41544144, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2bb4, iff); FatalError(g_ErrorMsg); return; }
  if (I32(iff, 0x90) == 0x18) { File_Read(iff, t + 0x38, 0x18); return; }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a3150, iff);
  FatalError(g_ErrorMsg);
}
u8 *__thiscall TurretGunType_Create(u8 *t) {                                                      /* 0042fb40 */
  u8 *o = op_new(0xb8);
  if (!o) return 0;
  Resource_ctor(o);
  Matrix3_ctor(o + 0x34);
  *(u32 *)o = VT_RESOBJ;
  Object_ctor(o);
  PTR(o, 0x74) = 0;
  *(u32 *)o = VT_MOBILE;
  Mobile_ctor(o);
  I32(o, 0x9c) = 0; I32(o, 0xa0) = 0; U8(o, 0xa4) = 0;
  *(u32 *)o = VT_TURRETGUN;
  TurretGun_Init_(o, t);
  return o;
}
u8 *__thiscall TurretGun_DeletingDtor(u8 *o, u8 flags) {                                          /* 0042fbc0 */
  TurretGun_dtor_(o);
  if (flags & 1) op_delete(o);
  return o;
}
u32 __cdecl TurretGunType_ClassId(void) { return 0x50; }                                           /* 0042fbe0 */
u8 __thiscall TurretGunType_OnHit(u8 *t, u8 *a, u8 *b, u32 c) { (void)t; (void)a; (void)b; (void)c; return 1; }  /* 0042fbf0 */
void __fastcall TurretGun_Clear(u8 *o) {                                                          /* 0042fc00 */
  PTR(o, 0x24) = 0;
  ObjRef_Set(o + 0x74, 0);
  for (int k = 0x7c; k <= 0x98; k += 4) I32(o, k) = 0;
  I32(o, 0xa8) = 0; I32(o, 0xac) = 0; I32(o, 0xb0) = 0;
  U8(o, 0xb4) = 0; U8(o, 0xb5) = 0;
}
void __thiscall TurretGun_Init(u8 *o, u8 *t) {                                                    /* 0042fc70 */
  TurretGun_Clear_(o);
  PTR(o, 0x24) = t;
  cp3((s32 *)(o + 0x7c), (s32 *)(t + 0x38));
  cp3((s32 *)(o + 0x88), (s32 *)(t + 0x44));
}
/* 0042fcc0: rides the turret; fires when told to and the refire timer is out */
u8 __fastcall TurretGun_Update(u8 *o) {
  Matrix3_Copy(o + 0x34, PTR(o, 0x74) + 0x34);
  Matrix3_Pitch(o + 0x34, (s32 *)(o + 0x94));
  cp3((s32 *)(o + 0x28), (s32 *)(PTR(o, 0x74) + 0x28));
  if (I32(o, 0xb0) >= 0) { I32(o, 0xb0) -= g_FrameTime; return 1; }
  if (U8(o, 0xb5)) { TurretGun_Fire_(o); I32(o, 0xb0) = I32(o, 0xac); }
  return 1;
}
/* 0042fd40: a shot from the next muzzle, either a guided one (aimed at
   the ship's target, sound 0xdeaf002c) or a plain bolt along the gun */
void __fastcall TurretGun_Fire(u8 *o) {
  u8 *s, *r;
  if (!U8(o, 0xb6)) {
    s = Object_Spawn((const char *)(o + 0x9c));
    Matrix3_Copy(s + 0x34, o + 0x34);
    cp3((s32 *)(s + 0x28), (s32 *)(o + (U8(o, 0xb4) ? 0x7c : 0x88)));
    U8(o, 0xb4) ^= 1;
    Vec3_MulMatrixT((s32 *)(s + 0x28), o + 0x34);
    for (int k = 0; k < 3; k++) I32(s, 0x28 + 4 * k) += I32(o, 0x28 + 4 * k);
    r = PTR(PTR(o, 0x74), 0x74);
    ObjRef_Set(s + 0x74, r);
    ObjRef_Clear((u8 *)&r);
    g_MissileLauncher = PTR(PTR(o, 0x74), 0x74);
    U8(s, 0x96) = 1;
    ObjRef_Set(s + 0x8c, PTR(PTR(o, 0x74), 0x80));
    I32(s, 0x70) = I32(PTR(o, 0x74), 0x70);
    ObjectList_Add(g_Objects, s);
    SoundBank_Play3D(g_SoundBank, 0xdeaf002c, I32(o, 0x28), I32(o, 0x2c), I32(o, 0x30));
    return;
  }
  s = Object_Spawn((const char *)(o + 0x9c));
  Matrix3_Copy(s + 0x34, o + 0x34);
  cp3((s32 *)(s + 0x58), (s32 *)(s + 0x40));
  for (int k = 0; k < 3; k++) I32(s, 0x58 + 4 * k) *= I32(o, 0xa8);
  I32(s, 0x70) = I32(PTR(PTR(o, 0x74), 0x74), 0x70);
  cp3((s32 *)(s + 0x28), (s32 *)(o + (U8(o, 0xb4) ? 0x7c : 0x88)));
  U8(o, 0xb4) ^= 1;
  Vec3_MulMatrixT((s32 *)(s + 0x28), o + 0x34);
  for (int k = 0; k < 3; k++) I32(s, 0x28 + 4 * k) += I32(o, 0x28 + 4 * k);
  r = PTR(PTR(o, 0x74), 0x74);
  ObjRef_Set(s + 0x74, r);
  ObjRef_Clear((u8 *)&r);
  ObjectList_Add(g_Objects, s);
  SoundBank_Play3D(g_SoundBank, 0xdeaf0021, I32(o, 0x28), I32(o, 0x2c), I32(o, 0x30));
}
u32 __cdecl TurretGun_TargetClass(void) { return 0x50; }                                           /* 0042ff30 */
s32 __thiscall TurretGun_ImpactDamage(u8 *o, u8 *x) { (void)o; (void)x; return 0; }                /* 0042ff40 */
void __fastcall TurretGun_dtor(u8 *o) { *(u32 *)o = VT_TURRETGUN; Mobile_dtor(o); }                /* 0042ff50 */
/* 0042ff60: the yaw step toward a target at (x, y) in turret space (y
   ahead): 80 degrees when behind, finer as it lines up */
s32 __cdecl Turret_TurnStep(s32 x, s32 y) {
  if (y < 0) return x < 0 ? 0x50 : -0x50;
  u8 neg = 0;
  s32 a = x, r = 0;
  if (a < 0) { a = -a; neg = 1; }
  if (SHL(a, 1) > y) r = -0x2d;
  else if (SHL(a, 2) > y) r = -0x1b;
  else if (SHL(a, 3) > y) r = -0xf;
  else if (SHL(a, 4) > y) r = -8;
  else if (SHL(a, 5) > y) r = -4;
  else if (SHL(a, 6) > y) r = -2;
  return neg ? -r : r;
}

/* ---- the fighter turret (a gunner seat on a fighter: 0xf0): Mobile;
   +0x74 parent ship, +0x7c active, +0x80 target ref, +0x84 target in
   turret space, +0x90/+0x9c muzzles (DATA 0x18 at +0x38), +0xa8 pitch,
   +0xb0 yaw, +0xb4 refire time, +0xb8 refire timer, +0xbc aiming cosine,
   +0xc0 range, +0xc4 shot speed, +0xcc shot type name, +0xd5 muzzle
   toggle, +0xd8 the gunner's input (+4 buttons, +0xc/+0x10 stick) when
   the player mans it (parent +0xe8), +0xdc pitch limit (deg; yaw keeps
   out of the front), +0xe0 sound, +0xe4 mount offset */
#define FTurret_Init_ ORIG(0x00449810, void(__thiscall *)(u8 *, u8 *))
#define FTurret_SelectTarget_ ORIG(0x00449ca0, void(__fastcall *)(u8 *))
#define FTurret_InArc_ ORIG(0x00449d70, u8(__thiscall *)(u8 *, u8 *))
#define FTurret_dtor_ ORIG(0x00449e70, void(__fastcall *)(u8 *))
#define Turret_FireGun_ ORIG(0x00449ea0, void(__fastcall *)(u8 *))
#define FTurret_TurnStep_ ORIG(0x00449fd0, s32(__cdecl *)(s32, s32))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, void(__fastcall *)(u8 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define VT_FTURRET 0x0049ce40

void __thiscall FighterTurretType_LoadData(u8 *t, u8 *iff) {                                      /* 004496c0 */
  ObjectType_LoadBase(t, iff);
  if (!IffFile_FindChunk(iff, 0x41544144, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2bb4, iff); FatalError(g_ErrorMsg); return; }
  if (I32(iff, 0x90) == 0x18) { File_Read(iff, t + 0x38, 0x18); return; }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a4000, iff);
  FatalError(g_ErrorMsg);
}
u8 *__thiscall FighterTurretType_Create(u8 *t) {                                                  /* 00449750 */
  u8 *o = op_new(0xf0);
  if (!o) return 0;
  Resource_ctor(o);
  Matrix3_ctor(o + 0x34);
  *(u32 *)o = VT_RESOBJ;
  Object_ctor(o);
  PTR(o, 0x74) = 0;
  *(u32 *)o = VT_MOBILE;
  Mobile_ctor(o);
  PTR(o, 0x80) = 0; PTR(o, 0xc8) = 0;
  I32(o, 0xcc) = 0; I32(o, 0xd0) = 0; U8(o, 0xd4) = 0;
  *(u32 *)o = VT_FTURRET;
  FTurret_Init_(o, t);
  return o;
}
u8 *__thiscall FighterTurret_DeletingDtor(u8 *o, u8 flags) {                                      /* 004497d0 */
  FTurret_dtor_(o);
  if (flags & 1) op_delete(o);
  return o;
}
u32 __cdecl FighterTurretType_ClassId(void) { return 0x6e; }                                       /* 004497f0 */
u8 __thiscall FighterTurretType_OnHit(u8 *t, u8 *a, u8 *b, u32 c) { (void)t; (void)a; (void)b; (void)c; return 1; }  /* 00449800 */
void __thiscall FighterTurret_Init(u8 *o, u8 *t) {                                                /* 00449810 */
  PTR(o, 0x24) = t;
  ObjRef_Set(o + 0x80, 0);
  I32(o, 0xb0) = 0; I32(o, 0xc0) = 0; U8(o, 0x7c) = 1; I32(o, 0xa8) = 0;
  cp3((s32 *)(o + 0x90), (s32 *)(t + 0x38));
  cp3((s32 *)(o + 0x9c), (s32 *)(t + 0x44));
  U8(o, 0x7d) = 0; U8(o, 0xd5) = 0;
}
static s32 ft_wrap(s32 a) { return a > 0xb400 ? a - 0x16800 : a < -0xb400 ? a + 0x16800 : a; }
static s32 ft_stick(s32 v) { return (s32)((u32)SHL(SHL(v, 8) >> 4, 3) * 15u); }
/* 00449890: rides the parent; the player's gunner turns it with the stick
   (15 deg/s per unit) inside its limits and fires with the trigger, else
   it tracks the nearest target in its arc and fires half the time when
   within 2 degrees */
u8 __fastcall FighterTurret_Update(u8 *o) {
  if (I32(o, 0xb8) >= 0) I32(o, 0xb8) -= g_FrameTime;
  u8 *mat = o + 0x34;
  Matrix3_Copy(mat, PTR(o, 0x74) + 0x34);
  s32 off[3], v[3], tmp;
  cp3(off, (s32 *)(o + 0xe4));
  Vec3_MulMatrixT(off, PTR(o, 0x74) + 0x34);
  u8 *p = PTR(o, 0x74);
  for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) = I32(p, 0x28 + 4 * k) + off[k];
  if (U8(p, 0xe8)) {
    u8 *in = PTR(o, 0xd8);
    s32 pd = FM(ft_stick(I32(in, 0xc)), g_FrameTime);
    s32 yd = FM(ft_stick(I32(PTR(o, 0xd8), 0x10)), g_FrameTime);
    s32 pitch = I32(o, 0xa8) + pd, yaw = I32(o, 0xb0) + yd, lim = I32(o, 0xdc);
    I32(o, 0xa8) = pitch; I32(o, 0xb0) = yaw;
    s32 e = SHL(lim, 8);
    if (e < pitch) I32(o, 0xa8) = e;
    else if (-e > pitch) I32(o, 0xa8) = -e;
    e = SHL(0xb4 - lim, 8);
    if (e > yaw && yaw >= 0) I32(o, 0xb0) = e;
    else { e = SHL(lim - 0xb4, 8); if (e < yaw && yaw <= 0) I32(o, 0xb0) = e; }
    Matrix3_Yaw(mat, (s32 *)(o + 0xb0));
    Matrix3_Pitch(mat, (s32 *)(o + 0xa8));
    I32(o, 0xb0) = ft_wrap(I32(o, 0xb0));
    if (I32(o, 0xb8) < 0 && (U8(PTR(o, 0xd8), 4) & 1)) Turret_FireGun_(o);
    return 1;
  }
  Matrix3_Yaw(mat, (s32 *)(o + 0xb0));
  Matrix3_Pitch(mat, (s32 *)(o + 0xa8));
  u8 *t = PTR(o, 0x80);
  if (!t) { FTurret_SelectTarget_(o); return 1; }
  for (int k = 0; k < 3; k++) I32(o, 0x84 + 4 * k) = I32(t, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k);
  p = PTR(o, 0x74);
  for (int k = 0; k < 3; k++) I32(o, 0x84 + 4 * k) -= I32(p, 0x58 + 4 * k);
  cp3(v, (s32 *)(o + 0x84));
  Vec3_MulMatrix((s32 *)(o + 0x84), mat);
  s32 dist = Vec3_ApproxLength(I32(o, 0x84), I32(o, 0x88), I32(o, 0x8c)) >> 8;
  if (I32(o, 0xc0) <= dist || !FTurret_InArc_(o, PTR(o, 0x80))) { FTurret_SelectTarget_(o); return 1; }
  s32 pd = FM(*Vec3_Pitch((s32 *)(o + 0x84), &tmp), g_FrameTime);
  s32 yaw = FTurret_TurnStep_(I32(o, 0x84) >> 8, I32(o, 0x88) >> 8) * g_FrameTime;
  Matrix3_Yaw(mat, &yaw);
  Matrix3_Pitch(mat, &pd);
  I32(o, 0xa8) += pd;
  I32(o, 0xb0) = ft_wrap(I32(o, 0xb0) + yaw);
  if (I32(o, 0xb8) < 0) {
    s32 ay = yaw < 0 ? -yaw : yaw, ap = pd < 0 ? -pd : pd;
    if (ay < 0x200 && ap < 0x200) {
      cp3((s32 *)(o + 0x40), v);
      Matrix3_Orthonormalize(mat);
      if (crt_rand() % 2 == 0) Turret_FireGun_(o);
    }
  }
  return 1;
}
/* 00449c80 FighterTurret_Draw is frame.c's */
/* 00449ca0: the nearest enemy (or, for a neutral, neutral) fighter in the arc */
void __fastcall FighterTurret_SelectTarget(u8 *o) {
  u8 *best = 0, *cur = 0;
  s32 bestd = 0x3ffffffb;
  for (s32 n = ObjectList_Count(g_Objects); n > 0; n--) {
    u8 *P32 it = cur, *x;
    if (cur && PTR(cur, 0x10)) x = PTR(cur, 0x10);
    else x = ObjectList_Next(g_Objects, &it);
    cur = x;
    if (!((s32(__fastcall *)(u8 *))VT(x)[3])(x)) continue;
    if (((s32(__fastcall *)(u8 *))VT(x)[7])(x) != 0x28) continue;
    if (I32(PTR(o, 0x74), 0x70) + I32(x, 0x70) != 0) continue;
    if (!FTurret_InArc_(o, x)) continue;
    s32 d = Vec3_ApproxLength(I32(x, 0x28) - I32(o, 0x28), I32(x, 0x2c) - I32(o, 0x2c), I32(x, 0x30) - I32(o, 0x30)) >> 8;
    if (d < bestd) { best = x; bestd = d; }
  }
  ObjRef_Set(o + 0x80, best);
}
/* 00449d70: inside the cone around the parent's down axis (-row 1) and not cloaked */
u8 __thiscall FighterTurret_InArc(u8 *o, u8 *x) {
  if (!x) return 0;
  s32 d[3], n[3], tmp;
  for (int k = 0; k < 3; k++) d[k] = I32(x, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k);
  u8 *p = PTR(o, 0x74);
  for (int k = 0; k < 3; k++) n[k] = -I32(p, 0x40 + 4 * k);
  s32 dot = *Vec3_DotTo(&tmp, d, n);
  if (dot < 0) return 0;
  s32 len = *Vec3_Length(d, &tmp);
  if (dot < FM(len, I32(o, 0xbc))) return 0;
  return !U8(x, 0xc5);
}
u32 __cdecl FighterTurret_TargetClass(void) { return 0x6e; }                                       /* 00449e50 */
s32 __thiscall FighterTurret_ImpactDamage(u8 *o, u8 *x) { (void)o; (void)x; return 0; }            /* 00449e60 */
void __fastcall FighterTurret_dtor(u8 *o) {                                                       /* 00449e70 */
  *(u32 *)o = VT_FTURRET;
  ObjRef_Clear(o + 0xc8);
  ObjRef_Clear(o + 0x80);
  Mobile_dtor(o);
}
/* 00449ea0: a bolt from the next muzzle along the turret, with the
   parent's velocity added */
void __fastcall Turret_FireGun(u8 *o) {
  u8 *s = Object_Spawn((const char *)(o + 0xcc));
  Matrix3_Copy(s + 0x34, o + 0x34);
  cp3((s32 *)(s + 0x58), (s32 *)(s + 0x40));
  for (int k = 0; k < 3; k++) I32(s, 0x58 + 4 * k) = I32(o, 0xc4) * I32(s, 0x58 + 4 * k);
  u8 *p = PTR(o, 0x74);
  for (int k = 0; k < 3; k++) I32(s, 0x58 + 4 * k) += I32(p, 0x58 + 4 * k);
  I32(s, 0x70) = I32(PTR(o, 0x74), 0x70);
  cp3((s32 *)(s + 0x28), (s32 *)(o + (U8(o, 0xd5) ? 0x90 : 0x9c)));
  U8(o, 0xd5) ^= 1;
  Vec3_MulMatrixT((s32 *)(s + 0x28), o + 0x34);
  for (int k = 0; k < 3; k++) I32(s, 0x28 + 4 * k) += I32(o, 0x28 + 4 * k);
  u8 *r = PTR(o, 0x74);
  ObjRef_Set(s + 0x74, r);
  ObjRef_Clear((u8 *)&r);
  ObjectList_Add(g_Objects, s);
  I32(o, 0xb8) = I32(o, 0xb4);
  SoundBank_Play3D(g_SoundBank, 0xdeaf0016u + U8(o, 0xe0), I32(o, 0x28), I32(o, 0x2c), I32(o, 0x30));
}
/* 00449fd0: as Turret_TurnStep with coarser steps */
s32 __cdecl FighterTurret_TurnStep(s32 x, s32 y) {
  if (y < 0) return x < 0 ? 0x50 : -0x50;
  u8 neg = 0;
  s32 a = x, r = 0;
  if (a < 0) { a = -a; neg = 1; }
  if (SHL(a, 1) > y) r = -0x50;
  else if (SHL(a, 2) > y) r = -0x28;
  else if (SHL(a, 3) > y) r = -0x14;
  else if (SHL(a, 4) > y) r = -0xa;
  else if (SHL(a, 5) > y) r = -5;
  else if (SHL(a, 6) > y) r = -2;
  return neg ? -r : r;
}

/* ---- the ground turret (0xa4): Mobile; +0x74 owner ref, +0x7c target
   ref, +0x80 target in turret space, +0x8c its gun, +0x90 its base,
   +0x94 (DATA +0x57), +0x98 range, +0x9c aiming cosine, +0xa0 place the
   gun and base on the next update. GroundTurretType DATA (0x28 at
   +0x38): +0x38 gun type, +0x41 base type, +0x4a shot type, +0x53 gun
   height, +0x57, +0x5b aiming cone (deg), +0x5f fires bolts (else
   missiles). GroundTurretGun (0xb4): +0x74 the turret ref, +0x7c/+0x88
   muzzles (DATA 0x18 at +0x38), +0x94 elevation, +0x98 shot type name,
   +0xa4 bolt speed, +0xa8 refire time, +0xac refire timer, +0xb0 muzzle
   toggle, +0xb1 fire, +0xb2 fires bolts. GroundTurretBase (0x7c): inert. */
#define GTurret_Clear_ ORIG(0x00423480, void(__fastcall *)(u8 *))
#define GTurret_Init_ ORIG(0x004234d0, void(__thiscall *)(u8 *, u8 *))
#define GTurret_SelectTarget_ ORIG(0x004236c0, void(__fastcall *)(u8 *))
#define GTurret_dtor_ ORIG(0x00423840, void(__fastcall *)(u8 *))
#define GTurret_PlaceGun_ ORIG(0x00423890, void(__fastcall *)(u8 *))
#define GTurretGun_Clear_ ORIG(0x00423a90, void(__fastcall *)(u8 *))
#define GTurretGun_Init_ ORIG(0x00423af0, void(__thiscall *)(u8 *, u8 *))
#define GTurretGun_Fire_ ORIG(0x00423bb0, void(__fastcall *)(u8 *))
#define GTurretGun_dtor_ ORIG(0x00423dc0, void(__fastcall *)(u8 *))
#define GTurretBase_Clear_ ORIG(0x00423e80, void(__fastcall *)(u8 *))
#define GTurretBase_Init_ ORIG(0x00423e90, void(__thiscall *)(u8 *, u8 *))
#define GTurretBase_dtor_ ORIG(0x00423ee0, void(__fastcall *)(u8 *))
#define GTurret_TurnStep_ ORIG(0x00423ef0, s32(__cdecl *)(s32, s32))
#define Cache_Preload ORIG(0x00456100, void(__thiscall *)(u8 *, const char *))
#define ObjectType_Load ORIG(0x004555d0, u8 *(__thiscall *)(u8 *, const char *, s32))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define Angle_Cos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define g_TypeCache ((u8 *)0x004ab360)
#define VT_GTURRET 0x0049bd68
#define VT_GTURRETGUN 0x0049bd98
#define VT_GTURRETBASE 0x0049bdc8

void __thiscall GroundTurretType_LoadData(u8 *t, u8 *iff) {                                       /* 004231b0 */
  ObjectType_LoadBase(t, iff);
  if (!IffFile_FindChunk(iff, 0x41544144, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2bb4, iff); FatalError(g_ErrorMsg); return; }
  if (I32(iff, 0x90) == 0x28) {
    File_Read(iff, t + 0x38, 0x28);
    Cache_Preload(g_TypeCache, (const char *)(t + 0x38));
    Cache_Preload(g_TypeCache, (const char *)(t + 0x41));
    return;
  }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a2bdc, iff);
  FatalError(g_ErrorMsg);
}
/* 00423260: the turret with its gun and base (no check that the
   allocation succeeded, as in the original) */
u8 *__thiscall GroundTurretType_Create(u8 *t) {
  u8 *o = op_new(0xa4);
  if (o) {
    Resource_ctor(o);
    Matrix3_ctor(o + 0x34);
    *(u32 *)o = VT_RESOBJ;
    Object_ctor(o);
    PTR(o, 0x74) = 0;
    *(u32 *)o = VT_MOBILE;
    Mobile_ctor(o);
    PTR(o, 0x7c) = 0;
    *(u32 *)o = VT_GTURRET;
    GTurret_Init_(o, t);
  }
  PTR(o, 0x90) = Object_Spawn((const char *)(t + 0x38));
  PTR(o, 0x8c) = Object_Spawn((const char *)(t + 0x41));
  I32(o, 0x94) = I32(t, 0x57);
  crt_strncpy((char *)(o + 4), (const char *)0x004a2c20, 8);
  U8(o, 0xc) = 0;
  u8 *nm = PTR(o, 0x8c) + 4;
  crt_strncpy((char *)nm, (const char *)0x004a2c18, 8);
  nm[8] = 0;
  u8 *g = PTR(o, 0x8c);
  U8(g, 0xb2) = U8(t, 0x5f) ? 1 : 0;
  u8 *st = ObjectType_Load(g_TypeCache, (const char *)(t + 0x4a), 1);
  nm = PTR(o, 0x8c) + 0x98;
  crt_strncpy((char *)nm, (const char *)(t + 0x4a), 8);
  nm[8] = 0;
  if (U8(t, 0x5f)) {
    I32(PTR(o, 0x8c), 0xa4) = I32(st, 0x4b);
    I32(PTR(o, 0x8c), 0xac) = I32(st, 0x53);
    I32(PTR(o, 0x8c), 0xa8) = I32(st, 0x53);
    I32(o, 0x98) = (I32(st, 0x4f) >> 8) * I32(st, 0x4b);
  } else {
    I32(PTR(o, 0x8c), 0xac) = I32(st, 0x53);
    I32(PTR(o, 0x8c), 0xa8) = I32(st, 0x53);
    I32(o, 0x98) = 0xfa0;
  }
  s32 ang = SHL(I32(t, 0x5b), 8), c;
  I32(o, 0x9c) = *Angle_Cos(&c, &ang);
  return o;
}
u8 *__thiscall GroundTurret_DeletingDtor(u8 *o, u8 flags) {                                       /* 00423440 */
  GTurret_dtor_(o);
  if (flags & 1) op_delete(o);
  return o;
}
u32 __cdecl GroundTurretType_ClassId(void) { return 0x96; }                                        /* 00423460 */
u8 __thiscall GroundTurretType_OnHit(u8 *t, u8 *a, u8 *b, u32 c) { (void)t; (void)a; (void)b; (void)c; return 1; }  /* 00423470 */
void __fastcall GroundTurret_Clear(u8 *o) {                                                       /* 00423480 */
  PTR(o, 0x24) = 0;
  ObjRef_Set(o + 0x74, 0);
  ObjRef_Set(o + 0x7c, 0);
  PTR(o, 0x8c) = 0; PTR(o, 0x90) = 0; I32(o, 0x94) = 0; I32(o, 0x98) = 0;
  U8(o, 0xa0) = 1;
  I32(o, 0x9c) = 0;
}
void __thiscall GroundTurret_Init(u8 *o, u8 *t) { GTurret_Clear_(o); PTR(o, 0x24) = t; }          /* 004234d0 */
/* 004234f0: leads the target by one frame of its velocity, yaws toward it
   and elevates the gun; fires within 5 degrees */
u8 __fastcall GroundTurret_Update(u8 *o) {
  U8(PTR(o, 0x8c), 0xb1) = 0;
  if (U8(o, 0xa0)) { GTurret_PlaceGun_(o); U8(o, 0xa0) = 0; }
  u8 *t = PTR(o, 0x7c);
  if (!t) GTurret_SelectTarget_(o);
  else {
    for (int k = 0; k < 3; k++) I32(o, 0x80 + 4 * k) = I32(t, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k) + I32(t, 0x58 + 4 * k);
    Vec3_MulMatrix((s32 *)(o + 0x80), o + 0x34);
    s32 dist = Vec3_ApproxLength(I32(o, 0x80), I32(o, 0x84), I32(o, 0x88)) >> 8;
    if (I32(o, 0x98) <= dist) GTurret_SelectTarget_(o);
    else {
      s32 yaw = GTurret_TurnStep_(I32(o, 0x80) >> 8, I32(o, 0x84) >> 8) * g_FrameTime;
      if (I32(o, 0x88) > 0 && I32(o, 0x84) > 0) {
        s32 tmp;
        s32 pd = FM(*Vec3_Pitch((s32 *)(o + 0x80), &tmp) - I32(PTR(o, 0x8c), 0x94), g_FrameTime);
        I32(PTR(o, 0x8c), 0x94) += pd;
        if (I32(o, 0x88) >= I32(o, 0x9c) * dist) {
          s32 ay = yaw < 0 ? -yaw : yaw, ap = pd < 0 ? -pd : pd;
          if (ay <= 0x500 && ap <= 0x500) U8(PTR(o, 0x8c), 0xb1) = 1;
        }
      }
      Matrix3_Yaw(o + 0x34, &yaw);
    }
  }
  u8 *g = PTR(o, 0x8c);
  ((void(__fastcall *)(u8 *))VT(g)[2])(g);
  return 1;
}
/* 004236a0 GroundTurret_Draw is frame.c's */
/* 004236c0: the last enemy fighter in the cone, else the nearest one
   nearer than a visible one found earlier (as in the original) */
void __fastcall GroundTurret_SelectTarget(u8 *o) {
  u8 *best = 0, *cur = 0;
  s32 bestd = -0x500;
  for (s32 n = ObjectList_Count(g_Objects); n > 0; n--) {
    u8 *P32 it = cur, *x;
    if (cur && PTR(cur, 0x10)) x = PTR(cur, 0x10);
    else x = ObjectList_Next(g_Objects, &it);
    cur = x;
    if (!((s32(__fastcall *)(u8 *))VT(x)[3])(x)) continue;
    if (((s32(__fastcall *)(u8 *))VT(x)[7])(x) != 0x28) continue;
    if (I32(PTR(o, 0x74), 0x70) + I32(x, 0x70) != 0 || U8(x, 0xc5)) continue;
    s32 d[3], tmp;
    for (int k = 0; k < 3; k++) d[k] = I32(x, 0x28 + 4 * k) - I32(o, 0x28 + 4 * k);
    s32 len = *Vec3_Length(d, &tmp);
    s32 dot = *Vec3_DotTo(&tmp, d, (s32 *)(o + 0x4c));
    if (dot >= 0 && FM(len, I32(o, 0x9c)) <= dot) { bestd = len; best = x; }
    else if (bestd > len) { bestd = len; best = x; }
  }
  ObjRef_Set(o + 0x7c, best);
}
u32 __cdecl GroundTurret_TargetClass(void) { return 0x96; }                                        /* 00423820 */
s32 __thiscall GroundTurret_ImpactDamage(u8 *o, u8 *x) { (void)o; (void)x; return 0; }             /* 00423830 */
void __fastcall GroundTurret_dtor(u8 *o) {                                                        /* 00423840 */
  *(u32 *)o = VT_GTURRET;
  u8 *g = PTR(o, 0x8c);
  if (g) ((void(__thiscall *)(u8 *, u32))VT(g)[0])(g, 1);
  PTR(o, 0x8c) = 0;
  g = PTR(o, 0x90);
  if (g) ((void(__thiscall *)(u8 *, u32))VT(g)[0])(g, 1);
  PTR(o, 0x90) = 0;
  ObjRef_Clear(o + 0x7c);
  Mobile_dtor(o);
}
/* 00423890: the base at the turret, the turret raised by the gun height,
   the gun on top. The original leaves the offset's y uninitialised (a
   stack leftover); 0 here. */
void __fastcall GroundTurret_PlaceGun(u8 *o) {
  u8 *b = PTR(o, 0x90);
  cp3((s32 *)(b + 0x28), (s32 *)(o + 0x28));
  Matrix3_Copy(PTR(o, 0x90) + 0x34, o + 0x34);
  s32 v[3] = {0, 0, I32(PTR(o, 0x24), 0x53)};
  Vec3_MulMatrixT(v, o + 0x34);
  for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) += v[k];
  cp3((s32 *)(PTR(o, 0x8c) + 0x28), (s32 *)(o + 0x28));
  Matrix3_Copy(PTR(o, 0x8c) + 0x34, o + 0x34);
}

void __thiscall GroundTurretGunType_LoadData(u8 *t, u8 *iff) {                                    /* 00423940 */
  ObjectType_LoadBase(t, iff);
  if (!IffFile_FindChunk(iff, 0x41544144, 0)) { crt_sprintf(g_ErrorMsg, (const char *)0x004a2bb4, iff); FatalError(g_ErrorMsg); return; }
  if (I32(iff, 0x90) == 0x18) { File_Read(iff, t + 0x38, 0x18); return; }
  crt_sprintf(g_ErrorMsg, (const char *)0x004a2c28, iff);
  FatalError(g_ErrorMsg);
}
u8 *__thiscall GroundTurretGunType_Create(u8 *t) {                                                /* 004239d0 */
  u8 *o = op_new(0xb4);
  if (!o) return 0;
  Resource_ctor(o);
  Matrix3_ctor(o + 0x34);
  *(u32 *)o = VT_RESOBJ;
  Object_ctor(o);
  PTR(o, 0x74) = 0;
  *(u32 *)o = VT_MOBILE;
  Mobile_ctor(o);
  I32(o, 0x98) = 0; I32(o, 0x9c) = 0; U8(o, 0xa0) = 0;
  *(u32 *)o = VT_GTURRETGUN;
  GTurretGun_Init_(o, t);
  return o;
}
u8 *__thiscall GroundTurretGun_DeletingDtor(u8 *o, u8 flags) {                                    /* 00423a50 */
  GTurretGun_dtor_(o);
  if (flags & 1) op_delete(o);
  return o;
}
u32 __cdecl GroundTurretGunType_ClassId(void) { return 0x96; }                                     /* 00423a70 */
u8 __thiscall GroundTurretGunType_OnHit(u8 *t, u8 *a, u8 *b, u32 c) { (void)t; (void)a; (void)b; (void)c; return 1; }  /* 00423a80 */
void __fastcall GroundTurretGun_Clear(u8 *o) {                                                    /* 00423a90 */
  PTR(o, 0x24) = 0;
  ObjRef_Set(o + 0x74, 0);
  for (int k = 0x7c; k <= 0x94; k += 4) I32(o, k) = 0;
  I32(o, 0xa4) = 0; I32(o, 0xa8) = 0; I32(o, 0xac) = 0;
  U8(o, 0xb0) = 0; U8(o, 0xb1) = 0;
}
void __thiscall GroundTurretGun_Init(u8 *o, u8 *t) {                                              /* 00423af0 */
  GTurretGun_Clear_(o);
  PTR(o, 0x24) = t;
  cp3((s32 *)(o + 0x7c), (s32 *)(t + 0x38));
  cp3((s32 *)(o + 0x88), (s32 *)(t + 0x44));
}
u8 __fastcall GroundTurretGun_Update(u8 *o) {                                                     /* 00423b40 */
  Matrix3_Copy(o + 0x34, PTR(o, 0x74) + 0x34);
  Matrix3_Pitch(o + 0x34, (s32 *)(o + 0x94));
  if (I32(o, 0xac) >= 0) { I32(o, 0xac) -= g_FrameTime; return 1; }
  if (U8(o, 0xb1)) { GTurretGun_Fire_(o); I32(o, 0xac) = I32(o, 0xa8); }
  return 1;
}
/* 00423bb0: a missile at the turret's target (sound 0xdeaf002c) or a bolt
   along the gun, from the next muzzle; neutral side */
void __fastcall GroundTurretGun_Fire(u8 *o) {
  u8 *s = Object_Spawn((const char *)(o + 0x98)), *r;
  Matrix3_Copy(s + 0x34, o + 0x34);
  int bolt = U8(o, 0xb2) != 0;
  if (bolt) {
    cp3((s32 *)(s + 0x58), (s32 *)(s + 0x40));
    for (int k = 0; k < 3; k++) I32(s, 0x58 + 4 * k) *= I32(o, 0xa4);
  }
  I32(s, 0x70) = 0;
  cp3((s32 *)(s + 0x28), (s32 *)(o + (U8(o, 0xb0) ? 0x7c : 0x88)));
  U8(o, 0xb0) ^= 1;
  Vec3_MulMatrixT((s32 *)(s + 0x28), o + 0x34);
  for (int k = 0; k < 3; k++) I32(s, 0x28 + 4 * k) += I32(o, 0x28 + 4 * k);
  r = PTR(PTR(o, 0x74), 0x74);
  ObjRef_Set(s + 0x74, r);
  ObjRef_Clear((u8 *)&r);
  if (!bolt) {
    g_MissileLauncher = PTR(PTR(o, 0x74), 0x74);
    U8(s, 0x96) = 1;
    ObjRef_Set(s + 0x8c, PTR(PTR(o, 0x74), 0x7c));
  }
  ObjectList_Add(g_Objects, s);
  SoundBank_Play3D(g_SoundBank, bolt ? 0xdeaf0021 : 0xdeaf002c, I32(o, 0x28), I32(o, 0x2c), I32(o, 0x30));
}
u32 __cdecl GroundTurretGun_TargetClass(void) { return 0x96; }                                     /* 00423da0 */
s32 __thiscall GroundTurretGun_ImpactDamage(u8 *o, u8 *x) { (void)o; (void)x; return 0; }          /* 00423db0 */
void __fastcall GroundTurretGun_dtor(u8 *o) { *(u32 *)o = VT_GTURRETGUN; Mobile_dtor(o); }         /* 00423dc0 */

void __thiscall GroundTurretBaseType_Load(u8 *t, u8 *iff) { ObjectType_LoadBase(t, iff); }        /* 00423dd0 */
u8 *__thiscall GroundTurretBaseType_Create(u8 *t) {                                               /* 00423de0 */
  u8 *o = op_new(0x7c);
  if (!o) return 0;
  Resource_ctor(o);
  Matrix3_ctor(o + 0x34);
  *(u32 *)o = VT_RESOBJ;
  Object_ctor(o);
  PTR(o, 0x74) = 0;
  *(u32 *)o = VT_MOBILE;
  Mobile_ctor(o);
  *(u32 *)o = VT_GTURRETBASE;
  GTurretBase_Init_(o, t);
  return o;
}
u8 *__thiscall GroundTurretBase_DeletingDtor(u8 *o, u8 flags) {                                   /* 00423e40 */
  GTurretBase_dtor_(o);
  if (flags & 1) op_delete(o);
  return o;
}
u32 __cdecl GroundTurretBaseType_ClassId(void) { return 0x96; }                                    /* 00423e60 */
u8 __thiscall GroundTurretBaseType_OnHit(u8 *t, u8 *a, u8 *b, u32 c) { (void)t; (void)a; (void)b; (void)c; return 1; }  /* 00423e70 */
void __fastcall GroundTurretBase_Clear(u8 *o) { (void)o; }                                         /* 00423e80 */
void __thiscall GroundTurretBase_Init(u8 *o, u8 *t) { GTurretBase_Clear_(o); PTR(o, 0x24) = t; }   /* 00423e90 */
u8 __fastcall GroundTurretBase_Update(u8 *o) { (void)o; return 1; }                                /* 00423eb0 */
u32 __cdecl GroundTurretBase_TargetClass(void) { return 0x96; }                                    /* 00423ec0 */
s32 __thiscall GroundTurretBase_ImpactDamage(u8 *o, u8 *x) { (void)o; (void)x; return 0; }         /* 00423ed0 */
void __fastcall GroundTurretBase_dtor(u8 *o) { *(u32 *)o = VT_GTURRETBASE; Mobile_dtor(o); }       /* 00423ee0 */
/* 00423ef0: the same steps as the fighter turret's */
s32 __cdecl GroundTurret_TurnStep(s32 x, s32 y) {
  if (y < 0) return x < 0 ? 0x50 : -0x50;
  u8 neg = 0;
  s32 a = x, r = 0;
  if (a < 0) { a = -a; neg = 1; }
  if (SHL(a, 1) > y) r = -0x50;
  else if (SHL(a, 2) > y) r = -0x28;
  else if (SHL(a, 3) > y) r = -0x14;
  else if (SHL(a, 4) > y) r = -0xa;
  else if (SHL(a, 5) > y) r = -5;
  else if (SHL(a, 6) > y) r = -2;
  return neg ? -r : r;
}

const Hook turret_hooks[] = {
  {0x00433ac0, (void *)DecoyType_LoadData, "DecoyType_LoadData"}, {0x00433b50, (void *)DecoyType_Create, "DecoyType_Create"},
  {0x00433bc0, (void *)Decoy_DeletingDtor, "Decoy_DeletingDtor"}, {0x00433be0, (void *)DecoyType_ClassId, "DecoyType_ClassId"},
  {0x00433bf0, (void *)DecoyType_dtor, "DecoyType_dtor"}, {0x00433c00, (void *)DecoyType_DeletingDtor, "DecoyType_DeletingDtor"},
  {0x00433c20, (void *)DecoyType_OnHit, "DecoyType_OnHit"}, {0x00433c30, (void *)Decoy_Clear, "Decoy_Clear"},
  {0x00433c50, (void *)Decoy_Init, "Decoy_Init"}, {0x00433ce0, (void *)Decoy_TargetClass, "Decoy_TargetClass"},
  {0x00433cf0, (void *)Decoy_Update, "Decoy_Update"}, {0x00433dd0, (void *)Decoy_ImpactDamage, "Decoy_ImpactDamage"},
  {0x00433df0, (void *)Decoy_dtor, "Decoy_dtor"},
  {0x0042f1c0, (void *)TurretType_Load, "TurretType_Load"}, {0x0042f1d0, (void *)TurretType_Create, "TurretType_Create"},
  {0x0042f240, (void *)Turret_DeletingDtor, "Turret_DeletingDtor"}, {0x0042f260, (void *)TurretType_ClassId, "TurretType_ClassId"},
  {0x0042f270, (void *)TurretType_OnHit, "TurretType_OnHit"}, {0x0042f280, (void *)Turret_Clear, "Turret_Clear"},
  {0x0042f300, (void *)Turret_Init, "Turret_Init"}, {0x0042f320, (void *)Turret_Think, "Turret_Think"},
  {0x0042f630, (void *)Turret_SelectTarget, "Turret_SelectTarget"},
  {0x0042f7c0, (void *)Turret_TargetClass, "Turret_TargetClass"}, {0x0042f7d0, (void *)Turret_ImpactDamage, "Turret_ImpactDamage"},
  {0x0042f7e0, (void *)Turret_LeadPoint, "Turret_LeadPoint"}, {0x0042fa70, (void *)Turret_dtor, "Turret_dtor"},
  {0x0042fab0, (void *)TurretGunType_LoadData, "TurretGunType_LoadData"}, {0x0042fb40, (void *)TurretGunType_Create, "TurretGunType_Create"},
  {0x0042fbc0, (void *)TurretGun_DeletingDtor, "TurretGun_DeletingDtor"}, {0x0042fbe0, (void *)TurretGunType_ClassId, "TurretGunType_ClassId"},
  {0x0042fbf0, (void *)TurretGunType_OnHit, "TurretGunType_OnHit"}, {0x0042fc00, (void *)TurretGun_Clear, "TurretGun_Clear"},
  {0x0042fc70, (void *)TurretGun_Init, "TurretGun_Init"}, {0x0042fcc0, (void *)TurretGun_Update, "TurretGun_Update"},
  {0x0042fd40, (void *)TurretGun_Fire, "TurretGun_Fire"}, {0x0042ff30, (void *)TurretGun_TargetClass, "TurretGun_TargetClass"},
  {0x0042ff40, (void *)TurretGun_ImpactDamage, "TurretGun_ImpactDamage"}, {0x0042ff50, (void *)TurretGun_dtor, "TurretGun_dtor"},
  {0x0042ff60, (void *)Turret_TurnStep, "Turret_TurnStep"},
  {0x004496c0, (void *)FighterTurretType_LoadData, "FighterTurretType_LoadData"}, {0x00449750, (void *)FighterTurretType_Create, "FighterTurretType_Create"},
  {0x004497d0, (void *)FighterTurret_DeletingDtor, "FighterTurret_DeletingDtor"}, {0x004497f0, (void *)FighterTurretType_ClassId, "FighterTurretType_ClassId"},
  {0x00449800, (void *)FighterTurretType_OnHit, "FighterTurretType_OnHit"}, {0x00449810, (void *)FighterTurret_Init, "FighterTurret_Init"},
  {0x00449890, (void *)FighterTurret_Update, "FighterTurret_Update"}, {0x00449ca0, (void *)FighterTurret_SelectTarget, "FighterTurret_SelectTarget"},
  {0x00449d70, (void *)FighterTurret_InArc, "FighterTurret_InArc"}, {0x00449e50, (void *)FighterTurret_TargetClass, "FighterTurret_TargetClass"},
  {0x00449e60, (void *)FighterTurret_ImpactDamage, "FighterTurret_ImpactDamage"}, {0x00449e70, (void *)FighterTurret_dtor, "FighterTurret_dtor"},
  {0x00449ea0, (void *)Turret_FireGun, "Turret_FireGun"}, {0x00449fd0, (void *)FighterTurret_TurnStep, "FighterTurret_TurnStep"},
  {0x004231b0, (void *)GroundTurretType_LoadData, "GroundTurretType_LoadData"},
  {0x00423260, (void *)GroundTurretType_Create, "GroundTurretType_Create"},
  {0x00423440, (void *)GroundTurret_DeletingDtor, "GroundTurret_DeletingDtor"},
  {0x00423460, (void *)GroundTurretType_ClassId, "GroundTurretType_ClassId"},
  {0x00423470, (void *)GroundTurretType_OnHit, "GroundTurretType_OnHit"},
  {0x00423480, (void *)GroundTurret_Clear, "GroundTurret_Clear"},
  {0x004234d0, (void *)GroundTurret_Init, "GroundTurret_Init"},
  {0x004234f0, (void *)GroundTurret_Update, "GroundTurret_Update"},
  {0x004236c0, (void *)GroundTurret_SelectTarget, "GroundTurret_SelectTarget"},
  {0x00423820, (void *)GroundTurret_TargetClass, "GroundTurret_TargetClass"},
  {0x00423830, (void *)GroundTurret_ImpactDamage, "GroundTurret_ImpactDamage"},
  {0x00423840, (void *)GroundTurret_dtor, "GroundTurret_dtor"},
  {0x00423890, (void *)GroundTurret_PlaceGun, "GroundTurret_PlaceGun"},
  {0x00423940, (void *)GroundTurretGunType_LoadData, "GroundTurretGunType_LoadData"},
  {0x004239d0, (void *)GroundTurretGunType_Create, "GroundTurretGunType_Create"},
  {0x00423a50, (void *)GroundTurretGun_DeletingDtor, "GroundTurretGun_DeletingDtor"},
  {0x00423a70, (void *)GroundTurretGunType_ClassId, "GroundTurretGunType_ClassId"},
  {0x00423a80, (void *)GroundTurretGunType_OnHit, "GroundTurretGunType_OnHit"},
  {0x00423a90, (void *)GroundTurretGun_Clear, "GroundTurretGun_Clear"},
  {0x00423af0, (void *)GroundTurretGun_Init, "GroundTurretGun_Init"},
  {0x00423b40, (void *)GroundTurretGun_Update, "GroundTurretGun_Update"},
  {0x00423bb0, (void *)GroundTurretGun_Fire, "GroundTurretGun_Fire"},
  {0x00423da0, (void *)GroundTurretGun_TargetClass, "GroundTurretGun_TargetClass"},
  {0x00423db0, (void *)GroundTurretGun_ImpactDamage, "GroundTurretGun_ImpactDamage"},
  {0x00423dc0, (void *)GroundTurretGun_dtor, "GroundTurretGun_dtor"},
  {0x00423dd0, (void *)GroundTurretBaseType_Load, "GroundTurretBaseType_Load"},
  {0x00423de0, (void *)GroundTurretBaseType_Create, "GroundTurretBaseType_Create"},
  {0x00423e40, (void *)GroundTurretBase_DeletingDtor, "GroundTurretBase_DeletingDtor"},
  {0x00423e60, (void *)GroundTurretBaseType_ClassId, "GroundTurretBaseType_ClassId"},
  {0x00423e70, (void *)GroundTurretBaseType_OnHit, "GroundTurretBaseType_OnHit"},
  {0x00423e90, (void *)GroundTurretBase_Init, "GroundTurretBase_Init"},
  {0x00423ec0, (void *)GroundTurretBase_TargetClass, "GroundTurretBase_TargetClass"},
  {0x00423ed0, (void *)GroundTurretBase_ImpactDamage, "GroundTurretBase_ImpactDamage"},
  {0x00423ee0, (void *)GroundTurretBase_dtor, "GroundTurretBase_dtor"},
  {0x00423ef0, (void *)GroundTurret_TurnStep, "GroundTurret_TurnStep"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: every routine against the original; the matrix and
   vector math runs for real, the rest is recorded */
typedef struct {
  u8 pad[0x20], d[0x100], dt[0x60], o[0x100], tt[0x60], g[0x100], gt[0x60], par[0x100], ship[0x100], f[0x100], ftt[0x60], inp[0x20], gu[0x100], gut[0x60], gg[0x100], ggt[0x60], gb[0x100], gbt[0x60], st[0x60];
  u8 obj[8][0x100], sp[4][0x100], appr[0x20], file[0xa0], out[0x10];
  u8 heap[0x200];
} TSide;
static TSide g_ts[2];
static int g_tsd;
static u32 g_tlog[2][256], g_tln[2], g_theap[2], g_tstream[64], g_tpos[2], g_tspawn[2];
static void tlog(u32 v) { if (g_tln[g_tsd] < 256) g_tlog[g_tsd][g_tln[g_tsd]] = v; g_tln[g_tsd]++; }
static u32 toff(const void *p) {
  const u8 *b = (const u8 *)&g_ts[g_tsd];
  u8 here;
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(TSide)) return 0x80000000u | (u32)((const u8 *)p - b);
  if ((const u8 *)p - &here < 0x10000u) return 0x5;   /* a stack temporary */
  return (u32)p;
}
static u32 tnext(void) { return g_tstream[g_tpos[g_tsd]++ & 63]; }
static u8 *__cdecl tr_new(u32 n) {
  tlog(0x400); tlog(n);
  if (!(tnext() & 15)) return 0;
  u32 at = (g_theap[g_tsd] + 3) & ~3u;
  if (at + n > sizeof g_ts[0].heap) return 0;
  g_theap[g_tsd] = at + n;
  return g_ts[g_tsd].heap + at;
}
static void __cdecl tr_delete(void *p) { tlog(0x401); tlog(toff(p)); }
static s32 __cdecl tr_rand(void) { tlog(0x402); return (s32)(tnext() & 0x7fff); }
static int __cdecl tr_sprintf(char *o, const char *f, u32 a) { tlog(0x403); tlog(toff(o)); tlog((u32)f); tlog(toff((void *)a)); return 0; }
static void __cdecl tr_fatal(const char *f) { tlog(0x404); tlog(toff(f)); }
static s32 __thiscall tr_find(u8 *f, u32 id, s32 z) {
  tlog(0x405); tlog(toff(f)); tlog(id); tlog((u32)z);
  u32 r = tnext();
  static const s32 sz[4] = {0x14, 0x18, 0x10, 0x1c};
  I32(f, 0x90) = sz[(r >> 4) & 3];
  return (r & 7) != 0;
}
static u32 __thiscall tr_read(u8 *f, u8 *b, u32 n) {
  tlog(0x406); tlog(toff(f)); tlog(toff(b)); tlog(n);
  for (u32 i = 0; i < n; i++) b[i] = (u8)tnext();
  return n;
}
static u8 *__cdecl tr_spawn(const char *n) { tlog(0x407); tlog(toff(n)); return g_ts[g_tsd].sp[g_tspawn[g_tsd]++ & 3]; }
static void __thiscall tr_refset(u8 *r, u8 *o) { tlog(0x408); tlog(toff(r)); tlog(toff(o)); PTR(r, 0) = o; }
static void __fastcall tr_refclear(u8 *r) { tlog(0x409); tlog(toff(r)); tlog(toff(PTR(r, 0))); PTR(r, 0) = 0; }
static s32 __fastcall tr_count(u8 *l) { tlog(0x40a); tlog(toff(l)); return (s32)(tnext() % 10); }
static u8 *__thiscall tr_listnext(u8 *l, u8 **cur) {
  TSide *S = &g_ts[g_tsd];
  tlog(0x40b); tlog(toff(l)); tlog(toff(*cur));
  u8 *r = !*cur ? S->obj[0] : S->obj[((u32)(*cur - S->obj[0]) / 0x100 + 1) & 7];
  *cur = r;
  return r;
}
static void __thiscall tr_add(u8 *l, u8 *o) { tlog(0x40c); tlog(toff(l)); tlog(toff(o)); }
static void __thiscall tr_play3d(u8 *b, u32 id, s32 x, s32 y, s32 z) { tlog(0x40d); tlog(toff(b)); tlog(id); tlog((u32)x); tlog((u32)y); tlog((u32)z); }
static void __thiscall tr_m2a(u8 *a, u8 *b) { tlog(0x40e); tlog(toff(a)); tlog(toff(b)); }
static void __thiscall tr_m2b(u8 *a, u8 *b) { tlog(0x40f); tlog(toff(a)); tlog(toff(b)); }
static void __thiscall tr_inittype(u8 *m, u8 *t) { tlog(0x410); tlog(toff(m)); tlog(toff(t)); PTR(m, 0x24) = t; }
static void __fastcall tr_m1a(u8 *a) { tlog(0x411); tlog(toff(a)); }
static void __fastcall tr_m1b(u8 *a) { tlog(0x412); tlog(toff(a)); }
static void __fastcall tr_m1c(u8 *a) { tlog(0x413); tlog(toff(a)); }
static void __fastcall tr_m1d(u8 *a) { tlog(0x414); tlog(toff(a)); }
static void __fastcall tr_m1e(u8 *a) { tlog(0x415); tlog(toff(a)); }
static void __fastcall tr_m1f(u8 *a) { tlog(0x416); tlog(toff(a)); }
static void __fastcall tr_m1g(u8 *a) { tlog(0x417); tlog(toff(a)); }
static void __thiscall tr_preload(u8 *c, const char *n) { tlog(0x419); tlog(toff(c)); tlog(toff(n)); }
static u8 *__thiscall tr_typeload(u8 *c, const char *n, s32 k) { tlog(0x41a); tlog(toff(c)); tlog(toff(n)); tlog((u32)k); return g_ts[g_tsd].st; }
static u8 __fastcall tr_soupdate(u8 *a) { tlog(0x418); tlog(toff(a)); return (u8)tnext(); }
/* one fake vtable for every object, appearance and type */
static u8 *__thiscall tv_del(u8 *o, u32 f) { tlog(0x420); tlog(toff(o)); tlog(f); return o; }
static void __fastcall tv_draw(u8 *o) { tlog(0x421); tlog(toff(o)); }
static u8 __fastcall tv_update(u8 *o) { tlog(0x422); tlog(toff(o)); return 1; }
static s32 __fastcall tv_targetable(u8 *o) { tlog(0x423); tlog(toff(o)); return I32(o, 0xf0); }
static void __thiscall tv_destroy(u8 *t, u8 *m, u32 k) { tlog(0x424); tlog(toff(t)); tlog(toff(m)); tlog(k); }
static void __fastcall tv_apprdraw(u8 *a) { tlog(0x425); tlog(toff(a)); }
static s32 __fastcall tv_class(u8 *o) { tlog(0x426); tlog(toff(o)); return I32(o, 0xf4); }
static void *g_tvt[8] = {(void *)tv_del, (void *)tv_draw, (void *)tv_update, (void *)tv_targetable, 0, (void *)tv_apprdraw, 0, (void *)tv_class};
static void *g_ttvt[4] = {(void *)tv_del, 0, 0, (void *)tv_destroy};   /* the types */
static s32 trnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void t_rot(u8 *x) {
  for (int i = 0; i < 9; i++) I32(x, 4 * i) = i % 4 == 0 ? 0x100 : 0;
  s32 a = trnd(0, 0x167ff), b = trnd(0, 0x167ff);
  Matrix3_ApplyRoll(x, &a); Matrix3_ApplyPitch(x, &b);
}
static void t_obj(u8 *o, const s32 *c, s32 sc) {
  *(void *P32 *P32 *)o = g_tvt;
  for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) = c[k] + trnd(-(1 << sc), 1 << sc);
  t_rot(o + 0x34);
  for (int q = 0x58; q < 0x64; q += 4) I32(o, q) = trnd(-0x800, 0x800);
}
static void t_build(TSide *S) {
  rng_fill(S, sizeof(TSide));
  s32 c[3];
  for (int k = 0; k < 3; k++) c[k] = trnd(-0x100000, 0x100000);
  /* the decoy */
  t_obj(S->d, c, 16);
  PTR(S->d, 0x20) = trnd(0, 2) ? S->appr : 0; *(void *P32 *P32 *)S->appr = g_tvt;
  PTR(S->d, 0x24) = S->dt; *(void *P32 *P32 *)S->dt = g_ttvt;
  I32(S->d, 0x7c) = trnd(-0x40, 0x400);
  for (int k = 0; k < 3; k++) I32(S->d, 0x64 + 4 * k) = trnd(-0x2000, 0x2000);
  /* the parent ship, its turret and gun */
  u8 *p = S->par, *o = S->o, *g = S->g;
  t_obj(p, c, 12);
  PTR(p, 0x74) = S->ship; *(void *P32 *P32 *)S->ship = g_tvt; I32(S->ship, 0x70) = trnd(-1, 1);
  PTR(p, 0x80) = trnd(0, 2) ? S->obj[rng_next() & 7] : 0; I32(p, 0x70) = trnd(-1, 1);
  t_obj(o, c, 12); PTR(o, 0x24) = S->tt; *(void *P32 *P32 *)S->tt = g_ttvt;
  PTR(o, 0x74) = p; PTR(o, 0x80) = trnd(0, 3) ? S->obj[rng_next() & 7] : 0; PTR(o, 0x94) = g;
  for (int k = 0x84; k <= 0x8c; k += 4) I32(o, k) = trnd(-0x40000, 0x40000);
  if (trnd(0, 1)) I32(o, 0x8c) = trnd(0, 0x40000);
  for (int k = 0x98; k <= 0xa0; k += 4) I32(o, k) = trnd(-0xb400, 0xb400);
  I32(o, 0xa8) = trnd(-4, 0x4000); I32(o, 0xac) = trnd(-2, 40); U8(o, 0xb0) = (u8)!trnd(0, 3);
  for (int k = 0xb8; k <= 0xc0; k += 4) I32(o, k) = trnd(-0x4000, 0x4000);
  I32(o, 0xc4) = trnd(0, 0x100);
  t_obj(g, c, 12); PTR(g, 0x24) = S->gt; *(void *P32 *P32 *)S->gt = g_ttvt; PTR(g, 0x74) = trnd(0, 1) ? o : p;
  I32(g, 0x94) = trnd(-0x4000, 0x4000); I32(g, 0xa8) = trnd(-0x40, 0x40); I32(g, 0xac) = trnd(0, 0x100);
  I32(g, 0xb0) = trnd(-0x100, 0x100); U8(g, 0xb4) = (u8)trnd(0, 1); U8(g, 0xb5) = (u8)trnd(0, 1); U8(g, 0xb6) = (u8)trnd(0, 1);
  for (int i = 0; i < 8; i++) {
    u8 *x = S->obj[i];
    t_obj(x, c, trnd(10, 20));
    PTR(x, 0x10) = i < 7 && !trnd(0, 3) ? S->obj[i + 1] : 0;
    I32(x, 0x70) = trnd(-1, 1); U8(x, 0xc5) = (u8)!trnd(0, 5);
    I32(x, 0xf0) = trnd(0, 4) != 0; I32(x, 0xf4) = trnd(0, 2) ? 0x28 : 0x32;
  }
  for (int i = 0; i < 4; i++) *(void *P32 *P32 *)S->sp[i] = g_tvt;
  /* the fighter turret on the parent */
  u8 *f = S->f;
  U8(p, 0xe8) = (u8)!trnd(0, 2);
  t_obj(f, c, 12); PTR(f, 0x24) = S->ftt; *(void *P32 *P32 *)S->ftt = g_ttvt; PTR(f, 0x74) = p;
  PTR(f, 0x80) = trnd(0, 4) ? S->obj[rng_next() & 7] : 0;
  for (int k = 0x84; k <= 0x8c; k += 4) I32(f, k) = trnd(-0x40000, 0x40000);
  I32(f, 0xa8) = trnd(-0x5a00, 0x5a00); I32(f, 0xb0) = trnd(-0xb400, 0xb400);
  I32(f, 0xb4) = trnd(0, 0x100); I32(f, 0xb8) = trnd(-0x40, 0x40); I32(f, 0xbc) = trnd(-0x40, 0x100);
  I32(f, 0xc0) = trnd(0, 0x3000); I32(f, 0xc4) = trnd(-0x40, 0x40); PTR(f, 0xc8) = trnd(0, 1) ? S->obj[5] : 0;
  U8(f, 0xd5) = (u8)trnd(0, 1); PTR(f, 0xd8) = S->inp; I32(f, 0xdc) = trnd(0, 100); U8(f, 0xe0) = (u8)rng_next();
  for (int k = 0xe4; k <= 0xec; k += 4) I32(f, k) = trnd(-0x4000, 0x4000);
  U8(S->inp, 4) = (u8)rng_next(); I32(S->inp, 0xc) = trnd(-0x200, 0x200); I32(S->inp, 0x10) = trnd(-0x200, 0x200);
  if (!trnd(0, 3)) I32(S->inp, 0xc + 4 * trnd(0, 1)) = 0;
  /* the ground turret, its gun and base */
  u8 *u = S->gu, *gg = S->gg;
  t_obj(u, c, 12); PTR(u, 0x24) = S->gut; *(void *P32 *P32 *)S->gut = g_ttvt; PTR(u, 0x74) = S->ship;
  PTR(u, 0x7c) = trnd(0, 3) ? S->obj[rng_next() & 7] : 0;
  for (int k = 0x80; k <= 0x88; k += 4) I32(u, k) = trnd(-0x40000, 0x40000);
  if (trnd(0, 1)) { I32(u, 0x84) = trnd(0, 0x40000); I32(u, 0x88) = trnd(0, 0x40000); }
  PTR(u, 0x8c) = gg; PTR(u, 0x90) = S->gb; I32(u, 0x98) = trnd(0, 0x3000); I32(u, 0x9c) = trnd(-0x40, 0x100); U8(u, 0xa0) = (u8)!trnd(0, 3);
  t_obj(gg, c, 12); PTR(gg, 0x24) = S->ggt; *(void *P32 *P32 *)S->ggt = g_ttvt; PTR(gg, 0x74) = u;
  I32(gg, 0x94) = trnd(-0x4000, 0x4000); I32(gg, 0xa4) = trnd(-0x40, 0x40); I32(gg, 0xa8) = trnd(0, 0x100); I32(gg, 0xac) = trnd(-0x100, 0x100);
  U8(gg, 0xb0) = (u8)trnd(0, 1); U8(gg, 0xb1) = (u8)trnd(0, 1); U8(gg, 0xb2) = (u8)trnd(0, 1);
  t_obj(S->gb, c, 12); PTR(S->gb, 0x24) = S->gbt; *(void *P32 *P32 *)S->gbt = g_ttvt;
  U8(S->gut, 0x5f) = (u8)trnd(0, 1); I32(S->gut, 0x53) = trnd(-0x400, 0x400); I32(S->gut, 0x5b) = trnd(0, 90);
  for (int i = 0; i < 9; i++) { S->gut[0x38 + i] = (u8)('A' + i); S->gut[0x41 + i] = (u8)('a' + i); S->gut[0x4a + i] = (u8)('K' + i); }
  S->gut[0x40] = S->gut[0x49] = S->gut[0x52] = 0;
  I32(S->st, 0x4b) = trnd(-0x40, 0x100); I32(S->st, 0x4f) = trnd(0, 0x40000); I32(S->st, 0x53) = trnd(0, 0x100);
}
#define TNOP 89
static u32 t_op(int op, int s, TSide *S, u32 a) {
#define T1(ad, Ty, fn, ...) (s ? (u32)fn(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define TV(ad, Ty, fn, ...) do { if (s) fn(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  u8 *x = (a >> 8) & 1 ? S->obj[(a >> 4) & 7] : 0;
  switch (op) {
    case 0: TV(0x00433ac0, void(__thiscall *)(u8 *, u8 *), DecoyType_LoadData, S->dt, S->file); return 0;
    case 1: return toff((void *)T1(0x00433b50, u8 *(__thiscall *)(u8 *), DecoyType_Create, S->dt));
    case 2: return toff((void *)T1(0x00433bc0, u8 *(__thiscall *)(u8 *, u8), Decoy_DeletingDtor, S->d, (u8)a));
    case 3: return T1(0x00433be0, u32(__cdecl *)(void), DecoyType_ClassId);
    case 4: TV(0x00433bf0, void(__fastcall *)(u8 *), DecoyType_dtor, S->dt); return 0;
    case 5: return toff((void *)T1(0x00433c00, u8 *(__thiscall *)(u8 *, u8), DecoyType_DeletingDtor, S->dt, (u8)a));
    case 6: return 0xff & T1(0x00433c20, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), DecoyType_OnHit, S->dt, S->d, x, a);
    case 7: TV(0x00433c30, void(__fastcall *)(u8 *), Decoy_Clear, S->d); return 0;
    case 8: TV(0x00433c50, void(__thiscall *)(u8 *, u8 *), Decoy_Init, S->d, S->dt); return 0;
    case 9: return T1(0x00433ce0, u32(__cdecl *)(void), Decoy_TargetClass);
    case 10: return 0xff & T1(0x00433cf0, u8(__fastcall *)(u8 *), Decoy_Update, S->d);
    case 11: return T1(0x00433dd0, s32(__thiscall *)(u8 *, u8 *), Decoy_ImpactDamage, S->d, x);
    case 12: TV(0x00433df0, void(__fastcall *)(u8 *), Decoy_dtor, S->d); return 0;
    case 13: TV(0x0042f1c0, void(__thiscall *)(u8 *, u8 *), TurretType_Load, S->tt, S->file); return 0;
    case 14: return toff((void *)T1(0x0042f1d0, u8 *(__thiscall *)(u8 *), TurretType_Create, S->tt));
    case 15: return toff((void *)T1(0x0042f240, u8 *(__thiscall *)(u8 *, u8), Turret_DeletingDtor, S->o, (u8)a));
    case 16: return T1(0x0042f260, u32(__cdecl *)(void), TurretType_ClassId);
    case 17: return 0xff & T1(0x0042f270, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), TurretType_OnHit, S->tt, S->o, x, a);
    case 18: TV(0x0042f280, void(__fastcall *)(u8 *), Turret_Clear, S->o); return 0;
    case 19: TV(0x0042f300, void(__thiscall *)(u8 *, u8 *), Turret_Init, S->o, S->tt); return 0;
    case 20: return 0xff & T1(0x0042f320, u8(__fastcall *)(u8 *), Turret_Think, S->o);
    case 21: return 0;   /* frame.c's */
    case 22: TV(0x0042f630, void(__fastcall *)(u8 *), Turret_SelectTarget, S->o); return 0;
    case 23: return T1(0x0042f7c0, u32(__cdecl *)(void), Turret_TargetClass);
    case 24: return T1(0x0042f7d0, s32(__thiscall *)(u8 *, u8 *), Turret_ImpactDamage, S->o, x);
    case 25:
      if (!PTR(S->o, 0x80)) PTR(S->o, 0x80) = S->obj[a & 7];
      return toff((void *)T1(0x0042f7e0, s32 *(__thiscall *)(u8 *, s32 *), Turret_LeadPoint, S->o, (s32 *)S->out));
    case 26: TV(0x0042fa70, void(__fastcall *)(u8 *), Turret_dtor, S->o); return 0;
    case 27: TV(0x0042fab0, void(__thiscall *)(u8 *, u8 *), TurretGunType_LoadData, S->gt, S->file); return 0;
    case 28: return toff((void *)T1(0x0042fb40, u8 *(__thiscall *)(u8 *), TurretGunType_Create, S->gt));
    case 29: return toff((void *)T1(0x0042fbc0, u8 *(__thiscall *)(u8 *, u8), TurretGun_DeletingDtor, S->g, (u8)a));
    case 30: return T1(0x0042fbe0, u32(__cdecl *)(void), TurretGunType_ClassId);
    case 31: return 0xff & T1(0x0042fbf0, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), TurretGunType_OnHit, S->gt, S->g, x, a);
    case 32: TV(0x0042fc00, void(__fastcall *)(u8 *), TurretGun_Clear, S->g); return 0;
    case 33: TV(0x0042fc70, void(__thiscall *)(u8 *, u8 *), TurretGun_Init, S->g, S->gt); return 0;
    case 34: return 0xff & T1(0x0042fcc0, u8(__fastcall *)(u8 *), TurretGun_Update, S->g);
    case 35: TV(0x0042fd40, void(__fastcall *)(u8 *), TurretGun_Fire, S->g); return 0;
    case 36: return T1(0x0042ff30, u32(__cdecl *)(void), TurretGun_TargetClass);
    case 37: return T1(0x0042ff40, s32(__thiscall *)(u8 *, u8 *), TurretGun_ImpactDamage, S->g, x);
    case 38: TV(0x0042ff50, void(__fastcall *)(u8 *), TurretGun_dtor, S->g); return 0;
    case 39: {
      s32 sx = (s32)g_tstream[60] >> (a % 31), sy = (s32)g_tstream[61] >> ((a >> 5) % 31);
      return T1(0x0042ff60, s32(__cdecl *)(s32, s32), Turret_TurnStep, sx, sy);
    }
    case 40: TV(0x004496c0, void(__thiscall *)(u8 *, u8 *), FighterTurretType_LoadData, S->ftt, S->file); return 0;
    case 41: return toff((void *)T1(0x00449750, u8 *(__thiscall *)(u8 *), FighterTurretType_Create, S->ftt));
    case 42: return toff((void *)T1(0x004497d0, u8 *(__thiscall *)(u8 *, u8), FighterTurret_DeletingDtor, S->f, (u8)a));
    case 43: return T1(0x004497f0, u32(__cdecl *)(void), FighterTurretType_ClassId);
    case 44: return 0xff & T1(0x00449800, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), FighterTurretType_OnHit, S->ftt, S->f, x, a);
    case 45: TV(0x00449810, void(__thiscall *)(u8 *, u8 *), FighterTurret_Init, S->f, S->ftt); return 0;
    case 46: return 0xff & T1(0x00449890, u8(__fastcall *)(u8 *), FighterTurret_Update, S->f);
    case 47: TV(0x00449ca0, void(__fastcall *)(u8 *), FighterTurret_SelectTarget, S->f); return 0;
    case 48: return 0xff & T1(0x00449d70, u8(__thiscall *)(u8 *, u8 *), FighterTurret_InArc, S->f, x);
    case 49: return T1(0x00449e50, u32(__cdecl *)(void), FighterTurret_TargetClass);
    case 50: return T1(0x00449e60, s32(__thiscall *)(u8 *, u8 *), FighterTurret_ImpactDamage, S->f, x);
    case 51: TV(0x00449e70, void(__fastcall *)(u8 *), FighterTurret_dtor, S->f); return 0;
    case 52: TV(0x00449ea0, void(__fastcall *)(u8 *), Turret_FireGun, S->f); return 0;
    case 53: {
      s32 sx = (s32)g_tstream[60] >> (a % 31), sy = (s32)g_tstream[61] >> ((a >> 5) % 31);
      return T1(0x00449fd0, s32(__cdecl *)(s32, s32), FighterTurret_TurnStep, sx, sy);
    }
    case 54: TV(0x004231b0, void(__thiscall *)(u8 *, u8 *), GroundTurretType_LoadData, S->gut, S->file); return 0;
    case 55: return toff((void *)T1(0x00423260, u8 *(__thiscall *)(u8 *), GroundTurretType_Create, S->gut));
    case 56: return toff((void *)T1(0x00423440, u8 *(__thiscall *)(u8 *, u8), GroundTurret_DeletingDtor, S->gu, (u8)a));
    case 57: return T1(0x00423460, u32(__cdecl *)(void), GroundTurretType_ClassId);
    case 58: return 0xff & T1(0x00423470, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), GroundTurretType_OnHit, S->gut, S->gu, x, a);
    case 59: TV(0x00423480, void(__fastcall *)(u8 *), GroundTurret_Clear, S->gu); return 0;
    case 60: TV(0x004234d0, void(__thiscall *)(u8 *, u8 *), GroundTurret_Init, S->gu, S->gut); return 0;
    case 61: return 0xff & T1(0x004234f0, u8(__fastcall *)(u8 *), GroundTurret_Update, S->gu);
    case 62: TV(0x004236c0, void(__fastcall *)(u8 *), GroundTurret_SelectTarget, S->gu); return 0;
    case 63: return T1(0x00423820, u32(__cdecl *)(void), GroundTurret_TargetClass);
    case 64: return T1(0x00423830, s32(__thiscall *)(u8 *, u8 *), GroundTurret_ImpactDamage, S->gu, x);
    case 65: TV(0x00423840, void(__fastcall *)(u8 *), GroundTurret_dtor, S->gu); return 0;
    case 66: TV(0x00423890, void(__fastcall *)(u8 *), GroundTurret_PlaceGun, S->gu); return 0;
    case 67: TV(0x00423940, void(__thiscall *)(u8 *, u8 *), GroundTurretGunType_LoadData, S->ggt, S->file); return 0;
    case 68: return toff((void *)T1(0x004239d0, u8 *(__thiscall *)(u8 *), GroundTurretGunType_Create, S->ggt));
    case 69: return toff((void *)T1(0x00423a50, u8 *(__thiscall *)(u8 *, u8), GroundTurretGun_DeletingDtor, S->gg, (u8)a));
    case 70: return T1(0x00423a70, u32(__cdecl *)(void), GroundTurretGunType_ClassId);
    case 71: return 0xff & T1(0x00423a80, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), GroundTurretGunType_OnHit, S->ggt, S->gg, x, a);
    case 72: TV(0x00423a90, void(__fastcall *)(u8 *), GroundTurretGun_Clear, S->gg); return 0;
    case 73: TV(0x00423af0, void(__thiscall *)(u8 *, u8 *), GroundTurretGun_Init, S->gg, S->ggt); return 0;
    case 74: return 0xff & T1(0x00423b40, u8(__fastcall *)(u8 *), GroundTurretGun_Update, S->gg);
    case 75: TV(0x00423bb0, void(__fastcall *)(u8 *), GroundTurretGun_Fire, S->gg); return 0;
    case 76: return T1(0x00423da0, u32(__cdecl *)(void), GroundTurretGun_TargetClass);
    case 77: return T1(0x00423db0, s32(__thiscall *)(u8 *, u8 *), GroundTurretGun_ImpactDamage, S->gg, x);
    case 78: TV(0x00423dc0, void(__fastcall *)(u8 *), GroundTurretGun_dtor, S->gg); return 0;
    case 79: TV(0x00423dd0, void(__thiscall *)(u8 *, u8 *), GroundTurretBaseType_Load, S->gbt, S->file); return 0;
    case 80: return toff((void *)T1(0x00423de0, u8 *(__thiscall *)(u8 *), GroundTurretBaseType_Create, S->gbt));
    case 81: return toff((void *)T1(0x00423e40, u8 *(__thiscall *)(u8 *, u8), GroundTurretBase_DeletingDtor, S->gb, (u8)a));
    case 82: return T1(0x00423e60, u32(__cdecl *)(void), GroundTurretBaseType_ClassId);
    case 83: return 0xff & T1(0x00423e70, u8(__thiscall *)(u8 *, u8 *, u8 *, u32), GroundTurretBaseType_OnHit, S->gbt, S->gb, x, a);
    case 84: TV(0x00423e90, void(__thiscall *)(u8 *, u8 *), GroundTurretBase_Init, S->gb, S->gbt); return 0;
    case 85: return T1(0x00423ec0, u32(__cdecl *)(void), GroundTurretBase_TargetClass);
    case 86: return T1(0x00423ed0, s32(__thiscall *)(u8 *, u8 *), GroundTurretBase_ImpactDamage, S->gb, x);
    case 87: TV(0x00423ee0, void(__fastcall *)(u8 *), GroundTurretBase_dtor, S->gb); return 0;
    case 88: {
      s32 sx = (s32)g_tstream[60] >> (a % 31), sy = (s32)g_tstream[61] >> ((a >> 5) % 31);
      return T1(0x00423ef0, s32(__cdecl *)(s32, s32), GroundTurret_TurnStep, sx, sy);
    }
  }
  return 0;
}
static int t_turret(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)tr_new}, {0x490810, (void *)tr_delete}, {0x491050, (void *)tr_rand}, {0x490820, (void *)tr_sprintf},
    {0x4702b0, (void *)tr_fatal}, {0x483830, (void *)tr_find}, {0x483c50, (void *)tr_read}, {0x434ec0, (void *)tr_spawn},
    {0x48cb40, (void *)tr_refset}, {0x48cb20, (void *)tr_refclear}, {0x4868a0, (void *)tr_count}, {0x486a40, (void *)tr_listnext},
    {0x4867b0, (void *)tr_add}, {0x438d20, (void *)tr_play3d}, {0x46c9e0, (void *)tr_m2a}, {0x46c970, (void *)tr_m2b},
    {0x45dd40, (void *)tr_inittype}, {0x46c910, (void *)tr_m1a}, {0x486f10, (void *)tr_m1b}, {0x46e0c0, (void *)tr_m1c},
    {0x48c880, (void *)tr_m1d}, {0x45dd10, (void *)tr_m1e}, {0x45dd60, (void *)tr_m1f}, {0x48c910, (void *)tr_m1g},
    {0x48c920, (void *)tr_soupdate}, {0x456100, (void *)tr_preload}, {0x4555d0, (void *)tr_typeload}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  static const u32 gl[] = {0x004ab280, 0x004ab3c0, 0x004b09bc};
  enum { NG = sizeof gl / sizeof gl[0] };
  u32 gsave[NG], gres[2][NG];
  u8 aasave = g_AutoAim;
  for (int i = 0; i < NG; i++) gsave[i] = GLOBAL(gl[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    static const u8 extra[11] = {20, 20, 46, 46, 46, 22, 47, 25, 61, 61, 62};
    int op = it % (TNOP + 11);
    if (op >= TNOP) op = extra[op - TNOP];
    t_build(&g_ts[0]);
    for (int i = 0; i < 64; i++) g_tstream[i] = rng_next();
    u32 a = rng_next(), r[2];
    if (op == 55) g_tstream[0] |= 1;   /* GroundTurretType_Create does not check the allocation */
    if (op == 66 || (op == 61 && U8(g_ts[0].gu, 0xa0)))   /* PlaceGun's y is a stack leftover: make it count for nothing */
      for (int k = 0; k < 3; k++) { I32(g_ts[0].gu, 0x34 + 0xc + 4 * k) = 0; I32(g_ts[0].gu, 0x34 + 4 + 0xc * k) = 0; }
    s32 ft = trnd(0, 2) ? trnd(1, 0x40) : trnd(1, 4);
    int pl = (a >> 20) % 3, aa = (a >> 24) & 1;
    u32 seed = rng_scrub(rng_next());   /* never a word in the DLL (the sides) */
    const u8 *A = (const u8 *)&g_ts[0]; u8 *B = (u8 *)&g_ts[1];
    for (u32 i = 0; i + 4 <= sizeof(TSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(TSide)) v = v - (u32)A + (u32)B;
      *(u32 *)(B + i) = v;
    }
    for (int s = 0; s < 2; s++) {
      TSide *S = &g_ts[s];
      g_tsd = s; g_tln[s] = 0; g_theap[s] = 0; g_tpos[s] = 0; g_tspawn[s] = 0;
      GLOBAL(0x004ab280, s32) = ft;
      GLOBAL(0x004ab3c0, u8 *P32) = pl == 0 ? PTR(S->o, 0x80) : pl == 1 ? S->obj[0] : 0;
      GLOBAL(0x004b09bc, u32) = seed;
      g_AutoAim = (u8)aa;
      r[s] = t_op(op, s, S, a);
      for (int i = 0; i < NG; i++) gres[s][i] = toff((void *)GLOBAL(gl[i], u32));
    }
    int ld = g_tln[0] != g_tln[1];
    for (u32 i = 0; !ld && i < g_tln[0] && i < 256; i++) ld = g_tlog[0][i] != g_tlog[1][i];
    int gd = 0;
    for (int i = 0; i < NG; i++) if (gres[0][i] != gres[1][i]) gd = i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(TSide); i++) {
      if (A[i] == B[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(TSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(B + j);
        if (p >= (u32)A && p < (u32)A + sizeof(TSide) && p - (u32)A == q - (u32)B) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int d = ld || gd || md || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: log %d (%u/%u) globals %x mem %x ret %x/%x\n", op, it, ld, g_tln[0], g_tln[1], gd, md ? md - 1 : 0, r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (int i = 0; i < NG; i++) GLOBAL(gl[i], u32) = gsave[i];
  g_AutoAim = aasave;
  return bad;
}
const Test turret_tests[] = {{"turrets", t_turret}, {0}};
#else
const Test turret_tests[] = {{0}};
#endif
