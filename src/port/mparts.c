/* Mission parts, areas, spots and scenes, and the mission's object
   helpers. Ported from the assembly.

   Part (0x7e, packed): +0 model (8), +9 the alternative model (8), +0x12
   (8), +0x1b id (its cast entry), +0x1f placed relative to the player,
   +0x20 its position reference (area, offset: PosRef), +0x24..0x2c offset
   (24.8), +0x30 heading, +0x34 pitch, +0x38 speed, +0x3c side, +0x40 the
   part it is ordered on, +0x44..0x4c an offset, +0x50 flags (1 active, 2
   dead, 4, 8 alternative update, 0x10, 0x20, 0x40), +0x54 its timer,
   +0x58 the jump countdown, +0x5c jumping in, +0x5d / +0x61, +0x65 a team
   member, +0x66 / +0x6a / +0x6e / +0x72 the spawn / update / deactivate /
   alternative update programs, +0x76 its object (ObjRef), +0x7a the nav
   (spot) it heads for.
   Area: vtable (+0 the kind, +4 contains), +4 name (0x20), +0x24..0x2c
   centre, +0x30 named (not "."), then the kind's sizes from +0x31.
   Spot (0x10): a PosRef. Scene (0x2d): +0 on, +1 active, +2 the mission,
   +6 area, +0xa / +0xe / +0x12 start / tick / end programs, +0x16 / +0x1a
   its part ids. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Mem_LargestFreeBlock ORIG(0x00480d7e, s32(__cdecl *)(void))
#define Iff_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define Iff_ExitForm ORIG(0x00483950, void(__thiscall *)(u8 *))
#define Iff_Read ORIG(0x00483c50, void(__thiscall *)(u8 *, void *, u32))
#define File_ReadByte ORIG(0x00483e30, u8(__thiscall *)(u8 *))
#define File_ReadLong ORIG(0x00483e70, s32(__thiscall *)(u8 *))
#define Error ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define crt_strncmp ORIG(0x00490e80, s32(__cdecl *)(const char *, const char *, u32))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define FixedMul ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedMul_To ORIG(0x00427dd0, s32 *(__cdecl *)(s32 *, s32 *, s32 *))
#define Fixed_MulAssign ORIG(0x00406440, void(__thiscall *)(s32 *, s32 *))
#define Vec3_Self ORIG(0x00406030, s32 *(__thiscall *)(s32 *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(s32 *, s32 *))
#define Vec3_Heading ORIG(0x0046d8a0, s32 *(__thiscall *)(s32 *, s32 *))
#define Vec3_Pitch ORIG(0x0046d7c0, s32 *(__thiscall *)(s32 *, s32 *))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__thiscall *)(s32 *))
#define Matrix3_SetIdentity ORIG(0x0046e0d0, void(__thiscall *)(s32 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(s32 *, const void *))
#define Matrix3_ApplyPitch ORIG(0x0046e1b0, void(__thiscall *)(s32 *, s32 *))
#define Matrix3_ApplyYaw ORIG(0x0046e510, void(__thiscall *)(s32 *, s32 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, void(__thiscall *)(s32 *))
#define PosRef_Resolve ORIG(0x0044c4d0, s32 *(__thiscall *)(u8 *, s32 *))
#define MissionVM_RunProgram ORIG(0x0044dbb0, void(__stdcall *)(s32, u8 *))
#define ProgList_Get ORIG(0x0044db50, s32(__thiscall *)(u8 *, s32))
#define Mission_GetPlayerShip ORIG(0x00450e20, u8 *(__cdecl *)(void))
#define Mission_GetSlotPart ORIG(0x00452c20, u8 *(__thiscall *)(u8 *))
#define Mission_IsTeamPart ORIG(0x00452b80, s32(__thiscall *)(u8 *, u8 *))
#define Mission_SceneChanged ORIG(0x00450ec0, void(__cdecl *)(void))
#define Cache_Preload ORIG(0x00456100, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__thiscall *)(u8 *))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define Object_Kill ORIG(0x00434ee0, void(__cdecl *)(u8 *, s32))
#define ObjectList_Add ORIG(0x004867b0, void(__thiscall *)(u8 *, u8 *))
#define ObjectList_RemoveAndDelete ORIG(0x00486970, void(__thiscall *)(u8 *, u8 *))
#define Pilot_LoadAIProfile ORIG(0x00432cb0, void(__thiscall *)(u8 *, u8 *))
#define SoundBank_Play ORIG(0x00438f60, void(__thiscall *)(u8 *, u32, s32, s32, s32))
#define CameraManager_Find ORIG(0x0048cc10, u8 *(__thiscall *)(u8 *, const char *))
#define CameraManager_Switch ORIG(0x0048cdb0, void(__thiscall *)(u8 *, u8 *))

#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_FrameTicks GLOBAL(0x004ab280, s32)
#define g_Player GLOBAL(0x004ab3c0, u8 *P32)
#define g_ErrBuf ((char *)0x004aa2a8)
#define g_ObjectList ((u8 *)0x004b2540)
#define g_CameraManager ((u8 *)0x004b1830)
#define g_SoundBank ((u8 *)0x004a9580)
#define g_SoundVolume GLOBAL(0x004a3a84, s32)
#define g_JumpSize GLOBAL(0x004a2dac, u8)
#define g_FriendlyCount GLOBAL(0x004a41b4, s32)
#define g_EnemyCount GLOBAL(0x004a41bc, s32)
#define g_WingSlot GLOBAL(0x004a41cc, s32)
#define g_Origin ((s32 *)0x004b1938)
#define TAG(a, b, c, d) ((u32)(a) | (u32)(b) << 8 | (u32)(c) << 16 | (u32)(d) << 24)
#define SKIP(f) (I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8)
#define CHUNK_END(f) (I32(f, 0x90) + I32(f, 0x94) + 8)
static void err(const char *f) { crt_sprintf(g_ErrBuf, f); Error(g_ErrBuf); }

void __fastcall Part_Spawn(u8 *p);
void __fastcall Part_Place(u8 *p);
void __fastcall Part_Activate(u8 *p);
void __fastcall Part_Deactivate(u8 *p);
void __fastcall Part_Remove(u8 *p);
u8 *__thiscall PartList_FindById(u8 *l, s32 id);
const char *__fastcall Part_GetCastName(u8 *p);
s32 *__thiscall Part_GetPosition(u8 *p, s32 *out);
s32 *__thiscall SpotList_GetPosition(u8 *l, s32 *out, s32 k);
u8 __thiscall Mission_GetWingmanSlot(u8 *l, u8 *o);
u8 *__thiscall AreaList_Get(u8 *l, u32 k);
u8 *__thiscall Mission_CreateObject(u8 *m, const char *model, const char *name, s32 *pos, s32 *mat, s32 speed);
void __thiscall Mission_AddObject(u8 *m, u8 *o);
void __thiscall Mission_DeleteObject(u8 *m, u8 *o);

/* 0044dcb0 */
void __fastcall Part_Reset(u8 *p) {
  I32(p, 0x40) = -1;
  I32(p, 0x54) = 0; I32(p, 0x58) = 0; U8(p, 0x5c) = 0;
  U32(p, 0x50) &= ~0x7fu;
  U8(p, 0x65) = 0;
  I32(p, 0x76) = 0;
  I32(p, 0x7a) = -1;
}

/* 0044dd00: a 0x5d-byte record */
void __thiscall Part_Load(u8 *p, u8 *f) {
  u8 *m = g_Mission, b[0x5d];
  Part_Reset(p);
  Iff_Read(f, b, 0x5d);
  I32(p, 0x1b) = I32(b, 0);
  crt_strncpy((char *)p, (const char *)b + 4, 8); p[8] = 0;
  crt_strncpy((char *)p + 9, (const char *)b + 0xc, 8); p[0x11] = 0;
  crt_strncpy((char *)p + 0x12, (const char *)b + 0x14, 8); p[0x1a] = 0;
  PTR(p, 0x20) = AreaList_Get(m + 0x1b, U32(b, 0x1c));
  U8(p, 0x1f) = b[0x20];
  I32(p, 0x24) = I32(b, 0x21) << 8; I32(p, 0x28) = I32(b, 0x25) << 8; I32(p, 0x2c) = I32(b, 0x29) << 8;
  for (int k = 0; k < 8; k++) I32(p, 0x30 + 4 * k) = I32(b, 0x2d + 4 * k);
  I32(p, 0x66) = ProgList_Get(m + 0x4f, I32(b, 0x4d));
  I32(p, 0x6a) = ProgList_Get(m + 0x4f, I32(b, 0x51));
  I32(p, 0x6e) = ProgList_Get(m + 0x4f, I32(b, 0x55));
  I32(p, 0x72) = ProgList_Get(m + 0x4f, I32(b, 0x59));
  I32(p, 0x61) = 0; I32(p, 0x5d) = 0;
  Cache_Preload((u8 *)0x004ab360, p);
}

/* the model to bring in: its own while it has never been on, the
   alternative (with no programs) once dead */
static const char *part_model(u8 *p) {
  if (U32(p, 0x50) & 1 || PTR(p, 0x76)) return 0;
  if (!(U32(p, 0x50) & 2)) return (const char *)p;
  I32(p, 0x72) = 0; I32(p, 0x6e) = 0; I32(p, 0x6a) = 0; I32(p, 0x66) = 0;
  return (const char *)p + 9;
}
/* a ship just made for the part: its side, its cast's flags, its order on
   the part named, the side counts */
static void part_ship(u8 *p) {
  u8 *o = PTR(p, 0x76);
  if (U32(p, 0x50) & 2 || (U8(o, 0x1c) & 0x7f) != 0x5e) return;
  I32(o, 0x70) = I32(p, 0x3c);
  u8 *m = g_Mission, *c = 0;
  if (I32(m, 0x33) > I32(p, 0x1b)) c = PTR(m, 0x37) + I32(p, 0x1b) * 13;
  I32(PTR(p, 0x76), 0xd4) = I32(c, 9);
  u8 *q = PartList_FindById(g_Mission + 0x3b, I32(p, 0x40));
  if (q) { o = PTR(p, 0x76); VT(o, 0x28, s32(__thiscall *)(u8 *, u32, u8 *, s32 *, s32))(o, 0xfeed00b3, PTR(q, 0x76), g_Origin, 0); }
  if (I32(p, 0x3c) == -1) g_EnemyCount++;
  else if (I32(p, 0x3c) == 1) g_FriendlyCount++;
}

/* 0044de40: make the part's object where its reference says, or relative
   to the player's ship */
