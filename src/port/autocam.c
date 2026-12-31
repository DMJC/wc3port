/* The scripted ("computer controlled") camera: vtable 0x49d538, the
   AUTO records of a mission's CAMR form. A record (0x14 bytes at +0x140:
   name8, +0x14a / +0x14e / +0x150 the Camera_Init values, +0x14e the fov)
   is followed by a byte-code script (+0xbc, length +0xc0). Update runs
   the script from +0xc4 until an opcode starts a timed state (+0x13c) or
   switches to another camera (0xfe). Ported from the assembly.

   Camera: +0x18 position, +0x24 matrix (rows +0x24 right, +0x30 forward,
   +0x3c up), +0xc8 time in state, +0xcc the object (ObjRef), +0xd0 offset
   in object space, +0xdc time left, +0xe0 / +0xe4 / +0xe8 zoom distance /
   speed / acceleration, +0xec look-at / orbit centre, +0xf8 distance,
   +0xfc velocity, +0x108 acceleration, +0x114 spin, +0x120 goal angles
   (or goal offset), +0x12c / +0x130 / +0x134 / +0x138 the turn rate,
   angle left, heading, pitch, +0x13c state (0xff = run the script),
   +0x13d follow the object, +0x13e orbit, +0x13f skippable. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))
typedef struct __attribute__((packed)) { s32 v; } Unal;
#define RD(p, o) (((const Unal *)((p) + (o)))->v)

#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define FM ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedDiv ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define ApproxLen ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, s32(__cdecl *)(void *))
#define File_Read ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, s32))
#define View_Init ORIG(0x00486e00, void(__fastcall *)(u8 *))
#define Camera_Reset ORIG(0x0048d120, s32(__fastcall *)(u8 *))
#define Camera_dtor ORIG(0x0048d1b0, void(__fastcall *)(u8 *))
#define Camera_Init ORIG(0x0048d160, s32(__thiscall *)(u8 *, u8 *, s32, s32, s32))
#define Camera_SetFov ORIG(0x0048d0a0, s32(__thiscall *)(u8 *, s32))
#define Camera_Deactivate ORIG(0x0042ed70, void(__fastcall *)(u8 *))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define ObjRef_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *))
#define ObjectList_FindByName ORIG(0x004869d0, u8 *(__thiscall *)(u8 *, const char *))
#define CameraManager_Find ORIG(0x0048cc10, u8 *(__thiscall *)(u8 *, const char *))
#define Vec3_Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define Vec3_NormalizeFast ORIG(0x0046dc20, s32 *(__fastcall *)(s32 *))
#define Vec3_RotateYZ ORIG(0x0046d9d0, s32 *(__thiscall *)(s32 *, const s32 *))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const u8 *))
#define Vec3_Scale ORIG(0x00454d50, s32 *(__cdecl *)(s32 *, const s32 *, s32))
#define Matrix3_SetIdentity ORIG(0x0046e0d0, s32 *(__fastcall *)(u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const u8 *))
#define Matrix3_RotatePRYVec ORIG(0x0046e180, s32 *(__thiscall *)(u8 *, const s32 *))
#define Matrix3_ApplyPitch ORIG(0x0046e1b0, s32 *(__thiscall *)(u8 *, const s32 *))
#define Matrix3_ApplyRoll ORIG(0x0046e360, s32 *(__thiscall *)(u8 *, const s32 *))
#define Matrix3_ApplyYaw ORIG(0x0046e510, s32 *(__thiscall *)(u8 *, const s32 *))
#define Matrix3_Orthonormalize ORIG(0x0046e7f0, s32 *(__fastcall *)(u8 *))
#define Matrix3_GetPitch ORIG(0x0046e8d0, s32 *(__thiscall *)(const u8 *, s32 *))
#define Matrix3_GetRoll ORIG(0x0046e8f0, s32 *(__thiscall *)(const u8 *, s32 *))
#define Matrix3_GetHeading ORIG(0x0046e9c0, s32 *(__thiscall *)(const u8 *, s32 *))
#define Matrix3_FromForward ORIG(0x0046e9e0, u32(__thiscall *)(u8 *, s32 *))

#define g_Objects ((u8 *)0x004b2540)
#define g_CamMgr ((u8 *)0x004b1830)
#define g_CurCamera GLOBAL(0x004b1840, u8 *P32)
#define g_RestoreView GLOBAL(0x004b183c, u16)
#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_ReloadArg GLOBAL(0x004a09d8, s32)
#define g_FrameTime GLOBAL(0x004ab280, s32)
#define g_FrameTime2 GLOBAL(0x004ab1fc, s32)
#define g_SkipKey GLOBAL(0x004a9b80, s32)
#define g_AutoCamOn GLOBAL(0x004a26e4, u8)
#define g_InAutoScript GLOBAL(0x004a55e8, u8)

/* 004672f0 */
s32 __fastcall AutoCamera_FreeScript(u8 *c) {
  s32 r = Mem_Free(PTR(c, 0xbc));
  PTR(c, 0xbc) = 0;
  return r;
}
/* 00467310 */
void __fastcall AutoCamera_dtor(u8 *c) {
  PTR(c, 0) = (u8 *)0x0049d538;
  AutoCamera_FreeScript(c);
  ObjRef_Clear(c + 0xcc);
  Camera_dtor(c);
}
/* 00467340 */
u8 *__fastcall AutoCamera_GetTarget(u8 *c) { return PTR(c, 0xcc); }
/* 00467350 */
u8 *__thiscall AutoCamera_DeletingDtor(u8 *c, u32 flags) {
  AutoCamera_dtor(c);
  if (flags & 1) op_delete(c);
  return c;
}
/* 00467370 */
s32 __fastcall AutoCamera_ResetScript(u8 *c) {
  U8(c, 0x13d) = U8(c, 0x13e) = U8(c, 0x13f) = 0;
  for (u32 o = 0xd0; o <= 0xd8; o += 4) I32(c, o) = 0;
  for (u32 o = 0xfc; o <= 0x11c; o += 4) I32(c, o) = 0;
  I32(c, 0x130) = 0;
  I32(c, 0xe0) = I32(c, 0xdc) = I32(c, 0xc8) = 0;
  U8(c, 0x13c) = 0xff;
  PTR(c, 0xc4) = PTR(c, 0xbc);
  return 0;
}
/* 00467490: the argument is not used: the name comes from the record at +0x140 */
s32 __thiscall AutoCamera_InitFromRecord(u8 *c, const u8 *rec) {
  (void)rec;
  crt_strncpy((char *)c + 0x70, (const char *)c + 0x140, 8);
  U8(c, 0x78) = 0;
  return Camera_Reset(c);
}
/* 00467400 */
u8 *__thiscall AutoCamera_ctor(u8 *c, u8 *iff) {
  View_Init(c + 4);
  I32(c, 0x70) = 0; I32(c, 0x74) = 0; U8(c, 0x78) = 0;
  PTR(c, 0) = (u8 *)0x0049bf98;
  Camera_Reset(c);
  PTR(c, 0) = (u8 *)0x0049bfc0;
  PTR(c, 0xcc) = 0;
  PTR(c, 0) = (u8 *)0x0049d538;
  File_Read(iff, c + 0x140, 0x14);
  AutoCamera_InitFromRecord(c, c + 0x140);
  I32(c, 0xc0) = I32(iff, 0x90) - 0x14;
  PTR(c, 0xbc) = Mem_Alloc((u32)I32(c, 0xc0));
  File_Read(iff, PTR(c, 0xbc), I32(c, 0xc0));
  return c;
}
/* 004674c0: the argument is not used */
s32 __thiscall AutoCamera_Reload(u8 *c, s32 unused) {
  (void)unused;
  VT(c, 0x10, void(__fastcall *)(u8 *))(c);
  Camera_Init(c, g_Screen, I32(c, 0x14a), U16(c, 0x14e), I32(c, 0x150));
  return Camera_SetFov(c, I16(c, 0x14e) << 8);
}
/* 00467510 */
u16 __fastcall AutoCamera_GetViewId(u8 *c) { (void)c; return 0xc; }
/* 00467520 */
u8 __fastcall AutoCamera_Activate(u8 *c) {
  void *P32 *vt = *(void *P32 *P32 *)c;
  ((void(__thiscall *)(u8 *, s32))vt[9])(c, g_ReloadArg);
  g_AutoCamOn = 1;
  AutoCamera_ResetScript(c);
  if (!((u8(__fastcall *)(u8 *))vt[5])(c)) AutoCamera_ResetScript(c);
  U8(c, 0x79) = 1;
  return 1;
}
/* 00467560 */
u8 __fastcall AutoCamera_Deactivate(u8 *c) {
  Camera_Deactivate(c);
  g_AutoCamOn = 0;
  U8(c, 0x79) = 0;
  return 0;
}

