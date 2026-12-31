/* Flight sequences: the buoy object, the jump, takeoff and landing
   cutscenes, the order at a route's end, the autopilot and the formation
   it leaves the player's wing in. Ported from the assembly. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Fixed_MulAssign ORIG(0x00406440, s32 *(__thiscall *)(s32 *, const s32 *))
#define Fixed_FromInt_2 ORIG(0x00424fe0, s32 *(__thiscall *)(s32 *, s32))
#define Fixed_FromInt ORIG(0x0040fc60, s32 *(__thiscall *)(s32 *, s32))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define ObjectList_RemoveAndDelete ORIG(0x00486970, u8(__thiscall *)(u8 *, u8 *))
#define g_Objects ((u8 *)0x004b2540)
#define Mobile_InitType ORIG(0x0045dd40, void(__thiscall *)(u8 *, u8 *))
#define Mobile_dtor ORIG(0x0045dd60, void(__fastcall *)(u8 *))
#define Buoy_Clear_ ORIG(0x00433ee0, void(__fastcall *)(u8 *))
#define SpaceObject_Update ORIG(0x0048c920, u8(__fastcall *)(u8 *))
#define Object_RotatePRY ORIG(0x00424ff0, void(__thiscall *)(u8 *, s32, s32, s32))
#define Object_Place ORIG(0x0046c1b0, void(__thiscall *)(u8 *, const s32 *, const s32 *, s32))
#define Ship_GetInput ORIG(0x0046c1d0, u8 *(__fastcall *)(u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_Rotate ORIG(0x0046e750, void(__thiscall *)(u8 *, const s32 *, const s32 *, const s32 *))
#define Matrix3_FromVectors ORIG(0x0046e860, void(__fastcall *)(u8 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Vec3_Prescale ORIG(0x0046dd90, void(__fastcall *)(s32 *))
#define Vec3_SetLength ORIG(0x0046dd40, void(__thiscall *)(s32 *, const s32 *))
#define Vec3_Normalize2 ORIG(0x0046dc20, void(__fastcall *)(s32 *))
#define Vec3_RotateYaw ORIG(0x0046da60, void(__thiscall *)(s32 *, const s32 *))
#define CameraManager_Find ORIG(0x0048cc10, u8 *(__thiscall *)(u8 *, const char *))
#define CameraManager_Switch ORIG(0x0048cdb0, void(__thiscall *)(u8 *, u8 *))
#define g_Cameras ((u8 *)0x004b1830)
#define Flight_UpdateWorld ORIG(0x0041f550, u8(__cdecl *)(void))
#define Flight_RenderAndTime ORIG(0x0041f6c0, void(__cdecl *)(void))
#define Input_PollFrame ORIG(0x0040f740, void(__fastcall *)(u8 *))
#define Music_UpdateFlightTune ORIG(0x00439520, void(__fastcall *)(u8 *))
#define SoundBank_Play ORIG(0x00438f60, s32(__thiscall *)(u8 *, u32, s32, s32, s32))
#define NavRoute_CompleteCurrent ORIG(0x00469090, void(__fastcall *)(u8 *))
#define NavRoute_IsLandingNext ORIG(0x00469050, u8(__fastcall *)(u8 *))
#define NavRoute_GetSpotPosition ORIG(0x00469270, u8(__thiscall *)(u8 *, s32 *))
#define PartList_FindPlayer ORIG(0x0044f0e0, u8 *(__fastcall *)(u8 *))
#define PartList_Carrier ORIG(0x0044f200, u8 *(__fastcall *)(u8 *))
#define PartList_FindByObject ORIG(0x0044f150, u8 *(__thiscall *)(u8 *, u8 *))
#define Part_JumpOut ORIG(0x0044ee40, void(__fastcall *)(u8 *))
#define Part_Place ORIG(0x0044eb20, void(__fastcall *)(u8 *))
#define Part_Fn44e3b0 ORIG(0x0044e3b0, void(__fastcall *)(u8 *))
#define Part_Fn44eb00 ORIG(0x0044eb00, u8(__fastcall *)(u8 *))
#define Part_Fn44e2e0 ORIG(0x0044e2e0, void(__fastcall *)(u8 *))
#define Mission_Fn44fde0 ORIG(0x0044fde0, void(__thiscall *)(u8 *, u8 *))
#define NavList_FindAt ORIG(0x0044fd00, u8 *(__thiscall *)(u8 *, const s32 *))
#define Nav_Fn44fa30 ORIG(0x0044fa30, s32(__thiscall *)(u8 *, s32))
#define Mission_ListWing ORIG(0x00452bc0, s32(__thiscall *)(u8 *, u8 *P32 *))
#define Autopilot_CanEngage ORIG(0x00450ef0, u8(__thiscall *)(u8 *, u8, u8))
#define HudMessage_Show ORIG(0x00459450, void(__thiscall *)(u8 *, s32, s32))
#define g_HudMessage ((u8 *)0x004ab128)
#define Flight_JumpSequence_ ORIG(0x00434020, void(__stdcall *)(s32))
#define Flight_Takeoff_ ORIG(0x00434120, void(__fastcall *)(u8 *))
#define Flight_Landing_ ORIG(0x00434290, void(__fastcall *)(u8 *))
#define Autopilot_Engage_ ORIG(0x00434870, void(__stdcall *)(u8))
#define Autopilot_ArrangeFormation_ ORIG(0x004345e0, u8(__cdecl *)(u8 *P32 *, s32, const s32 *, u8 *, s32, u8))
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_InCutscene B(0x004a3524)
#define g_FlightExit GLOBAL(0x004a41c8, s32)
#define g_Sounds ((u8 *)0x004a9580)

static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }
static int mission_is(const char *a, const char *b) {
  char b1[12] = {0}, b2[12] = {0};
  crt_strncpy(b1, a, 8); b1[8] = 0;
  crt_strncpy(b2, b, 8); b2[8] = 0;
  s32 m0 = I32(g_Mission, 0);
  return (*(s32 *)b1 == m0 && I32(g_Mission, 4) == *(s32 *)(b1 + 4)) || (*(s32 *)b2 == m0 && I32(g_Mission, 4) == *(s32 *)(b2 + 4));
}
/* run the world under a named camera until the sequence ends */
static void run_camera(const char *name, int music) {
  u8 *cam = CameraManager_Find(g_Cameras, name);
  if (!cam) return;
  CameraManager_Switch(g_Cameras, cam);
  if (!Flight_UpdateWorld()) return;
  do {
    Flight_RenderAndTime();
    if (music) Music_UpdateFlightTune(g_Sounds);
  } while (Flight_UpdateWorld());
}
static void end_sequence(void) { Input_PollFrame((u8 *)0x004a9578); g_InCutscene = 0; }

