/* Asteroid fields (renderer batch F): AsteroidField (a Resource in the
   object list, one per ASTR record of the world file), its records (where
   each rock is), the pool of Asteroid objects placed on the visible records
   each frame, and AsteroidType (the ObjectType of the rocks).

   Ported from the assembly (0x457020-0x45810f). Internal calls that tests
   redirect go through their original addresses (hooked to the ports here).

   Layouts (offsets):
     AsteroidField (0xb4): Resource; +0x20 record count, +0x24 asteroid
       count, +0x28[3] per-class counts, +0x34[3] centre, +0x40 records,
       +0x44 asteroids, +0x54[9] per-class velocity, +0x78, +0x7c radius,
       +0x80 view distance, +0x84 appearance count, +0x88 appearances,
       +0x8c[3] spin ranges, +0x98 near (u8), +0x9c[3] visible per class,
       +0xa8 bucket, +0xac type, +0xb0 active (u8).
     AsteroidRecord (0x14): pos[3], +0xc size class, +0x10 hidden,
       +0x11 / +0x12 / +0x13 spin (to Asteroid +0x80 / +0x7c / +0x84).
     Asteroid (0x94): Mobile; +0x20 appearance, +0x24 type, +0x28 pos,
       +0x34 orient, +0x58 velocity, +0x74 owner, +0x7c / +0x80 / +0x84 spin,
       +0x88 record (-1 none), +0x8c used, +0x90 field. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))

#define VIEW_NEAR GLOBAL(0x004b3548, s32)
#define VIEW_W GLOBAL(0x004b354c, s16)
#define VIEW_H GLOBAL(0x004b354e, s16)
#define VIEW_CX GLOBAL(0x004b3550, s16)
#define VIEW_CY GLOBAL(0x004b3552, s16)
#define VIEW_SX GLOBAL(0x004b3554, s32)
#define VIEW_SY GLOBAL(0x004b3558, s32)
#define VIEW_POS (&GLOBAL(0x004b355c, s32))
#define VIEW_ORIENT (&GLOBAL(0x004b3568, s32))
#define g_FrameDt GLOBAL(0x004ab280, s32)
#define g_BucketSerial GLOBAL(0x004a4b08, s32)   /* "Astr%03d" bucket names */
#define g_AstPlaced GLOBAL(0x004a4b0c, s32)      /* records placed this frame */
#define g_ObjectList ((u8 *)0x004b2540)

#define Fatal(m) ORIG(0x004702b0, void(__cdecl *)(const void *))(m)
#define op_new(n) ORIG(0x00491080, u8 *(__cdecl *)(u32))(n)
#define op_delete(p) ORIG(0x00490810, void(__cdecl *)(void *))(p)
#define strncpy_(d, s, n) ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))(d, s, n)
#define sprintf_ ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))
#define ReadLong(iff) ORIG(0x00483e70, s32(__fastcall *)(u8 *))(iff)
#define Name8_Read(n, iff) ORIG(0x00489900, void(__thiscall *)(char *, u8 *))(n, iff)
#define Name8_Normalize(n) ORIG(0x00489930, void(__fastcall *)(char *))(n)
#define IffFile_ctor(f) ORIG(0x004834e0, void(__fastcall *)(u8 *))(f)
#define FindForm(f, id) ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))(f, id, 0)
#define FindChunk(f, id) ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))(f, id, 0)
#define ExitForm(f) ORIG(0x00483950, void(__fastcall *)(u8 *))(f)
#define File_Close(f) ORIG(0x00484090, u32(__fastcall *)(u8 *))(f)
#define Random_Int(n) ORIG(0x0046fc30, s32(__cdecl *)(s32))(n)
#define Random_Signed(n) ORIG(0x0046fc50, s32(__cdecl *)(s32))(n)
#define FixedMul_ ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))

/* calls that the tests redirect: through the original addresses */
#define Activate_(f) ORIG(0x004574f0, u32(__fastcall *)(u8 *))(f)
#define Deactivate_(f) ORIG(0x00457730, u32(__fastcall *)(u8 *))(f)
#define AcquireSlot_(f, r) ORIG(0x00457b70, s32(__thiscall *)(u8 *, s32))(f, r)
#define Generate_(f) ORIG(0x00457f40, u32(__fastcall *)(u8 *))(f)
#define LoadAppearance_(f, i, n) ORIG(0x00457810, u32(__thiscall *)(u8 *, s32, const char *))(f, i, n)
#define LoadType_(f, n) ORIG(0x004579e0, u32(__thiscall *)(u8 *, const char *))(f, n)
#define AsteroidType_Load_(t, iff) ORIG(0x00457020, u32(__thiscall *)(u8 *, u8 *))(t, iff)
#define Asteroid_ctor_(a) ORIG(0x00457670, u8 *(__fastcall *)(u8 *))(a)
#define Asteroid_dtor_(a) ORIG(0x00457310, u32(__fastcall *)(u8 *))(a)
#define AsteroidField_dtor_(f) ORIG(0x00457770, u32(__fastcall *)(u8 *))(f)
#define Asteroid_Init_(a) ORIG(0x004571c0, u32(__fastcall *)(u8 *))(a)
#define AsteroidRecord_ctor_(r) ORIG(0x00457650, u8 *(__fastcall *)(u8 *))(r)
#define AsteroidType_dtor_(t) ORIG(0x00457050, u32(__fastcall *)(u8 *))(t)

/* ---- AsteroidType ---- */

/* 00457020: (calls the empty 00457010) Expl_Load */
u32 __thiscall AsteroidType_Load(u8 *t, u8 *iff) {
  return ORIG(0x0046c9e0, u32(__thiscall *)(u8 *, u8 *))(t, iff);
}
/* 00457040 / 00457300 */
u32 __fastcall AsteroidType_ClassId(void *t) { (void)t; return 0x5a; }
u32 __fastcall Asteroid_TargetClass(void *a) { (void)a; return 0x5a; }
/* 00457200: ret 4 */
u32 __thiscall Asteroid_ImpactDamage(void *a, u32 x) { (void)a; (void)x; return 100; }
/* 00457050 */
u32 __fastcall AsteroidType_dtor(u8 *t) {
  I32(t, 0) = 0x0049d0a0;
  return ORIG(0x0046c910, u32(__fastcall *)(u8 *))(t);
}
/* 00457060 */
u8 *__thiscall AsteroidType_DeletingDtor(u8 *t, u32 flags) {
  AsteroidType_dtor_(t);
  if (flags & 1) op_delete(t);
  return t;
}

/* 00457080: a hit destroys the rock: its record is hidden for good, it
   leaves the bucket, and (memory permitting) a ZAPX5 explosion and debris
   are thrown; returns al = 0 (eax upper bytes from the sound call) */