static void ident_pry(u8 *c) { Matrix3_SetIdentity(c + 0x24); Matrix3_RotatePRYVec(c + 0x24, (const s32 *)(c + 0x120)); }

/* 00467580: returns 0 when the script has finished (or switched camera) */
u8 __fastcall AutoCamera_Update(u8 *c) {
  u8 *m = c + 0x24, *o, *p;
  s32 *pos = (s32 *)(c + 0x18), *fwd = (s32 *)(c + 0x30), *ctr = (s32 *)(c + 0xec);
  s32 v[3], t[3], tmp, a, b, e;
  g_InAutoScript = 1;
  if (g_SkipKey == 1 && U8(c, 0x13f)) U8(c, 0x13c) = 0xff;
  switch (U8(c, 0x13c)) {
    case 1:   /* wait */
      if (I32(c, 0xc8) >= I32(c, 0xdc)) U8(c, 0x13c) = 0xff;
      break;
    case 4:   /* turn to the goal angles */
      if (I32(c, 0xdc) <= 0) { ident_pry(c); U8(c, 0x13c) = 0xff; break; }
      v[0] = I32(c, 0x120) - *Matrix3_GetPitch(m, &tmp);
      v[1] = I32(c, 0x124) - *Matrix3_GetRoll(m, &tmp);
      v[2] = I32(c, 0x128) - *Matrix3_GetHeading(m, &tmp);
      if (*Vec3_Length(v, &tmp) < 0x200) { ident_pry(c); U8(c, 0x13c) = 0xff; break; }
      for (int i = 0; i < 3; i++) v[i] = FixedDiv(v[i], I32(c, 0xdc));
      for (int i = 0; i < 3; i++) v[i] = FM(v[i], g_FrameTime);
      Matrix3_RotatePRYVec(m, v);
      break;
    case 0xb:   /* turn toward the centre */
      v[0] = ctr[0] - pos[0]; v[1] = ctr[1] - pos[1]; v[2] = ctr[2] - pos[2];
      if (I32(c, 0xdc) >= 0) {
        s32 r = ApproxLen(v[0], v[1], v[2]);
        for (int i = 0; i < 3; i++) t[i] = FM(fwd[i], r);
        for (int i = 0; i < 3; i++) fwd[i] = t[i];
        a = FixedDiv(v[0], I32(c, 0xdc));
        b = FixedDiv(v[1], I32(c, 0xdc));
        e = FixedDiv(v[2], I32(c, 0xdc));
        fwd[0] += a; fwd[1] += b; fwd[2] += e;
        Vec3_NormalizeFast(fwd);
        Matrix3_Orthonormalize(m);
      } else {
        Vec3_NormalizeFast(v);
        for (int i = 0; i < 3; i++) fwd[i] = v[i];
        for (int i = 0; i < 3; i++) I32(c, 0x3c + 4 * i) = v[i];
        tmp = 0x5a00;
        Vec3_RotateYZ((s32 *)(c + 0x3c), &tmp);
        Matrix3_Orthonormalize(m);
        U8(c, 0x13c) = 0xff;
      }
      break;
    case 0x1d:   /* move to the goal offset from the object */
      o = PTR(c, 0xcc);
      if (o && I32(c, 0xdc) > 0) {
        for (int i = 0; i < 3; i++) t[i] = I32(c, 0x120 + 4 * i);
        Vec3_MulMatrixT(t, o + 0x34);
        for (int i = 0; i < 3; i++) v[i] = t[i] - ctr[i];
        for (int i = 0; i < 3; i++) v[i] = FixedDiv(v[i], I32(c, 0xdc));
        for (int i = 0; i < 3; i++) pos[i] = ctr[i];
        for (int i = 0; i < 3; i++) t[i] = FM(v[i], g_FrameTime);
        for (int i = 0; i < 3; i++) pos[i] += t[i];
        for (int i = 0; i < 3; i++) ctr[i] = pos[i];
        for (int i = 0; i < 3; i++) pos[i] += I32(o, 0x28 + 4 * i);
      } else {   /* the original reads through a null object here */
        for (int i = 0; i < 3; i++) pos[i] = ctr[i] + I32(o, 0x28 + 4 * i);
        U8(c, 0x13c) = 0xff;
      }
      break;
  }
  while (U8(c, 0x13c) == 0xff) {
    p = PTR(c, 0xc4);
    o = PTR(c, 0xcc);
    switch (*p) {
      case 1: I32(c, 0xdc) = RD(p, 1); U8(c, 0x13c) = 1; PTR(c, 0xc4) = p + 5; break;
      case 2:
        pos[0] = RD(p, 1) << 8; pos[1] = RD(p, 5) << 8; pos[2] = RD(p, 9) << 8;
        U8(c, 0x13d) = 0; U8(c, 0x13e) = 0; PTR(c, 0xc4) = p + 13; break;
      case 3: Matrix3_SetIdentity(m); /* fall through */
      case 0x11: {
        s32 pi, ro, ya;
        p = PTR(c, 0xc4);
        pi = RD(p, 1) << 8; ro = RD(p, 5) << 8; ya = RD(p, 9) << 8;
        Matrix3_ApplyYaw(m, &ya); Matrix3_ApplyPitch(m, &pi); Matrix3_ApplyRoll(m, &ro);
        Matrix3_Orthonormalize(m);
        PTR(c, 0xc4) = p + 13; break;
      }
      case 4:
        I32(c, 0xdc) = RD(p, 1);
        I32(c, 0x120) = RD(p, 5) << 8; I32(c, 0x124) = RD(p, 9) << 8; I32(c, 0x128) = RD(p, 13) << 8;
        PTR(c, 0xc4) = p + 17; U8(c, 0x13c) = 4; break;
      case 5:
        I32(c, 0x114) = RD(p, 1) << 8; I32(c, 0x118) = RD(p, 5) << 8; I32(c, 0x11c) = RD(p, 9) << 8;
        PTR(c, 0xc4) = p + 13; break;
      case 6:
        I32(c, 0xfc) = RD(p, 1); I32(c, 0x100) = RD(p, 5); I32(c, 0x104) = RD(p, 9);
        U8(c, 0x13d) = 0; U8(c, 0x13e) = 0; PTR(c, 0xc4) = p + 13; break;
      case 7: {
        char nm[8];
        crt_strncpy(nm, (const char *)p + 1, 8);
        ObjRef_Set(c + 0xcc, ObjectList_FindByName(g_Objects, nm));
        PTR(c, 0xc4) += 9; break;
      }
      case 8:
        I32(c, 0xdc) = RD(p, 1); PTR(c, 0xc4) = p + 5;
        U8(c, 0x13d) = 0; U8(c, 0x13e) = 0; U8(c, 0x13c) = 8; break;
      case 9:
        I32(c, 0xf8) = RD(p, 1); PTR(c, 0xc4) = p + 5;
        if (o) { U8(c, 0x13d) = 1; U8(c, 0x13e) = 1; }
        break;
      case 0xa: ctr[0] = RD(p, 1) << 8; ctr[1] = RD(p, 5) << 8; ctr[2] = RD(p, 9) << 8; PTR(c, 0xc4) = p + 13; break;
      case 0xb:
        I32(c, 0xdc) = RD(p, 1); PTR(c, 0xc4) = p + 5;
        U8(c, 0x13d) = 0; U8(c, 0x13e) = 0; U8(c, 0x13c) = 0xb; break;
      case 0xc: I32(c, 0xf8) = RD(p, 1); U8(c, 0x13d) = 0; U8(c, 0x13e) = 1; PTR(c, 0xc4) = p + 5; break;
      case 0xd:   /* zoom: distance, time, speed, accelerate? */
        I32(c, 0xe0) = RD(p, 1); I32(c, 0xdc) = RD(p, 5); I32(c, 0xe4) = RD(p, 9);
        if (p[13]) {
          s32 r = FM(I32(c, 0xe4), I32(c, 0xdc));
          I32(c, 0xe8) = I32(c, 0xe0) - r;
          I32(c, 0xe8) <<= 1;
          r = FM(I32(c, 0xdc), I32(c, 0xdc));
          I32(c, 0xe8) = FixedDiv(I32(c, 0xe8), r);
        } else {
          I32(c, 0xe4) = FixedDiv(I32(c, 0xe0), I32(c, 0xdc));
          I32(c, 0xe8) = 0;
        }
        PTR(c, 0xc4) = p + 14; break;
      case 0xe:
        t[0] = RD(p, 1) << 8; t[1] = RD(p, 5) << 8; t[2] = RD(p, 9) << 8;
        if (o) {
          Vec3_MulMatrixT(t, o + 0x34);
          for (int i = 0; i < 3; i++) pos[i] = I32(o, 0x28 + 4 * i) + t[i];
          U8(c, 0x13d) = 0; U8(c, 0x13e) = 0;
        }
        PTR(c, 0xc4) = p + 13; break;
      case 0xf:
        I32(c, 0x12c) = RD(p, 1); I32(c, 0x130) = RD(p, 5) << 8; PTR(c, 0xc4) = p + 9;
        I32(c, 0x134) = *Matrix3_GetHeading(m, &tmp);
        I32(c, 0x138) = *Matrix3_GetPitch(m, &tmp);
        break;
      case 0x10: if (o) Matrix3_Copy(m, o + 0x34); PTR(c, 0xc4) += 1; break;
      case 0x12: I32(c, 0xd0) = RD(p, 1); I32(c, 0xd4) = RD(p, 5); I32(c, 0xd8) = RD(p, 9); PTR(c, 0xc4) = p + 13; break;
      case 0x13: PTR(c, 0xc4) = p + 1; U8(c, 0x13e) = 0; U8(c, 0x13d) = 1; break;
      case 0x14: case 0x16: {
        s32 s = RD(p, 1);
        PTR(c, 0xc4) = p + 5;
        for (int i = 0; i < 3; i++) t[i] = FM(fwd[i], s);
        for (int i = 0; i < 3; i++) I32(c, (*p == 0x14 ? 0xfc : 0x108) + 4 * i) = t[i];
        break;
      }
      case 0x15: I32(c, 0x108) = RD(p, 1); I32(c, 0x10c) = RD(p, 5); I32(c, 0x110) = RD(p, 9); PTR(c, 0xc4) = p + 13; break;
      case 0x17: {
        s32 s = RD(p, 1);
        PTR(c, 0xc4) = p + 5;
        for (int i = 0; i < 3; i++) I32(c, 0xfc + 4 * i) = FixedDiv(I32(c, 0xfc + 4 * i), s);
        break;
      }
      case 0x18: if (o) for (int i = 0; i < 3; i++) I32(c, 0xfc + 4 * i) = I32(o, 0x58 + 4 * i); PTR(c, 0xc4) = p + 1; break;
      case 0x19: if (o) Vec3_MulMatrixT((s32 *)(c + 0xfc), o + 0x34); PTR(c, 0xc4) += 1; break;
      case 0x1a: if (o) Vec3_MulMatrixT((s32 *)(c + 0x108), o + 0x34); PTR(c, 0xc4) += 1; break;
      case 0x1b: g_AutoCamOn = 0; U8(c, 0x13f) = 1; PTR(c, 0xc4) += 1; break;
      case 0x1c:
        if (o) {
          for (int i = 0; i < 3; i++) v[i] = I32(o, 0x28 + 4 * i) - pos[i];
          I32(c, 0xf8) = *Vec3_Length(v, &tmp);
          U8(c, 0x13e) = 1; U8(c, 0x13d) = 1;
        }
        PTR(c, 0xc4) += 1; break;
      case 0x1d:
        I32(c, 0xdc) = RD(p, 1);
        I32(c, 0x120) = RD(p, 5); I32(c, 0x124) = RD(p, 9); I32(c, 0x128) = RD(p, 13);
        PTR(c, 0xc4) = p + 17;
        if (o) {
          for (int i = 0; i < 3; i++) ctr[i] = pos[i] - I32(o, 0x28 + 4 * i);
          U8(c, 0x13e) = 0; U8(c, 0x13d) = 1; U8(c, 0x13c) = 0x1d;
        }
        break;
      case 0xfe: {   /* switch to the named camera (or refresh the current one) */
        char nm[8];
        u8 *cam;
        crt_strncpy(nm, (const char *)PTR(c, 0xc4) + 1, 8);
        PTR(c, 0xc4) += 9;
        cam = g_CurCamera;
        if (nm[0]) cam = CameraManager_Find(g_CamMgr, nm);
        if (cam) { g_CurCamera = cam; g_RestoreView = VT(cam, 0x20, u16(__fastcall *)(u8 *))(cam); }
        g_InAutoScript = 0;
        return 0;
      }
      default: FatalErrorF((const char *)0x004a55ec, (u32)*p); break;   /* "Invalid Camera Command ..." */
    }
    if (g_SkipKey == 1 && U8(c, 0x13f)) U8(c, 0x13c) = 0xff;
  }
  if (I32(c, 0xfc) | I32(c, 0x100) | I32(c, 0x104)) {   /* drift */
    s32 dt = g_FrameTime2;
    for (int i = 0; i < 3; i++) t[i] = FM(I32(c, 0xfc + 4 * i), dt);
    for (int i = 0; i < 3; i++) pos[i] += t[i];
  }
  if (I32(c, 0x108) | I32(c, 0x10c) | I32(c, 0x110)) {   /* accelerate */
    s32 dt = g_FrameTime;
    for (int i = 0; i < 3; i++) t[i] = FM(I32(c, 0x108 + 4 * i), dt);
    for (int i = 0; i < 3; i++) I32(c, 0xfc + 4 * i) += t[i];
  }
  if (I32(c, 0x114) | I32(c, 0x118) | I32(c, 0x11c)) {   /* spin */
    s32 dt = g_FrameTime;
    for (int i = 0; i < 3; i++) t[i] = FM(I32(c, 0x114 + 4 * i), dt);
    Matrix3_RotatePRYVec(m, t);
  }
  o = PTR(c, 0xcc);
  if (!U8(c, 0x13e)) {
    if (U8(c, 0x13d) && o) {   /* look at the object */
      for (int i = 0; i < 3; i++) v[i] = I32(o, 0x28 + 4 * i) - pos[i];
      Matrix3_FromForward(m, v);
    }
  } else {   /* orbit the centre */
    if (U8(c, 0x13d) && o) {
      for (int i = 0; i < 3; i++) t[i] = I32(c, 0xd0 + 4 * i);
      Vec3_MulMatrixT(t, o + 0x34);
      for (int i = 0; i < 3; i++) ctr[i] = I32(o, 0x28 + 4 * i) + t[i];
    }
    if (I32(c, 0xe0) > 0 && I32(c, 0xdc) > 0) {
      I32(c, 0xe4) += FM(I32(c, 0xe8), g_FrameTime);
      s32 s = FM(I32(c, 0xe4), g_FrameTime2);
      I32(c, 0xe0) -= s;
      I32(c, 0xf8) -= s;
    }
    if (I32(c, 0x130) > 0) {
      s32 r = FM(I32(c, 0x12c) << 8, g_FrameTime), ar = r < 0 ? -r : r;
      I32(c, 0x130) -= ar;
      I32(c, 0x134) += r;
      Matrix3_SetIdentity(m);
      Matrix3_ApplyYaw(m, (const s32 *)(c + 0x134));
      Matrix3_ApplyPitch(m, (const s32 *)(c + 0x138));
      Matrix3_Orthonormalize(m);
    }
    s32 *r = Vec3_Scale(t, fwd, -I32(c, 0xf8));
    for (int i = 0; i < 3; i++) v[i] = r[i];
    for (int i = 0; i < 3; i++) pos[i] = v[i] + ctr[i];
  }
  if (I32(c, 0xdc) > 0 && U8(c, 0x13c) != 1) I32(c, 0xdc) -= g_FrameTime;
  I32(c, 0xc8) += g_FrameTime;
  if (U8(c, 0x13c) == 0xff) { g_InAutoScript = 0; return 0; }
  return 1;
}