/* ---- the buoy: spins at a random rate */
void __thiscall Buoy_Init(u8 *b, u8 *rec) {                                                         /* 00433f00 */
  Mobile_InitType(b, rec);
  Buoy_Clear_(b);
  I32(b, 0x7c) = crt_rand() % 32 - 16;
  I32(b, 0x80) = crt_rand() % 32 - 16;
  I32(b, 0x84) = crt_rand() % 32 - 16;
  U8(b, 0x1c) |= 0x3c;
}
u32 __fastcall Buoy_TargetClass(u8 *b) { (void)b; return 0x78; }                                    /* 00433f80 */
u8 __fastcall Buoy_Update(u8 *b) {                                                                  /* 00433f90 */
  u8 r = SpaceObject_Update(b);
  s32 r2, r1, r0;
  Fixed_FromInt_2(&r2, I32(b, 0x84));
  Fixed_FromInt_2(&r1, I32(b, 0x80));
  Fixed_FromInt_2(&r0, I32(b, 0x7c));
  Object_RotatePRY(b, r0, r1, r2);
  return r;
}
u32 __thiscall Buoy_ImpactDamage(u8 *b, u8 *o) { (void)b; (void)o; return 0; }                      /* 00433ff0 */
void __fastcall Buoy_dtor(u8 *b) { *(u32 *)b = 0x0049c810; Mobile_dtor(b); }                        /* 00434000 */

#define Resource_ctor ORIG(0x00486f10, void(__fastcall *)(u8 *))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define Object_ctor ORIG(0x0048c880, void(__fastcall *)(u8 *))
#define Mobile_ctor ORIG(0x0045dd10, void(__fastcall *)(u8 *))
#define ObjectType_InitInstance ORIG(0x0046c970, void(__thiscall *)(u8 *, u8 *))
#define ObjectType_dtor ORIG(0x0046c910, void(__fastcall *)(u8 *))
#define ObjectType_LoadBase ORIG(0x0046c9e0, u32(__thiscall *)(u8 *, u8 *))
#define Buoy_Init_ ORIG(0x00433f00, void(__thiscall *)(u8 *, u8 *))
#define Buoy_dtor_ ORIG(0x00434000, void(__fastcall *)(u8 *))
#define BuoyType_dtor_ ORIG(0x00433eb0, void(__fastcall *)(u8 *))
u32 __thiscall BuoyType_Load(u8 *t, u8 *iff) { return ObjectType_LoadBase(t, iff); }                 /* 00433e00 */
u8 *__thiscall BuoyType_Create(u8 *t) {                                                             /* 00433e10 */
  u8 *d = op_new(0x88);
  if (d) {
    Resource_ctor(d);
    Matrix3_ctor(d + 0x34);
    *(u32 *)d = 0x0049b460;
    Object_ctor(d);
    PTR(d, 0x74) = 0;
    *(u32 *)d = 0x0049b430;
    Mobile_ctor(d);
    *(u32 *)d = 0x0049c810;
    Buoy_Init_(d, t);
  }
  ObjectType_InitInstance(t, d);
  return d;
}
u8 *__thiscall Buoy_DeletingDtor(u8 *b, u8 flags) {                                                /* 00433e80 */
  Buoy_dtor_(b);
  if (flags & 1) op_delete(b);
  return b;
}
u32 __cdecl BuoyType_ClassId(void) { return 0x78; }                                                 /* 00433ea0 */
void __fastcall BuoyType_dtor(u8 *t) { *(u32 *)t = 0x0049c840; ObjectType_dtor(t); }                /* 00433eb0 */
u8 *__thiscall BuoyType_DeletingDtor(u8 *t, u8 flags) {                                            /* 00433ec0 */
  BuoyType_dtor_(t);
  if (flags & 1) op_delete(t);
  return t;
}
void __fastcall Buoy_Clear(u8 *b) { I32(b, 0x7c) = 0; I32(b, 0x80) = 0; I32(b, 0x84) = 0; }          /* 00433ee0 */

/* 00434020: the jump: full throttle under the jump camera; after 3
   seconds the player's part jumps out (0) or in (1) */