u32 __thiscall AsteroidType_OnHit(u8 *t, u8 *a, u32 x, u32 y) {
  (void)x; (void)y;
  GLOBAL(0x004a57fc, u8) = 0;
  s32 rec = I32(a, 0x88);
  if (rec == -1) return 0xffffff00u;
  U8(PTR(PTR(a, 0x90), 0x40), rec * 0x14 + 0x10) = 1;
  ORIG(0x00486c40, void(__thiscall *)(u8 *, u8 *))(PTR(PTR(a, 0x90), 0xa8), a);
  I32(a, 0x8c) = 0;
  I32(a, 0x88) = -1;
  if (ORIG(0x00480d7e, s32(__cdecl *)(void))() > 150000) {
    u8 *o = ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))((const char *)0x004a4b10);
    if (o) {
      for (int i = 0; i < 3; i++) I32(o, 0x28 + i * 4) = I32(a, 0x28 + i * 4);
      ORIG(0x0046e130, void(__thiscall *)(u8 *, u8 *))(o + 0x34, a + 0x34);
      s32 buf[3];
      s32 *v = ((s32 *(__thiscall *)(u8 *, s32 *))VT(a)[8])(a, buf);
      for (int i = 0; i < 3; i++) I32(o, 0x58 + i * 4) = v[i];
      I32(o, 0x88) = 0;
      ((void(__thiscall *)(u8 *))VT(o)[2])(o);
      for (int i = 0; i < 3; i++) I32(o, 0x28 + i * 4) = I32(a, 0x28 + i * 4);
      ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))(o + 0x74, a);
      ORIG(0x004867b0, void(__thiscall *)(u8 *, u8 *))(g_ObjectList, o);
    }
    ORIG(0x0046ccf0, void(__thiscall *)(u8 *, u8 *, s32, s32))(t, a, 4, 0);
  }
  u32 r = ORIG(0x00438d20, u32(__thiscall *)(u8 *, u32, s32, s32, s32))(
      (u8 *)0x004a9580, 0xdeaf0016, I32(a, 0x28), I32(a, 0x2c), I32(a, 0x30));
  return r & ~0xffu;
}

/* ---- Asteroid ---- */

/* 004571c0: returns eax = 0 with al = the new flags */
u32 __fastcall Asteroid_Init(u8 *a) {
  I32(a, 0x84) = 0; I32(a, 0x80) = 0; I32(a, 0x7c) = 0;
  I32(a, 0x90) = 0;
  I32(a, 0x18) = 1;
  u8 f = U8(a, 0x1c);
  f |= 0x16;
  U8(a, 0x1c) = f;
  return f;
}
/* 00457210: drift by velocity, animate the appearance, spin; al = 1 (upper
   bytes from Matrix3_RotatePRY) */
u32 __fastcall Asteroid_Update(u8 *a) {
  s32 dt = g_FrameDt;
  s32 p = I32(a, 0x7c) * dt, q = I32(a, 0x80) * dt, r = I32(a, 0x84) * dt;
  s32 vx = I32(a, 0x58), vy = I32(a, 0x5c), vz = I32(a, 0x60);
  s32 dx = FixedMul_(vx, dt), dy = FixedMul_(vy, dt), dz = FixedMul_(vz, dt);
  I32(a, 0x28) += dx; I32(a, 0x2c) += dy; I32(a, 0x30) += dz;
  u8 *ap = PTR(a, 0x20);
  if (ap) ((void(__thiscall *)(u8 *))VT(ap)[5])(ap);
  u32 ret = ORIG(0x0046e750, u32(__thiscall *)(u8 *, s32 *, s32 *, s32 *))(a + 0x34, &p, &q, &r);
  return (ret & ~0xffu) | 1;
}
/* 00457310 */
u32 __fastcall Asteroid_dtor(u8 *a) {
  I32(a, 0) = 0x0049d0b8;
  return ORIG(0x0045dd60, u32(__fastcall *)(u8 *))(a);
}
/* 00457670 */
u8 *__fastcall Asteroid_ctor(u8 *a) {
  ORIG(0x00486f10, void(__fastcall *)(u8 *))(a);
  ORIG(0x0046e0c0, void(__fastcall *)(u8 *))(a + 0x34);
  I32(a, 0) = 0x0049b460;
  ORIG(0x0048c880, void(__fastcall *)(u8 *))(a);
  I32(a, 0) = 0x0049b430;
  I32(a, 0x74) = 0;
  ORIG(0x0045dd10, void(__fastcall *)(u8 *))(a);
  I32(a, 0) = 0x0049d0b8;
  Asteroid_Init_(a);
  return a;
}
/* 004576c0: flag 2 = array delete (count in the word before) */
u8 *__thiscall Asteroid_DeletingDtor(u8 *a, u32 flags) {
  if (flags & 2) {
    s32 n = I32(a, -4);
    u8 *p = a + n * 0x94;
    while (--n >= 0) { p -= 0x94; Asteroid_dtor_(p); }
    op_delete(a - 4);
    return a;
  }
  Asteroid_dtor_(a);
  if (flags & 1) op_delete(a);
  return a;
}
/* 00457650 */
u8 *__fastcall AsteroidRecord_ctor(u8 *r) {
  I32(r, 0) = 0; I32(r, 4) = 0; I32(r, 8) = 0;
  U8(r, 0x10) = 0; I32(r, 0xc) = 0;
  U8(r, 0x13) = 0; U8(r, 0x12) = 0; U8(r, 0x11) = 0;
  return r;
}

/* ---- AsteroidField ---- */

/* 00457320: the ASTR record of a world file */
u8 *__thiscall AsteroidField_Load(u8 *f, u8 *iff) {
  ORIG(0x00486f10, void(__fastcall *)(u8 *))(f);
  I32(f, 0) = 0x0049d0e8;
  I32(f, 0x18) = 0;
  strncpy_((char *)f + 4, (const char *)0x004a4b18, 8);
  U8(f, 0xc) = 0;
  U8(f, 0xb0) = 0;
  static const u8 at[] = {0x20, 0x28, 0x2c, 0x30, 0x34, 0x38, 0x3c, 0x54, 0x58, 0x5c, 0x60, 0x64, 0x68,
                          0x6c, 0x70, 0x74, 0x78, 0x7c, 0x80, 0x8c, 0x90, 0x94, 0x84};
  for (u32 i = 0; i < sizeof at; i++) I32(f, at[i]) = ReadLong(iff);
  PTR(f, 0x88) = op_new((u32)I32(f, 0x84) << 2);
  char nm[12];
  for (int i = 0; i < 9; i++) nm[i] = 0;
  for (s32 i = 0; i < I32(f, 0x84); i++) {
    Name8_Read(nm, iff);
    LoadAppearance_(f, i, nm);
  }
  I32(f, 0xac) = 0;
  char tn[12];
  for (int i = 0; i < 9; i++) tn[i] = 0;
  Name8_Read(tn, iff);
  LoadType_(f, tn);
  U8(f, 0x1c) |= 0x80;
  return f;
}
/* 004574d0 */
u8 *__thiscall AsteroidField_DeletingDtor(u8 *f, u32 flags) {
  AsteroidField_dtor_(f);
  if (flags & 1) op_delete(f);
  return f;
}
/* 004574f0: the field comes in range: records, the asteroid pool, a bucket
   in the object list, then Generate (its eax, always 0) */