const Hook autocam_hooks[] = {
  {0x004672f0, (void *)AutoCamera_FreeScript, "AutoCamera_FreeScript"}, {0x00467310, (void *)AutoCamera_dtor, "AutoCamera_dtor"},
  {0x00467340, (void *)AutoCamera_GetTarget, "AutoCamera_GetTarget"}, {0x00467350, (void *)AutoCamera_DeletingDtor, "AutoCamera_DeletingDtor"},
  {0x00467370, (void *)AutoCamera_ResetScript, "AutoCamera_ResetScript"}, {0x00467400, (void *)AutoCamera_ctor, "AutoCamera_ctor"},
  {0x00467490, (void *)AutoCamera_InitFromRecord, "AutoCamera_InitFromRecord"}, {0x004674c0, (void *)AutoCamera_Reload, "AutoCamera_Reload"},
  {0x00467510, (void *)AutoCamera_GetViewId, "AutoCamera_GetViewId"}, {0x00467520, (void *)AutoCamera_Activate, "AutoCamera_Activate"},
  {0x00467560, (void *)AutoCamera_Deactivate, "AutoCamera_Deactivate"}, {0x00467580, (void *)AutoCamera_Update, "AutoCamera_Update"},
  {0}};

#include "trace.h"
#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: one camera running random scripts against three objects;
   allocation, files, names and camera hooks are traced */