void __stdcall Flight_JumpSequence(s32 in) {
  B(0x004a2d9c) = 0;
  ObjRef_Set((u8 *)0x004ab3b8, 0);
  s32 t = 0x300;
  u8 done = 0;
  I32(Ship_GetInput(g_Player), 8) = 100;
  g_InCutscene = 1;
  u8 *cam = CameraManager_Find(g_Cameras, (const char *)0x004a352c);   /* JUMPCAM */
  if (cam) {
    CameraManager_Switch(g_Cameras, cam);
    if (Flight_UpdateWorld()) do {
        t -= g_FrameTime;
        if (t < 0 && !done) {
          u8 *p = PartList_FindPlayer(g_Mission + 0x3b);
          done = 1;
          if (!in) { Part_JumpOut(p); U8(g_Player, 0xc5) = 1; U8(g_Player, 0xc6) = 0; }
          else { Part_Place(p); U8(g_Player, 0xc5) = 0; U8(g_Player, 0xc6) = 1; }
        }
        Flight_RenderAndTime();
      } while (Flight_UpdateWorld());
  }
  end_sequence();
  NavRoute_CompleteCurrent(g_Mission + 0x95);
}
void __thiscall Flight_JumpThunk(u8 *self, s32 in) { (void)self; Flight_JumpSequence_(in); }       /* 00434010 */
/* 00434130: launch from the carrier, turned round in two missions */
void __fastcall Flight_TakeoffSequence(u8 *self) {
  (void)self;
  B(0x004a2d9c) = 0;
  ObjRef_Set((u8 *)0x004ab3b8, 0);
  I32(Ship_GetInput(g_Player), 8) = 100;
  u8 *carrier = PartList_Carrier(g_Mission + 0x3b);
  if (!carrier) return;
  Matrix3_Copy(g_Player + 0x34, carrier + 0x34);
  if (mission_is((const char *)0x004a3548, (const char *)0x004a353c)) {   /* MISNP002, MISNP003 */
    s32 a[2] = {0, 0xb400};
    Matrix3_Rotate(g_Player + 0x34, &a[0], &a[0], &a[1]);
  }
  B(0x004a41a0) = 0;
  g_InCutscene = 1;
  run_camera((const char *)0x004a3534, 1);   /* TAKEOFF */
  end_sequence();
  NavRoute_CompleteCurrent(g_Mission + 0x95);
}
/* 004342a0: land: the wing lines up behind the player, 3500 units
   behind the carrier, 1000 units apart */
void __fastcall Flight_LandingSequence(u8 *self) {
  (void)self;
  if (!Autopilot_CanEngage(g_Mission, 1, 1)) return;
  B(0x004a2d9c) = 0;
  ObjRef_Set((u8 *)0x004ab3b8, 0);
  I32(Ship_GetInput(g_Player), 8) = 0x32;
  u8 *s = PartList_Carrier(g_Mission + 0x3b);
  if (!s) return;
  s32 pos[3], fwd[3];
  cp3(pos, (s32 *)(s + 0x28));
  cp3(fwd, (s32 *)(s + 0x40));
  s32 d0 = FM(fwd[0], 0xdac00), d1 = FM(fwd[1], 0xdac00), d2 = FM(fwd[2], 0xdac00);
  pos[0] -= d0; pos[1] -= d1; pos[2] -= d2;
  cp3((s32 *)(g_Player + 0x28), pos);
  Matrix3_Copy(g_Player + 0x34, s + 0x34);
  u8 *P32 list[32];
  s32 n = Mission_ListWing(g_Mission, list), back = -0x3e800;
  for (s32 i = 1; i < n; i++, back -= 0x3e800) {
    u8 *o = list[i];
    if (U8(o, 0x1c) == 0xde) continue;
    Matrix3_Copy(o + 0x34, list[0] + 0x34);
    s32 v[3];
    cp3(v, (s32 *)(list[0] + 0x40));
    for (int k = 0; k < 3; k++) v[k] = FM(v[k], back);
    for (int k = 0; k < 3; k++) v[k] += I32(list[0], 0x28 + 4 * k);
    s32 spd;
    Fixed_FromInt(&spd, 0);
    Object_Place(o, v, (s32 *)(list[0] + 0x40), spd);
    U8(o, 0x1c) &= ~2;
    I32(o, 0x18) = 0;
  }
  U8(list[0], 0x1c) &= ~2;
  I32(list[0], 0x18) = 0;
  g_InCutscene = 1;
  run_camera((const char *)0x004a3554, 1);   /* LANDING */
  end_sequence();
  g_FlightExit = 2;
}
/* 00434510: at the route's end: launch, land (if cleared), or autopilot */
void __cdecl Flight_DoRouteEndOrder(void) {
  u32 o = (u32)I32(g_Mission, 0xa1) - 0xfeed00a1u;
  if (o > 6) return;
  if (o == 0) {
    u8 *t = op_new(1);
    if (t) Flight_Takeoff_(t);
    op_delete(t);
  } else if (o == 1) {
    if (B(0x004a41a0)) {
      u8 *t = op_new(1);
      if (t) Flight_Landing_(t);
      op_delete(t);
    } else {
      s32 v;
      Fixed_FromInt_2(&v, 3);
      HudMessage_Show(g_HudMessage, 0x19, v);
    }
  } else if (o >= 4) Autopilot_Engage_(0);
}
/* 004345e0: place the wing in a V behind list[0], spaced by the widest
   ship (at least 200 units); true if a capital ship widened it */
u8 __cdecl Autopilot_ArrangeFormation(u8 *P32 *list, s32 n, const s32 *pos, u8 *m, s32 speed, u8 wide) {
  u8 big = 0;
  s32 r = 0xc800;
  for (s32 i = 0; i < n; i++) {
    s32 v = I32(PTR(PTR(list[i], 0x24), 0x28), 0x10) * 2;
    if (v > r) { big = 1; r = v; }
  }
  if (big) speed = 0xc800;
  r >>= 8;
  s32 s1 = r >> 1;
  if (wide) s1 <<= 2;
  s1 = (s32)((u32)s1 << 8);
  s32 v1[3], v2[3], p[3], a[3], b[3], k;
  cp3(v1, (s32 *)m);
  v1[0] = FM(v1[0], s1);
  v1[1] = FM(v1[1], s1);
  Fixed_MulAssign(&v1[2], &s1);
  s32 s2 = -(r >> 2);
  if (wide) s2 <<= 2;
  s2 = (s32)((u32)s2 << 8);
  cp3(v2, (s32 *)(m + 0xc));
  v2[0] = FM(v2[0], s2);
  v2[1] = FM(v2[1], s2);
  Fixed_MulAssign(&v2[2], &s2);
  cp3(p, pos);
  for (k = 0; k < 3; k++) p[k] += v2[k];
  for (k = 0; k < 3; k++) p[k] += v1[k];
  cp3(a, v1);
  cp3(b, v2);
  s32 two = 0x200;
  a[0] = FM(a[0], two);
  Fixed_MulAssign(&a[1], &two);
  Fixed_MulAssign(&a[2], &two);
  b[0] = FM(b[0], two);
  Fixed_MulAssign(&b[1], &two);
  Fixed_MulAssign(&b[2], &two);
  for (s32 i = 1; i < n; i++) {
    Matrix3_Copy(list[i] + 0x34, m);
    Object_Place(list[i], p, (s32 *)(m + 0xc), speed);
    if (i & 1) for (k = 0; k < 3; k++) p[k] -= a[k];
    else for (k = 0; k < 3; k++) p[k] += a[k] + b[k];
  }
  return big;
}
/* 00434870: autopilot to the next nav point: clears stray objects, plays
   the autopilot camera (unless `quiet`), then steps toward the nav point
   until something is in range, and places the wing there */