void __fastcall Part_Spawn(u8 *p) {
  if (U8(p, 0x65)) return;
  const char *model = part_model(p);
  if (!model || !*model) return;
  s32 pos[3], hd, pt, t, mt[9], r[9], nh, *v;
  if (U8(p, 0x1f)) {
    Matrix3_ctor(mt);
    Matrix3_Copy(mt, Mission_GetPlayerShip() + 0x34);
    hd = (I32(p, 0x30) << 8) + *Vec3_Heading(mt + 3, &t);
    pt = (I32(p, 0x34) << 8) + *Vec3_Pitch(mt + 3, &t);
    u8 *s = Mission_GetPlayerShip();
    pos[0] = I32(s, 0x28); pos[1] = I32(s, 0x2c); pos[2] = I32(s, 0x30);
    for (int k = 0; k < 3; k++) {
      s32 d = I32(p, 0x24 + 4 * k), a = FixedMul(mt[3 * k], d), b = FixedMul(mt[3 * k + 1], d), c = FixedMul(mt[3 * k + 2], d);
      pos[0] += a; pos[1] += b; pos[2] += c;
    }
  } else {
    v = PosRef_Resolve(p + 0x20, mt);
    pos[0] = v[0]; pos[1] = v[1]; pos[2] = v[2];
    hd = I32(p, 0x30) << 8; pt = I32(p, 0x34) << 8;
  }
  Matrix3_ctor(r);
  Matrix3_SetIdentity(r);
  nh = -hd;
  Matrix3_ApplyYaw(r, &nh);
  Matrix3_ApplyPitch(r, &pt);
  Matrix3_Orthonormalize(r);
  s32 sp = I32(p, 0x38);
  u8 *o = Mission_CreateObject(g_Mission, model, Part_GetCastName(p), pos, r, sp);
  ObjRef_Set(p + 0x76, o);
  if (!PTR(p, 0x76)) return;
  part_ship(p);
  char nb[12];
  crt_strncpy(nb, (const char *)0x004a4384, 8);
  nb[8] = 0;
  o = PTR(p, 0x76);
  if (I32(o, 4) == I32(nb, 0) && I32(o, 8) == I32(nb, 4)) U8(o, 0x1c) &= 0xf7;
  Part_Activate(p);
}

/* 0044e150: make it beside another part's object (offset), heading as
   that one does at its speed */
void __thiscall Part_SpawnBeside(u8 *p, u8 *q, s32 *off) {
  if (U8(p, 0x65)) return;
  const char *model = part_model(p);
  if (!model || !*model) return;
  u8 *o = PTR(q, 0x76);
  if (!o) Error((const char *)0x004a438c);
  s32 pos[3], mt[9], vel[3], spd;
  pos[0] = I32(o, 0x28) + off[0]; pos[1] = I32(o, 0x2c) + off[1]; pos[2] = I32(o, 0x30) + off[2];
  Matrix3_Copy(mt, o + 0x34);
  Vec3_Length(VT(o, 0x20, s32 *(__thiscall *)(u8 *, s32 *))(o, vel), &spd);
  u8 *n = Mission_CreateObject(g_Mission, model, Part_GetCastName(p), pos, mt, spd >> 8);
  ObjRef_Set(p + 0x76, n);
  if (!PTR(p, 0x76)) return;
  part_ship(p);
  Part_Activate(p);
}

/* 0044e2e0 */
void __fastcall Part_Remove(u8 *p) {
  u8 *o = PTR(p, 0x76);
  if (o) {
    if (!(U32(p, 0x50) & 2) && (U8(o, 0x1c) & 0x7f) == 0x5e) {
      if (I32(p, 0x3c) == -1) g_EnemyCount--;
      else if (I32(p, 0x3c) == 1) g_FriendlyCount--;
    }
    Mission_DeleteObject(g_Mission, PTR(p, 0x76));
  }
  U32(p, 0x50) &= ~1u;
}

/* 0044e330 / 0044e350 */
void __thiscall Part_StartJumpIn(u8 *p, s32 t) {
  if (U8(p, 0x65)) return;
  U8(p, 0x5c) = 1; U32(p, 0x50) |= 1; I32(p, 0x58) = t;
}
void __thiscall Part_StartJumpOut(u8 *p, s32 t) { U8(p, 0x5c) = 0; I32(p, 0x58) = t; }

/* 0044e360 / 0044e370 */
void __fastcall Part_ReviveSpawn(u8 *p) { if (!U8(p, 0x65)) { U32(p, 0x50) &= ~2u; Part_Spawn(p); } }
void __fastcall Part_RevivePlace(u8 *p) { if (!U8(p, 0x65)) { U32(p, 0x50) &= ~2u; Part_Place(p); } }

/* 0044e380 / 0044e3b0 */
void __fastcall Part_Activate(u8 *p) {
  I32(p, 0x54) = 0;
  U32(p, 0x50) = (U32(p, 0x50) | 1) & ~0xcu;
  MissionVM_RunProgram(I32(p, 0x66), p);
}
void __fastcall Part_Deactivate(u8 *p) {
  if (!(U32(p, 0x50) & 1)) return;
  U32(p, 0x50) = (U32(p, 0x50) & ~1u) | 2;
  MissionVM_RunProgram(I32(p, 0x6e), p);
}

/* 0044e3e0: put it out of action: a ship is disabled (a wingman's slot
   noted lost), anything else killed; the player's ends the mission */
void __fastcall Part_Disable(u8 *p) {
  u8 *o = PTR(p, 0x76);
  if (!o) return;
  if (o == g_Player) { GLOBAL(0x004a2d90, u8) = 1; return; }
  if ((U8(o, 0x1c) & 0x7f) == 0x5e) {
    if (U8(o, 0x7d)) return;
    U8(o, 0x7d) = 1;
    I32(PTR(p, 0x76), 0x90) = 0x300;
    u8 s = Mission_GetWingmanSlot(g_Mission + 0x3b, PTR(p, 0x76));
    u8 *m;
    switch (s) {
      case 1: m = g_Mission; if (I32(m, 0x4dc) != -1) GLOBAL(0x004a57f0, u8) = 1; break;
      case 2: m = g_Mission; if (I32(m, 0x4e0) != -1) GLOBAL(0x004a57f4, u8) = 1; break;
      case 3: m = g_Mission; if (I32(m, 0x4e4) != -1) GLOBAL(0x004a57f8, u8) = 1; break;
    }
    GLOBAL(0x004ab880, s32) = 2;
    return;
  }
  Object_Kill(o, 0);
  Part_Deactivate(p);
}

/* 0044e4d0: an order (0xfeed00a4..bf) for the part's object, with what it
   is about: an area, a spot, another part; the target and where to go
   handed on through the object's vtable +0x28. The locals are as the
   original lays them out (a spot read lands across two of them). */
s32 __thiscall Part_GiveOrder(u8 *p, s32 op, s32 arg, s32 arg2) {
  u8 *q = 0;
  u32 L[14];   /* +0 order, +1 temp, +4 where, +7 target, +8 extra, +11 */
  if (!PTR(p, 0x76) || U32(p, 0x50) & 2) return 0;
  u8 *m = g_Mission;
  L[7] = 0; L[8] = 0;
  L[0] = (u32)op;
  I32(p, 0x7a) = -1;
  s32 *r;
  switch ((u32)op - 0xfeed00a4u) {
    case 0x00: {
      r = Part_GetPosition(p, (s32 *)&L[1]);
      L[11] = (u32)r[0]; L[12] = (u32)r[1]; L[13] = (u32)r[2];
      u8 *a = AreaList_Get(m + 0x1b, (u32)arg);
      if (VT(a, 4, s32(__thiscall *)(u8 *, s32 *))(a, (s32 *)&L[11])) return 0;
      L[0] = 0xfeed00a5;
      L[4] = U32(a, 0x24); L[5] = U32(a, 0x28); L[6] = U32(a, 0x2c);
      if (arg2 == -1) { err((const char *)0x004a43dc); break; }
      SpotList_GetPosition(m + 0x23, (s32 *)&L[8], arg2);
      L[8] = (u32)&L[1];
      break;
    }
    case 0x01: case 0x02: case 0x09:   /* a5 a6 ad */
      if (arg2 == -1) err((const char *)0x004a43f4);
      else { SpotList_GetPosition(m + 0x23, (s32 *)&L[8], arg2); L[8] = (u32)&L[1]; }
      goto spot;
    case 0x04: case 0x05:   /* a8 a9: on a part, heading where it heads */
      q = PartList_FindById(m + 0x3b, arg);
      if (!q) { L[0] = op == (s32)0xfeed00a8 ? (u32)-2 : (u32)-1; break; }
      r = Part_GetPosition(q, (s32 *)&L[1]);
      L[4] = (u32)r[0]; L[5] = (u32)r[1]; L[6] = (u32)r[2];
      I32(p, 0x7a) = I32(q, 0x7a);
      break;
    case 0x06: case 0x1b: goto spot;   /* aa bf */
    case 0x07:   /* ab: at an offset, on a part (its own by default) */
      if (arg == -1) arg = I32(p, 0x40);
      q = PartList_FindById(m + 0x3b, arg);
      if (!q) { L[0] = (u32)-2; break; }
      L[4] = U32(p, 0x44) << 8; L[5] = U32(p, 0x48) << 8; L[6] = U32(p, 0x4c) << 8;
      I32(p, 0x7a) = I32(q, 0x7a);
      break;
    case 0x08:   /* ac */
      q = PTR(m, 0x81);
      L[8] = (u32)arg;
      break;
    case 0x0f: case 0x11:   /* b3 b5 */
      q = PartList_FindById(m + 0x3b, arg);
      if (!q) { L[0] = (u32)-2; break; }
      r = Part_GetPosition(q, (s32 *)&L[1]);
      L[4] = (u32)r[0]; L[5] = (u32)r[1]; L[6] = (u32)r[2];
      break;
    case 0x10:   /* b4 */
      r = SpotList_GetPosition(m + 0x23, (s32 *)&L[1], arg);
      L[4] = (u32)r[0]; L[5] = (u32)r[1]; L[6] = (u32)r[2];
      break;
    default: break;
  }
  if (0) {
  spot:
    r = SpotList_GetPosition(m + 0x23, (s32 *)&L[1], arg);
    L[4] = (u32)r[0]; L[5] = (u32)r[1]; L[6] = (u32)r[2];
    I32(p, 0x7a) = arg;
  }
  if (L[0] == (u32)-2) return 0;
  if (L[0] == (u32)-1) return 1;
  if (q) L[7] = U32(q, 0x76);
  u8 *o = PTR(p, 0x76);
  return VT(o, 0x28, s32(__thiscall *)(u8 *, u32, u32, s32 *, u32))(o, L[0], L[7], (s32 *)&L[4], L[8]);
}

/* 0044e8a0: a frame: an object-less part counts down its jump in (or
   drops out when done); a live one runs its update program (the
   alternative one leaves it once out of range of the nav part), heads
   where the nav order points, and counts down its jump out */