u32 __fastcall AsteroidField_Activate(u8 *f) {
  s32 n = I32(f, 0x20);
  u8 *recs = n ? op_new(n * 0x14) : 0;
  if (recs) {
    u8 *r = recs;
    while (--n >= 0) { AsteroidRecord_ctor_(r); r += 0x14; }
  }
  PTR(f, 0x40) = recs;
  s32 c = I32(f, 0x28) + I32(f, 0x2c) + I32(f, 0x30);
  I32(f, 0x24) = c;
  u8 *pool = c ? op_new(c * 0x94 + 4) : 0;
  if (pool) {
    I32(pool, 0) = c;
    u8 *a = pool + 4;
    while (--c >= 0) { Asteroid_ctor_(a); a += 0x94; }
    PTR(f, 0x44) = pool + 4;
  } else PTR(f, 0x44) = 0;
  U8(f, 0x1c) |= 0x80;
  char nm[16];
  nm[0] = 0;
  sprintf_(nm, (const char *)0x004a4b24, g_BucketSerial);
  u8 *b = op_new(0x18);
  if (b) {
    I32(b, 0) = 0; I32(b, 4) = 0; U8(b, 8) = 0; I32(b, 0xc) = 0; I32(b, 0x14) = 0; I32(b, 0x10) = 0;
  }
  PTR(f, 0xa8) = b;
  strncpy_((char *)b, nm, 8);
  U8(b, 8) = 0;
  ORIG(0x00486870, void(__thiscall *)(u8 *, u8 *))(g_ObjectList, PTR(f, 0xa8));
  g_BucketSerial++;
  u8 *a = PTR(f, 0x44);
  for (s32 i = 0; i < I32(f, 0x24); i++, a += 0x94) {
    I32(a, 0x24) = I32(f, 0xac);
    PTR(a, 0x90) = f;
    I32(a, 0x88) = -1;
    I32(a, 0x8c) = 0;
  }
  return Generate_(f);
}
/* 00457730 */
u32 __fastcall AsteroidField_Deactivate(u8 *f) {
  u8 *a = PTR(f, 0x44);
  if (a) ((void(__thiscall *)(u8 *, u32))VT(a)[0])(a, 3);
  PTR(f, 0x44) = 0;
  op_delete(PTR(f, 0x40));
  PTR(f, 0x40) = 0;
  return ORIG(0x00486bd0, u32(__fastcall *)(u8 *))(PTR(f, 0xa8));
}
/* 00457770 */
u32 __fastcall AsteroidField_dtor(u8 *f) {
  I32(f, 0) = 0x0049d0e8;
  if (U8(f, 0xb0)) { U8(f, 0xb0) = 0; Deactivate_(f); }
  for (s32 i = 0; i < I32(f, 0x84); i++) {
    u8 *ap = ((u8 *P32 *)PTR(f, 0x88))[i];
    if (ap) ((void(__thiscall *)(u8 *, u32))VT(ap)[0])(ap, 1);
    ((u8 *P32 *)PTR(f, 0x88))[i] = 0;
  }
  op_delete(PTR(f, 0x88));
  PTR(f, 0x88) = 0;
  u8 *t = PTR(f, 0xac);
  if (t) ((void(__thiscall *)(u8 *, u32))VT(t)[0])(t, 1);
  PTR(f, 0xac) = 0;
  return ORIG(0x00486f70, u32(__fastcall *)(u8 *))(f);
}
/* 00457810: the PolyAppr of one rock size, radius from OBJT/EXTE; the
   error message is printed with no argument for its %s, as the original */
u32 __thiscall AsteroidField_LoadAppearance(u8 *f, s32 idx, const char *name) {
  u8 iff[0xa4];
  char nm[12], path[0x50];
  IffFile_ctor(iff);
  strncpy_(nm, name, 8);
  nm[8] = 0;
  Name8_Normalize(nm);
  ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))(
      path, (const char *)0x004aa430, nm, (const char *)0x004a3020);
  ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))(iff, path, 1, 1, 0);
  const char *err = (const char *)0x004a2fac;
  if (FindForm(iff, 0x4c414552) && FindForm(iff, 0x52505041)) {
    if (FindForm(iff, 0x594c4f50)) {
      u8 *p = op_new(0xb0);
      if (p) {
        I32(p, 0) = 0x0049c680;
        I32(p, 4) = 0;
        I32(p, 0) = 0x0049c650;
        ORIG(0x00487b10, void(__fastcall *)(u8 *))(p);
        U16(p, 0x94) = 0; U16(p, 0x96) = 0; U16(p, 0x98) = 0;
        I32(p, 0x9c) = 0; I32(p, 0xa0) = 0;
        I32(p, 0) = 0x0049c660;
        I32(p, 0xa8) = 0; I32(p, 0xac) = 0;
        ORIG(0x004657b0, void(__thiscall *)(u8 *, u8 *, s32))(p, iff, 0);
      }
      ((u8 *P32 *)PTR(f, 0x88))[idx] = p;
      ExitForm(iff);
      ExitForm(iff);
      if (FindForm(iff, 0x544a424f) && FindChunk(iff, 0x45545845))
        I32(((u8 *P32 *)PTR(f, 0x88))[idx], 4) = ReadLong(iff);
      return File_Close(iff);
    }
    err = (const char *)0x004a2fd0;
  }
  sprintf_((char *)0x004aa2a8, err);
  Fatal((const void *)0x004aa2a8);
  return File_Close(iff);
}
/* 004579e0: the rocks' ObjectType (FORM REAL/OBJT/ORNT); +8 and +0xc are
   cleared even when the type was not made (null: faults, as the original) */
u32 __thiscall AsteroidField_LoadType(u8 *f, const char *name) {
  u8 iff[0xa4];
  char nm[12], path[0x50];
  IffFile_ctor(iff);
  strncpy_(nm, name, 8);
  nm[8] = 0;
  Name8_Normalize(nm);
  ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))(
      path, (const char *)0x004aa430, nm, (const char *)0x004a3020);
  ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))(iff, path, 1, 1, 0);
  if (FindForm(iff, 0x4c414552) && FindForm(iff, 0x544a424f) && FindForm(iff, 0x544e524f)) {
    u8 *t = op_new(0x38);
    if (t) {
      I32(t, 0x2d) = 0; I32(t, 0x31) = 0; U8(t, 0x35) = 0;
      I32(t, 0) = 0x0049d070;
      ORIG(0x0046c9c0, void(__fastcall *)(u8 *))(t);
      I32(t, 0) = 0x0049d0a0;
      AsteroidType_Load_(t, iff);
    }
    PTR(f, 0xac) = t;
    ExitForm(iff);
    ORIG(0x0046cbf0, void(__thiscall *)(u8 *, u8 *))(PTR(f, 0xac), iff);
    strncpy_((char *)PTR(f, 0xac) + 0x2d, name, 8);
    U8(PTR(f, 0xac), 0x35) = 0;
    Name8_Normalize((char *)PTR(f, 0xac) + 0x2d);
  }
  U8(PTR(f, 0xac), 0xc) = 0;
  I32(PTR(f, 0xac), 8) = 0;
  return File_Close(iff);
}
/* 00457b50: draws the bucket when near (otherwise eax is left as it came:
   the port returns 0) */
u32 __fastcall AsteroidField_Draw(u8 *f) {
  if (U8(f, 0x98)) return ORIG(0x00486c70, u32(__fastcall *)(u8 *))(PTR(f, 0xa8));
  return 0;
}
/* 00457b70: the asteroid already on record r, else a free one, else an
   unused one on a lower record */