void __stdcall Autopilot_Engage(u8 quiet) {
  u8 *P32 list[32];
  s32 minDist = 0x1f400;
  s32 n = Mission_ListWing(g_Mission, list);
  u8 *P = list[0];
  s32 pos[3], dest[3], dir[3], d[3], spdlen;
  cp3(pos, (s32 *)(P + 0x28));
  if (GLOBAL(0x004a2708, s32)) pos[2] += 0x7d000;
  u8 *start = PTR(g_Mission, 0x79);
  if (NavRoute_IsLandingNext(g_Mission + 0x95)) B(0x004a3aa8) = 1;
  if (!NavRoute_GetSpotPosition(g_Mission + 0x95, dest)) {
    if ((u32)I32(g_Mission, 0xa1) == 0xfeed00a2u) g_FlightExit = 2;
    return;
  }
  u8 *nav = NavList_FindAt(g_Mission + 0x43, dest);
  if (!Autopilot_CanEngage(g_Mission, quiet, 1)) return;
  B(0x004a2d9c) = 0;
  ObjRef_Set((u8 *)0x004ab3b8, 0);
  if (nav != start) {   /* clear what we leave behind */
    u8 *P32 it = 0, *prev = 0;
    for (;;) {
      if (it && PTR(it, 0x10)) it = PTR(it, 0x10);
      else if (!ObjectList_Next(g_Objects, &it)) break;
      u8 *o = it, *part = PartList_FindByObject(g_Mission + 0x3b, o);
      u8 f = U8(o, 0x1c);
      if (!part) {
        if (f & 0x21) { ObjectList_RemoveAndDelete(g_Objects, o); it = prev; }
        prev = it;
        continue;
      }
      if ((f & 0x7f) == 0x5e && U8(o, 0x7d)) Part_Fn44e3b0(part);
      if (Part_Fn44eb00(part)) { Part_Fn44e2e0(part); it = prev; }
      if (U8(part, 0x50) & 4) { Mission_Fn44fde0(g_Mission, o); it = prev; }
      prev = it;
    }
  }
  GLOBAL(0x004a3340, s32) = 0;
  GLOBAL(0x004a3344, s32) = 0;
  Vec3_Length((s32 *)(P + 0x58), &spdlen);
  s32 speed = 0x15e00;
  for (int k = 0; k < 3; k++) dir[k] = dest[k] - pos[k];
  Vec3_Prescale(dir);
  Vec3_Normalize2(dir);
  g_InCutscene = 1;
  cp3((s32 *)(P + 0x40), dir);
  I32(P, 0x4c) = 0; I32(P, 0x50) = 0; I32(P, 0x54) = 0x100;
  u8 *m = P + 0x34;
  Matrix3_FromVectors(m);
  Object_Place(P, pos, dir, speed);
  u8 big = Autopilot_ArrangeFormation_(list, n, pos, m, speed, 0);
  if (big) Object_Place(P, pos, dir, 0xc800);
  for (s32 i = 0; i < n; i++) { I32(list[i], 0x18) = 0; U8(list[i], 0x1c) &= ~2; }
  B(0x004a41a0) = 0;
  if (!quiet) {
    u8 *cam = CameraManager_Find(g_Cameras, (const char *)(big ? 0x004a3568 : 0x004a355c));   /* AUTOCAPS, AUTOPILT */
    if (cam) {
      CameraManager_Switch(g_Cameras, cam);
      SoundBank_Play(g_Sounds, 0xdeaf003a, 0x8000, GLOBAL(0x004a3a84, s32), 0);
      if (Flight_UpdateWorld()) do {
          Flight_RenderAndTime();
          Music_UpdateFlightTune(g_Sounds);
        } while (Flight_UpdateWorld());
    }
    end_sequence();
  } else g_FlightExit = 2;
  for (s32 i = 0; i < n; i++) {   /* refill the guns' energy */
    u8 *o = list[i], *w = PTR(o, 0xa0), *wt = PTR(w, 8);
    if (U8(o, 0x1c) != 0xde) { I32(w, 0x20) = I32(wt, 8); I32(w, 0x24) = I32(wt, 0xc); I32(w, 0x28) = I32(wt, 0x10); I32(w, 0x2c) = I32(wt, 0x14); }
    else { I32(w, 0x14) = I32(wt, 8); I32(w, 0x18) = I32(wt, 0xc); I32(w, 0x1c) = I32(wt, 0x10); I32(w, 0x20) = I32(wt, 0x14); }
  }
  if (!nav) return;
  u8 stop = 0, arrived = 0, *cur = start;
  s32 yaw = -1;
  for (;;) {
    for (int k = 0; k < 3; k++) d[k] = dest[k] - pos[k];
    if (cur) {
      if (nav == cur) {
        arrived = 1;
        if (quiet || !I32(cur, 0x16)) { cp3(pos, dest); break; }
        s32 dist = Vec3_ApproxLength(d[0], d[1], d[2]);
        if (dist < minDist) minDist = dist;
        if (dist < 0x1f400) stop = 1;
        if (Nav_Fn44fa30(cur, -1) > 0) { arrived = 0; stop = 1; }
      } else if (cur != start && Nav_Fn44fa30(cur, -1) > 0) stop = 1;
    }
    if (stop) break;
    Vec3_Prescale(d);
    Vec3_SetLength(d, &minDist);
    for (int k = 0; k < 3; k++) pos[k] += d[k];
    cur = NavList_FindAt(g_Mission + 0x43, pos);
  }
  if (cur && U8(cur, 0x1e)) {
    pos[0] = (s32)((u32)I32(cur, 0x21) << 8);
    pos[1] = (s32)((u32)I32(cur, 0x25) << 8);
    pos[2] = (s32)((u32)I32(cur, 0x29) << 8);
    yaw = U16(cur, 0x1f);
  }
  if (yaw != -1) {
    s32 a = -(s32)((u32)yaw << 8);
    dir[0] = 0; dir[1] = 0x100; dir[2] = 0;
    Vec3_RotateYaw(dir, &a);
  }
  for (s32 i = 0; i < n; i++) { I32(list[i], 0x18) = 1; U8(list[i], 0x1c) |= 2; }
  speed = spdlen;
  Object_Place(P, pos, dir, speed);
  Autopilot_ArrangeFormation_(list, n, pos, m, speed, 1);
  if (arrived) NavRoute_CompleteCurrent(g_Mission + 0x95);
}