void __fastcall Part_Update(u8 *p) {
  u8 *m = g_Mission;
  s32 t;
  if (!PTR(p, 0x76)) {
    if (U32(p, 0x50) & 1 && !I32(p, 0x58)) Part_Deactivate(p);
    t = I32(p, 0x58);
    if (!t || !U8(p, 0x5c)) return;
    t -= g_FrameTicks;
    I32(p, 0x58) = t;
    if (t > 0) return;
    U32(p, 0x50) &= ~1u;
    Part_Spawn(p);
    I32(p, 0x58) = 0;
    return;
  }
  if (U32(p, 0x50) & 2) return;
  if (U32(p, 0x50) & 8) {
    MissionVM_RunProgram(I32(p, 0x72), p);
    s32 tmp[3], v[3], w[3], *c;
    u8 *np = PTR(m, 0x81);
    if (np) { s32 *r = Part_GetPosition(np, tmp); v[0] = r[0]; v[1] = r[1]; v[2] = r[2]; c = v; }
    else c = g_Origin;
    w[0] = c[0]; w[1] = c[1]; w[2] = c[2];
    tmp[0] = -w[0]; tmp[1] = -w[1]; tmp[2] = -w[2];
    w[0] = tmp[0]; w[1] = tmp[1]; w[2] = tmp[2];
    u8 *o = PTR(p, 0x76);
    s32 x = I32(o, 0x28) + tmp[0];
    w[1] += I32(o, 0x2c); w[2] += I32(o, 0x30);
    tmp[0] = Vec3_ApproxLength(x, w[1], w[2]);
    if (GLOBAL(0x004b36b0, s32) << 8 < tmp[0]) Part_Remove(p);
  } else {
    MissionVM_RunProgram(I32(p, 0x6a), p);
    if (PTR(PTR(m, 0x81), 0x76) == PTR(p, 0x76)) {
      s32 k = -1, e = I32(m, 0xa1);
      if (e == (s32)0xfeed00a6 || e == (s32)0xfeed00a7 || e == (s32)0xfeed00a2) k = I32(m, 0xa5);
      I32(p, 0x7a) = k;
    }
  }
  t = I32(p, 0x58);
  if (!t || U8(p, 0x5c)) return;
  t -= g_FrameTicks;
  I32(p, 0x58) = t;
  if (t > 0) return;
  Part_Remove(p);
  I32(p, 0x58) = 0;
}

/* 0044ea60: its cast entry (13 bytes: the name first) */
const char *__fastcall Part_GetCastName(u8 *p) {
  u8 *m = g_Mission;
  return I32(m, 0x33) > I32(p, 0x1b) ? (const char *)PTR(m, 0x37) + I32(p, 0x1b) * 13 : 0;
}

/* 0044ea80 */
s32 *__thiscall Part_GetPosition(u8 *p, s32 *out) {
  u8 *o = PTR(p, 0x76);
  if (!o) {
    s32 t[3], v[3], *r = PosRef_Resolve(p + 0x20, t);
    v[0] = r[0]; v[1] = r[1]; v[2] = r[2];
    out[0] = v[0]; out[1] = v[1]; out[2] = v[2];
    return out;
  }
  out[0] = I32(o, 0x28); out[1] = I32(o, 0x2c); out[2] = I32(o, 0x30);
  return out;
}

/* 0044eaf0 / 0044eb00 */
s32 __fastcall Part_IsTeam(u8 *p) { return Mission_IsTeamPart(g_Mission, p); }
u8 __fastcall Part_IsPlaced(u8 *p) { return PTR(p, 0x20) && PTR(p, 0x76) && !(U32(p, 0x50) & 0x20); }

/* 0044eb20: jump it in: a jump flash at the spot (if memory allows), the
   sound, and the countdown to its arrival */
void __fastcall Part_Place(u8 *p) {
  if (PTR(p, 0x76)) return;
  s32 t[3], s, a, b, pos[3], c, e, hd, pt, mt[9], nh, r[9], *v;
  (void)c; (void)e;
  if (U8(p, 0x1f)) {
    Matrix3_ctor(mt);
    Matrix3_Copy(mt, Mission_GetPlayerShip() + 0x34);
    hd = (I32(p, 0x30) << 8) + *Vec3_Heading(mt + 3, t);
    pt = (I32(p, 0x34) << 8) + *Vec3_Pitch(mt + 3, t);
    u8 *sh = Mission_GetPlayerShip();
    pos[0] = I32(sh, 0x28); pos[1] = I32(sh, 0x2c); pos[2] = I32(sh, 0x30);
    s = I32(p, 0x24);
    t[0] = FixedMul(mt[0], s);
    t[1] = *FixedMul_To(&a, mt + 1, &s);
    b = *FixedMul_To(&e, mt + 2, &s);
    pos[0] += t[0]; pos[1] += t[1]; pos[2] += b;
    s = I32(p, 0x28);
    t[0] = *FixedMul_To(&c, mt + 3, &s);
    t[1] = *FixedMul_To(&a, mt + 4, &s);
    b = *FixedMul_To(&e, mt + 5, &s);
    pos[0] += t[0]; pos[1] += t[1]; pos[2] += b;
    s = I32(p, 0x2c);
    Vec3_Self(t);
    t[0] = *FixedMul_To(&c, mt + 6, &s);
    t[1] = *FixedMul_To(&a, mt + 7, &s);
    t[2] = *FixedMul_To(&e, mt + 8, &s);
    pos[2] += t[2]; pos[0] += t[0]; pos[1] += t[1];
  } else {
    v = PosRef_Resolve(p + 0x20, mt);
    pos[0] = v[0]; pos[1] = v[1]; pos[2] = v[2];
    hd = I32(p, 0x30) << 8; pt = I32(p, 0x34) << 8;
  }
  Matrix3_ctor(r);
  Matrix3_SetIdentity(r);
  nh = -hd;
  Matrix3_ApplyYaw(r, &nh);
  Matrix3_ApplyPitch(r, &pt);
  Matrix3_Orthonormalize(r);
  g_JumpSize = 2;
  if (Mem_LargestFreeBlock() > 0x249f0) {
    u8 *f = Object_Spawn((const char *)0x004a4424);
    I32(f, 0x28) = pos[0]; I32(f, 0x2c) = pos[1]; I32(f, 0x30) = pos[2];
    I32(f, 0x58) = r[3]; I32(f, 0x5c) = r[4]; I32(f, 0x60) = r[5];
    s32 sp = I32(p, 0x38) << 8;
    I32(f, 0x58) = FixedMul(I32(f, 0x58), sp);
    I32(f, 0x5c) = FixedMul(I32(f, 0x5c), sp);
    Fixed_MulAssign((s32 *)(f + 0x60), &sp);
    Mission_AddObject(g_Mission, f);
  }
  SoundBank_Play(g_SoundBank, 0xdeaf002f, 0x8000, g_SoundVolume, 0);
  Part_StartJumpIn(p, 0x80);
}

/* 0044ee40: jump it out: a flash sized to the object, its velocity, the
   sound, the countdown */
void __fastcall Part_JumpOut(u8 *p) {
  u8 *o = PTR(p, 0x76);
  if (!o) return;
  s32 rad = I32(PTR(PTR(o, 0x24), 0x28), 0x10), t[3];
  if (Mem_LargestFreeBlock() > 0x249f0) {
    u8 *f;
    if (rad < 0x6400) { f = Object_Spawn((const char *)0x004a4424); g_JumpSize = 1; }
    else if (rad < 0x3e800) { f = Object_Spawn((const char *)0x004a4434); g_JumpSize = 2; }
    else { f = Object_Spawn((const char *)0x004a442c); g_JumpSize = 3; }
    o = PTR(p, 0x76);
    I32(f, 0x28) = I32(o, 0x28); I32(f, 0x2c) = I32(o, 0x2c); I32(f, 0x30) = I32(o, 0x30);
    o = PTR(p, 0x76);
    s32 *v = VT(o, 0x20, s32 *(__thiscall *)(u8 *, s32 *))(o, t);
    I32(f, 0x58) = v[0]; I32(f, 0x5c) = v[1]; I32(f, 0x60) = v[2];
    Mission_AddObject(g_Mission, f);
  }
  SoundBank_Play(g_SoundBank, 0xdeaf002e, 0x8000, g_SoundVolume, 0);
  Part_StartJumpOut(p, 0x80);
}

/* 0044ef40 .. 0044f230: +0 count, +4 the parts (op_new'd with a count) */
void __fastcall PartList_Init(u8 *l) { I32(l, 4) = 0; I32(l, 0) = 0; }

u8 *__fastcall Part_ctor(u8 *p) {
  I32(p, 0) = 0; I32(p, 4) = 0; p[8] = 0;
  I32(p, 9) = 0; I32(p, 0xd) = 0; p[0x11] = 0;
  I32(p, 0x12) = 0; I32(p, 0x16) = 0; p[0x1a] = 0;
  I32(p, 0x76) = 0;
  Part_Reset(p);
  return p;
}
void __fastcall Part_dtor(u8 *p) { ObjRef_Clear(p + 0x76); }

void __thiscall PartList_Load(u8 *l, u8 *f) {
  PartList_Init(l);
  u32 n = U32(f, 0x90) / 0x5d;
  U32(l, 0) = n;
  if (n * 0x5d != U32(f, 0x90)) err((const char *)0x004a443c);
  s32 c = I32(l, 0);
  u8 *a = op_new((u32)(c * 0x7e + 4));
  if (a) {
    I32(a, 0) = c;
    for (s32 k = 0; k < c; k++) Part_ctor(a + 4 + k * 0x7e);
    PTR(l, 4) = a + 4;
  } else PTR(l, 4) = 0;
  u8 *p = PTR(l, 4);
  for (s32 i = 0; I32(l, 0) > i; i++, p += 0x7e) Part_Load(p, f);
}

void __fastcall PartList_Free(u8 *l) {
  if (!I32(l, 0)) return;
  u8 *a = PTR(l, 4);
  if (a) {
    s32 n = I32(a - 4, 0);
    u8 *p = a + n * 0x7e;
    for (s32 k = n - 1; k >= 0; k--) { p -= 0x7e; Part_dtor(p); }
    op_delete(a - 4);
  }
  I32(l, 4) = 0; I32(l, 0) = 0;
}

u8 *__thiscall PartList_Get(u8 *l, u32 k) { return U32(l, 0) > k ? PTR(l, 4) + k * 0x7e : 0; }

u8 *__fastcall PartList_FindPlayer(u8 *l) {
  u8 *p = PTR(l, 4);
  for (s32 i = 0; I32(l, 0) > i; i++, p += 0x7e)
    if (!crt_strncmp(Part_GetCastName(p), (const char *)0x004a4188, 6)) return p;
  return 0;
}
u8 *__thiscall PartList_FindById(u8 *l, s32 id) {
  u8 *p = PTR(l, 4);
  for (s32 i = 0; I32(l, 0) > i; i++, p += 0x7e) if (I32(p, 0x1b) == id) return p;
  return 0;
}
u8 *__thiscall PartList_FindByObject(u8 *l, u8 *o) {
  u8 *p = PTR(l, 4);
  for (s32 i = 0; i < I32(l, 0); i++, p += 0x7e) if (PTR(p, 0x76) == o) return p;
  return 0;
}
void __fastcall PartList_Update(u8 *l) {
  u8 *p = PTR(l, 4);
  for (s32 i = 0; I32(l, 0) > i; i++, p += 0x7e) if (U32(p, 0x50) & 1) Part_Update(p);
}

/* 0044f1b0: which wing slot (1..3) the object's part holds, through the
   mission's slot lookup (keyed by the global) */