static u8 g_ac_cam[0x160], g_ac_obj[3][0x80], g_ac_scr[0x100], g_ac_heap[0x100], g_ac_iff[0xa0], g_ac_cur[2][0x80], g_ac_src[0x80];
static void *g_ac_vt[12], *g_ac_curvt[12];
static u8 *const g_acmem[] = {g_ac_cam, g_ac_obj[0], g_ac_obj[1], g_ac_obj[2], g_ac_scr, g_ac_heap, g_ac_iff, g_ac_cur[0], g_ac_cur[1]};
static const u32 g_aclen[] = {0x160, 0x80, 0x80, 0x80, 0x100, 0x100, 0xa0, 0x80, 0x80};
enum { NACM = sizeof g_aclen / sizeof g_aclen[0] };
static const u32 g_acglob[] = {0x4b1840, 0x4b183c, 0x49f97c, 0x4a09d8, 0x4ab280, 0x4ab1fc, 0x4a9b80, 0x4a26e4, 0x4a55e8};
enum { NACG = sizeof g_acglob / sizeof g_acglob[0] };
static u32 g_ac_seen, g_ac_fail, g_ac_k;
static u8 g_ac_upd;
static u16 g_ac_view;
static s32 acr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void ac_name(const u32 *a) { const u32 *n = (const u32 *)a[0]; g_ac_seen = g_ac_seen * 31 + n[0]; g_ac_seen = g_ac_seen * 31 + n[1]; }
static s32 ac_find(u32 ecx, const u32 *a) { ac_name(a); return (g_ac_fail & 1) ? 0 : (s32)g_ac_obj[(g_ac_seen >> 3) % 3]; }
static s32 ac_findcam(u32 ecx, const u32 *a) { ac_name(a); return (g_ac_fail & 2) ? 0 : (s32)g_ac_cur[1]; }
static s32 ac_set(u32 ecx, const u32 *a) { PTR(ecx, 0) = (u8 *)a[0]; return 0; }
static s32 ac_clear(u32 ecx, const u32 *a) { PTR(ecx, 0) = 0; return 0; }
static s32 ac_fatal(u32 ecx, const u32 *a) { *PTR(g_ac_cam, 0xc4) = 0xfe; return 0; }   /* the original does not return */
static s32 ac_div(u32 ecx, const u32 *a) {   /* FixedDiv, with 0x7fffffff where the original faults */
  s64 n = (s64)(s32)a[0] << 8;
  s32 d = (s32)a[1], q;
  if (!d) return 0x7fffffff;
  s64 ad = d < 0 ? -(s64)d : d, an = n < 0 ? -n : n;
  if (an >= ad << 31) return 0x7fffffff;
  __asm__("idivl %3" : "=a"(q) : "a"((u32)n), "d"((u32)(n >> 32)), "r"(d));
  return q;
}
static s32 ac_alloc(u32 ecx, const u32 *a) { return (s32)g_ac_heap; }
static s32 ac_read(u32 ecx, const u32 *a) {
  u8 *d = (u8 *)a[0];
  for (u32 i = 0; i < a[1] && i < 0x100; i++) d[i] = g_ac_src[(i + g_ac_k * 5) & 0x7f];
  g_ac_k++;
  return (s32)a[1];
}
static s32 ac_init(u32 ecx, const u32 *a) { if (g_trace_n - 1 < TRACE_LOG) g_trace_log[g_trace_n - 1].a[2] &= 0xffff; return 0; }   /* the original passes a stale high half */
static s32 ac_upd(u32 ecx, const u32 *a) { return g_ac_upd; }
static s32 ac_view(u32 ecx, const u32 *a) { return g_ac_view; }
static const u8 g_ac_oplen[0x1e] = {0, 5, 13, 13, 17, 13, 13, 9, 5, 5, 13, 5, 5, 14, 13, 9, 1, 13, 13, 1, 5, 13, 5, 5, 1, 1, 1, 1, 1, 17};
static void ac_script(void) {
  u8 *s = g_ac_scr;
  u32 n = 0;
  for (u32 i = 0; i < 0x100; i++) s[i] = 0xfe;
  while (n < 0xb0) {
    u32 op = (u32)acr(1, 0x1d);
    if (acr(0, 40) == 0) op = acr(0, 1) ? 0 : 0x77;   /* an invalid opcode */
    if (acr(0, 20) == 0) op = 0xfe;
    s[n] = (u8)op;
    u32 len = op < 0x1e ? g_ac_oplen[op] : 1;
    if (op == 0xfe) len = 9;
    for (u32 k = 1; k + 3 < len; k += 4) {
      s32 v = acr(0, 3) ? acr(-0x400, 0x400) : (s32)rng_next() >> 8;
      if (op == 1 || op == 4 || op == 8 || op == 0xb || (op == 0xd && k == 5) || (op == 0x1d && k == 1)) v = acr(-0x40, 0x300);
      if ((op == 0x17 || op == 0x14 || op == 0x16) && k == 1) v = acr(0, 6) ? acr(1, 0x400) : 0;
      s[n + k] = (u8)v; s[n + k + 1] = (u8)(v >> 8); s[n + k + 2] = (u8)(v >> 16); s[n + k + 3] = (u8)(v >> 24);
    }
    if (op == 0xd) s[n + 13] = (u8)acr(0, 1);
    if (op == 7 || op == 0xfe) for (u32 k = 1; k < 9; k++) s[n + k] = (u8)(k == 1 && acr(0, 3) == 0 ? 0 : acr('A', 'Z'));
    n += len;
  }
}
static int t_autocam(void) {
  static TraceDef defs[] = {
    {0x480c92, 1, 0, 1}, {0x480b0b, 1, 0, 1, 0, 0, ac_alloc}, {0x483c50, 2, 1, 0, 0, 0, ac_read}, {0x486e00, 0, 1, 0},
    {0x48d120, 0, 1, 0}, {0x48cb20, 0, 1, 0, 0, 0, ac_clear}, {0x48cb40, 1, 1, 0, 0, 0, ac_set}, {0x48d1b0, 0, 1, 0},
    {0x4869d0, 1, 1, 0, 0, 0, ac_find}, {0x4702b0, 2, 0, 1, 0, 0, ac_fatal}, {0x42ed70, 0, 1, 0}, {0x48d160, 4, 1, 0, 0, 0, ac_init},
    {0x48d0a0, 1, 1, 0}, {0x490810, 1, 0, 1}, {0x48cc10, 1, 1, 0, 0, 0, ac_findcam}, {0x46eabc, 2, 0, 1, 0, 0, ac_div},
    {0, 0, 1, 0}, {0, 0, 1, 0, 0, 0, ac_upd}, {0, 1, 1, 0}, {0, 0, 1, 0, 0, 0, ac_view},   /* 16-19: vt +0x10, +0x14, +0x24; other camera +0x20 */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static u8 save[NACM][0x160], mout[2][NACM][0x160];
  u32 gsave[NACG], gin[NACG], gout[2][NACG];
  static const u8 states[] = {0xff, 0xff, 1, 4, 8, 0xb, 0x1d, 0x1d, 0};
  for (u32 k = 0; k < NACG; k++) gsave[k] = GLOBAL(g_acglob[k], u32);
  int bad = 0;
  enum { NH = sizeof autocam_hooks / sizeof autocam_hooks[0] - 1 };
  for (int it = 0; it < 12000; it++) {
    const Hook *hk = &autocam_hooks[it % NH];
    u32 x = hk->addr, a = rng_next(), h[2], r[2];
    for (u32 mm = 0; mm < NACM; mm++) rng_fill(g_acmem[mm], g_aclen[mm]);
    rng_fill(g_ac_src, sizeof g_ac_src);
    for (int i = 0; i < 12; i++) g_ac_vt[i] = g_ac_curvt[i] = g_trace_thunks[16];
    g_ac_vt[5] = g_trace_thunks[17]; g_ac_vt[9] = g_trace_thunks[18]; g_ac_curvt[8] = g_trace_thunks[19];
    u8 *c = g_ac_cam;
    PTR(c, 0) = (u8 *)g_ac_vt;
    PTR(g_ac_cur[0], 0) = PTR(g_ac_cur[1], 0) = (u8 *)g_ac_curvt;
    /* near-orthonormal matrices, moderate positions */
    for (int i = 0; i < 9; i++) I32(c, 0x24 + 4 * i) = (i % 4 == 0 ? 0x100 : 0) + acr(-0x20, 0x20);
    for (int i = 0; i < 3; i++) I32(c, 0x18 + 4 * i) = acr(-0x100000, 0x100000);
    for (int j = 0; j < 3; j++) {
      u8 *o = g_ac_obj[j];
      for (int i = 0; i < 9; i++) I32(o, 0x34 + 4 * i) = (i % 4 == 0 ? 0x100 : 0) + acr(-0x20, 0x20);
      for (int i = 0; i < 3; i++) { I32(o, 0x28 + 4 * i) = acr(-0x100000, 0x100000); I32(o, 0x58 + 4 * i) = acr(-0x1000, 0x1000); }
    }
    for (u32 off = 0xc8; off < 0x13c; off += 4) I32(c, off) = acr(0, 2) ? acr(-0x2000, 0x2000) : 0;
    for (u32 off = 0xfc; off < 0x120; off += 4) if (acr(0, 2)) I32(c, off) = 0;
    I32(c, 0xdc) = acr(-0x40, 0x300); I32(c, 0xc8) = acr(0, 0x300); I32(c, 0x130) = acr(-0x100, 0x2000);
    I32(c, 0x134) = acr(0, 0x16800); I32(c, 0x138) = acr(0, 0x16800);
    if (acr(0, 3) == 0) I32(c, 0xc8) = I32(c, 0xdc);   /* edges: the wait ends, no time left */
    if (acr(0, 5) == 0) I32(c, 0xdc) = 0;
    if (acr(0, 2) == 0) {   /* goal angles near the current ones */
      for (int i = 0; i < 9; i++) I32(c, 0x24 + 4 * i) = i % 4 == 0 ? 0x100 : 0;
      s32 an[3];
      Matrix3_GetPitch(c + 0x24, &an[0]); Matrix3_GetRoll(c + 0x24, &an[1]); Matrix3_GetHeading(c + 0x24, &an[2]);
      for (int i = 0; i < 3; i++) I32(c, 0x120 + 4 * i) = an[i] + acr(-0x1a0, 0x1a0);
    }
    PTR(c, 0xcc) = acr(0, 3) ? g_ac_obj[acr(0, 2)] : 0;
    U8(c, 0x13c) = states[acr(0, 8)];
    if (U8(c, 0x13c) == 0x1d && !PTR(c, 0xcc)) PTR(c, 0xcc) = g_ac_obj[0];
    U8(c, 0x13d) = (u8)acr(0, 1); U8(c, 0x13e) = (u8)acr(0, 1); U8(c, 0x13f) = (u8)(acr(0, 3) == 0);
    ac_script();
    PTR(c, 0xbc) = g_ac_scr; PTR(c, 0xc4) = g_ac_scr; I32(c, 0xc0) = 0x100;
    I32(g_ac_iff, 0x90) = acr(0x14, 0x80);
    gin[0] = acr(0, 2) ? (u32)g_ac_cur[0] : 0; gin[1] = rng_next(); gin[2] = rng_next(); gin[3] = rng_next();
    gin[4] = (u32)acr(1, 0x80); gin[5] = (u32)acr(1, 0x80); gin[6] = (u32)acr(0, 2); gin[7] = rng_next(); gin[8] = rng_next();
    g_ac_fail = rng_next() & rng_next() & 3; g_ac_upd = (u8)acr(0, 1); g_ac_view = (u16)rng_next();
    for (u32 mm = 0; mm < NACM; mm++) for (u32 i = 0; i < g_aclen[mm]; i++) save[mm][i] = g_acmem[mm][i];
    for (int s = 0; s < 2; s++) {
      for (u32 mm = 0; mm < NACM; mm++) for (u32 i = 0; i < g_aclen[mm]; i++) g_acmem[mm][i] = save[mm][i];
      for (u32 k = 0; k < NACG; k++) GLOBAL(g_acglob[k], u32) = gin[k];
      g_ac_seen = 0; g_ac_k = 0;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x004672f0: r[s] = (u32)((s32(__fastcall *)(u8 *))fn)(c); break;
        case 0x00467310: ((void(__fastcall *)(u8 *))fn)(c); r[s] = 0; break;
        case 0x00467340: r[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(c); break;
        case 0x00467350: r[s] = (u32)((u8 *(__thiscall *)(u8 *, u32))fn)(c, a & 3); break;
        case 0x00467370: r[s] = (u32)((s32(__fastcall *)(u8 *))fn)(c); break;
        case 0x00467400: r[s] = (u32)((u8 *(__thiscall *)(u8 *, u8 *))fn)(c, g_ac_iff); break;
        case 0x00467490: r[s] = (u32)((s32(__thiscall *)(u8 *, const u8 *))fn)(c, g_ac_src); break;
        case 0x004674c0: r[s] = (u32)((s32(__thiscall *)(u8 *, s32))fn)(c, (s32)a); break;
        case 0x00467510: r[s] = ((u16(__fastcall *)(u8 *))fn)(c); break;
        case 0x00467520: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x00467560: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
        case 0x00467580: r[s] = ((u8(__fastcall *)(u8 *))fn)(c); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_ac_seen;
      for (u32 k = 0; k < NACG; k++) gout[s][k] = GLOBAL(g_acglob[k], u32);
      for (u32 mm = 0; mm < NACM; mm++) for (u32 i = 0; i < g_aclen[mm]; i++) mout[s][mm][i] = g_acmem[mm][i];
    }
    int d = h[0] != h[1] || r[0] != r[1], gd = 0, md = 0;
    for (u32 k = 0; k < NACG; k++) if (gout[0][k] != gout[1][k]) gd = (int)k + 1;
    for (u32 mm = 0; mm < NACM && !md; mm++) for (u32 i = 0; i < g_aclen[mm]; i++) if (mout[0][mm][i] != mout[1][mm][i]) { md = (int)(mm << 12 | i) + 1; break; }
    d |= gd || md;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x globals %d mem %x\n", hk->name, it, h[0], h[1], r[0], r[1], gd, md ? md - 1 : 0);
    bad += d;
  }
  for (u32 k = 0; k < NACG; k++) GLOBAL(g_acglob[k], u32) = gsave[k];
  return bad;
}
const Test autocam_tests[] = {{"auto camera", t_autocam}, {0}};
#else
const Test autocam_tests[] = {{0}};
#endif