const Hook flight_hooks[] = {
  {0x00433e00, (void *)BuoyType_Load, "BuoyType_Load"}, {0x00433e10, (void *)BuoyType_Create, "BuoyType_Create"},
  {0x00433e80, (void *)Buoy_DeletingDtor, "Buoy_DeletingDtor"}, {0x00433ea0, (void *)BuoyType_ClassId, "BuoyType_ClassId"},
  {0x00433eb0, (void *)BuoyType_dtor, "BuoyType_dtor"}, {0x00433ec0, (void *)BuoyType_DeletingDtor, "BuoyType_DeletingDtor"},
  {0x00433ee0, (void *)Buoy_Clear, "Buoy_Clear"},
  {0x00433f00, (void *)Buoy_Init, "Buoy_Init"}, {0x00433f80, (void *)Buoy_TargetClass, "Buoy_TargetClass"},
  {0x00433f90, (void *)Buoy_Update, "Buoy_Update"}, {0x00433ff0, (void *)Buoy_ImpactDamage, "Buoy_ImpactDamage"},
  {0x00434000, (void *)Buoy_dtor, "Buoy_dtor"}, {0x00434010, (void *)Flight_JumpThunk, "Flight_JumpThunk"},
  {0x00434020, (void *)Flight_JumpSequence, "Flight_JumpSequence"}, {0x00434130, (void *)Flight_TakeoffSequence, "Flight_TakeoffSequence"},
  {0x004342a0, (void *)Flight_LandingSequence, "Flight_LandingSequence"}, {0x00434510, (void *)Flight_DoRouteEndOrder, "Flight_DoRouteEndOrder"},
  {0x004345e0, (void *)Autopilot_ArrangeFormation, "Autopilot_ArrangeFormation"}, {0x00434870, (void *)Autopilot_Engage, "Autopilot_Engage"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test */
typedef struct {
  u8 pad[0x10], mission[0x100], obj[8][0x100], type[3][0x40], tin[3][0x20], w[8][0x40], wt[0x20], inp[0x30], carrier[0x100], part[3][0x60], nav[3][0x40];
  u8 heap[0x100];
} LSide;
static LSide g_ls[2];
static int g_lsd;
static u32 g_llog[2][512], g_lln[2], g_lstream[128], g_lpos[2], g_lworld[2], g_lfind[2], g_lfa30[2], g_lnextn[2];
static u8 *g_lfirst[2];
static void llog(u32 v) { if (g_lln[g_lsd] < 512) g_llog[g_lsd][g_lln[g_lsd]] = v; g_lln[g_lsd]++; }
static u32 loff(const void *p) {
  const u8 *b = (const u8 *)&g_ls[g_lsd];
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(LSide)) return 0x80000000u | (u32)((const u8 *)p - b);
  return (u32)p;
}
static void llog3(const s32 *v) { llog((u32)v[0]); llog((u32)v[1]); llog((u32)v[2]); }
static u32 lnext(void) { return g_lstream[g_lpos[g_lsd]++ & 127]; }
#define LS (&g_ls[g_lsd])
static u8 *__cdecl lr_new(u32 n) { llog(0x800); llog(n); return lnext() & 7 ? LS->heap : 0; }
static void __cdecl lr_delete(void *p) { llog(0x801); llog(loff(p)); }
static s32 __cdecl lr_rand(void) { llog(0x802); return (s32)(lnext() & 0x7fff); }
static void __thiscall lr_refset(u8 *r, u8 *o) { llog(0x807); llog(loff(r)); llog(loff(o)); }
static u8 *__thiscall lr_next(u8 *l, u8 **it) {
  llog(0x811); llog(loff(l)); llog(loff(*it));
  u32 r = lnext() % 10;
  *it = r < 8 && ++g_lnextn[g_lsd] < 40 ? LS->obj[r] : 0;   /* the list ends */
  return *it;
}
static u8 *g_llast[2];
static void l_unlink(u8 *o) {   /* removals really unlink, so the loops end */
  for (int i = 0; i < 8; i++) if (PTR(LS->obj[i], 0x10) == o) PTR(LS->obj[i], 0x10) = o ? PTR(o, 0x10) : 0;
}
static u8 __thiscall lr_remove(u8 *l, u8 *o) { llog(0x812); llog(loff(l)); llog(loff(o)); l_unlink(o); return 1; }
static void __thiscall lr_minit(u8 *b, u8 *r) { llog(0x813); llog(loff(b)); llog(loff(r)); }
static void __fastcall lr_mdtor(u8 *b) { llog(0x814); llog(loff(b)); llog(*(u32 *)b); }
static u8 __fastcall lr_soupd(u8 *b) { llog(0x816); llog(loff(b)); return (u8)lnext(); }
static void __thiscall lr_rot(u8 *b, s32 x, s32 y, s32 z) { llog(0x817); llog(loff(b)); llog((u32)x); llog((u32)y); llog((u32)z); }
static void __thiscall lr_place(u8 *o, const s32 *p, const s32 *v, s32 s) { llog(0x818); llog(loff(o)); llog3(p); llog3(v); llog((u32)s); }
static u8 *__fastcall lr_getin(u8 *s) { llog(0x819); llog(loff(s)); return LS->inp; }
static u8 *__thiscall lr_find(u8 *cm, const char *n) { llog(0x81a); llog(loff(cm)); llog((u32)n); return lnext() & 3 ? LS->heap + 8 : 0; }
static void __thiscall lr_switch(u8 *cm, u8 *c) { llog(0x81b); llog(loff(cm)); llog(loff(c)); }
static u8 __cdecl lr_world(void) { llog(0x81c); return ++g_lworld[g_lsd] < 6 && (lnext() & 3); }
static void __cdecl lr_render(void) { llog(0x81d); }
static void __fastcall lr_poll(u8 *p) { llog(0x81e); llog(loff(p)); }
static void __fastcall lr_music(u8 *p) { llog(0x81f); llog(loff(p)); }
static s32 __thiscall lr_play(u8 *b, u32 id, s32 x, s32 y, s32 z) { llog(0x820); llog(loff(b)); llog(id); llog((u32)x); llog((u32)y); llog((u32)z); return 0; }
static void __fastcall lr_complete(u8 *r) { llog(0x821); llog(loff(r)); }
static u8 __fastcall lr_landnext(u8 *r) { llog(0x822); llog(loff(r)); return (u8)(lnext() & 1); }
static u8 __thiscall lr_spot(u8 *r, s32 *p) {
  llog(0x823); llog(loff(r));
  for (int k = 0; k < 3; k++) p[k] = I32(LS->obj[0], 0x28 + 4 * k) + (s32)(lnext() % 0x2000000) - 0x1000000;
  return lnext() % 5 != 0;
}
static u8 *__fastcall lr_findplayer(u8 *l) { llog(0x824); llog(loff(l)); return LS->part[0]; }
static u8 *__fastcall lr_carrier(u8 *l) { llog(0x825); llog(loff(l)); return lnext() % 5 ? LS->carrier : 0; }
static u8 *__thiscall lr_byobj(u8 *l, u8 *o) { llog(0x826); llog(loff(l)); llog(loff(o)); g_llast[g_lsd] = o; u32 r = lnext() % 4; return r < 3 ? LS->part[r] : 0; }
static void __fastcall lr_jumpout(u8 *p) { llog(0x827); llog(loff(p)); }
static void __fastcall lr_pplace(u8 *p) { llog(0x828); llog(loff(p)); }
static void __fastcall lr_p3b0(u8 *p) { llog(0x829); llog(loff(p)); }
static u8 __fastcall lr_pb00(u8 *p) { llog(0x82a); llog(loff(p)); return (u8)(lnext() % 3 == 0); }
static void __fastcall lr_p2e0(u8 *p) { llog(0x82b); llog(loff(p)); l_unlink(g_llast[g_lsd]); }
static void __thiscall lr_mde0(u8 *m, u8 *o) { llog(0x82c); llog(loff(m)); llog(loff(o)); l_unlink(o); }
static u8 *__thiscall lr_findat(u8 *l, const s32 *p) {
  llog(0x82d); llog(loff(l)); llog3(p);
  u32 c = ++g_lfind[g_lsd], r = lnext() % 4;
  u8 *v = r < 3 ? LS->nav[r] : 0;
  if (c == 1) g_lfirst[g_lsd] = v;
  else if (c > 30) v = g_lfirst[g_lsd];
  return v;
}
static s32 __thiscall lr_fa30(u8 *n, s32 a) { llog(0x82e); llog(loff(n)); llog((u32)a); return ++g_lfa30[g_lsd] > 30 ? 1 : (s32)(lnext() % 3) - 1; }
static s32 __thiscall lr_listwing(u8 *m, u8 **l) {
  llog(0x82f); llog(loff(m));
  s32 n = (s32)(lnext() % 8) + 1;
  for (s32 i = 0; i < n; i++) l[i] = LS->obj[i];
  return n;
}
static u8 __thiscall lr_canengage(u8 *m, u8 a, u8 b) { llog(0x830); llog(loff(m)); llog(a); llog(b); return lnext() % 4 != 0; }
static void __thiscall lr_hud(u8 *h, s32 id, s32 v) { llog(0x831); llog(loff(h)); llog((u32)id); llog((u32)v); }
static void __fastcall lr_resctor(u8 *d) { llog(0x832); llog(loff(d)); llog(*(u32 *)d); }
static void __fastcall lr_objctor(u8 *d) { llog(0x833); llog(loff(d)); llog(*(u32 *)d); }
static void __fastcall lr_mobctor(u8 *d) { llog(0x834); llog(loff(d)); llog(*(u32 *)d); }
static void __thiscall lr_initinst(u8 *t, u8 *d) { llog(0x835); llog(loff(t)); llog(loff(d)); }
static void __fastcall lr_otdtor(u8 *t) { llog(0x836); llog(loff(t)); llog(*(u32 *)t); }
static u32 __thiscall lr_otload(u8 *t, u8 *f) { llog(0x837); llog(loff(t)); llog(loff(f)); return lnext(); }
static s32 lrnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void l_build(LSide *S) {
  rng_fill(S, sizeof(LSide));   /* (scrubbed: words in the DLL range are relocated by side copies) */
  static const char *mn[3] = {"MISNP002", "MISNP003", "MISNA001"};
  const char *m = mn[lrnd(0, 2)];
  for (int i = 0; i < 8; i++) S->mission[i] = (u8)m[i];
  PTR(S->mission, 0x79) = lrnd(0, 3) ? S->nav[lrnd(0, 2)] : 0;
  I32(S->mission, 0xa1) = (s32)(0xfeed00a1u + (u32)lrnd(0, 8));
  for (int i = 0; i < 8; i++) {
    u8 *o = S->obj[i];
    for (int k = 0; k < 3; k++) I32(o, 0x28 + 4 * k) = lrnd(-0x4000000, 0x4000000);
    for (int k = 0; k < 9; k++) I32(o, 0x34 + 4 * k) = lrnd(-0x100, 0x100);
    for (int k = 0; k < 3; k++) I32(o, 0x58 + 4 * k) = lrnd(-0x10000, 0x10000);
    PTR(o, 0x10) = lrnd(0, 2) || i == 7 ? 0 : S->obj[lrnd(i + 1, 7)];   /* acyclic */
    U8(o, 0x1c) = (u8)(lrnd(0, 4) ? rng_next() : (lrnd(0, 1) ? 0xde : 0x5e));
    int t = lrnd(0, 2);
    PTR(o, 0x24) = S->type[t];
    PTR(o, 0xa0) = S->w[i];
    PTR(S->w[i], 8) = S->wt;
  }
  for (int t = 0; t < 3; t++) { PTR(S->type[t], 0x28) = S->tin[t]; I32(S->tin[t], 0x10) = lrnd(0, 3) ? lrnd(0, 0x6400) : lrnd(0, 0x40000); }
  for (int k = 0; k < 3; k++) I32(S->carrier, 0x28 + 4 * k) = lrnd(-0x4000000, 0x4000000);
  for (int k = 0; k < 12; k++) I32(S->carrier, 0x34 + 4 * k) = lrnd(-0x100, 0x100);
  for (int i = 0; i < 3; i++) {
    I32(S->nav[i], 0x16) = lrnd(0, 1);
    U8(S->nav[i], 0x1e) = (u8)lrnd(0, 1);
    I32(S->nav[i], 0x21) = lrnd(-0x40000, 0x40000); I32(S->nav[i], 0x25) = lrnd(-0x40000, 0x40000); I32(S->nav[i], 0x29) = lrnd(-0x40000, 0x40000);
  }
  for (int i = 0; i < 3; i++) U8(S->part[i], 0x50) = (u8)rng_next();
}
static int t_flight(void) {
  static const struct { u32 at; void *fn; } R[] = {
    {0x491080, (void *)lr_new}, {0x490810, (void *)lr_delete}, {0x491050, (void *)lr_rand}, {0x48cb40, (void *)lr_refset},
    {0x486a40, (void *)lr_next}, {0x486970, (void *)lr_remove}, {0x45dd40, (void *)lr_minit}, {0x45dd60, (void *)lr_mdtor},
{0x48c920, (void *)lr_soupd}, {0x424ff0, (void *)lr_rot}, {0x46c1b0, (void *)lr_place},
    {0x46c1d0, (void *)lr_getin}, {0x48cc10, (void *)lr_find}, {0x48cdb0, (void *)lr_switch}, {0x41f550, (void *)lr_world},
    {0x41f6c0, (void *)lr_render}, {0x40f740, (void *)lr_poll}, {0x439520, (void *)lr_music}, {0x438f60, (void *)lr_play},
    {0x469090, (void *)lr_complete}, {0x469050, (void *)lr_landnext}, {0x469270, (void *)lr_spot}, {0x44f0e0, (void *)lr_findplayer},
    {0x44f200, (void *)lr_carrier}, {0x44f150, (void *)lr_byobj}, {0x44ee40, (void *)lr_jumpout}, {0x44eb20, (void *)lr_pplace},
    {0x44e3b0, (void *)lr_p3b0}, {0x44eb00, (void *)lr_pb00}, {0x44e2e0, (void *)lr_p2e0}, {0x44fde0, (void *)lr_mde0},
    {0x44fd00, (void *)lr_findat}, {0x44fa30, (void *)lr_fa30}, {0x452bc0, (void *)lr_listwing}, {0x450ef0, (void *)lr_canengage},
    {0x459450, (void *)lr_hud}, {0x486f10, (void *)lr_resctor}, {0x48c880, (void *)lr_objctor}, {0x45dd10, (void *)lr_mobctor},
    {0x46c970, (void *)lr_initinst}, {0x46c910, (void *)lr_otdtor}, {0x46c9e0, (void *)lr_otload}};
  enum { NR = sizeof R / sizeof R[0] };
  static u8 sv[NR][5];
  static const u32 G[] = {0x004a2d9c, 0x004a3524, 0x004a41a0, 0x004a41c8, 0x004a3aa8, 0x004a3340, 0x004a3344, 0x004a2708, 0x004a3a84, 0x004ab280, 0x004ab3c0, 0x004a41ac};
  enum { NG = sizeof G / sizeof G[0] };
  u32 gsave[NG], gres[2][NG];
  for (int i = 0; i < NG; i++) gsave[i] = GLOBAL(G[i], u32);
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 24000; it++) {
    int op = it % 19;
    l_build(&g_ls[0]);
    for (int i = 0; i < 128; i++) g_lstream[i] = rng_next();
    u32 a = rng_next(), r[2], gv[NG];
    for (int i = 0; i < NG; i++) gv[i] = rng_next();
    gv[2] = (u32)lrnd(0, 1); gv[7] = (u32)lrnd(0, 1); gv[9] = (u32)lrnd(1, 0x200);
    const u8 *A = (const u8 *)&g_ls[0]; u8 *Bp = (u8 *)&g_ls[1];
    for (u32 i = 0; i + 4 <= sizeof(LSide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(LSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    {   /* the mission's start nav pointer is unaligned (+0x79) */
      u32 at = (u32)(g_ls[0].mission - A) + 0x79, v = *(const u32 *)(A + at);
      if (v >= (u32)A && v < (u32)A + sizeof(LSide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + at) = v;
    }
    for (int s = 0; s < 2; s++) {
      LSide *S = &g_ls[s];
      g_lsd = s; g_lln[s] = 0; g_lpos[s] = 0; g_lworld[s] = 0; g_lfind[s] = 0; g_lfa30[s] = 0; g_lnextn[s] = 0;
      for (int i = 0; i < NG - 2; i++) GLOBAL(G[i], u32) = gv[i];
      GLOBAL(0x004ab3c0, u8 *P32) = S->obj[0]; GLOBAL(0x004a41ac, u8 *P32) = S->mission;
      u8 *b = S->obj[a % 8];
      switch (op) {
        case 0: if (s) Buoy_Init(b, S->carrier); else ORIG(0x00433f00, void(__thiscall *)(u8 *, u8 *))(b, S->carrier); r[s] = 0; break;
        case 1: r[s] = s ? Buoy_TargetClass(b) : ORIG(0x00433f80, u32(__fastcall *)(u8 *))(b); break;
        case 2: r[s] = s ? Buoy_Update(b) : ORIG(0x00433f90, u8(__fastcall *)(u8 *))(b); break;
        case 3: r[s] = s ? Buoy_ImpactDamage(b, S->carrier) : ORIG(0x00433ff0, u32(__thiscall *)(u8 *, u8 *))(b, S->carrier); break;
        case 4: if (s) Buoy_dtor(b); else ORIG(0x00434000, void(__fastcall *)(u8 *))(b); r[s] = 0; break;
        case 5: if (s) Flight_JumpSequence((s32)(a >> 8 & 1)); else Flight_JumpSequence_((s32)(a >> 8 & 1)); r[s] = 0; break;
        case 6: if (s) Flight_JumpThunk(b, (s32)(a >> 8 & 1)); else ORIG(0x00434010, void(__thiscall *)(u8 *, s32))(b, (s32)(a >> 8 & 1)); r[s] = 0; break;
        case 7: if (s) Flight_TakeoffSequence(b); else ORIG(0x00434130, void(__fastcall *)(u8 *))(b); r[s] = 0; break;
        case 8: if (s) Flight_LandingSequence(b); else ORIG(0x004342a0, void(__fastcall *)(u8 *))(b); r[s] = 0; break;
        case 9: if (s) Flight_DoRouteEndOrder(); else ORIG(0x00434510, void(__cdecl *)(void))(); r[s] = 0; break;
        case 10: {
          u8 *list[8];
          s32 n = (s32)(a % 9);
          for (s32 i = 0; i < 8; i++) list[i] = S->obj[(i + (a >> 4)) % 8];
          s32 spd = (s32)(a >> 12 & 0xffff);
          u8 wide = (u8)(a >> 28 & 1);
          r[s] = s ? Autopilot_ArrangeFormation(list, n, (s32 *)(S->carrier + 0x28), S->carrier + 0x34, spd, wide)
                   : Autopilot_ArrangeFormation_(list, n, (s32 *)(S->carrier + 0x28), S->carrier + 0x34, spd, wide);
          break;
        }
        case 12: r[s] = s ? BuoyType_Load(S->carrier, b) : ORIG(0x00433e00, u32(__thiscall *)(u8 *, u8 *))(S->carrier, b); break;
        case 13: r[s] = loff(s ? BuoyType_Create(S->carrier) : ORIG(0x00433e10, u8 *(__thiscall *)(u8 *))(S->carrier)); break;
        case 14: r[s] = loff(s ? Buoy_DeletingDtor(b, (u8)a) : ORIG(0x00433e80, u8 *(__thiscall *)(u8 *, u8))(b, (u8)a)); break;
        case 15: r[s] = s ? BuoyType_ClassId() : ORIG(0x00433ea0, u32(__cdecl *)(void))(); break;
        case 16: if (s) BuoyType_dtor(b); else ORIG(0x00433eb0, void(__fastcall *)(u8 *))(b); r[s] = 0; break;
        case 17: r[s] = loff(s ? BuoyType_DeletingDtor(b, (u8)a) : ORIG(0x00433ec0, u8 *(__thiscall *)(u8 *, u8))(b, (u8)a)); break;
        case 18: if (s) Buoy_Clear(b); else ORIG(0x00433ee0, void(__fastcall *)(u8 *))(b); r[s] = 0; break;
        case 11: if (s) Autopilot_Engage((u8)(a >> 8 & 1)); else Autopilot_Engage_((u8)(a >> 8 & 1)); r[s] = 0; break;
      }
      for (int i = 0; i < NG; i++) gres[s][i] = GLOBAL(G[i], u32);
      gres[s][NG - 2] = loff((void *)gres[s][NG - 2]); gres[s][NG - 1] = loff((void *)gres[s][NG - 1]);
    }
    int ld = g_lln[0] != g_lln[1];
    u32 li = 0;
    for (; li < g_lln[0] && li < g_lln[1] && li < 512; li++) if (g_llog[0][li] != g_llog[1][li]) { ld = 1; li++; break; }
    if (ld && bad < 4) for (int s2 = 0; s2 < 2; s2++) {
      log_fmt("   side %d:", s2);
      for (u32 i = li > 12 ? li - 12 : 0; i < li + 8 && i < g_lln[s2] && i < 512; i++) log_fmt(" %x", g_llog[s2][i]);
      log_fmt("\n");
    }
    int gd = 0;
    for (int i = 0; i < NG; i++) if (gres[0][i] != gres[1][i]) gd = i + 1;
    int md = 0;
    for (u32 i = 0; i < sizeof(LSide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(LSide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(Bp + j);
        if (p >= (u32)A && p < (u32)A + sizeof(LSide) && p - (u32)A == q - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = (int)i + 1; break; }
    }
    int dd = ld || gd || md || r[0] != r[1];
    if (dd && bad < 10)
      log_fmt("  op %d step %d: log %d at %u (%u/%u: %x/%x) globals %d mem %x ret %x/%x\n", op, it, ld, li ? li - 1 : 0, g_lln[0], g_lln[1],
              li && li <= 512 ? g_llog[0][li - 1] : 0, li && li <= 512 ? g_llog[1][li - 1] : 0, gd, md ? md - 1 : 0, r[0], r[1]);
    bad += dd;
  }
  for (int i = 0; i < NR; i++) port_redirect(R[i].at, 0, sv[i]);
  for (int i = 0; i < NG; i++) GLOBAL(G[i], u32) = gsave[i];
  return bad;
}
const Test flight_tests[] = {{"flightseq", t_flight}, {0}};
#else
const Test flight_tests[] = {{0}};
#endif