u8 __thiscall Mission_GetWingmanSlot(u8 *l, u8 *o) {
  u8 *p = PartList_FindByObject(l, o);
  if (!p) return 0;
  g_WingSlot = 1;
  do {
    u8 *c = Mission_GetSlotPart(g_Mission);
    s32 k = g_WingSlot;
    if (c == p) return (u8)k;
    g_WingSlot = ++k;
  } while (g_WingSlot < 4);
  g_WingSlot = 1;
  return 0;
}

/* 0044f200: the first live, flagged (0x40), undead part's object */
u8 *__fastcall PartList_FindFlagged(u8 *l) {
  u8 *p = PTR(l, 4);
  for (s32 i = 0; i < I32(l, 0); i++, p += 0x7e) {
    u32 fl = U32(p, 0x50);
    if (fl & 1 && fl & 0x40 && !(fl & 2)) return PTR(p, 0x76);
  }
  return 0;
}

/* 0044f230: the shared part of an area record */
void __thiscall Area_Read(u8 *a, u8 *f) {
  Iff_Read(f, a + 4, 0x20);
  I32(a, 0x24) = File_ReadLong(f) << 8;
  I32(a, 0x28) = File_ReadLong(f) << 8;
  s32 z = File_ReadLong(f);
  U8(a, 0x30) = 1;
  I32(a, 0x2c) = z << 8;
  if (a[4] == '.') U8(a, 0x30) = 0;
}

/* 0044f290 .. 0044f490: sphere (radius), box (+x -x +y -y +z, from the
   centre up), cylinder (height, radius) */
u8 *__thiscall SphereArea_ctor(u8 *a, u8 *f) {
  PTR(a, 0) = (u8 *)0x0049ceb8;
  Area_Read(a, f);
  I32(a, 0x31) = File_ReadLong(f);
  return a;
}
u8 __thiscall SphereArea_Contains(u8 *a, s32 *v) {
  s32 d[3] = {v[0] - I32(a, 0x24), v[1] - I32(a, 0x28), v[2] - I32(a, 0x2c)};
  d[0] = Vec3_ApproxLength(d[0], d[1], d[2]);
  return I32(a, 0x31) << 8 >= d[0];
}
u8 __fastcall SphereArea_GetType(u8 *a) { (void)a; return 'S'; }
u8 *__thiscall BoxArea_ctor(u8 *a, u8 *f) {
  PTR(a, 0) = (u8 *)0x0049cec0;
  Area_Read(a, f);
  for (int k = 0; k < 5; k++) I32(a, 0x31 + 4 * k) = File_ReadLong(f);
  return a;
}
u8 __thiscall BoxArea_Contains(u8 *a, s32 *v) {
  s32 c = I32(a, 0x24);
  if ((I32(a, 0x31) << 8) + c < v[0]) return 0;
  if (v[0] < c - (I32(a, 0x35) << 8)) return 0;
  c = I32(a, 0x28);
  if ((I32(a, 0x39) << 8) + c < v[1]) return 0;
  if (v[1] < c - (I32(a, 0x3d) << 8)) return 0;
  c = I32(a, 0x2c);
  if ((I32(a, 0x41) << 8) + c < v[2]) return 0;
  return v[2] >= c;
}
u8 __fastcall BoxArea_GetType(u8 *a) { (void)a; return 'B'; }
u8 *__thiscall CylinderArea_ctor(u8 *a, u8 *f) {
  PTR(a, 0) = (u8 *)0x0049cec8;
  Area_Read(a, f);
  I32(a, 0x31) = File_ReadLong(f);
  I32(a, 0x35) = File_ReadLong(f);
  return a;
}
u8 __fastcall CylinderArea_GetType(u8 *a) { (void)a; return 'C'; }
u8 __thiscall CylinderArea_Contains(u8 *a, s32 *v) {
  s32 c = I32(a, 0x2c);
  if ((I32(a, 0x31) << 8) + c < v[2]) return 0;
  if (v[2] < c) return 0;
  s32 l = Vec3_ApproxLength(v[0] - I32(a, 0x24), v[1] - I32(a, 0x28), 0);
  return I32(a, 0x35) << 8 >= l;
}

/* 0044f520 .. 0044f770: +0 count, +4 the areas */
void __fastcall AreaList_Init(u8 *l) { I32(l, 4) = 0; I32(l, 0) = 0; }

void __thiscall AreaList_Load(u8 *l, u8 *f) {
  s32 n = 0;
  AreaList_Init(l);
  I32(f, 0xa4) = I32(f, 0x60);
  while (CHUNK_END(f) > I32(f, 0x60)) {   /* (an unknown kind is reported and read again) */
    u8 k = File_ReadByte(f);
    if (k == 'B') { I32(f, 0x60) += 0x40; n++; }
    else if (k == 'C') { I32(f, 0x60) += 0x34; n++; }
    else if (k == 'S') { I32(f, 0x60) += 0x30; n++; }
    else err((const char *)0x004a44a0);
  }
  I32(f, 0x60) = I32(f, 0xa4);
  PTR(l, 4) = op_new((u32)n << 2);
  if (!PTR(l, 4)) err((const char *)0x004a4484);
  while (CHUNK_END(f) > I32(f, 0x60)) {
    u8 *a = 0;
    s8 k = (s8)File_ReadByte(f);
    if (k == 'B') { u8 *b = op_new(0x45); if (b) a = BoxArea_ctor(b, f); }
    else if (k == 'C') { u8 *b = op_new(0x39); if (b) a = CylinderArea_ctor(b, f); }
    else if (k == 'S') { u8 *b = op_new(0x35); if (b) a = SphereArea_ctor(b, f); }
    else err((const char *)0x004a4470);
    if (a) { ((u8 *P32 *)PTR(l, 4))[I32(l, 0)] = a; I32(l, 0)++; }
    else err((const char *)0x004a445c);
  }
}

void __fastcall AreaList_Free(u8 *l) {
  if (!I32(l, 0)) return;
  for (s32 i = 0; I32(l, 0) > i; i++) { op_delete(((u8 *P32 *)PTR(l, 4))[i]); ((u8 *P32 *)PTR(l, 4))[i] = 0; }
  op_delete(PTR(l, 4));
  I32(l, 0) = 0; I32(l, 4) = 0;
}

u8 *__thiscall AreaList_Get(u8 *l, u32 k) { return U32(l, 0) > k ? ((u8 *P32 *)PTR(l, 4))[k] : 0; }

/* 0044f770 .. 0044f910: +0 count, +4 the spots */
void __fastcall SpotList_Init(u8 *l) { I32(l, 4) = 0; I32(l, 0) = 0; }
u8 *__fastcall Spot_ctor(u8 *s) { return s; }

void __thiscall SpotList_Load(u8 *l, u8 *m, u8 *f) {
  SpotList_Init(l);
  u32 n = U32(f, 0x90) >> 4;
  U32(l, 0) = n;
  if (n << 4 != U32(f, 0x90)) err((const char *)0x004a44b4);
  s32 c = I32(l, 0);
  u8 *a = op_new((u32)c << 4);
  if (a) { for (s32 k = 0; k < c; k++) Spot_ctor(a + 16 * k); PTR(l, 4) = a; }
  else PTR(l, 4) = 0;
  u8 *s = PTR(l, 4);
  for (s32 i = 0; I32(l, 0) > i; i++, s += 16) {
    s32 b[4];
    Iff_Read(f, b, 0x10);
    PTR(s, 0) = AreaList_Get(m + 0x1b, (u32)b[0]);
    I32(s, 4) = b[1] << 8; I32(s, 8) = b[2] << 8; I32(s, 0xc) = b[3] << 8;
  }
}

void __fastcall SpotList_Free(u8 *l) {
  if (!I32(l, 0)) return;
  op_delete(PTR(l, 4));
  I32(l, 0) = 0; I32(l, 4) = 0;
}

s32 *__thiscall SpotList_GetPosition(u8 *l, s32 *out, s32 k) {
  s32 v[3] = {0, 0, 0}, t[3];
  u8 *s = I32(l, 0) > k ? PTR(l, 4) + (k << 4) : 0;
  if (s) { s32 *r = PosRef_Resolve(s, t); v[0] = r[0]; v[1] = r[1]; v[2] = r[2]; }
  out[0] = v[0]; out[1] = v[1]; out[2] = v[2];
  return out;
}

/* 0044f910: a 0x22-byte record, then the part ids */
void __thiscall Scene_Load(u8 *sc, u8 *m, u8 *f) {
  u8 b[0x24];
  PTR(sc, 2) = m;
  Iff_Read(f, b, 0x22);
  sc[0] = b[0];
  sc[1] = 0;
  PTR(sc, 6) = AreaList_Get(PTR(sc, 2) + 0x1b, U32(b, 1));
  I32(sc, 0xa) = ProgList_Get(PTR(sc, 2) + 0x4f, I32(b, 5));
  I32(sc, 0xe) = ProgList_Get(PTR(sc, 2) + 0x4f, I32(b, 9));
  I32(sc, 0x12) = ProgList_Get(PTR(sc, 2) + 0x4f, I32(b, 0xd));
  U16(sc, 0x1f) = U16(b, 0x12);
  sc[0x1e] = b[0x11];
  I32(sc, 0x21) = I32(b, 0x16);
  I32(sc, 0x29) = I32(b, 0x1e);
  I32(sc, 0x25) = I32(b, 0x1a);
  u32 n = (U32(f, 0x90) - 0x22) >> 2;
  U32(sc, 0x16) = n;
  if (!n) { PTR(sc, 0x1a) = 0; return; }
  PTR(sc, 0x1a) = op_new(n << 2);
  Iff_Read(f, PTR(sc, 0x1a), U32(sc, 0x16) << 2);
}

void __fastcall Scene_Free(u8 *sc) {
  if (!I32(sc, 0x16)) return;
  I32(sc, 0x16) = 0;
  op_delete(PTR(sc, 0x1a));
  PTR(sc, 0x1a) = 0;
}

/* 0044fa30: the scene's parts on a side still in it */
s32 __thiscall Scene_CountLiveSide(u8 *sc, s32 side) {
  s32 n = 0;
  for (s32 i = 0; I32(sc, 0x16) > i; i++) {
    u8 *p = PartList_Get(PTR(sc, 2) + 0x3b, U32(PTR(sc, 0x1a), 4 * i));
    if (!p || I32(p, 0x3c) != side) continue;
    u8 *o = PTR(p, 0x76);
    if (o && (U8(o, 0x1c) & 0x7f) == 0x5e && U8(o, 0x7d)) continue;
    u32 fl = U32(p, 0x50);
    if ((fl & 1 && fl & 2) || !(fl & 6)) n++;
  }
  return n;
}