s32 __thiscall AsteroidField_AcquireSlot(u8 *f, s32 r) {
  s32 n = I32(f, 0x24);
  u8 *base = PTR(f, 0x44), *a;
  s32 i;
  for (i = 0, a = base; i < n; i++, a += 0x94) if (I32(a, 0x88) == r) return i;
  for (i = 0, a = base; i < n; i++, a += 0x94) if (I32(a, 0x88) == -1) return i;
  for (i = 0, a = base; i < n; i++, a += 0x94) if (I32(a, 0x88) < r && I32(a, 0x8c) == 0) return i;
  return -1;
}
static s32 clamp32k(s32 v) { return v > 0x7d00 ? 0x7d00 : v < -0x7d00 ? -0x7d00 : v; }
/* 00457bf0: activate within the radius (distance >> 9), deactivate beyond
   a third of it (distance >> 8, times 3); when near, put an asteroid on
   each on-screen record (class quotas, at most the pool size); al = 1 */
u32 __fastcall AsteroidField_Update(u8 *f) {
  u32 len = ORIG(0x0046f320, u32(__cdecl *)(s32, s32, s32))(
      VIEW_POS[0] - I32(f, 0x34), VIEW_POS[1] - I32(f, 0x38), VIEW_POS[2] - I32(f, 0x3c));
  u32 eax;
  if (((s32)len >> 9) < I32(f, 0x7c)) {
    U8(f, 0x98) = 1;
    if (!U8(f, 0xb0)) { U8(f, 0xb0) = 1; Activate_(f); }
    eax = 0;
  } else {
    eax = (u32)((s32)len >> 8);
    if ((s32)eax * 3 > I32(f, 0x7c)) {
      U8(f, 0x98) = 0;
      if (U8(f, 0xb0)) { U8(f, 0xb0) = 0; eax = Deactivate_(f); }
    }
  }
  if (!U8(f, 0x98)) return (eax & ~0xffu) | 1;
  ORIG(0x00486bd0, u32(__fastcall *)(u8 *))(PTR(f, 0xa8));
  u8 *a = PTR(f, 0x44);
  for (s32 i = 0; i < I32(f, 0x24); i++, a += 0x94) I32(a, 0x8c) = 0;
  g_AstPlaced = 0;
  u8 *rec = PTR(f, 0x40), *pool = PTR(f, 0x44);
  I32(f, 0x9c) = 0; I32(f, 0xa0) = 0; I32(f, 0xa4) = 0;
  for (s32 i = 0; i < I32(f, 0x20) && g_AstPlaced < I32(f, 0x24); i++, rec += 0x14) {
    s32 v[3] = {I32(rec, 0) - VIEW_POS[0], I32(rec, 4) - VIEW_POS[1], I32(rec, 8) - VIEW_POS[2]};
    ORIG(0x0046f683, void(__cdecl *)(s32 *, s32 *))(v, VIEW_ORIENT);
    s32 cls = I32(rec, 0xc);
    int ok = (u32)cls < 3 && I32(f, 0x28 + cls * 4) > I32(f, 0x9c + cls * 4);
    if (U8(rec, 0x10)) ok = 0;
    if (!ok || !(VIEW_NEAR * 10 < v[1]) || !(I32(f, 0x80) << 8 > v[1])) continue;
    s32 sx = clamp32k((Int_MulDiv(v[0], VIEW_SX, v[1]) >> 8) + VIEW_CX);
    s32 sy = clamp32k(VIEW_CY - (Int_MulDiv(v[2], VIEW_SY, v[1]) >> 8));
    if (!(sx > 0 && sx < VIEW_W && sy > 0 && sy < VIEW_H)) continue;
    s32 k = AcquireSlot_(f, i);
    if (k >= 0) {
      u8 *s = pool + k * 0x94;
      I32(s, 0x80) = U8(rec, 0x11);
      I32(s, 0x7c) = U8(rec, 0x12);
      I32(s, 0x84) = U8(rec, 0x13);
      I32(s, 0x28) = I32(rec, 0); I32(s, 0x2c) = I32(rec, 4); I32(s, 0x30) = I32(rec, 8);
      I32(s, 0x88) = i;
      I32(s, 0x8c) = 1;
      ((void(__thiscall *)(u8 *))VT(s)[2])(s);
      ORIG(0x00486b30, void(__thiscall *)(u8 *, u8 *))(PTR(f, 0xa8), s);
      if ((u32)I32(rec, 0xc) < 3) I32(f, 0x9c + I32(rec, 0xc) * 4)++;
    }
    g_AstPlaced++;
  }
  a = PTR(f, 0x44);
  for (s32 i = 0; i < I32(f, 0x24); i++, a += 0x94) if (I32(a, 0x8c) == 0) I32(a, 0x88) = -1;
  return 1;
}
/* 00457f40: scatter the records in the cube of the radius around the
   centre (spins and size class random), give each pool asteroid its
   class velocity and an appearance instance; returns 0 */
u32 __fastcall AsteroidField_Generate(u8 *f) {
  u8 *r = PTR(f, 0x40);
  for (s32 n = I32(f, 0x20); n; n--, r += 0x14) {
    U8(r, 0x12) = (u8)Random_Int(I32(f, 0x8c));
    U8(r, 0x11) = (u8)Random_Int(I32(f, 0x90));
    U8(r, 0x13) = (u8)Random_Int(I32(f, 0x94));
    I32(r, 0) = Random_Signed(I32(f, 0x7c) >> 4) << 11;
    I32(r, 4) = Random_Signed(I32(f, 0x7c) >> 4) << 11;
    I32(r, 8) = Random_Signed(I32(f, 0x7c) >> 4) << 11;
    I32(r, 0) += I32(f, 0x34); I32(r, 4) += I32(f, 0x38); I32(r, 8) += I32(f, 0x3c);
    I32(r, 0xc) = I32(f, 0x30) ? Random_Int(3) : I32(f, 0x2c) ? Random_Int(2) : 0;
  }
  u8 *a = PTR(f, 0x44);
  for (int c = 0; c < 3; c++)
    for (s32 n = I32(f, 0x28 + c * 4); n; n--, a += 0x94) {
      for (int i = 0; i < 3; i++) I32(a, 0x58 + i * 4) = I32(f, 0x54 + c * 12 + i * 4);
      u8 *ap = ((u8 *P32 *)PTR(f, 0x88))[c];
      u8 *in = ((u8 *(__thiscall *)(u8 *, u8 *))VT(ap)[1])(ap, a);
      PTR(a, 0x20) = in;
      if (!in) Fatal((const void *)0x004a4b30);
    }
  return 0;
}