void __fastcall Scene_ActivateParts(u8 *sc) {
  sc[1] = 1;
  for (s32 i = 0; I32(sc, 0x16) > i; i++) {
    u8 *p = PartList_Get(PTR(sc, 2) + 0x3b, U32(PTR(sc, 0x1a), 4 * i));
    if (!p) continue;
    if (!PTR(p, 0x76)) Part_Spawn(p);
    else if (U32(p, 0x50) & 8) U32(p, 0x50) &= ~8u;
  }
}
void __fastcall Scene_DeactivateParts(u8 *sc) {
  for (s32 i = 0; I32(sc, 0x16) > i; i++) {
    u8 *p = PartList_Get(PTR(sc, 2) + 0x3b, U32(PTR(sc, 0x1a), 4 * i));
    if (p && I32(p, 0x72)) U32(p, 0x50) |= 8;
  }
  sc[1] = 0;
}
void __fastcall Scene_Start(u8 *sc) { Scene_ActivateParts(sc); MissionVM_RunProgram(I32(sc, 0xa), 0); }
void __fastcall Scene_Tick(u8 *sc) { MissionVM_RunProgram(I32(sc, 0xe), 0); }
void __fastcall Scene_End(u8 *sc) { Scene_DeactivateParts(sc); MissionVM_RunProgram(I32(sc, 0x12), 0); }

/* 0044fbb0 .. 0044fde0: +0 count, +4 the scenes (Mem_Alloc'd), +8 the
   mission */
void __fastcall SceneList_Init(u8 *l) { I32(l, 8) = 0; I32(l, 0) = 0; }
u8 *__thiscall SceneList_ctor(u8 *l, u8 *m) { SceneList_Init(l); PTR(l, 8) = m; return m; }   /* (eax: the argument) */

/* the PLAY form's SCNE chunks (32 at most counted) */
void __thiscall SceneList_Load(u8 *l, u8 *m, u8 *f) {
  I32(l, 0) = 0;
  SceneList_ctor(l, m);
  Iff_ExitForm(f);
  Iff_FindForm(f, TAG('P', 'L', 'A', 'Y'), 0);
  while (Iff_FindChunk(f, TAG('S', 'C', 'N', 'E'), 1)) {
    if (I32(l, 0) < 0x20) I32(l, 0)++;
    SKIP(f);
  }
  PTR(l, 4) = Mem_Alloc((u32)(I32(l, 0) * 0x2d));
  Iff_ExitForm(f);
  Iff_FindForm(f, TAG('P', 'L', 'A', 'Y'), 0);
  u8 *sc = PTR(l, 4);
  for (s32 i = 0; I32(l, 0) > i; i++)
    if (Iff_FindChunk(f, TAG('S', 'C', 'N', 'E'), 1)) { Scene_Load(sc, PTR(l, 8), f); sc += 0x2d; }
}

void __fastcall SceneList_Free(u8 *l) {
  if (!I32(l, 0)) return;
  u8 *sc = PTR(l, 4);
  for (s32 i = 0; I32(l, 0) > i; i++, sc += 0x2d) Scene_Free(sc);
  Mem_Free(PTR(l, 4));
  I32(l, 0) = 0;
}

/* 0044fd00: the first scene on whose area the point lies */
u8 *__thiscall SceneList_FindAt(u8 *l, s32 *v) {
  for (s32 i = 0; I32(l, 0) > i; i++) {
    u8 *sc = PTR(l, 4) + i * 0x2d, *a = PTR(sc, 6);
    if (sc[0] && a && VT(a, 4, u8(__thiscall *)(u8 *, s32 *))(a, v)) return sc;
  }
  return 0;
}
/* 0044fd50: the scene of an area */
u8 *__thiscall SceneList_Get(u8 *l, u8 *a) {
  for (s32 i = 0; i < I32(l, 0); i++) if (PTR(PTR(l, 4) + i * 0x2d, 6) == a) return PTR(l, 4) + i * 0x2d;
  return 0;
}
/* 0044fd90: change scene when the point moves into another one */
u8 *__thiscall SceneList_UpdateCurrent(u8 *l, s32 *v, u8 *cur) {
  u8 *s = SceneList_FindAt(l, v);
  if (cur == s) return cur;
  if (cur) Scene_End(cur);
  if (s) {
    Scene_Start(s);
    if (PTR(g_Mission, 0x7d) != s) Mission_SceneChanged();
    PTR(g_Mission, 0x7d) = s;
  }
  return s;
}

/* 0044fde0 .. 0044ff40 */
void __thiscall Mission_DeleteObject(u8 *m, u8 *o) { (void)m; ObjectList_RemoveAndDelete(g_ObjectList, o); }
void __thiscall Mission_AddObject(u8 *m, u8 *o) { (void)m; ObjectList_Add(g_ObjectList, o); }

u8 *__thiscall Mission_CreateObject(u8 *m, const char *model, const char *name, s32 *pos, s32 *mat, s32 speed) {
  u8 *o = Object_Spawn(model);
  if (!o) {
    crt_sprintf(g_ErrBuf, (const char *)0x004a44d0, model, name);
    Error(g_ErrBuf);
    return 0;
  }
  I32(o, 0x28) = pos[0]; I32(o, 0x2c) = pos[1]; I32(o, 0x30) = pos[2];
  Matrix3_Copy((s32 *)(o + 0x34), mat);
  crt_strncpy((char *)o + 4, name, 8);
  o[0xc] = 0;
  if (VT(o, 0x1c, s32(__thiscall *)(u8 *))(o) == 0x28) {
    if (speed) { u8 *d = PTR(o, 0x98); VT(d, 0xc, void(__thiscall *)(u8 *, s32))(d, speed); }
    Pilot_LoadAIProfile(PTR(o, 0x94) + 0xc, o);
  }
  Mission_AddObject(m, o);
  return o;
}

/* 0044fee0: the camera named by a cast entry */
void __thiscall Mission_SwitchCamera(u8 *m, s32 k) {
  const char *n = I32(m, 0x33) > k ? (const char *)PTR(m, 0x37) + k * 13 : 0;
  char b[12];
  crt_strncpy(b, n, 8);
  b[8] = 0;
  u8 *c = CameraManager_Find(g_CameraManager, b);
  if (c) CameraManager_Switch(g_CameraManager, c);
}

const Hook mparts_hooks[] = {
  {0x0044dcb0, (void *)Part_Reset, "Part_Reset"}, {0x0044dd00, (void *)Part_Load, "Part_Load"},
  {0x0044de40, (void *)Part_Spawn, "Part_Spawn"}, {0x0044e150, (void *)Part_SpawnBeside, "Part_SpawnBeside"},
  {0x0044e2e0, (void *)Part_Remove, "Part_Remove"}, {0x0044e330, (void *)Part_StartJumpIn, "Part_StartJumpIn"},
  {0x0044e350, (void *)Part_StartJumpOut, "Part_StartJumpOut"}, {0x0044e360, (void *)Part_ReviveSpawn, "Part_ReviveSpawn"},
  {0x0044e370, (void *)Part_RevivePlace, "Part_RevivePlace"}, {0x0044e380, (void *)Part_Activate, "Part_Activate"},
  {0x0044e3b0, (void *)Part_Deactivate, "Part_Deactivate"}, {0x0044e3e0, (void *)Part_Disable, "Part_Disable"},
  {0x0044e4d0, (void *)Part_GiveOrder, "Part_GiveOrder"}, {0x0044e8a0, (void *)Part_Update, "Part_Update"},
  {0x0044ea60, (void *)Part_GetCastName, "Part_GetCastName"}, {0x0044ea80, (void *)Part_GetPosition, "Part_GetPosition"},
  {0x0044eaf0, (void *)Part_IsTeam, "Part_IsTeam"}, {0x0044eb00, (void *)Part_IsPlaced, "Part_IsPlaced"},
  {0x0044eb20, (void *)Part_Place, "Part_Place"}, {0x0044ee40, (void *)Part_JumpOut, "Part_JumpOut"},
  {0x0044ef40, (void *)PartList_Init, "PartList_Init"}, {0x0044ef50, (void *)PartList_Load, "PartList_Load"},
  {0x0044f020, (void *)Part_ctor, "Part_ctor"}, {0x0044f060, (void *)Part_dtor, "Part_dtor"},
  {0x0044f070, (void *)PartList_Free, "PartList_Free"}, {0x0044f0c0, (void *)PartList_Get, "PartList_Get"},
  {0x0044f0e0, (void *)PartList_FindPlayer, "PartList_FindPlayer"}, {0x0044f120, (void *)PartList_FindById, "PartList_FindById"},
  {0x0044f150, (void *)PartList_FindByObject, "PartList_FindByObject"}, {0x0044f180, (void *)PartList_Update, "PartList_Update"},
  {0x0044f1b0, (void *)Mission_GetWingmanSlot, "Mission_GetWingmanSlot"}, {0x0044f200, (void *)PartList_FindFlagged, "PartList_FindFlagged"},
  {0x0044f230, (void *)Area_Read, "Area_Read"}, {0x0044f290, (void *)SphereArea_ctor, "SphereArea_ctor"},
  {0x0044f2c0, (void *)SphereArea_Contains, "SphereArea_Contains"}, {0x0044f330, (void *)SphereArea_GetType, "SphereArea_GetType"},
  {0x0044f340, (void *)BoxArea_ctor, "BoxArea_ctor"}, {0x0044f390, (void *)BoxArea_Contains, "BoxArea_Contains"},
  {0x0044f440, (void *)BoxArea_GetType, "BoxArea_GetType"}, {0x0044f450, (void *)CylinderArea_ctor, "CylinderArea_ctor"},
  {0x0044f480, (void *)CylinderArea_GetType, "CylinderArea_GetType"}, {0x0044f490, (void *)CylinderArea_Contains, "CylinderArea_Contains"},
  {0x0044f520, (void *)AreaList_Init, "AreaList_Init"}, {0x0044f530, (void *)AreaList_Load, "AreaList_Load"},
  {0x0044f6f0, (void *)AreaList_Free, "AreaList_Free"}, {0x0044f750, (void *)AreaList_Get, "AreaList_Get"},
  {0x0044f770, (void *)SpotList_Init, "SpotList_Init"}, {0x0044f780, (void *)SpotList_Load, "SpotList_Load"},
  {0x0044f860, (void *)Spot_ctor, "Spot_ctor"}, {0x0044f870, (void *)SpotList_Free, "SpotList_Free"},
  {0x0044f8a0, (void *)SpotList_GetPosition, "SpotList_GetPosition"}, {0x0044f910, (void *)Scene_Load, "Scene_Load"},
  {0x0044fa00, (void *)Scene_Free, "Scene_Free"}, {0x0044fa30, (void *)Scene_CountLiveSide, "Scene_CountLiveSide"},
  {0x0044faa0, (void *)Scene_ActivateParts, "Scene_ActivateParts"}, {0x0044fb00, (void *)Scene_DeactivateParts, "Scene_DeactivateParts"},
  {0x0044fb50, (void *)Scene_Start, "Scene_Start"}, {0x0044fb70, (void *)Scene_Tick, "Scene_Tick"},
  {0x0044fb90, (void *)Scene_End, "Scene_End"}, {0x0044fbb0, (void *)SceneList_Init, "SceneList_Init"},
  {0x0044fbc0, (void *)SceneList_ctor, "SceneList_ctor"}, {0x0044fbe0, (void *)SceneList_Load, "SceneList_Load"},
  {0x0044fcc0, (void *)SceneList_Free, "SceneList_Free"}, {0x0044fd00, (void *)SceneList_FindAt, "SceneList_FindAt"},
  {0x0044fd50, (void *)SceneList_Get, "SceneList_Get"}, {0x0044fd90, (void *)SceneList_UpdateCurrent, "SceneList_UpdateCurrent"},
  {0x0044fde0, (void *)Mission_DeleteObject, "Mission_DeleteObject"}, {0x0044fe00, (void *)Mission_AddObject, "Mission_AddObject"},
  {0x0044fe20, (void *)Mission_CreateObject, "Mission_CreateObject"}, {0x0044fee0, (void *)Mission_SwitchCamera, "Mission_SwitchCamera"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a mission in an arena (parts, objects, areas, spots, scenes,
   casts), every callee outside this file a stub that folds its arguments;
   the IFF reads advance the file position so the loaders end */
static u8 g_mp_ar[0x2400];
static u32 g_mp_x;
enum { MP_MIS = 0, MP_PARTS = 0x504 /* 6 x 0x7e */, MP_OBJ = 0x800 /* 4 x 0xe0 */, MP_CAST = 0xb80, MP_AREA = 0xc00 /* 4 x 0x48 */,
  MP_AREAP = 0xd20, MP_SPOT = 0xd40, MP_SCENE = 0xd80 /* 4 x 0x2d */, MP_IDS = 0xe40, MP_LIST = 0xe80, MP_IFF = 0xea0, MP_CLS = 0xf60,
  MP_SHIP = 0xfc0, MP_VEC = 0x1020, MP_PIL = 0x1060, MP_DRV = 0x1080, MP_NAME = 0x10a0, MP_HEAP = 0x1100 /* 0x1300 */ };
#define NB(o) (g_mp_ar + (o))
static void *g_mp_ovt[16], *g_mp_avt[2], *g_mp_dvt[4];
static u32 g_mp_k, g_mp_n, g_mp_seen, g_mp_heap, g_mp_sp, g_mp_fc;
static u32 mph(u32 k) { u32 x = g_mp_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 mps(s32 lo, s32 hi) { return lo + (s32)(mph(g_mp_n++) % (u32)(hi - lo + 1)); }
static s32 mpr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void mp_fold(u32 v) { if (v - (g_mp_sp - 0x10000) < 0x20000) v = 0x57ac0000; g_mp_seen = g_mp_seen * 31 + v; }
static void mp_folds(const char *s) { if (!s) { mp_fold(1); return; } for (int i = 0; i < 12 && s[i]; i++) mp_fold((u8)s[i]); mp_fold(0); }
static void mp_fv(const s32 *v, int n) { for (int i = 0; i < n; i++) mp_fold((u32)v[i]); }
static s32 mp_ret(void) { return (s32)mph(0x1000 + g_mp_n++); }
static s32 mp_r0(u32 ecx, const u32 *a) { return mp_ret(); }   /* (cdecl: ecx is junk) */
static s32 mp_t0(u32 ecx, const u32 *a) { mp_fold(ecx); return mp_ret(); }
static s32 mp_t1(u32 ecx, const u32 *a) { mp_fold(ecx); mp_fold(a[0]); return mp_ret(); }
static s32 mp_c1(u32 ecx, const u32 *a) { mp_fold(a[0]); return 0; }
static s32 mp_alloc(u32 ecx, const u32 *a) {
  mp_fold(a[0]);
  u32 n = (a[0] + 15) & ~15u;
  int must = g_mp_x == 0x0044ef50 || g_mp_x == 0x0044f530 || g_mp_x == 0x0044f780 || g_mp_x == 0x0044f910 || g_mp_x == 0x0044fbe0;   /* (these read into it unchecked) */
  if (must && g_mp_heap + n > 0x1300) g_mp_heap = 0;
  if ((!must && n > 0x400) || g_mp_heap + n > 0x1300 || (!must && !mps(0, 15))) return 0;
  u8 *p = NB(MP_HEAP) + g_mp_heap;
  g_mp_heap += n;
  return (s32)p;
}
static s32 mp_largest(u32 ecx, const u32 *a) { return mps(0, 2) ? 0x30000 : mps(0x249ef, 0x249f1); }
static s32 mp_form(u32 ecx, const u32 *a) { mp_fold(ecx); mp_fold(a[0]); mp_fold(a[1]); I32(ecx, 0x60) = mps(0, 0x40); return mps(0, 3) != 0; }
static s32 mp_chunk(u32 ecx, const u32 *a) {
  mp_fold(ecx); mp_fold(a[0]); mp_fold(a[1]);
  if (++g_mp_fc > 40) return 0;
  if (g_mp_x == 0x0044fbe0 && g_mp_fc <= 36 && g_mp_k & 1) { I32(ecx, 0x90) = mps(0x22, 0x40); I32(ecx, 0x94) = mps(0, 0x100); return 1; }   /* (past the 32 scenes counted) */
  I32(ecx, 0x90) = mps(0x22, 0x40); I32(ecx, 0x94) = mps(0, 0x100);
  return mps(0, 5) != 0;
}
static s32 mp_read(u32 ecx, const u32 *a) {
  mp_fold(ecx); mp_fold(a[0]); mp_fold(a[1]);
  u8 *b = (u8 *)a[0];
  for (u32 i = 0; i < a[1]; i++) b[i] = (u8)(i & 3 ? (mps(0, 3) ? 0 : mps(0, 255)) : mps(0, 7));
  if (a[1] && !mps(0, 3)) b[0] = '.';   /* (an area named from a dot is hidden) */
  I32(ecx, 0x60) += (s32)a[1];
  return 0;
}
static s32 mp_rbyte(u32 ecx, const u32 *a) { mp_fold(ecx); I32(ecx, 0x60) += 1; s32 k = mps(0, 15); return k < 5 ? 'B' : k < 10 ? 'C' : k < 15 ? 'S' : mps(0, 255); }
static s32 mp_rlong(u32 ecx, const u32 *a) { mp_fold(ecx); I32(ecx, 0x60) += 4; return mps(-0x200, 0x200); }
static s32 mp_error(u32 ecx, const u32 *a) { mp_folds((const char *)a[0]); return 0; }
static s32 mp_sprintf(u32 ecx, const u32 *a) {
  const char *f = (const char *)a[1];
  mp_folds(f);
  if (f == (const char *)0x004a44d0) { mp_folds((const char *)a[2]); mp_folds((const char *)a[3]); }
  char *b = (char *)a[0];
  b[0] = 'e'; b[1] = (char)('a' + (mph(g_mp_n++) & 15)); b[2] = 0;
  return 2;
}
static s32 mp_strncpy(u32 ecx, const u32 *a) {
  char *d = (char *)a[0]; const char *s = (const char *)a[1];
  mp_fold(a[2]); mp_folds(s);
  u32 i = 0;
  if (s) for (; i < a[2] && s[i]; i++) d[i] = s[i];
  for (; i < a[2]; i++) d[i] = 0;
  return (s32)a[0];
}
static s32 mp_strncmp(u32 ecx, const u32 *a) { mp_folds((const char *)a[0]); mp_folds((const char *)a[1]); mp_fold(a[2]); return mps(0, 3) - 1; }
static s32 mp_len(u32 ecx, const u32 *a) { mp_fold(a[0]); mp_fold(a[1]); mp_fold(a[2]); return mps(0, 3) ? (s32)((a[0] ^ a[1] * 3 ^ a[2] * 5) & 0x7fffff) : mps(0, 0x800); }
static s32 mp_s1(u32 ecx, const u32 *a) { s32 *o = (s32 *)a[0]; mp_fold(ecx); mp_fv((const s32 *)ecx, 3); *o = mps(0, 3) ? mps(-0x8000, 0x8000) : mps(0x63fe, 0x6402); return (s32)o; }   /* (one word out) */
static s32 mp_mcopy(u32 ecx, const u32 *a) { s32 *d = (s32 *)ecx; const s32 *s = (const s32 *)a[0]; mp_fold(ecx); mp_fold(a[0]); for (int i = 0; i < 9; i++) d[i] = s[i]; return 0; }
static s32 mp_mrot(u32 ecx, const u32 *a) {
  s32 *m = (s32 *)ecx, v = *(s32 *)a[0];
  mp_fold(ecx); mp_fold(a[0]); mp_fold((u32)v);
  for (int i = 0; i < 9; i++) m[i] = m[i] * 3 + v + i;
  return 0;
}
static s32 mp_mortho(u32 ecx, const u32 *a) { s32 *m = (s32 *)ecx; mp_fold(ecx); mp_fv(m, 9); for (int i = 0; i < 9; i++) m[i] ^= 0x55; return 0; }
static s32 mp_posref(u32 ecx, const u32 *a) {
  s32 *o = (s32 *)a[0];
  mp_fold(ecx); mp_fold(a[0]);
  for (int i = 0; i < 3; i++) o[i] = mps(-0x100000, 0x100000);
  return (s32)o;
}
static s32 mp_run(u32 ecx, const u32 *a) { mp_fold(a[0]); mp_fold(a[1]); return 0; }
static s32 mp_progget(u32 ecx, const u32 *a) { mp_fold(ecx); mp_fold(a[0]); return mps(0, 3) ? 0x00ac0000 + 0x10 * mps(0, 15) : 0; }
static s32 mp_ship(u32 ecx, const u32 *a) { return (s32)NB(MP_SHIP); }
static s32 mp_slot(u32 ecx, const u32 *a) { mp_fold(ecx); mp_fold(GLOBAL(0x004a41cc, u32)); return mps(0, 2) ? (s32)(NB(MP_PARTS) + 0x7e * mps(0, 5)) : 0; }
static s32 mp_objset(u32 ecx, const u32 *a) { mp_fold(ecx); mp_fold(a[0]); *(u32 *)ecx = a[0]; return 0; }
static s32 mp_objclr(u32 ecx, const u32 *a) { mp_fold(ecx); *(u32 *)ecx = 0; return 0; }
static s32 mp_spawn(u32 ecx, const u32 *a) { mp_folds((const char *)a[0]); return mps(0, 7) || g_mp_x != 0x0044fe20 ? (s32)(NB(MP_OBJ) + 0xe0 * mps(0, 3)) : 0; }   /* (only CreateObject checks)*/
static s32 mp_c2(u32 ecx, const u32 *a) { mp_fold(a[0]); mp_fold(a[1]); return 0; }
static s32 mp_t4(u32 ecx, const u32 *a) { mp_fold(ecx); mp_fold(a[0]); mp_fold(a[1]); mp_fold(a[2]); mp_fold(a[3]); return 0; }
static s32 mp_camfind(u32 ecx, const u32 *a) { mp_fold(ecx); mp_folds((const char *)a[0]); return mps(0, 1) ? 0x00ad0000 : 0; }
static s32 mp_otype(u32 ecx, const u32 *a) { mp_fold(ecx); return mps(0, 1) ? 0x28 : 0x32; }
static s32 mp_ovel(u32 ecx, const u32 *a) { s32 *o = (s32 *)a[0]; mp_fold(ecx); mp_fold(a[0]); for (int i = 0; i < 3; i++) o[i] = mps(-0x8000, 0x8000); return (s32)o; }
static s32 mp_oorder(u32 ecx, const u32 *a) {   /* (the place only for the orders that set it: the rest pass stale stack) */
  u32 k = a[0] - 0xfeed00a4u;
  mp_fold(ecx); mp_fold(a[0]); mp_fold(a[1]); mp_fold(a[2]);
  if (k < 0x1c && (0x080382f6u >> k & 1)) mp_fv((const s32 *)a[2], 3);
  mp_fold(a[3]); return mps(0, 3);
}
static s32 mp_contains(u32 ecx, const u32 *a) { mp_fold(ecx); mp_fold(a[0]); mp_fv((const s32 *)a[0], 3); return mps(0, 2) == 0; }
static int t_mparts(void) {
  static TraceDef defs[] = {
    {0x491080, 1, 0, 1, 0, 0, mp_alloc}, {0x490810, 1, 0, 1, 0, 0, mp_c1}, {0x480b0b, 1, 0, 1, 0, 0, mp_alloc}, {0x480c92, 1, 0, 1, 0, 0, mp_c1},
    {0x480d7e, 0, 0, 1, 0, 0, mp_largest}, {0x4835b0, 2, 1, 0, 0, 0, mp_form}, {0x483830, 2, 1, 0, 0, 0, mp_chunk}, {0x483950, 0, 1, 0, 0, 0, mp_t0},
    {0x483c50, 2, 1, 0, 0, 0, mp_read}, {0x483e30, 0, 1, 0, 0, 0, mp_rbyte}, {0x483e70, 0, 1, 0, 0, 0, mp_rlong}, {0x4702b0, 1, 0, 1, 0, 0, mp_error},
    {0x490820, 2, 0, 1, 0, 0, mp_sprintf}, {0x490b20, 3, 0, 1, 0, 0, mp_strncpy}, {0x490e80, 3, 0, 1, 0, 0, mp_strncmp}, {0x46f320, 3, 0, 1, 0, 0, mp_len},
    {0x46d4c0, 1, 1, 0, 0, 0, mp_s1}, {0x46d8a0, 1, 1, 0, 0, 0, mp_s1}, {0x46d7c0, 1, 1, 0, 0, 0, mp_s1}, {0x46e130, 1, 1, 0, 0, 0, mp_mcopy},
    {0x46e1b0, 1, 1, 0, 0, 0, mp_mrot}, {0x46e510, 1, 1, 0, 0, 0, mp_mrot}, {0x46e7f0, 0, 1, 0, 0, 0, mp_mortho}, {0x44c4d0, 1, 1, 0, 0, 0, mp_posref},
    {0x44dbb0, 2, 0, 0, 0, 0, mp_run}, {0x44db50, 1, 1, 0, 0, 0, mp_progget}, {0x450e20, 0, 0, 1, 0, 0, mp_ship}, {0x452c20, 0, 1, 0, 0, 0, mp_slot},
    {0x452b80, 1, 1, 0, 0, 0, mp_t1}, {0x450ec0, 0, 0, 1, 0, 0, mp_r0}, {0x456100, 1, 1, 0, 0, 0, mp_t1}, {0x48cb40, 1, 1, 0, 0, 0, mp_objset},
    {0x48cb20, 0, 1, 0, 0, 0, mp_objclr}, {0x434ec0, 1, 0, 1, 0, 0, mp_spawn}, {0x434ee0, 2, 0, 1, 0, 0, mp_c2}, {0x4867b0, 1, 1, 0, 0, 0, mp_t1},
    {0x486970, 1, 1, 0, 0, 0, mp_t1}, {0x432cb0, 1, 1, 0, 0, 0, mp_t1}, {0x438f60, 4, 1, 0, 0, 0, mp_t4}, {0x48cc10, 1, 1, 0, 0, 0, mp_camfind},
    {0x48cdb0, 1, 1, 0, 0, 0, mp_t1},
    {0, 0, 1, 0, 0, 0, mp_otype}, {0, 1, 1, 0, 0, 0, mp_ovel}, {0, 4, 1, 0, 0, 0, mp_oorder}, {0, 1, 1, 0, 0, 0, mp_contains}, {0, 1, 1, 0, 0, 0, mp_t1},
  };
  enum { ND = sizeof defs / sizeof defs[0], TH = ND - 5 };
  static const u32 rg[][2] = {{0x4a2d90, 4}, {0x4a2dac, 4}, {0x4a41ac, 4}, {0x4a41b4, 0xc}, {0x4a41cc, 4}, {0x4a57f0, 0xc}, {0x4aa2a8, 0x10},
    {0x4ab280, 4}, {0x4ab3c0, 4}, {0x4ab880, 4}, {0x4b36b0, 4}};
  enum { NR = sizeof rg / sizeof rg[0], NG = 0x50 };
  static u8 save[sizeof g_mp_ar], mout[2][sizeof g_mp_ar], gsave[NG], gin[NG], gout[2][NG];
  #define MPG(body) { u32 o = 0; for (u32 r_ = 0; r_ < NR; r_++) for (u32 i_ = 0; i_ < rg[r_][1]; i_++, o++) { u8 *g = (u8 *)rg[r_][0] + i_; body; } }
  MPG(gsave[o] = *g);
  int bad = 0;
  enum { NH = sizeof mparts_hooks / sizeof mparts_hooks[0] - 1 };
  for (int it = 0; it < 24000; it++) {
    const Hook *hk = &mparts_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_mp_ar, sizeof g_mp_ar);
    for (int i = 0; i < 16; i++) g_mp_ovt[i] = 0;
    g_mp_ovt[7] = g_trace_thunks[TH]; g_mp_ovt[8] = g_trace_thunks[TH + 1]; g_mp_ovt[10] = g_trace_thunks[TH + 2];
    g_mp_avt[0] = 0; g_mp_avt[1] = g_trace_thunks[TH + 3]; g_mp_dvt[3] = g_trace_thunks[TH + 4];
    u8 *m = NB(MP_MIS);
    /* casts, areas, spots */
    s32 ncast = mpr(1, 8), npart = mpr(1, 6), narea = mpr(0, 4), nspot = mpr(0, 4), nscene = mpr(0, 4);
    I32(m, 0x33) = ncast; PTR(m, 0x37) = NB(MP_CAST);
    for (int k = 0; k < 8; k++) { u8 *c = NB(MP_CAST) + 13 * k; c[mpr(0, 9)] = 0; if (!mpr(0, 3)) for (int j = 0; j < 6; j++) c[j] = "Player"[j]; }
    for (int k = 0; k < 4; k++) {
      u8 *a = NB(MP_AREA) + 0x48 * k;
      PTR(a, 0) = (u8 *)g_mp_avt; ((u8 *P32 *)NB(MP_AREAP))[k] = a;
      for (int j = 0; j < 6; j++) I32(a, 0x24 + 4 * j) = mpr(0, 3) ? mpr(-0x1000, 0x1000) : (s32)rng_next();
      for (int j = 0; j < 5; j++) I32(a, 0x31 + 4 * j) = mpr(0, 0x40);
      u8 *s = NB(MP_SPOT) + 16 * k;
      PTR(s, 0) = mpr(0, 1) ? a : 0;
    }
    I32(m, 0x1b) = narea; PTR(m, 0x1f) = NB(MP_AREAP);
    I32(m, 0x23) = nspot; PTR(m, 0x27) = NB(MP_SPOT);
    /* parts and their objects */
    I32(NB(MP_PARTS), -4) = npart;
    I32(m, 0x3b) = npart; PTR(m, 0x3f) = NB(MP_PARTS);
    for (int k = 0; k < 6; k++) {
      u8 *p = NB(MP_PARTS) + 0x7e * k;
      p[mpr(0, 8)] = 0; p[9 + mpr(0, 8)] = 0;
      if (!mpr(0, 5)) p[0] = 0;
      I32(p, 0x1b) = x != 0x0044ea60 ? mpr(0, ncast - 1) : mpr(0, 3) ? mpr(0, 9) : mpr(-2, 100);   /* (in range: Part_Spawn, reached from several, reads its cast unchecked) */
      U8(p, 0x1f) = (u8)mpr(0, 1); U8(p, 0x65) = (u8)!mpr(0, 5); U8(p, 0x5c) = (u8)mpr(0, 1);
      PTR(p, 0x20) = mpr(0, 1) ? NB(MP_AREA) : 0;
      I32(p, 0x3c) = mpr(-1, 2); I32(p, 0x40) = mpr(0, 3) ? mpr(0, 9) : -1;
      U32(p, 0x50) = (u32)mpr(0, 0x7f);
      I32(p, 0x58) = mpr(0, 2) ? 0 : mpr(-0x100, 0x400); I32(p, 0x72) = mpr(0, 1) ? 0 : 0x00ac0000;
      PTR(p, 0x76) = mpr(0, 2) ? NB(MP_OBJ) + 0xe0 * mpr(0, 3) : 0;
    }
    for (int k = 0; k < 4; k++) {
      u8 *o = NB(MP_OBJ) + 0xe0 * k;
      PTR(o, 0) = (u8 *)g_mp_ovt;
      U8(o, 0x1c) = (u8)(mpr(0, 2) ? 0x5e | (mpr(0, 1) << 7) | (mpr(0, 1) << 3) : 0x13);
      U8(o, 0x7d) = (u8)!mpr(0, 3);
      PTR(o, 0x24) = NB(MP_CLS); PTR(o, 0x94) = NB(MP_PIL); PTR(o, 0x98) = NB(MP_DRV);
      if (!mpr(0, 3)) { I32(o, 4) = I32((const void *)0x004a4384, 0); I32(o, 8) = I32((const void *)0x004a4384, 4); if (mpr(0, 1)) I32(o, 8) ^= 1 << mpr(0, 31); }   /* (or only its second half different) */
    }
    PTR(NB(MP_CLS), 0x28) = NB(MP_CLS + 0x30); I32(NB(MP_CLS + 0x30), 0x10) = mpr(0, 1) ? mpr(0, 0x50000) : 0x6400 * mpr(0, 1) + 0x3e800 * mpr(0, 1) + mpr(-1, 0);
    PTR(NB(MP_DRV), 0) = (u8 *)g_mp_dvt;
    /* scenes */
    for (int k = 0; k < 4; k++) {
      u8 *sc = NB(MP_SCENE) + 0x2d * k;
      sc[0] = (u8)mpr(0, 3) != 0; PTR(sc, 2) = m; PTR(sc, 6) = mpr(0, 3) ? NB(MP_AREA) + 0x48 * mpr(0, 3) : 0;
      I32(sc, 0x16) = mpr(0, 4); PTR(sc, 0x1a) = NB(MP_IDS) + 16 * k;
    }
    for (int k = 0; k < 16; k++) I32(NB(MP_IDS), 4 * k) = mpr(0, 3) ? mpr(0, 7) : (s32)rng_next();
    I32(m, 0x43) = nscene; PTR(m, 0x47) = NB(MP_SCENE); PTR(m, 0x4b) = m;
    PTR(m, 0x7d) = mpr(0, 1) ? NB(MP_SCENE) : 0;
    PTR(m, 0x81) = NB(MP_PARTS) + 0x7e * mpr(0, 5);
    I32(m, 0xa1) = (s32)(0xfeed00a0u + (u32)mpr(0, 8)); I32(m, 0x4dc) = mpr(-1, 0); I32(m, 0x4e0) = mpr(-1, 0); I32(m, 0x4e4) = mpr(-1, 0);
    /* the file, the player's ship, the vectors */
    u8 *f = NB(MP_IFF);
    I32(f, 0x94) = mpr(0, 0x100); I32(f, 0x60) = I32(f, 0x94) + 8; I32(f, 0x90) = mpr(0, 0x60);
    if (x == 0x0044ef50) I32(f, 0x90) = 0x5d * mpr(0, 4) + (mpr(0, 3) ? 0 : 1);
    if (x == 0x0044f780) I32(f, 0x90) = 16 * mpr(0, 4) + (mpr(0, 3) ? 0 : 3);
    if (x == 0x0044f910) I32(f, 0x90) = 0x22 + 4 * mpr(0, 4);
    for (int k = 0; k < 8; k++) I32(NB(MP_VEC), 4 * k) = mpr(-0x2000, 0x2000);
    if (mpr(0, 1)) {   /* (a point inside the first area, or on one of its faces) */
      u8 *a = NB(MP_AREA);
      s32 *v = (s32 *)NB(MP_VEC);
      for (int j = 0; j < 3; j++) {
        s32 c = I32(a, 0x24 + 4 * j), hi = c + (I32(a, 0x31 + 8 * j) << 8), lo = j < 2 ? c - (I32(a, 0x35 + 8 * j) << 8) : c, cy = c + (I32(a, 0x31) << 8);
        s32 k = mpr(0, 5);
        v[j] = k == 0 ? hi : k == 1 ? lo : k == 2 ? (j == 2 ? cy : c) : k == 3 ? hi + 1 : k == 4 ? lo - 1 : (j == 2 ? cy + 1 : c);
      }
    }
    for (int k = 0; k < 12; k++) I32(NB(MP_NAME), k) = 0; for (int k = 0; k < 8; k++) NB(MP_NAME)[k] = (u8)('a' + mpr(0, 25));
    /* globals */
    MPG((void)g; gin[o] = (u8)rng_next());
    #define MPS(a, v) MPG(if ((u32)g == (a)) { *(u32 *)(gin + o) = (u32)(v); })
    MPS(0x4a41ac, m); MPS(0x4ab280, mpr(1, 0x200)); MPS(0x4ab3c0, mpr(0, 3) ? 0 : (u32)NB(MP_OBJ)); MPS(0x4b36b0, mpr(0, 0x40));
    u32 seed = rng_next();
    u8 *p = NB(MP_PARTS) + 0x7e * mpr(0, 5), *q = NB(MP_PARTS) + 0x7e * mpr(0, 5);
    s32 a1 = mpr(0, 3) ? mpr(-1, 8) : (s32)rng_next(), op = (s32)(0xfeed00a3u + (u32)mpr(0, 0x1e)), a2 = mpr(0, 3) ? mpr(0, 4) : -1;
    if (x == 0x0044e4d0 && !mpr(0, 3)) op = (s32)0xfeed00ab;   /* (the part-relative order more often) */
    if (x == 0x0044fee0) a1 = mpr(-1, 9);   /* (the camera's cast index is trusted) */
    if (op == (s32)0xfeed00ab && !mpr(0, 2)) a1 = mpr(-5, -2);   /* (negative, but not the -1 default) */
    if (op == (s32)0xfeed00a4) a1 = mpr(0, narea ? narea - 1 : 0);   /* (an area there is: the original takes it for granted) */
    if (!narea && (x == 0x0044e4d0 && op == (s32)0xfeed00a4)) op = (s32)0xfeed00a5;
    u8 *tg = NB(MP_OBJ) + 0xe0 * mpr(0, 3);
    if (x == 0x0044e150 && !PTR(q, 0x76)) PTR(q, 0x76) = NB(MP_OBJ);   /* (the original only reports a missing one) */
    for (u32 i = 0; i < sizeof g_mp_ar; i++) save[i] = g_mp_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_mp_ar; i++) g_mp_ar[i] = save[i];
      MPG(*g = gin[o]);
      u32 here; g_mp_sp = (u32)&here;
      g_mp_seen = 0; g_mp_k = seed; g_mp_n = 0; g_mp_heap = 0; g_mp_fc = 0; g_mp_x = x;
      void *fn = s ? hk->fn : (void *)x;
      s32 *vv = (s32 *)NB(MP_VEC), out[3] = {0, 0, 0};
      u8 *L = NB(MP_LIST);
      trace_begin(defs, ND);
      switch (x) {
        case 0x0044dd00: ((void(__thiscall *)(u8 *, u8 *))fn)(p, f); break;
        case 0x0044e150: ((void(__thiscall *)(u8 *, u8 *, s32 *))fn)(p, q, vv); break;
        case 0x0044e330: case 0x0044e350: ((void(__thiscall *)(u8 *, s32))fn)(p, a1); break;
        case 0x0044e4d0: ret[s] = (u32)((s32(__thiscall *)(u8 *, s32, s32, s32))fn)(p, op, a1, a2); break;
        case 0x0044ea80: ret[s] = (u32)((s32 *(__thiscall *)(u8 *, s32 *))fn)(p, out) - (u32)out; ret[s] ^= (u32)(out[0] ^ out[1] * 3 ^ out[2] * 5); break;
        case 0x0044ea60: case 0x0044eaf0: case 0x0044f020: ret[s] = ((u32(__fastcall *)(u8 *))fn)(p); break;
        case 0x0044eb00: ret[s] = ((u8(__fastcall *)(u8 *))fn)(p); break;
        case 0x0044ef40: case 0x0044f070: case 0x0044f180: ((void(__fastcall *)(u8 *))fn)(m + 0x3b); break;
        case 0x0044f0e0: case 0x0044f200: ret[s] = ((u32(__fastcall *)(u8 *))fn)(m + 0x3b); break;
        case 0x0044ef50: ((void(__thiscall *)(u8 *, u8 *))fn)(m + 0x3b, f); break;
        case 0x0044f0c0: case 0x0044f120: ret[s] = ((u32(__thiscall *)(u8 *, s32))fn)(m + 0x3b, a1); break;
        case 0x0044f150: ret[s] = ((u32(__thiscall *)(u8 *, u8 *))fn)(m + 0x3b, tg); break;
        case 0x0044f1b0: ret[s] = ((u8(__thiscall *)(u8 *, u8 *))fn)(m + 0x3b, tg); break;
        case 0x0044f230: ((void(__thiscall *)(u8 *, u8 *))fn)(NB(MP_AREA), f); break;
        case 0x0044f290: case 0x0044f340: case 0x0044f450: ret[s] = ((u32(__thiscall *)(u8 *, u8 *))fn)(NB(MP_AREA), f); break;
        case 0x0044f2c0: case 0x0044f390: case 0x0044f490: ret[s] = ((u8(__thiscall *)(u8 *, s32 *))fn)(NB(MP_AREA), vv); break;
        case 0x0044f330: case 0x0044f440: case 0x0044f480: ret[s] = ((u8(__fastcall *)(u8 *))fn)(NB(MP_AREA)); break;
        case 0x0044f520: case 0x0044f6f0: ((void(__fastcall *)(u8 *))fn)(m + 0x1b); break;
        case 0x0044f530: ((void(__thiscall *)(u8 *, u8 *))fn)(L, f); break;
        case 0x0044f750: ret[s] = ((u32(__thiscall *)(u8 *, s32))fn)(m + 0x1b, a1); break;
        case 0x0044f770: case 0x0044f870: ((void(__fastcall *)(u8 *))fn)(m + 0x23); break;
        case 0x0044f780: ((void(__thiscall *)(u8 *, u8 *, u8 *))fn)(L, m, f); break;
        case 0x0044f860: ret[s] = ((u32(__fastcall *)(u8 *))fn)(NB(MP_SPOT)); break;
        case 0x0044f8a0: ret[s] = (u32)((s32 *(__thiscall *)(u8 *, s32 *, s32))fn)(m + 0x23, out, a1) - (u32)out; ret[s] ^= (u32)(out[0] ^ out[1] * 3 ^ out[2] * 5); break;
        case 0x0044f910: ((void(__thiscall *)(u8 *, u8 *, u8 *))fn)(NB(MP_SCENE), m, f); break;
        case 0x0044fa30: ret[s] = (u32)((s32(__thiscall *)(u8 *, s32))fn)(NB(MP_SCENE) + 0x2d * (a2 & 3), a1); break;
        case 0x0044fa00: case 0x0044faa0: case 0x0044fb00: case 0x0044fb50: case 0x0044fb70: case 0x0044fb90:
          ((void(__fastcall *)(u8 *))fn)(NB(MP_SCENE) + 0x2d * (a2 & 3)); break;
        case 0x0044fbb0: case 0x0044fcc0: ((void(__fastcall *)(u8 *))fn)(m + 0x43); break;
        case 0x0044fbc0: ret[s] = ((u32(__thiscall *)(u8 *, u8 *))fn)(L, m); break;
        case 0x0044fbe0: ((void(__thiscall *)(u8 *, u8 *, u8 *))fn)(L, m, f); break;
        case 0x0044fd00: ret[s] = ((u32(__thiscall *)(u8 *, s32 *))fn)(m + 0x43, vv); break;
        case 0x0044fd50: ret[s] = ((u32(__thiscall *)(u8 *, u8 *))fn)(m + 0x43, NB(MP_AREA) + 0x48 * (a2 & 3)); break;
        case 0x0044fd90: ret[s] = ((u32(__thiscall *)(u8 *, s32 *, u8 *))fn)(m + 0x43, vv, a2 & 1 ? NB(MP_SCENE) + 0x2d * (a2 & 2) : 0); break;
        case 0x0044fde0: case 0x0044fe00: ((void(__thiscall *)(u8 *, u8 *))fn)(m, tg); break;
        case 0x0044fe20: ret[s] = ((u32(__thiscall *)(u8 *, const char *, const char *, s32 *, s32 *, s32))fn)(m, (const char *)NB(MP_NAME), (const char *)NB(MP_NAME) + 2, vv, vv, a2 & 1 ? a1 : 0); break;
        case 0x0044fee0: ((void(__thiscall *)(u8 *, s32))fn)(m, a1); break;
        default: ((void(__fastcall *)(u8 *))fn)(p); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_mp_seen;
      MPG(gout[s][o] = *g);
      for (u32 i = 0; i < sizeof g_mp_ar; i++) mout[s][i] = g_mp_ar[i];
    }
    int d = h[0] != h[1] || ret[0] != ret[1], gd = 0, md = 0;
    MPG(if (gout[0][o] != gout[1][o] && !gd) gd = (int)(u32)g);
    for (u32 i = 0; i < sizeof g_mp_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x global %x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  MPG(*g = gsave[o]);
  return bad;
}
const Test mparts_tests[] = {{"mission parts", t_mparts}, {0}};
#else
const Test mparts_tests[] = {{0}};
#endif