const Hook asteroid_hooks[] = {
  {0x00457020, (void *)AsteroidType_Load, "AsteroidType_Load"},
  {0x00457040, (void *)AsteroidType_ClassId, "AsteroidType_ClassId"},
  {0x00457050, (void *)AsteroidType_dtor, "AsteroidType_dtor"},
  {0x00457060, (void *)AsteroidType_DeletingDtor, "AsteroidType_DeletingDtor"},
  {0x00457080, (void *)AsteroidType_OnHit, "AsteroidType_OnHit"},
  {0x004571c0, (void *)Asteroid_Init, "Asteroid_Init"},
  {0x00457200, (void *)Asteroid_ImpactDamage, "Asteroid_ImpactDamage"},
  {0x00457210, (void *)Asteroid_Update, "Asteroid_Update"},
  {0x00457300, (void *)Asteroid_TargetClass, "Asteroid_TargetClass"},
  {0x00457310, (void *)Asteroid_dtor, "Asteroid_dtor"},
  {0x00457320, (void *)AsteroidField_Load, "AsteroidField_Load"},
  {0x004574d0, (void *)AsteroidField_DeletingDtor, "AsteroidField_DeletingDtor"},
  {0x004574f0, (void *)AsteroidField_Activate, "AsteroidField_Activate"},
  {0x00457650, (void *)AsteroidRecord_ctor, "AsteroidRecord_ctor"},
  {0x00457670, (void *)Asteroid_ctor, "Asteroid_ctor"},
  {0x004576c0, (void *)Asteroid_DeletingDtor, "Asteroid_DeletingDtor"},
  {0x00457730, (void *)AsteroidField_Deactivate, "AsteroidField_Deactivate"},
  {0x00457770, (void *)AsteroidField_dtor, "AsteroidField_dtor"},
  {0x00457810, (void *)AsteroidField_LoadAppearance, "AsteroidField_LoadAppearance"},
  {0x004579e0, (void *)AsteroidField_LoadType, "AsteroidField_LoadType"},
  {0x00457b50, (void *)AsteroidField_Draw, "AsteroidField_Draw"},
  {0x00457b70, (void *)AsteroidField_AcquireSlot, "AsteroidField_AcquireSlot"},
  {0x00457bf0, (void *)AsteroidField_Update, "AsteroidField_Update"},
  {0x00457f40, (void *)AsteroidField_Generate, "AsteroidField_Generate"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests ---- */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void bcopy_(void *d, const void *s, u32 n) { for (u32 i = 0; i < n; i++) ((u8 *)d)[i] = ((const u8 *)s)[i]; }
static int bdiff(const void *a, const void *b, u32 n) { for (u32 i = 0; i < n; i++) if (((const u8 *)a)[i] != ((const u8 *)b)[i]) return (int)i + 1; return 0; }
#define SEED GLOBAL(0x004a834c, u32)

/* call log shared by the recorders */
static u32 g_alog[2][1024], g_aln[2];
static int g_as;   /* side being run */
static void alog(u32 v) { if (g_aln[g_as] < 1024) g_alog[g_as][g_aln[g_as]] = v; g_aln[g_as]++; }
static int alog_diff(void) {
  if (g_aln[0] != g_aln[1]) return 1;
  for (u32 i = 0; i < g_aln[0] && i < 1024; i++) if (g_alog[0][i] != g_alog[1][i]) return 1;
  return 0;
}

#define NPOOL 48
#define NREC 96
typedef struct { u8 f[0xb4]; u8 rec[NREC * 0x14]; u8 pool[4 + NPOOL * 0x94]; u8 bucket[0x18]; u8 *P32 apprs[3]; } ASide;
static ASide g_a[2];
static u32 aoff(const void *p) {
  for (int s = 0; s < 2; s++) { u32 o = (u32)((const u8 *)p - (const u8 *)&g_a[s]); if (o < sizeof(ASide)) return 0x10000000u | o; }
  return (u32)p;
}
/* a fake appearance: vt[1] CreateInstance logs (appearance, owner) and
   returns a fake instance; vt[5] (instance animate) logs */
static u8 g_fappr[3][16];
static u8 g_finst[16];
static u8 *__thiscall fake_create(u8 *ap, u8 *owner) { alog(0x1000 + (u32)(ap - g_fappr[0])); alog(aoff(owner)); return g_finst; }
static void __thiscall fake_animate(u8 *in) { alog(0x2000 + (u32)(in - g_finst)); }
static void *g_fapvt[8] = {0, (void *)fake_create, 0, 0, 0, (void *)fake_animate, 0, 0};
/* a fake Asteroid vtable: vt[2] logs the asteroid, vt[8] get_velocity */
static s32 g_fvel[3];
static void __thiscall fake_slot2(u8 *a) { alog(0x3000); alog(aoff(a)); }
static s32 *__thiscall fake_getvel(u8 *a, s32 *buf) { alog(0x4000); alog(aoff(a)); (void)buf; return g_fvel; }
static void *g_fastvt[12] = {0, 0, (void *)fake_slot2, 0, 0, 0, 0, 0, (void *)fake_getvel, 0, 0, 0};

static void rand_field(ASide *a) {
  for (u32 i = 0; i < sizeof a->f; i++) a->f[i] = (u8)rng_next();
  for (u32 i = 0; i < sizeof a->rec; i++) a->rec[i] = (u8)rng_next();
  for (u32 i = 0; i < sizeof a->pool; i++) a->pool[i] = (u8)rng_next();
  for (u32 i = 0; i < sizeof a->bucket; i++) a->bucket[i] = 0;
  s32 c[3] = {fr(0, 16), fr(0, 3) ? 0 : fr(0, 16), fr(0, 3) ? 0 : fr(0, 16)};
  while (c[0] + c[1] + c[2] > NPOOL) c[fr(0, 2)] /= 2;
  for (int i = 0; i < 3; i++) I32(a->f, 0x28 + i * 4) = c[i];
  I32(a->f, 0x24) = fr(0, 7) ? c[0] + c[1] + c[2] : fr(0, NPOOL);
  I32(a->f, 0x20) = fr(0, NREC);
  PTR(a->f, 0x40) = a->rec;
  PTR(a->f, 0x44) = a->pool + 4;
  PTR(a->f, 0xa8) = a->bucket;
  for (int i = 0; i < 3; i++) { a->apprs[i] = g_fappr[i]; *(void *P32 *P32 *)g_fappr[i] = g_fapvt; }
  PTR(a->f, 0x88) = (u8 *)a->apprs;
  for (s32 i = 0; i < NPOOL; i++) { u8 *s = a->pool + 4 + i * 0x94; *(void *P32 *P32 *)s = g_fastvt; I32(s, 0x88) = fr(-1, NREC); I32(s, 0x8c) = fr(0, 1); }
  I32(a->f, 0x7c) = fr(0, 3) ? fr(0, 0x40000) : (s32)rng_next();
  for (int i = 0; i < 3; i++) I32(a->f, 0x8c + i * 4) = fr(0, 3) ? fr(0, 300) : 0;
}
/* the same side contents with the pointers moved to side d */
static void side_copy(int d, int s) {
  bcopy_(&g_a[d], &g_a[s], sizeof(ASide));
  ASide *a = &g_a[d];
  PTR(a->f, 0x40) = a->rec; PTR(a->f, 0x44) = a->pool + 4; PTR(a->f, 0xa8) = a->bucket; PTR(a->f, 0x88) = (u8 *)a->apprs;
}
/* compare the sides, pointers into a side as offsets */
static int side_diff(void) {
  const u8 *x = (const u8 *)&g_a[0], *y = (const u8 *)&g_a[1];
  for (u32 i = 0; i + 4 <= sizeof(ASide); i += 4) {
    u32 a = *(const u32 *)(x + i), b = *(const u32 *)(y + i);
    if (a != b && aoff((void *)a) != aoff((void *)b)) return (int)i + 1;
  }
  return 0;
}

static int t_asmall(void) {
  int bad = 0;
  static u8 m[2][0x100];
  for (int it = 0; it < 5000; it++) {
    for (int i = 0; i < 0x100; i++) m[0][i] = m[1][i] = (u8)rng_next();
    u32 r0 = (u32)AsteroidRecord_ctor(m[0]) - (u32)m[0], r1 = (u32)ORIG(0x00457650, u8 *(__fastcall *)(u8 *))(m[1]) - (u32)m[1];
    bad += r0 != r1 || bdiff(m[0], m[1], 0x100);
    r0 = Asteroid_Init(m[0]); r1 = ORIG(0x004571c0, u32(__fastcall *)(u8 *))(m[1]);
    bad += r0 != r1 || bdiff(m[0], m[1], 0x100);
  }
  bad += AsteroidType_ClassId(0) != ORIG(0x00457040, u32(__fastcall *)(void *))(0);
  bad += Asteroid_TargetClass(0) != ORIG(0x00457300, u32(__fastcall *)(void *))(0);
  bad += Asteroid_ImpactDamage(0, 7) != ORIG(0x00457200, u32(__thiscall *)(void *, u32))(0, 7);
  int hits[4] = {0};
  for (int it = 0; it < 20000; it++) {
    rand_field(&g_a[0]);
    for (s32 i = 0; i < NPOOL; i++) { u8 *s = g_a[0].pool + 4 + i * 0x94; I32(s, 0x88) = fr(0, 4) ? fr(-1, 40) : (s32)rng_next(); }
    s32 r = fr(-2, 40);
    s32 a = AsteroidField_AcquireSlot(g_a[0].f, r), b = ORIG(0x00457b70, s32(__thiscall *)(u8 *, s32))(g_a[0].f, r);
    bad += a != b;
    hits[a < 0 ? 0 : I32(g_a[0].pool + 4 + a * 0x94, 0x88) == r ? 1 : I32(g_a[0].pool + 4 + a * 0x94, 0x88) == -1 ? 2 : 3]++;
  }
  log_fmt("  slots: none %d, same %d, free %d, older %d\n", hits[0], hits[1], hits[2], hits[3]);
  return bad;
}

static int t_agen(void) {
  int bad = 0;
  u32 sv = SEED;
  for (int it = 0; it < 3000; it++) {
    rand_field(&g_a[0]);
    I32(g_a[0].f, 0x24) = I32(g_a[0].f, 0x28) + I32(g_a[0].f, 0x2c) + I32(g_a[0].f, 0x30);
    side_copy(1, 0);
    u32 seed = rng_next(), r[2];
    g_aln[0] = g_aln[1] = 0;
    for (int s = 0; s < 2; s++) {
      g_as = s; SEED = seed;
      r[s] = s ? AsteroidField_Generate(g_a[1].f) : ORIG(0x00457f40, u32(__fastcall *)(u8 *))(g_a[0].f);
    }
    int d = side_diff();
    if ((r[0] != r[1] || d || alog_diff()) && bad < 4) log_fmt("  generate %d: ret %x/%x, byte %d, log %u/%u\n", it, r[0], r[1], d, g_aln[0], g_aln[1]);
    bad += r[0] != r[1] || d || alog_diff();
  }
  SEED = sv;
  return bad;
}

/* the view globals 0x4b3548..0x4b3594 */
static s32 g_svv[19];
static void view_save(void) { for (int i = 0; i < 19; i++) g_svv[i] = (&GLOBAL(0x004b3548, s32))[i]; }
static void view_restore(void) { for (int i = 0; i < 19; i++) (&GLOBAL(0x004b3548, s32))[i] = g_svv[i]; }
static u32 __fastcall rec_activate(u8 *f) { alog(0x5000); alog(aoff(f)); return rng_next(); }
static u32 g_deact_ret;
static u32 __fastcall rec_deactivate(u8 *f) { alog(0x6000); alog(aoff(f)); return g_deact_ret; }
static int t_aupdate(void) {
  int bad = 0, placed = 0, near = 0, deact = 0;
  view_save();
  u8 sv[2][5];
  port_redirect(0x004574f0, (void *)rec_activate, sv[0]);
  port_redirect(0x00457730, (void *)rec_deactivate, sv[1]);
  u32 svp = g_AstPlaced;
  for (int it = 0; it < 4000; it++) {
    rand_field(&g_a[0]);
    ASide *a = &g_a[0];
    /* view: identity or a scaled permutation-free random matrix */
    s32 *M = VIEW_ORIENT;
    for (int i = 0; i < 9; i++) M[i] = (i % 4 == 0) ? 0x100 : 0;
    if (fr(0, 1)) for (int i = 0; i < 9; i++) M[i] = fr(-0x100, 0x100);
    VIEW_W = (s16)fr(64, 640); VIEW_H = (s16)fr(48, 480);
    VIEW_CX = (s16)(VIEW_W / 2 + fr(-4, 4)); VIEW_CY = (s16)(VIEW_H / 2 + fr(-4, 4));
    VIEW_SX = fr(0x4000, 0x20000); VIEW_SY = fr(0x4000, 0x20000);
    VIEW_NEAR = fr(0, 0x100);
    for (int i = 0; i < 3; i++) VIEW_POS[i] = fr(-0x1000000, 0x1000000);
    for (int i = 0; i < 3; i++) I32(a->f, 0x34 + i * 4) = VIEW_POS[i] + (fr(0, 2) ? fr(-0x80000, 0x80000) : fr(-0x2000000, 0x2000000));
    I32(a->f, 0x7c) = fr(0, 0x10000);
    I32(a->f, 0x80) = fr(0, 0x10000);
    U8(a->f, 0x98) = (u8)fr(0, 1); U8(a->f, 0xb0) = (u8)fr(0, 1);
    for (s32 i = 0; i < NREC; i++) {
      u8 *r = a->rec + i * 0x14;
      s32 y = fr(-0x10000, 0x1000000);
      I32(r, 0) = VIEW_POS[0] + fr(-y, y); I32(r, 4) = VIEW_POS[1] + y; I32(r, 8) = VIEW_POS[2] + fr(-y, y);
      I32(r, 0xc) = fr(0, 7) ? fr(0, 2) : fr(-2, 5);
      U8(r, 0x10) = fr(0, 5) ? 0 : (u8)rng_next();
    }
    g_deact_ret = rng_next();
    side_copy(1, 0);
    g_aln[0] = g_aln[1] = 0;
    u32 r[2], pl[2];
    for (int s = 0; s < 2; s++) {
      g_as = s; g_AstPlaced = 0x55;
      r[s] = s ? AsteroidField_Update(g_a[1].f) : ORIG(0x00457bf0, u32(__fastcall *)(u8 *))(g_a[0].f);
      pl[s] = g_AstPlaced;
    }
    int d = side_diff();
    if ((r[0] != r[1] || d || pl[0] != pl[1] || alog_diff()) && bad < 4)
      log_fmt("  update %d: ret %x/%x, byte %d, placed %u/%u, log %u/%u\n", it, r[0], r[1], d, pl[0], pl[1], g_aln[0], g_aln[1]);
    bad += r[0] != r[1] || d || pl[0] != pl[1] || alog_diff();
    if (U8(g_a[1].f, 0x98)) near++;
    if (r[1] != 1 && (r[1] & 0xff) == 1) deact++;
    placed += pl[1] != 0x55 ? (s32)pl[1] : 0;
  }
  port_redirect(0x004574f0, 0, sv[0]);
  port_redirect(0x00457730, 0, sv[1]);
  g_AstPlaced = svp;
  view_restore();
  log_fmt("  update: near %d, placed %d, far returns %d\n", near, placed, deact);
  return bad;
}

static int t_aspin(void) {
  int bad = 0;
  s32 svdt = g_FrameDt;
  static u8 m[2][0x94];
  for (int it = 0; it < 20000; it++) {
    for (int i = 0; i < 0x94; i++) m[0][i] = (u8)rng_next();
    for (int i = 0; i < 9; i++) I32(m[0], 0x34 + i * 4) = fr(0, 1) ? ((i % 4 == 0) ? 0x100 : 0) : fr(-0x100, 0x100);
    for (int i = 0; i < 3; i++) I32(m[0], 0x7c + i * 4) = fr(0, 255);
    for (int i = 0; i < 3; i++) I32(m[0], 0x58 + i * 4) = fr(-0x100000, 0x100000);
    PTR(m[0], 0x20) = fr(0, 3) ? g_finst : 0;
    *(void *P32 *P32 *)g_finst = g_fapvt;
    bcopy_(m[1], m[0], 0x94);
    g_FrameDt = fr(0, 0x200);
    g_aln[0] = g_aln[1] = 0;
    u32 r[2];
    g_as = 0; r[0] = ORIG(0x00457210, u32(__fastcall *)(u8 *))(m[0]);
    g_as = 1; r[1] = Asteroid_Update(m[1]);
    int d = bdiff(m[0], m[1], 0x94);
    r[0] &= 0xff; r[1] &= 0xff;   /* upper bytes: Matrix3_RotatePRY's leftover eax (a stack address) */
    if ((r[0] != r[1] || d || alog_diff()) && bad < 4) log_fmt("  spin %d: ret %x/%x byte %d\n", it, r[0], r[1], d);
    bad += r[0] != r[1] || d || alog_diff();
  }
  g_FrameDt = svdt;
  return bad;
}

/* OnHit with every callee a recorder */
static s32 g_largest;
static u8 g_spawn[0x100];
static int g_spawn_ok;
static u32 g_play_ret;
static s32 __cdecl rec_largest(void) { alog(0x7000); return g_largest; }
static u8 *__cdecl rec_spawn(const char *n) { alog(0x7100); alog((u32)n); return g_spawn_ok ? g_spawn : 0; }
static void __thiscall rec_objref(u8 *r, u8 *o) { alog(0x7200); alog((u32)(r - g_spawn)); alog(aoff(o)); }
static void __thiscall rec_listadd(u8 *l, u8 *o) { alog(0x7300); alog((u32)l); alog((u32)(o - g_spawn)); }
static void __thiscall rec_debris(u8 *t, u8 *o, s32 n, s32 k) { alog(0x7400); alog(aoff(t)); alog(aoff(o)); alog((u32)n); alog((u32)k); }
static u32 __thiscall rec_play(u8 *b, u32 id, s32 x, s32 y, s32 z) { alog(0x7500); alog((u32)b); alog(id); alog((u32)x); alog((u32)y); alog((u32)z); return g_play_ret; }
static void __thiscall rec_bremove(u8 *b, u8 *o) { alog(0x7600); alog(aoff(b)); alog(aoff(o)); }
static void *__fastcall spawn_vt2(u8 *o) { alog(0x7700); alog((u32)(o - g_spawn)); return 0; }
static void *g_spawnvt[4] = {0, 0, (void *)spawn_vt2, 0};
static int t_ahit(void) {
  int bad = 0, kinds[3] = {0};
  static const u32 at[7] = {0x480d7e, 0x434ec0, 0x48cb40, 0x4867b0, 0x46ccf0, 0x438d20, 0x486c40};
  static void *const fn[7] = {(void *)rec_largest, (void *)rec_spawn, (void *)rec_objref, (void *)rec_listadd, (void *)rec_debris, (void *)rec_play, (void *)rec_bremove};
  u8 sv[7][5];
  for (int i = 0; i < 7; i++) port_redirect(at[i], fn[i], sv[i]);
  u8 svf = GLOBAL(0x004a57fc, u8);
  static u8 spawn0[0x100];
  for (int it = 0; it < 4000; it++) {
    rand_field(&g_a[0]);
    s32 k = fr(0, NPOOL - 1);
    u8 *ast = g_a[0].pool + 4 + k * 0x94;
    I32(ast, 0x88) = fr(0, 4) ? fr(0, NREC - 1) : -1;
    PTR(ast, 0x90) = g_a[0].f;
    for (int i = 0; i < 9; i++) I32(ast, 0x34 + i * 4) = (s32)rng_next();
    for (int i = 0; i < 3; i++) g_fvel[i] = (s32)rng_next();
    g_largest = fr(0, 1) ? fr(149990, 150010) : fr(0, 1000000);
    g_spawn_ok = fr(0, 3) != 0;
    g_play_ret = rng_next();
    for (int i = 0; i < 0x100; i++) spawn0[i] = (u8)rng_next();
    *(void *P32 *P32 *)spawn0 = g_spawnvt;
    side_copy(1, 0);
    PTR(g_a[1].pool + 4 + k * 0x94, 0x90) = g_a[1].f;
    u8 spawn_after[0x100];
    g_aln[0] = g_aln[1] = 0;
    u32 r[2];
    for (int s = 0; s < 2; s++) {
      g_as = s;
      bcopy_(g_spawn, spawn0, 0x100);
      u8 *a = g_a[s].pool + 4 + k * 0x94;
      r[s] = s ? AsteroidType_OnHit(g_a[s].f, a, 1, 2)
               : ORIG(0x00457080, u32(__thiscall *)(u8 *, u8 *, u32, u32))(g_a[s].f, a, 1, 2);
      if (!s) bcopy_(spawn_after, g_spawn, 0x100);
    }
    int d = side_diff(), e = bdiff(spawn_after, g_spawn, 0x100);
    if ((r[0] != r[1] || d || e || alog_diff()) && bad < 4) log_fmt("  hit %d: ret %x/%x byte %d spawn %d log %u/%u\n", it, r[0], r[1], d, e, g_aln[0], g_aln[1]);
    bad += r[0] != r[1] || d || e || alog_diff();
    kinds[I32(ast, 0x88) == -1 && r[1] == 0xffffff00u ? 0 : g_largest > 150000 ? 2 : 1]++;
  }
  for (int i = 0; i < 7; i++) port_redirect(at[i], 0, sv[i]);
  GLOBAL(0x004a57fc, u8) = svf;
  log_fmt("  hits: no record %d, low memory %d, explosion %d\n", kinds[0], kinds[1], kinds[2]);
  return bad;
}

const Test asteroid_tests[] = {{"asteroid small", t_asmall}, {"asteroid generate", t_agen}, {"asteroid update", t_aupdate},
                               {"asteroid spin", t_aspin}, {"asteroid hit", t_ahit}, {0}};

/* ---- late test: the fields of real world files, loaded, activated,
   placed and spun, deactivated and destroyed by the original (hooks
   swapped out) and by the port, each in its own arena region ---- */
u8 *port_arena_begin(void);
u32 port_arena_end(u32 *nalloc, u32 *nfree, const u32 **alog);
int port_tre_has(const char *name);
static u32 g_lr[2][512], g_lrn[2];
static void lr(int s, u32 v) { if (g_lrn[s] < 512) g_lr[s][g_lrn[s]] = v; g_lrn[s]++; }
static void place_view(const s32 *c, s32 dx) {
  s32 *M = VIEW_ORIENT;
  for (int i = 0; i < 9; i++) M[i] = (i % 4 == 0) ? 0x100 : 0;
  VIEW_W = 640; VIEW_H = 480; VIEW_CX = 320; VIEW_CY = 240;
  VIEW_SX = 0x14000; VIEW_SY = 0x14000; VIEW_NEAR = 0x100;
  VIEW_POS[0] = c[0] + dx; VIEW_POS[1] = c[1]; VIEW_POS[2] = c[2];
}
static int t_aload(void) {
  static const char *const worlds[] = {"..\\..\\DATA\\MISSIONS\\WRLDD1.IFF", "..\\..\\DATA\\MISSIONS\\WRLDI1.IFF",
                                       "..\\..\\DATA\\MISSIONS\\WRLDL2.IFF", 0};
  static u8 iff[2][0x200];
  static u32 alog0[4096];
  int bad = 0;
  view_save();
  u32 seed0 = SEED;
  s32 serial = g_BucketSerial, placed = g_AstPlaced;
  u8 *list = g_ObjectList;
  u32 lhead = I32(list, 0), ltail = I32(list, 4), ltnext = ltail ? I32(ltail, 0xc) : 0;
  for (int w = 0; worlds[w]; w++) {
    if (!port_tre_has(worlds[w])) { log_fmt("  %s: not in an open tree, skipped\n", worlds[w]); continue; }
    u8 *base[2];
    u32 used[2], na[2], nf[2];
    u32 seed = rng_next();
    for (int pass = 0; pass < 3; pass++) {   /* pass 0 warms the file caches (port side, not compared) */
      int s = pass ? pass - 1 : 1;
      g_lrn[s] = 0;
      SEED = seed; g_BucketSerial = serial;
      if (!s) port_hooks_swap();   /* before the arena's redirects: the swap takes in the heap's hooks */
      base[s] = port_arena_begin();
      if (!base[s]) { if (!s) port_hooks_swap(); log_fmt("  arena: VirtualAlloc failed\n"); return 1; }
      for (int k = 0; k < 0x200; k++) iff[s][k] = 0;
      u8 *fl[8];
      s32 n = 0;
      ORIG(0x004834e0, void(__fastcall *)(u8 *))(iff[s]);
      ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))(iff[s], worlds[w], 1, 1, 0);
      if (FindForm(iff[s], 0x444c5257) && FindChunk(iff[s], 0x52545341)) {
        n = ReadLong(iff[s]);
        for (s32 i = 0; i < n && i < 8; i++) {
          u8 *f = op_new(0xb4);
          fl[i] = ORIG(0x00457320, u8 *(__thiscall *)(u8 *, u8 *))(f, iff[s]);
          lr(s, (u32)(fl[i] - base[s]));
        }
      }
      File_Close(iff[s]);
      for (s32 i = 0; i < n && i < 8; i++) {
        u8 *f = fl[i];
        s32 c[3] = {I32(f, 0x34), I32(f, 0x38), I32(f, 0x3c)};
        place_view(c, 0);
        lr(s, ORIG(0x00457bf0, u32(__fastcall *)(u8 *))(f));
        lr(s, (u32)I32(f, 0x9c));
        u8 *a = PTR(f, 0x44);
        for (s32 j = 0; j < I32(f, 0x24); j++, a += 0x94)
          if (I32(a, 0x8c)) lr(s, ORIG(0x00457210, u32(__fastcall *)(u8 *))(a) & 0xff);
        place_view(c, 0x40000);
        lr(s, ORIG(0x00457bf0, u32(__fastcall *)(u8 *))(f));
        lr(s, (u32)I32(f, 0x9c));
        lr(s, (u32)g_AstPlaced);
        place_view(c, 0x10000000);
        lr(s, ORIG(0x00457bf0, u32(__fastcall *)(u8 *))(f) & 0xff);
        lr(s, U8(f, 0xb0));
        ((void(__thiscall *)(u8 *, u32))VT(f)[0])(f, 1);
      }
      const u32 *al;
      used[s] = port_arena_end(&na[s], &nf[s], &al);
      if (!s) port_hooks_swap();
      if (pass == 1) for (u32 i = 0; i < 4096; i++) alog0[i] = al[i];
      else if (pass == 2) for (u32 i = 0; i < na[0] && i < 4096; i++) if (alog0[i] != al[i]) { bad++; log_fmt("  alloc %u: %x/%x\n", i, alog0[i], al[i]); break; }
      I32(list, 0) = lhead; I32(list, 4) = ltail; if (ltail) I32(ltail, 0xc) = ltnext;
    }
    u32 ndiff = 0, first = 0xffffffff, n = used[0] < used[1] ? used[0] : used[1];
    for (u32 i = 0; i + 4 <= n; i += 4) {
      u32 a = *(u32 *)(base[0] + i), b = *(u32 *)(base[1] + i);
      if (a != b && !(a - (u32)base[0] < n && a - (u32)base[0] == b - (u32)base[1])) { if (first == 0xffffffff) first = i; ndiff++; }
    }
    int ld = g_lrn[0] != g_lrn[1];
    for (u32 i = 0; i < g_lrn[0] && i < 512; i++) if (g_lr[0][i] != g_lr[1][i]) { if (!ld) log_fmt("  result %u: %x/%x\n", i, g_lr[0][i], g_lr[1][i]); ld = 1; }
    int d = ld || ndiff || used[0] != used[1] || na[0] != na[1] || nf[0] != nf[1];
    log_fmt("  %s: %u results, %u bytes in %u allocs (%u frees)", worlds[w] + 20, g_lrn[1], used[1], na[1], nf[1]);
    if (d) log_fmt(" DIFF: used %u, allocs %u, frees %u, %u words from +%x\n", used[0], na[0], nf[0], ndiff, first);
    else log_fmt(" same\n");
    bad += d;
  }
  SEED = seed0; g_BucketSerial = serial; g_AstPlaced = placed;
  view_restore();
  return bad;
}
const Test asteroid_late_tests[] = {{"asteroid load", t_aload}, {0}};
#else
const Test asteroid_tests[] = {{0}};
const Test asteroid_late_tests[] = {{0}};
#endif
