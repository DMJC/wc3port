/* The type registry (0x4ab360), its preload cache, the ObjectType base and
   the type factory (ObjectType_Load). Ported from the assembly.

   TypeRegistry (vtable 0x49bea0): an SList (+4 first node; node 0x10:
   vtable 0x49d9dc, +4 next, +8 type, +0xc owned (word), +0xe references)
   and at +0xc the preload cache (vtable 0x49bec4, an SList of 0x18-byte
   entries: +8 MemBlock *, +0xc name[8] + NUL). Vtable: 0 deleting dtor,
   1 ReleaseEntry, 2 Release(type), 3 ReleaseAt(index), 4 Find(name),
   5 Load(name, owned) = ObjectType_Load, 6 Spawn, 7 Clear, 8 Destroy.

   ObjectType (0x38; vtable 0x49d070: 0 deleting dtor, 1 Create, 2 ClassId,
   3 Destroy, 4 OnHit): +4 flags (bit 0: indestructible), +8 appearance,
   +0xc owns it, +0x10 explosion type name (0x11 bytes), +0x14 debris
   throw count, +0x18 debris records, +0x1c the records (0x22 each: name,
   +9 anchored, +0xa pos spread, +0x10 velocity, +0x16 spread, +0x1c spin
   spread), +0x20 / +0x24 DEST records (0x1b each: name, +0xf velocity
   spread, +0x15 spin spread), +0x28 extent box (0x1c), +0x2c, +0x2d name.
   Type files (.iff in the directory at 0x4aa430, or the current one):
   FORM REAL > FORM OBJT > BOBJ / GRND / ORNT (plain) or one of 18 class
   forms, then EXTE and the appearance. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define crt_toupper ORIG(0x00490cc0, s32(__cdecl *)(s32))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define Mem_Largest ORIG(0x00480d7e, s32(__cdecl *)(void))
#define Name8_Normalize ORIG(0x00489930, void(__fastcall *)(char *))
#define Path_Build ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))
#define SList_Append ORIG(0x004704a0, u32(__thiscall *)(u8 *, u8 *))
#define SList_RemoveAndDelete ORIG(0x004704d0, void(__thiscall *)(u8 *, u8 *, u32))
#define SList_DeleteAll ORIG(0x00470570, void(__fastcall *)(u8 *))
#define IffFile_ctor ORIG(0x004834e0, void(__fastcall *)(u8 *))
#define File_Open ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, u32))
#define File_OpenMemBlock ORIG(0x00486020, s32(__thiscall *)(u8 *, const char *, u8 *))
#define File_Close ORIG(0x00484090, void(__fastcall *)(u8 *))
#define IffFile_FindForm ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, s32))
#define IffFile_ExitForm ORIG(0x00483950, void(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(u8 *, void *, u32))
#define File_ReadByte ORIG(0x00483e30, u32(__fastcall *)(u8 *))
#define File_ReadShort ORIG(0x00483e50, u32(__fastcall *)(u8 *))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define MemBlock_ctor ORIG(0x00484760, u8 *(__fastcall *)(u8 *))
#define MemBlock_dtor ORIG(0x00484780, void(__fastcall *)(u8 *))
#define MemBlock_Alloc ORIG(0x004847c0, s32(__thiscall *)(u8 *, u32))
#define MemBlock_Seal ORIG(0x00484830, void(__thiscall *)(u8 *, u32))
#define File_ReadMemBlock ORIG(0x004860a0, void(__thiscall *)(u8 *, u8 *, u32))
#define Appearance_Load ORIG(0x00463ba0, u8 *(__cdecl *)(u8 *))
#define Extent_Read ORIG(0x0040d2e0, u8 *(__cdecl *)(u8 *))
#define ExtentList_DeleteAll ORIG(0x0040d990, void(__fastcall *)(u8 *))
#define Resource_ctor ORIG(0x00486f10, u8 *(__fastcall *)(u8 *))
#define Matrix3_ctor ORIG(0x0046e0c0, s32 *(__fastcall *)(s32 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, u8 *))
#define Object_ctor ORIG(0x0048c880, u32(__fastcall *)(u8 *))
#define Mobile_InitType ORIG(0x0045dd40, void(__thiscall *)(u8 *, u8 *))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define ObjectList_Add ORIG(0x004867b0, u32(__thiscall *)(u8 *, u8 *))
#define ObjRef_Set ORIG(0x0048cb40, u8 *(__thiscall *)(u8 *, u8 *))
#define Vec3_ScaleInPlace ORIG(0x0046dd00, void(__thiscall *)(s32 *, s32))
#define Random_Int ORIG(0x0046fc30, s32(__cdecl *)(s32))
#define Random_Signed ORIG(0x0046fc50, s32(__cdecl *)(s32))
#define SoundBank_Play3D ORIG(0x00438d20, u32(__thiscall *)(void *, u32, s32, s32, s32))
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_Registry ((u8 *)0x004ab360)
#define g_ObjectList ((u8 *)0x004b2540)
#define g_DebrisFlag GLOBAL(0x004a2c90, u8)
#define g_TypeDirOn GLOBAL(0x0049f708, u8)
#define g_NoDestSpin GLOBAL(0x004a2708, s32)

#define R_ReleaseEntry(r, e) ((void(__thiscall *)(u8 *, u8 *))VT(r)[1])(r, e)
#define T_ReadExtents ORIG(0x0046cbf0, void(__thiscall *)(u8 *, u8 *))
#define T_InitFields ORIG(0x0046c9c0, u32(__fastcall *)(u8 *))
#define T_InitInstance ORIG(0x0046c970, void(__thiscall *)(u8 *, u8 *))
#define T_LoadBase ORIG(0x0046c9e0, void(__thiscall *)(u8 *, u8 *))
#define T_dtor ORIG(0x0046c910, void(__fastcall *)(u8 *))
#define T_ThrowDebris ORIG(0x0046ccf0, void(__thiscall *)(u8 *, u8 *, s32, u32))
#define R_Add ORIG(0x0048ceb0, u32(__thiscall *)(u8 *, u8 *, u32))
#define R_AddRef ORIG(0x0048cf40, void(__thiscall *)(u8 *, u8 *))
#define R_FindByName ORIG(0x004554e0, u8 *(__thiscall *)(u8 *, const char *))
#define C_Find ORIG(0x00456360, u8 *(__thiscall *)(u8 *, const char *))
#define C_Add ORIG(0x004562d0, u32(__thiscall *)(u8 *, u8 *, const char *))
#define C_Clear ORIG(0x00456290, void(__fastcall *)(u8 *))
#define R_Clear ORIG(0x004560c0, void(__fastcall *)(u8 *))

static void name8(char *key, const char *name) { crt_strncpy(key, name, 8); key[8] = 0; }

/* ---- registry */
/* 004553d0: an instance of the named type (loaded on demand); the
   appearance instance goes in +0x20 */
u8 *__thiscall TypeRegistry_Spawn(u8 *r, const char *name, u32 owned) {
  char key[12];
  name8(key, name);
  Name8_Normalize(key);
  void *P32 *vt = VT(r);
  u8 *t = ((u8 *(__thiscall *)(u8 *, const char *))vt[4])(r, key);
  if (!t && !(t = ((u8 *(__thiscall *)(u8 *, const char *, u32))vt[5])(r, key, owned))) return 0;
  u8 *o = ((u8 *(__fastcall *)(u8 *))VT(t)[1])(t);
  if (!o) return 0;
  u8 *a = PTR(t, 8), *ai = 0;
  if (a) ai = ((u8 *(__thiscall *)(u8 *, u8 *))VT(a)[1])(a, o);
  PTR(o, 0x20) = ai;
  a = PTR(t, 8);
  if (((s32(__fastcall *)(u8 *))VT(a)[2])(a) == 1) I32(PTR(t, 8), 4) = I32(PTR(t, 0x28), 0x10);
  R_AddRef(r, t);
  return o;
}
/* 00455480 (vt 4; port name): by the 8-byte name at type +0x2d */
u8 *__thiscall TypeRegistry_Find(u8 *r, const char *name) {
  char key[12];
  name8(key, name);
  for (u8 *n = PTR(r, 4); n; n = PTR(n, 4)) {
    u8 *t = PTR(n, 8);
    if (I32(t, 0x2d) == I32(key, 0) && I32(t, 0x31) == I32(key, 4)) return t;
  }
  return 0;
}
/* 004554e0: a ship's appearance donor: names compared with a trailing 'P'
   (either case) dropped from both; returns its appearance */
u8 *__thiscall TypeRegistry_FindByName(u8 *r, const char *name) {
  char key[12], tmp[12];
  name8(key, name);
  u32 len = 0; while (name[len]) len++;
  if (len && crt_toupper((s8)key[len - 1]) == 'P') key[len - 1] = 0;
  for (u8 *n = PTR(r, 4); n; n = PTR(n, 4)) {
    name8(tmp, (const char *)PTR(n, 8) + 0x2d);
    u32 l2 = 0; while (tmp[l2]) l2++;
    if (l2 && crt_toupper((s8)tmp[l2 - 1]) == 'P') tmp[l2 - 1] = 0;
    if (I32(tmp, 0) == I32(key, 0) && I32(tmp, 4) == I32(key, 4)) return PTR(PTR(n, 8), 8);
  }
  return 0;
}
void __fastcall TypeRegistry_Clear(u8 *r) {   /* 004560c0 */
  for (u8 *n; (n = PTR(r, 4)) != 0;) {
    u8 *t = PTR(n, 8);
    if (t) ((void(__thiscall *)(u8 *, u32))VT(t)[0])(t, 1);
    SList_RemoveAndDelete(r, n, 0);
  }
  C_Clear(r + 0xc);
}
void __thiscall TypeRegistry_ReleaseAt(u8 *r, s32 idx) {   /* 004561f0 (vt 3; port name) */
  u8 *n = 0; s32 i = 0;
  for (;;) {
    n = n ? PTR(n, 4) : PTR(r, 4);
    if (!n) return;
    if (idx > i++) continue;
    R_ReleaseEntry(r, n);
    return;
  }
}
void __thiscall TypeRegistry_Release(u8 *r, u8 *t) {   /* 00456220 */
  for (u8 *n = PTR(r, 4); n; n = PTR(n, 4))
    if (PTR(n, 8) == t) { R_ReleaseEntry(r, n); return; }
}
void __thiscall TypeRegistry_ReleaseEntry(u8 *r, u8 *e) {   /* 00456250: last reference to an owned type deletes it */
  if (!e) return;
  u8 *t = PTR(e, 8);
  if (--I16(e, 0xe) != 0 || !U16(e, 0xc)) return;
  if (t) ((void(__thiscall *)(u8 *, u32))VT(t)[0])(t, 1);
  SList_RemoveAndDelete(r, e, 0);
}
void __thiscall TypeRegistry_AddRef(u8 *r, u8 *t) {   /* 0048cf40 (port name) */
  for (u8 *n = PTR(r, 4); n; n = PTR(n, 4)) if (PTR(n, 8) == t) { I16(n, 0xe)++; return; }
}
u8 __thiscall TypeRegistry_Destroy(u8 *r, u8 *o, u32 x) {   /* 004560a0 (vt 8): the object's type destroys it */
  (void)r;
  u8 *t = PTR(o, 0x24);
  ((void(__thiscall *)(u8 *, u8 *, u32))VT(t)[3])(t, o, x);
  return 1;
}
u8 *__thiscall TypeRegistry_DeletingDtor(u8 *r, u32 flags) {   /* 00424ae0 */
  I32(r, 0) = 0x0049bea0;
  R_Clear(r);
  I32(r, 0xc) = 0x0049bec4;
  C_Clear(r + 0xc);
  I32(r, 0xc) = 0x0049bd24;
  SList_DeleteAll(r + 0xc);
  ORIG(0x0048cf30, void(__fastcall *)(u8 *))(r);
  if (flags & 1) op_delete(r);
  return r;
}
void __fastcall SList_dtor(u8 *l) { I32(l, 0) = 0x0049bd24; SList_DeleteAll(l); }   /* 0048cf30 (port name) */
u8 *__thiscall RegistryEntry_DeletingDtor(u8 *e, u32 flags) {   /* 0048cf10 (port name) */
  I32(e, 0) = 0x0049bd2c;
  if (flags & 1) op_delete(e);
  return e;
}

/* ---- preload cache */
u8 *__thiscall PreloadCache_Find(u8 *c, const char *name) {   /* 00456360 */
  char key[12];
  name8(key, name);
  Name8_Normalize(key);
  for (u8 *n = PTR(c, 4); n; n = PTR(n, 4))
    if (I32(n, 0xc) == I32(key, 0) && I32(n, 0x10) == I32(key, 4)) return PTR(n, 8);
  return 0;
}
u32 __thiscall PreloadCache_Add(u8 *c, u8 *mb, const char *name) {   /* 004562d0 */
  u8 *e = op_new(0x18);
  if (e) {
    I32(e, 0) = 0x0049bd2c; I32(e, 4) = 0;
    I32(e, 0xc) = 0; I32(e, 0x10) = 0; U8(e, 0x14) = 0;
    I32(e, 0) = 0x0049d084;
    PTR(e, 8) = mb;
    crt_strncpy((char *)e + 0xc, name, 8);
    U8(e, 0x14) = 0;
    Name8_Normalize((char *)e + 0xc);
  }
  return SList_Append(c, e);
}
void __fastcall PreloadCache_Clear(u8 *c) {   /* 00456290 (port name) */
  for (u8 *n; (n = PTR(c, 4)) != 0;) {
    u8 *mb = PTR(n, 8);
    if (mb) { MemBlock_dtor(mb); op_delete(mb); }
    SList_RemoveAndDelete(c, n, 0);
  }
}
u8 *__thiscall PreloadEntry_DeletingDtor(u8 *e, u32 flags) {   /* 00456340 */
  I32(e, 0) = 0x0049bd2c;
  if (flags & 1) op_delete(e);
  return e;
}
u8 *__thiscall PreloadCache_DeletingDtor(u8 *c, u32 flags) {   /* 00424aa0 (port name) */
  I32(c, 0) = 0x0049bec4;
  C_Clear(c);
  I32(c, 0) = 0x0049bd24;
  SList_DeleteAll(c);
  if (flags & 1) op_delete(c);
  return c;
}
/* 00456100: read a type file whole into a MemBlock kept by name */
u8 __thiscall Cache_Preload(u8 *r, const char *name) {
  u8 *c = r + 0xc;
  if (C_Find(c, name)) return 1;
  char path[0x50];
  u8 file[0x80];
  Path_Build(path, (const char *)0x004aa430, name, (const char *)0x004a3020);
  I32(file, 0x78) = 0; I32(file, 0x7c) = 0; I32(file, 0x6c) = 0;
  U8(file, 0x4f) = 0; U8(file, 0) = 0; U8(file, 0x74) = 0;
  File_Open(file, path, 1, 1, 0);
  u8 *mb = op_new(0xc);
  if (mb) mb = MemBlock_ctor(mb);
  u32 size = (u32)I32(file, 0x64);
  if (!MemBlock_Alloc(mb, size)) FatalError((const char *)0x004a4ad8, name);
  else { File_ReadMemBlock(file, mb, size); MemBlock_Seal(mb, 1); }
  C_Add(c, mb, name);
  File_Close(file);
  return 1;
}

/* ---- ObjectType */
u32 __fastcall ObjectType_InitFields(u8 *t) {   /* 0046c9c0 */
  I32(t, 4) &= ~1; U8(t, 0xc) = 1;
  I32(t, 8) = 0; I32(t, 0x28) = 0; U8(t, 0x2c) = 0; I32(t, 0x10) = 0; I32(t, 0x1c) = 0; I32(t, 0x24) = 0;
  return 0;
}
void __fastcall ObjectType_dtor(u8 *t) {   /* 0046c910 */
  u8 *e = PTR(t, 0x28);
  I32(t, 0) = 0x0049d070;
  if (e) { ExtentList_DeleteAll(e); op_delete(e); }
  Mem_Free(PTR(t, 0x10)); Mem_Free(PTR(t, 0x1c)); Mem_Free(PTR(t, 0x24));
  if (U8(t, 0xc) && PTR(t, 8)) ((void(__thiscall *)(u8 *, u32))VT(PTR(t, 8))[0])(PTR(t, 8), 1);
}
static u8 *ddtor(u8 *t, u32 flags) { if (flags & 1) op_delete(t); return t; }
u8 *__thiscall ObjectType_DeletingDtor(u8 *t, u32 f) { T_dtor(t); return ddtor(t, f); }   /* 00455ef0 */
u8 *__thiscall GunType_DeletingDtor(u8 *t, u32 f) { ORIG(0x00467000, void(__fastcall *)(u8 *))(t); return ddtor(t, f); }   /* 00455f10 */
u8 *__thiscall ShipType_DeletingDtor(u8 *t, u32 f) { ORIG(0x00469330, void(__fastcall *)(u8 *))(t); return ddtor(t, f); }   /* 00455f60 */
#define SUBDD(name, vt) u8 *__thiscall name(u8 *t, u32 f) { I32(t, 0) = vt; T_dtor(t); return ddtor(t, f); }
SUBDD(FighterTurretType_DeletingDtor, 0x0049d040) SUBDD(TurretType_DeletingDtor, 0x0049d028)
SUBDD(TurretGunType_DeletingDtor, 0x0049cfe0) SUBDD(CargoType_DeletingDtor, 0x0049d058)
SUBDD(GroundTurretType_DeletingDtor, 0x0049d010) SUBDD(GroundTurretGunType_DeletingDtor, 0x0049cfc8)
SUBDD(GroundTurretBaseType_DeletingDtor, 0x0049cfb0)
void __thiscall ObjectType_InitInstance(u8 *t, u8 *o) {   /* 0046c970: name and the extent box's flag */
  if (!o) return;
  crt_strncpy((char *)o + 4, (const char *)t + 0x2d, 8);
  U8(o, 0xc) = 0;
  I32(o, 0x18) = U8(PTR(t, 0x28), 0x18) ? 1 : 0;
}
u8 *__fastcall ObjectType_FlagSetData(u8 *t) { return PTR(t, 8); }   /* 0046c900 (Ghidra FlagSet_Data) */
u32 __fastcall ObjectType_ClassId(u8 *t) { (void)t; return 1; }   /* 0046cc70 */
u32 __thiscall ObjectType_OnHitDefault(u8 *t, u32 a, u32 b, u32 c) {   /* 0046cce0: al = destructible */
  (void)a; (void)b; (void)c;
  u32 f = ~(u32)I32(t, 4);
  return (f & ~0xffu) | (f & 1);
}
/* 0046cc80: a plain Mobile (0x7c) of this type */
u8 *__fastcall ObjectType_Create(u8 *t) {
  u8 *o = op_new(0x7c);
  if (o) {
    Resource_ctor(o);
    Matrix3_ctor((s32 *)(o + 0x34));
    I32(o, 0) = 0x0049b460;
    Object_ctor(o);
    I32(o, 0x74) = 0;
    I32(o, 0) = 0x0049b430;
    Mobile_InitType(o, t);
  }
  T_InitInstance(t, o);
  return o;
}
/* 0046c9e0 (Ghidra Expl_Load): the plain type's chunks: EXPL (explosion
   type name), DEBR (throw count, debris records), DEST records; the named
   types are preloaded */
void __thiscall ObjectType_LoadBase(u8 *t, u8 *f) {
  g_DebrisFlag = 0;
  T_InitFields(t);
  u8 *e = op_new(0x1c);
  if (!e) PTR(t, 0x28) = 0;
  else {
    I32(e, 0x10) = 0x5dc00;
    I32(e, 4) = 0; I32(e, 0) = 0; I32(e, 0xc) = 0; I32(e, 8) = 0; I32(e, 0x14) = 0; U8(e, 0x18) = 0;
    PTR(t, 0x28) = e;
  }
  if (IffFile_FindForm(f, 0x4c505845, 0)) {   /* EXPL */
    if (IffFile_FindChunk(f, 0x41544144, 0)) {   /* DATA */
      PTR(t, 0x10) = Mem_Alloc(0x11);
      if (I32(f, 0x90) == 0x11) {
        File_Read(f, PTR(t, 0x10), 0x11);
        IffFile_ExitForm(f);
        ORIG(0x00456100, u8(__thiscall *)(u8 *, const char *))(g_Registry, (const char *)PTR(t, 0x10));
      } else { crt_sprintf(g_ErrorMsg, (const char *)0x004a5a10, f); FatalError(g_ErrorMsg); }
    } else { crt_sprintf(g_ErrorMsg, (const char *)0x004a59dc, f); FatalError(g_ErrorMsg); }
  }
  if (IffFile_FindForm(f, 0x52424544, 0)) {   /* DEBR */
    if (IffFile_FindChunk(f, 0x41544144, 0)) {
      if (I32(f, 0x90) > 0) {
        I32(t, 0x14) = (s32)(File_ReadShort(f) & 0xffff);
        u32 n = ((u32)I32(f, 0x90) - 2) / 0x22;
        I32(t, 0x18) = (s32)n;
        if (n) {
          PTR(t, 0x1c) = Mem_Alloc(n * 0x22);
          File_Read(f, PTR(t, 0x1c), (u32)I32(t, 0x18) * 0x22);
        }
      } else { I32(t, 0x14) = 0; I32(t, 0x18) = 0; I32(t, 0x1c) = 0; }
      IffFile_ExitForm(f);
      u8 *rec = PTR(t, 0x1c);
      for (s32 i = 0; I32(t, 0x18) > i; i++, rec += 0x22)
        ORIG(0x00456100, u8(__thiscall *)(u8 *, const char *))(g_Registry, (const char *)rec);
    } else { I32(t, 0x14) = 0; I32(t, 0x18) = 0; I32(t, 0x1c) = 0; }
  }
  if (IffFile_FindChunk(f, 0x54534544, 0)) {   /* DEST: only the first record preloaded */
    u32 n = (u32)I32(f, 0x90) / 0x1b;
    I32(t, 0x20) = (s32)n;
    if (n) PTR(t, 0x24) = Mem_Alloc(n * 0x1b);
    if (PTR(t, 0x24)) {
      File_Read(f, PTR(t, 0x24), (u32)I32(t, 0x20) * 0x1b);
      ORIG(0x00456100, u8(__thiscall *)(u8 *, const char *))(g_Registry, (const char *)PTR(t, 0x24));
    }
  }
}
/* 0046cbf0: EXTE: radius, extent count, flag byte, then the extents */
void __thiscall ObjectType_ReadExtents(u8 *t, u8 *f) {
  if (!IffFile_FindChunk(f, 0x45545845, 0)) return;
  I32(PTR(t, 0x28), 0x10) = File_ReadLong(f);
  u32 n = File_ReadShort(f) & 0xffff;
  U8(PTR(t, 0x28), 0x18) = (u8)File_ReadByte(f);
  I32(PTR(t, 0x28), 0x14) = 0;
  for (; n; n--) {
    u8 *x = Extent_Read(f), *e = PTR(t, 0x28);
    if (!x) continue;
    I32(e, 0x14)++;
    if (!PTR(e, 4)) { PTR(e, 4) = x; PTR(e, 0) = x; }
    else { PTR(PTR(e, 4), 4) = x; PTR(e, 4) = x; }
  }
}
/* one spread value: RandomSigned(spread) + base, << 8 */
static s32 spr(const u8 *rec, s32 o) { return Random_Signed(I16(rec, o)) << 8; }
static void debris_place(u8 *d, const u8 *rec, const u8 *o, const s32 *v) {
  I32(d, 0x28) = spr(rec, 0xa) + I32(o, 0x28);
  I32(d, 0x2c) = spr(rec, 0xc) + I32(o, 0x2c);
  I32(d, 0x30) = spr(rec, 0xe) + I32(o, 0x30);
  s32 w[3];
  w[0] = ((Random_Signed(I16(rec, 0x16)) + I16(rec, 0x10)) << 8) + v[0];
  w[1] = ((Random_Signed(I16(rec, 0x18)) + I16(rec, 0x12)) << 8) + v[1];
  w[2] = ((Random_Signed(I16(rec, 0x1a)) + I16(rec, 0x14)) << 8) + v[2];
  I32(d, 0x58) = w[0]; I32(d, 0x5c) = w[1]; I32(d, 0x60) = w[2];
  w[0] = (Random_Signed(I16(rec, 0x1c)) + 10) << 8;
  w[1] = (Random_Signed(I16(rec, 0x1e)) + 10) << 8;
  w[2] = (Random_Signed(I16(rec, 0x20)) + 10) << 8;
  I32(d, 0x64) = w[0]; I32(d, 0x68) = w[1]; I32(d, 0x6c) = w[2];
  ObjectList_Add(g_ObjectList, d);
}
/* 0046ccf0: count pieces of debris around o, carrying 0xe6/256 of its
   velocity: first the anchored records in order (when asked), the rest
   random unanchored ones (the original loops forever if there are none) */
void __thiscall Object_ThrowDebris(u8 *t, u8 *o, s32 count, u32 anchored) {
  if (!PTR(t, 0x1c) || Mem_Largest() <= 0x493e0) return;
  g_DebrisFlag = 0;
  s32 v[3];
  v[0] = I32(o, 0x58); v[1] = I32(o, 0x5c); v[2] = I32(o, 0x60);
  Vec3_ScaleInPlace(v, 0xe6);
  s32 thrown = 0;
  u8 *rec = PTR(t, 0x1c);
  if ((u8)anchored && U8(rec, 9) && count > 0) {
    for (s32 n = count; n; n--, rec += 0x22) {
      if (!U8(rec, 9)) continue;
      u8 *d = Object_Spawn((const char *)rec);
      if (!d) continue;
      debris_place(d, rec, o, v);
      thrown++;
    }
  }
  s32 rem = count - thrown;
  if (rem <= 0) return;
  for (s32 n = rem; n; n--) {
    do rec = PTR(t, 0x1c) + Random_Int(I32(t, 0x18)) * 0x22; while (U8(rec, 9));
    u8 *d = Object_Spawn((const char *)rec);
    if (d) debris_place(d, rec, o, v);
  }
}
/* 0046d040: the explosion object (when memory allows), the debris, the
   DEST pieces (0x99/256 of the velocity) and the explosion sound */
u8 __thiscall ObjectType_Destroy(u8 *t, u8 *o, u32 unused) {
  (void)unused;
  u32 sound = 0;
  if (I32(t, 4) & 1) return 0;
  g_DebrisFlag = 0;
  if (PTR(t, 0x10)) {
    int go = U8(o, 0x1c) == 0xde ? Mem_Largest() > 0x3d090 : Mem_Largest() > 0x30d40;
    if (go) {
      u8 *e = Object_Spawn((const char *)PTR(t, 0x10));
      if (e) {
        I32(e, 0x28) = I32(o, 0x28); I32(e, 0x2c) = I32(o, 0x2c); I32(e, 0x30) = I32(o, 0x30);
        Matrix3_Copy(e + 0x34, o + 0x34);
        I32(e, 0x58) = I32(o, 0x58); I32(e, 0x5c) = I32(o, 0x5c); I32(e, 0x60) = I32(o, 0x60);
        I32(e, 0x88) = I32(PTR(t, 0x10), 0xd);
        ((void(__fastcall *)(u8 *))VT(e)[2])(e);
        I32(e, 0x28) = I32(o, 0x28); I32(e, 0x2c) = I32(o, 0x2c); I32(e, 0x30) = I32(o, 0x30);
        ObjRef_Set(e + 0x74, o);
        ObjectList_Add(g_ObjectList, e);
      }
    }
    s32 k = ((s32(__fastcall *)(u8 *))VT(o)[7])(o);
    sound = k == 0x32 || k == 0x1e ? 0xdeaf0016 : 0xdeaf0014;
  }
  if (PTR(t, 0x1c)) T_ThrowDebris(t, o, I32(t, 0x14), PTR(t, 0x24) ? 0 : 1);
  if (PTR(t, 0x24) && Mem_Largest() > 0x61a80) {
    s32 tmp[3], v[3];
    s32 *p = ((s32 *(__thiscall *)(u8 *, s32 *))VT(o)[8])(o, tmp);
    v[0] = p[0]; v[1] = p[1]; v[2] = p[2];
    Vec3_ScaleInPlace(v, 0x99);
    u8 *rec = PTR(t, 0x24);
    s32 i = 0;
    if (I32(t, 0x20) > 0) do {
      u8 *d = Object_Spawn((const char *)rec);
      if (d) {
        I32(d, 0x28) = I32(o, 0x28); I32(d, 0x2c) = I32(o, 0x2c); I32(d, 0x30) = I32(o, 0x30);
        Matrix3_Copy(d + 0x34, o + 0x34);
        if (g_NoDestSpin) { I32(d, 0x18) = 0; U8(d, 0x1c) &= 0xfd; }
        s32 w[3];
        w[0] = spr(rec, 0xf) + v[0];
        w[1] = spr(rec, 0x11) + v[1];
        w[2] = spr(rec, 0x13) + v[2];
        I32(d, 0x58) = w[0]; I32(d, 0x5c) = w[1]; I32(d, 0x60) = w[2];
        w[0] = (Random_Signed(I16(rec, 0x15)) + 10) << 8;
        w[1] = (Random_Signed(I16(rec, 0x17)) + 10) << 8;
        w[2] = (Random_Signed(I16(rec, 0x19)) + 10) << 8;
        I32(d, 0x64) = w[0]; I32(d, 0x68) = w[1]; I32(d, 0x6c) = w[2];
        ObjectList_Add(g_ObjectList, d);
      }
      rec += 0x1b; i++;
    } while (I32(t, 0x20) > i);
  }
  if (sound) SoundBank_Play3D((void *)0x004a9580, sound, I32(o, 0x28), I32(o, 0x2c), I32(o, 0x30));
  return 1;
}

/* ---- the type factory (004555d0, registry vt 5) */
typedef struct { u32 id, size, vt, load, extra; u8 ship; } TypeClass;
static const TypeClass g_tclass[] = {
  {0x50485353, 0x84, 0x49cff8, 0x4694c0, 0x5c, 1},   /* SSHP ship */
  {0x534e5547, 0x5c, 0x49cf98, 0x467050, 0, 0},      /* GUNS */
  {0x4c53494d, 0x98, 0x49c978, 0x439ed0, 0x74, 0},   /* MISL */
  {0x4c505845, 0x3c, 0x49be58, 0x424820, 0, 0},      /* EXPL */
  {0x52424544, 0x3c, 0x49cd90, 0x442d40, 0, 0},      /* DEBR */
  {0x444c4853, 0x38, 0x49c888, 0x434f20, 0, 0},      /* SHLD */
  {0x54534944, 0x38, 0x49ce00, 0x443a80, 0, 0},      /* DIST */
  {0x54525554, 0x38, 0x49d028, 0x42f1c0, 0, 0},      /* TURT */
  {0x4e554754, 0x50, 0x49cfe0, 0x42fab0, 0, 0},      /* TGUN */
  {0x54525447, 0x60, 0x49d010, 0x4231b0, 0, 0},      /* GTRT */
  {0x4e475447, 0x50, 0x49cfc8, 0x423940, 0, 0},      /* GTGN */
  {0x53425447, 0x38, 0x49cfb0, 0x423dd0, 0, 0},      /* GTBS */
  {0x59434544, 0x4c, 0x49c7f8, 0x433ac0, 0, 0},      /* DECY */
  {0x54525446, 0x50, 0x49d040, 0x4496c0, 0, 0},      /* FTRT */
  {0x594f5542, 0x38, 0x49c840, 0x433e00, 0, 0},      /* BUOY */
  {0x544c5045, 0x50, 0x49c6e8, 0x42edf0, 0, 0},      /* EPLT */
  {0x4f475243, 0x38, 0x49d058, 0x4084e0, 0, 0},      /* CRGO */
  {0x594d5544, 0x38, 0x49bef8, 0x424e70, 0, 0},      /* DUMY */
};
static void clear_name(u8 *p) { I32(p, 0) = 0; I32(p, 4) = 0; U8(p, 8) = 0; }
static u8 *plain_type(u8 *f) {
  u8 *t = op_new(0x38);
  if (!t) return 0;
  clear_name(t + 0x2d);
  I32(t, 0) = 0x0049d070;
  T_LoadBase(t, f);
  return t;
}
u8 *__thiscall ObjectType_Load(u8 *r, const char *name, u32 owned) {
  u8 file[0xa8];
  char key[12], path[0x50];
  u8 ship = 0;
  IffFile_ctor(file);
  name8(key, name);
  Name8_Normalize(key);
  u8 *t = ((u8 *(__thiscall *)(u8 *, const char *))VT(r)[4])(r, key);
  if (t) { File_Close(file); return t; }
  u8 *mb = C_Find(r + 0xc, name);
  if (mb) File_OpenMemBlock(file, name, mb);
  else {
    Path_Build(path, g_TypeDirOn ? (const char *)0x004aa430 : (const char *)0x004a0df8, name, (const char *)0x004a3020);
    File_Open(file, path, 1, 1, 0);
  }
  if (!IffFile_FindForm(file, 0x4c414552, 0)) {   /* REAL */
    crt_sprintf(g_ErrorMsg, (const char *)0x004a4a68, file); FatalError(g_ErrorMsg);
    goto done;
  }
  if (!IffFile_FindForm(file, 0x544a424f, 0)) goto leave;   /* OBJT */
  if (IffFile_FindForm(file, 0x4a424f42, 0) || IffFile_FindForm(file, (u32)GLOBAL(0x004a4ad0, s32), 0)) t = plain_type(file);   /* BOBJ / GRND */
  else if (IffFile_FindForm(file, 0x544e524f, 0)) t = plain_type(file);   /* ORNT */
  else {
    const TypeClass *c = 0;
    for (u32 i = 0; i < sizeof g_tclass / sizeof g_tclass[0]; i++)
      if (IffFile_FindForm(file, g_tclass[i].id, 0)) { c = &g_tclass[i]; break; }
    if (!c) {
      crt_sprintf(g_ErrorMsg, (const char *)0x004a4aa4, file); FatalError(g_ErrorMsg);
      goto noexit;
    }
    t = op_new(c->size);
    if (t) {
      clear_name(t + 0x2d);
      I32(t, 0) = 0x0049d070;
      T_InitFields(t);
      if (c->extra) clear_name(t + c->extra);
      I32(t, 0) = (s32)c->vt;
      ((void(__thiscall *)(u8 *, u8 *))c->load)(t, file);
    }
    if (c->ship) ship = 1;
  }
  IffFile_ExitForm(file);
noexit:
  if (t) {
    T_ReadExtents(t, file);
    R_Add(r, t, (u8)owned);
    crt_strncpy((char *)t + 0x2d, name, 8);
    U8(t, 0x35) = 0;
    Name8_Normalize((char *)t + 0x2d);
  } else { crt_sprintf(g_ErrorMsg, (const char *)0x004a4a84, file); FatalError(g_ErrorMsg); }
leave:
  IffFile_ExitForm(file);
  if (t) {
    PTR(t, 8) = ship ? R_FindByName(r, (const char *)t + 0x2d) : 0;
    if (!PTR(t, 8)) PTR(t, 8) = Appearance_Load(file);
    else U8(t, 0xc) = 0;
  }
done:
  if (!t) { crt_sprintf(g_ErrorMsg, (const char *)0x004a4a4c, name); FatalError(g_ErrorMsg); }
  File_Close(file);
  return t;
}

const Hook typereg_hooks[] = {
  {0x004553d0, (void *)TypeRegistry_Spawn, "TypeRegistry_Spawn"}, {0x00455480, (void *)TypeRegistry_Find, "TypeRegistry_Find"},
  {0x004554e0, (void *)TypeRegistry_FindByName, "TypeRegistry_FindByName"}, {0x004560c0, (void *)TypeRegistry_Clear, "TypeRegistry_Clear"},
  {0x004561f0, (void *)TypeRegistry_ReleaseAt, "TypeRegistry_ReleaseAt"}, {0x00456220, (void *)TypeRegistry_Release, "TypeRegistry_Release"},
  {0x00456250, (void *)TypeRegistry_ReleaseEntry, "TypeRegistry_ReleaseEntry"}, {0x0048cf40, (void *)TypeRegistry_AddRef, "FUN_0048cf40"},
  {0x004560a0, (void *)TypeRegistry_Destroy, "FUN_004560a0"}, {0x00424ae0, (void *)TypeRegistry_DeletingDtor, "TypeRegistry_DeletingDtor"},
  {0x0048cf30, (void *)SList_dtor, "FUN_0048cf30"}, {0x0048cf10, (void *)RegistryEntry_DeletingDtor, "FUN_0048cf10"},
  {0x00456360, (void *)PreloadCache_Find, "PreloadCache_Find"}, {0x004562d0, (void *)PreloadCache_Add, "PreloadCache_Add"},
  {0x00456290, (void *)PreloadCache_Clear, "FUN_00456290"}, {0x00456340, (void *)PreloadEntry_DeletingDtor, "PreloadEntry_DeletingDtor"},
  {0x00424aa0, (void *)PreloadCache_DeletingDtor, "PreloadCache_DeletingDtor"}, {0x00456100, (void *)Cache_Preload, "Cache_Preload"},
  {0x0046c9c0, (void *)ObjectType_InitFields, "ObjectType_InitFields"}, {0x0046c910, (void *)ObjectType_dtor, "ObjectType_dtor"},
  {0x00455ef0, (void *)ObjectType_DeletingDtor, "ObjectType_DeletingDtor"}, {0x00455f10, (void *)GunType_DeletingDtor, "GunType_DeletingDtor"},
  {0x00455f60, (void *)ShipType_DeletingDtor, "ShipType_DeletingDtor"},
  {0x00455f30, (void *)FighterTurretType_DeletingDtor, "FighterTurretType_DeletingDtor"}, {0x00455f80, (void *)TurretType_DeletingDtor, "TurretType_DeletingDtor"},
  {0x00455fb0, (void *)TurretGunType_DeletingDtor, "TurretGunType_DeletingDtor"}, {0x00455fe0, (void *)CargoType_DeletingDtor, "CargoType_DeletingDtor"},
  {0x00456010, (void *)GroundTurretType_DeletingDtor, "GroundTurretType_DeletingDtor"},
  {0x00456040, (void *)GroundTurretGunType_DeletingDtor, "GroundTurretGunType_DeletingDtor"},
  {0x00456070, (void *)GroundTurretBaseType_DeletingDtor, "GroundTurretBaseType_DeletingDtor"},
  {0x0046c970, (void *)ObjectType_InitInstance, "ObjectType_InitInstance"}, {0x0046c900, (void *)ObjectType_FlagSetData, "FlagSet_Data"},
  {0x0046cc70, (void *)ObjectType_ClassId, "ObjectType_ClassId"}, {0x0046cce0, (void *)ObjectType_OnHitDefault, "ObjectType_OnHitDefault"},
  {0x0046cc80, (void *)ObjectType_Create, "ObjectType_Create"}, {0x0046c9e0, (void *)ObjectType_LoadBase, "Expl_Load"},
  {0x0046cbf0, (void *)ObjectType_ReadExtents, "ObjectType_ReadExtents"}, {0x0046ccf0, (void *)Object_ThrowDebris, "Object_ThrowDebris"},
  {0x0046d040, (void *)ObjectType_Destroy, "ObjectType_Destroy"}, {0x004555d0, (void *)ObjectType_Load, "ObjectType_Load"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define TN 8
typedef struct {
  u8 reg[0x18]; u8 node[TN][0x10]; u8 type[TN][0x40]; u8 cent[TN][0x18]; u8 obj[TN][0x90]; u8 rec[8][0x22]; u8 dest[6][0x1b];
  u8 ext[0x1c]; s32 vel[3]; u8 heap[0x800];
} TSide;
static TSide g_ts[2];
static int g_tsd;
static u32 g_tlog[2][512], g_tln[2], g_theap[2], g_tfail, g_tobjn[2], g_tspawnfail, g_tkind;
static s32 g_tlargest;
static void tlog(u32 v) { if (g_tln[g_tsd] < 512) g_tlog[g_tsd][g_tln[g_tsd]] = v; g_tln[g_tsd]++; }
static u32 toff(const void *p) {
  const u8 *b = (const u8 *)&g_ts[g_tsd];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(TSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static void tname(const char *n) { u32 w = 0; for (int i = 0; i < 9 && n; i++) w = w * 31 + (u8)n[i]; tlog(w); }
static u8 *__cdecl trec_new(u32 n) {
  tlog(0x100); tlog(n);
  if (g_tfail) return 0;
  u32 at = (g_theap[g_tsd] + 3) & ~3u;
  if (at + n > sizeof g_ts[0].heap) return 0;
  g_theap[g_tsd] = at + n;
  return g_ts[g_tsd].heap + at;
}
static void __cdecl trec_delete(void *p) { tlog(0x110); tlog(toff(p)); }
static void __cdecl trec_free(void *p) { tlog(0x130); tlog(toff(p)); }
static void __fastcall trec_mbdtor(u8 *m) { tlog(0x140); tlog(toff(m)); }
static void __fastcall trec_extdel(u8 *e) { tlog(0x150); tlog(toff(e)); }
static void __fastcall trec_sub(u8 *t) { tlog(0x160); tlog(toff(t)); }
static void __thiscall trec_mobile(u8 *o, u8 *t) { tlog(0x170); tlog(toff(o)); tlog(toff(t)); }
static s32 __cdecl trec_largest(void) { tlog(0x180); return g_tlargest; }
static u8 *__cdecl trec_spawn(const char *n) {
  tlog(0x190); tname(n);
  if (g_tspawnfail & 1 || g_tobjn[g_tsd] >= TN) { g_tspawnfail >>= 1; return 0; }
  g_tspawnfail >>= 1;
  return g_ts[g_tsd].obj[g_tobjn[g_tsd]++];
}
static u32 __thiscall trec_listadd(u8 *l, u8 *o) { tlog(0x1a0); tlog(toff(l)); tlog(toff(o)); return 1; }
static u8 *__thiscall trec_refset(u8 *r, u8 *o) { tlog(0x1b0); tlog(toff(r)); tlog(toff(o)); return 0; }
static u32 __thiscall trec_sound(void *b, u32 id, s32 x, s32 y, s32 z) { tlog(0x1c0); tlog((u32)b); tlog(id); tlog((u32)x); tlog((u32)y); tlog((u32)z); return 0; }
static void __thiscall tvt_ddel(u8 *t, u32 f) { tlog(0x200); tlog(toff(t)); tlog(f); }
static void __fastcall tvt_upd(u8 *o) { tlog(0x210); tlog(toff(o)); }
static s32 __fastcall tvt_kind(u8 *o) { tlog(0x220); tlog(toff(o)); return (s32)g_tkind; }
static s32 *__thiscall tvt_vel(u8 *o, s32 *out) { tlog(0x230); tlog(toff(o)); out[0] = I32(o, 0x58) + 7; out[1] = I32(o, 0x5c) - 3; out[2] = I32(o, 0x60); return out; }
static void __thiscall tvt_destroy(u8 *t, u8 *o, u32 x) { tlog(0x240); tlog(toff(t)); tlog(toff(o)); tlog(x); }
static void *g_tvt[12] = {(void *)tvt_ddel, 0, (void *)tvt_upd, (void *)tvt_destroy, 0, 0, 0, (void *)tvt_kind, (void *)tvt_vel};
static void t_build(TSide *s) {
  rng_fill(s, sizeof(TSide));
  static const char *nm[5] = {"ARROW", "ARROWP", "hellcat", "DRALTHI", "x"};
  I32(s->reg, 0) = 0x0049bea0; I32(s->reg, 0xc) = 0x0049bec4;
  int nn = fr(0, TN), nc = fr(0, TN);
  PTR(s->reg, 4) = 0; PTR(s->reg, 8) = 0; PTR(s->reg, 0x10) = 0; PTR(s->reg, 0x14) = 0;
  for (int i = 0; i < TN; i++) {
    u8 *t = s->type[i];
    *(void *P32 *P32 *)t = g_tvt;
    const char *n = nm[fr(0, 4)];
    for (int k = 0; k < 9; k++) t[0x2d + k] = 0;
    for (int k = 0; k < 8 && n[k]; k++) t[0x2d + k] = (u8)n[k];
    PTR(t, 8) = fr(0, 2) ? s->obj[fr(0, TN - 1)] : 0;
    PTR(t, 0x28) = s->ext;
    *(void *P32 *P32 *)s->obj[i] = g_tvt;
    PTR(s->obj[i], 0x24) = s->type[fr(0, TN - 1)];
  }
  for (int i = 0; i < nn; i++) {   /* registry nodes */
    u8 *n = s->node[i];
    I32(n, 0) = 0x0049d9dc; PTR(n, 4) = i + 1 < nn ? s->node[i + 1] : 0;
    PTR(n, 8) = s->type[fr(0, TN - 1)];   /* never 0: Find reads the name unchecked */
    I16(n, 0xc) = (s16)fr(0, 1); I16(n, 0xe) = (s16)fr(0, 3);
  }
  if (nn) { PTR(s->reg, 4) = s->node[0]; PTR(s->reg, 8) = s->node[nn - 1]; }
  for (int i = 0; i < nc; i++) {   /* cache entries */
    u8 *e = s->cent[i];
    I32(e, 0) = 0x0049d084; PTR(e, 4) = i + 1 < nc ? s->cent[i + 1] : 0;
    PTR(e, 8) = fr(0, 3) ? s->heap + fr(0, 0x10) * 4 : 0;
    const char *n = nm[fr(0, 4)];
    for (int k = 0; k < 9; k++) e[0xc + k] = 0;
    for (int k = 0; k < 8 && n[k]; k++) e[0xc + k] = (u8)n[k];
  }
  if (nc) { PTR(s->reg, 0x10) = s->cent[0]; PTR(s->reg, 0x14) = s->cent[nc - 1]; }
  for (int i = 0; i < 8; i++) {
    u8 *r = s->rec[i];
    const char *n = nm[fr(0, 4)];
    for (int k = 0; k < 9; k++) r[k] = 0;
    for (int k = 0; k < 8 && n[k]; k++) r[k] = (u8)n[k];
    r[9] = (u8)(fr(0, 2) == 0);
    for (int k = 0xa; k < 0x22; k += 2) I16(r, k) = (s16)fr(-300, 300);
  }
  s->rec[fr(0, 7)][9] = 0;   /* at least one unanchored record */
  for (int i = 0; i < 6; i++) for (int k = 0xf; k < 0x1b; k += 2) I16(s->dest[i], k) = (s16)fr(-300, 300);
  for (int i = 0; i < 0x10; i++) s->heap[i] = (u8)("DECPOOF\0\0\0\0\0\0\0\0\0"[i]);
}
static void t_copy(void) {
  const u8 *a = (const u8 *)&g_ts[0]; u8 *b = (u8 *)&g_ts[1];
  for (u32 i = 0; i + 4 <= sizeof(TSide); i += 4) {
    u32 v = *(const u32 *)(a + i);
    if (v >= (u32)a && v < (u32)a + sizeof(TSide)) v = v - (u32)a + (u32)b;
    *(u32 *)(b + i) = v;
  }
}
static int t_diff(void) {
  const u8 *x = (const u8 *)&g_ts[0], *y = (const u8 *)&g_ts[1];
  for (u32 i = 0; i + 4 <= sizeof(TSide); i += 4) {
    u32 a = *(const u32 *)(x + i), b = *(const u32 *)(y + i);
    if (a == b) continue;
    if (a >= (u32)x && a < (u32)x + sizeof(TSide) && a - (u32)x == b - (u32)y) continue;
    return (int)i + 1;
  }
  return 0;
}
#define TNOP 27
static u32 t_call(int op, int s, TSide *S, u32 a, u32 b) {
  u8 *R = S->reg, *T = S->type[a % TN], *O = S->obj[b % TN], *N = S->node[b % TN], *C = R + 0xc;
  static const char *keys[5] = {"ARROW", "ARROWP", "arrowp", "DRALTHI", "nothere"};
  const char *K = keys[b % 5];
#define T1(ad, Ty, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(ad, Ty)(__VA_ARGS__))
#define TV(ad, Ty, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(ad, Ty)(__VA_ARGS__); } while (0)
  switch (op) {
    case 0: return toff((u8 *)T1(0x00455480, u8 *(__thiscall *)(u8 *, const char *), TypeRegistry_Find, R, K));
    case 1: return toff((u8 *)T1(0x004554e0, u8 *(__thiscall *)(u8 *, const char *), TypeRegistry_FindByName, R, K));
    case 2: TV(0x004560c0, void(__fastcall *)(u8 *), TypeRegistry_Clear, R); return 0;
    case 3: TV(0x004561f0, void(__thiscall *)(u8 *, s32), TypeRegistry_ReleaseAt, R, (s32)(b % 10) - 1); return 0;
    case 4: TV(0x00456220, void(__thiscall *)(u8 *, u8 *), TypeRegistry_Release, R, T); return 0;
    case 5: TV(0x00456250, void(__thiscall *)(u8 *, u8 *), TypeRegistry_ReleaseEntry, R, (b & 8) ? 0 : PTR(R, 4)); return 0;
    case 6: TV(0x0048cf40, void(__thiscall *)(u8 *, u8 *), TypeRegistry_AddRef, R, T); return 0;
    case 7: return 0xff & T1(0x004560a0, u8(__thiscall *)(u8 *, u8 *, u32), TypeRegistry_Destroy, R, O, b);
    case 8: return toff((u8 *)T1(0x00424ae0, u8 *(__thiscall *)(u8 *, u32), TypeRegistry_DeletingDtor, R, b));
    case 9: return toff((u8 *)T1(0x0048cf10, u8 *(__thiscall *)(u8 *, u32), RegistryEntry_DeletingDtor, N, b));
    case 10: return toff((u8 *)T1(0x00456360, u8 *(__thiscall *)(u8 *, const char *), PreloadCache_Find, C, K));
    case 11: return T1(0x004562d0, u32(__thiscall *)(u8 *, u8 *, const char *), PreloadCache_Add, C, S->heap + 0x40, K) != 0;
    case 12: TV(0x00456290, void(__fastcall *)(u8 *), PreloadCache_Clear, C); return 0;
    case 13: return toff((u8 *)T1(0x00456340, u8 *(__thiscall *)(u8 *, u32), PreloadEntry_DeletingDtor, S->cent[0], b));
    case 14: return toff((u8 *)T1(0x00424aa0, u8 *(__thiscall *)(u8 *, u32), PreloadCache_DeletingDtor, C, b));
    case 15: return T1(0x0046c9c0, u32(__fastcall *)(u8 *), ObjectType_InitFields, T);
    case 16: if (!(b & 1)) PTR(T, 0x28) = 0;
      TV(0x0046c910, void(__fastcall *)(u8 *), ObjectType_dtor, T); return 0;
    case 17: { static const u32 ad[10] = {0x455ef0, 0x455f10, 0x455f60, 0x455f30, 0x455f80, 0x455fb0, 0x455fe0, 0x456010, 0x456040, 0x456070};
      static u8 *(__thiscall *const fp[10])(u8 *, u32) = {ObjectType_DeletingDtor, GunType_DeletingDtor, ShipType_DeletingDtor,
        FighterTurretType_DeletingDtor, TurretType_DeletingDtor, TurretGunType_DeletingDtor, CargoType_DeletingDtor,
        GroundTurretType_DeletingDtor, GroundTurretGunType_DeletingDtor, GroundTurretBaseType_DeletingDtor};
      int k = (int)(b % 10);
      return toff(s ? fp[k](T, a) : ORIG(ad[k], u8 *(__thiscall *)(u8 *, u32))(T, a)); }
    case 18: TV(0x0046c970, void(__thiscall *)(u8 *, u8 *), ObjectType_InitInstance, T, (b & 4) ? 0 : O); return 0;
    case 19: return toff((u8 *)T1(0x0046c900, u8 *(__fastcall *)(u8 *), ObjectType_FlagSetData, T));
    case 20: return T1(0x0046cc70, u32(__fastcall *)(u8 *), ObjectType_ClassId, T);
    case 21: return T1(0x0046cce0, u32(__thiscall *)(u8 *, u32, u32, u32), ObjectType_OnHitDefault, T, a, b, 3);
    case 22: return toff((u8 *)T1(0x0046cc80, u8 *(__fastcall *)(u8 *), ObjectType_Create, T));
    case 23: case 24: {   /* debris */
      PTR(T, 0x1c) = (b & 3) ? S->rec[0] : 0; I32(T, 0x18) = 8;
      TV(0x0046ccf0, void(__thiscall *)(u8 *, u8 *, s32, u32), Object_ThrowDebris, T, O, (s32)(a % 12) - 1, b >> 8); return 0; }
    case 25: case 26: {   /* destroy */
      PTR(T, 0x1c) = (b & 3) ? S->rec[0] : 0; I32(T, 0x18) = 8; I32(T, 0x14) = (s32)(a % 5);
      PTR(T, 0x24) = (b & 4) ? S->dest[0] : 0; I32(T, 0x20) = (s32)(a >> 8) % 7;
      PTR(T, 0x10) = (b & 0x10) ? S->heap : 0; I32(T, 4) = (b >> 5) & 1;
      U8(O, 0x1c) = (b & 0x40) ? 0xde : 0;
      return 0xff & T1(0x0046d040, u8(__thiscall *)(u8 *, u8 *, u32), ObjectType_Destroy, T, O, a); }
  }
  return 0;
}
static int t_treg(void) {
  static const u32 at[14] = {0x491080, 0x490810, 0x480c92, 0x484780, 0x40d990, 0x467000, 0x469330, 0x45dd40, 0x480d7e,
                             0x434ec0, 0x4867b0, 0x48cb40, 0x438d20, 0};
  static void *const fn[13] = {(void *)trec_new, (void *)trec_delete, (void *)trec_free, (void *)trec_mbdtor, (void *)trec_extdel,
                               (void *)trec_sub, (void *)trec_sub, (void *)trec_mobile, (void *)trec_largest, (void *)trec_spawn,
                               (void *)trec_listadd, (void *)trec_refset, (void *)trec_sound};
  u8 sv[13][5];
  for (int i = 0; i < 13; i++) port_redirect(at[i], fn[i], sv[i]);
  u32 seed0 = GLOBAL(0x004a834c, u32);
  u8 dflag = g_DebrisFlag; s32 nospin = g_NoDestSpin;
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    int op = it % TNOP;
    t_build(&g_ts[0]);
    g_tfail = fr(0, 9) == 0 && op != 11;
    g_tlargest = fr(0, 1) ? fr(0x30000, 0x70000) : fr(0, 0x800000);
    g_tspawnfail = fr(0, 2) ? 0 : rng_next();
    g_tkind = (u32)(fr(0, 2) ? 0x32 : fr(0, 1) ? 0x1e : fr(0, 100));
    g_NoDestSpin = fr(0, 1);
    u32 a = rng_next(), b = rng_next(), seed = rng_next(), r[2];
    t_copy();
    u32 sp = g_tspawnfail;
    for (int s = 0; s < 2; s++) {
      g_tsd = s; g_tln[s] = 0; g_theap[s] = 0; g_tobjn[s] = 0; g_tspawnfail = sp;
      GLOBAL(0x004a834c, u32) = seed; g_DebrisFlag = 0x77;
      if (!s) port_set_hooks(typereg_hooks, 0);
      r[s] = t_call(op, s, &g_ts[s], a, b);
      if (!s) port_set_hooks(typereg_hooks, 1);
    }
    int ld = g_tln[0] != g_tln[1];
    for (u32 i = 0; !ld && i < g_tln[0] && i < 512; i++) ld = g_tlog[0][i] != g_tlog[1][i];
    int d = t_diff() || ld || r[0] != r[1];
    if (d && bad < 8) log_fmt("  op %d step %d: byte %d log %d (%u/%u) ret %x/%x\n", op, it, t_diff(), ld, g_tln[0], g_tln[1], r[0], r[1]);
    bad += d;
  }
  for (int i = 0; i < 13; i++) port_redirect(at[i], 0, sv[i]);
  GLOBAL(0x004a834c, u32) = seed0; g_DebrisFlag = dflag; g_NoDestSpin = nospin;
  return bad;
}
const Test typereg_tests[] = {{"type registry", t_treg}, {0}};

/* late: ObjectType_Load (and Cache_Preload, ReadExtents, LoadBase, Spawn,
   Find) on shipped types of every class present, each side with its own
   scratch registry in an arena region (warm-up pass first) */
u8 *port_arena_begin(void);
u32 port_arena_end(u32 *nalloc, u32 *nfree, const u32 **alog);
int port_tre_has(const char *name);
void port_hooks_swap(void);
static int t_tload(void) {
  static const char *const names[] = {"ARROW", "ARROWP", "ARROWF", "BEHEMOTH", "DEPOT", "KEELGUN", "MASSGUN", "CAPMISS", "HSMISS",
    "AM069", "BIGBOOM", "ARRD1", "ARRDEB1", "SHLDFX", "ALCOR", "COMET", "CRUL_TRT", "CRUL_GUN", "BARRKD", "GIRDD1",
    "DECOY", "FTTURT", "EJKPILOT", "ARR_H", "BOX3", "ASTER", "AFBURN1", 0};
  static u32 alog0[8192], res[2][64];
  static u8 *tp[2][64];
  u8 *base[2]; u32 used[2], na[2], nf[2];
  int bad = 0, nres = 0;
  u32 tdiff = 0;
  u8 dflag = g_DebrisFlag;
  for (int pass = 0; pass < 3; pass++) {
    int s = pass ? pass - 1 : 1;
    nres = 0;
    if (!s) port_hooks_swap();   /* before the arena's redirects: the swap takes in the heap's hooks */
    base[s] = port_arena_begin();
    if (!base[s]) { if (!s) port_hooks_swap(); log_fmt("  arena: VirtualAlloc failed\n"); return 1; }
    u8 *reg = op_new(0x18);
    I32(reg, 0) = 0x0049bea0; I32(reg, 4) = 0; I32(reg, 8) = 0; I32(reg, 0xc) = 0x0049bec4; I32(reg, 0x10) = 0; I32(reg, 0x14) = 0;
    for (int i = 0; names[i]; i++) {
      char path[0x60];
      Path_Build(path, g_TypeDirOn ? (const char *)0x004aa430 : (const char *)0x004a0df8, names[i], (const char *)0x004a3020);
      for (char *c = path; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;   /* tree names are upper case */
      if (!port_tre_has(path)) { if (pass == 1) log_fmt("  %s: not in an open tree\n", names[i]); tp[s][nres] = 0; res[s][nres++] = 0; continue; }
      u8 *t = ((u8 *(__thiscall *)(u8 *, const char *, u32))VT(reg)[5])(reg, names[i], 1);
      tp[s][nres] = t;
      res[s][nres++] = t ? (u32)(t - base[s]) : 0;
      u8 *t2 = ((u8 *(__thiscall *)(u8 *, const char *))VT(reg)[4])(reg, names[i]);
      if (t2 != t) res[s][nres - 1] ^= 0x40000000;
    }
    if (pass) {   /* snapshot each type (0x98 covers the largest class) before Clear frees them */
      static u8 snap[2][64][0x98];
      for (int i = 0; i < nres; i++) for (int k = 0; k < 0x98; k++) snap[s][i][k] = tp[s][i] ? tp[s][i][k] : 0;
      if (pass == 2) for (int i = 0; i < nres; i++) {
        u32 sz = 0x38;
        if (tp[1][i]) for (u32 c = 0; c < sizeof g_tclass / sizeof g_tclass[0]; c++) if ((u32)I32(tp[1][i], 0) == g_tclass[c].vt) sz = g_tclass[c].size;
        for (u32 k = 0; k + 4 <= sz; k += 4) {
          u32 a = *(u32 *)(snap[0][i] + k), b = *(u32 *)(snap[1][i] + k);
          u32 oa = a - (u32)base[0], ob = b - (u32)base[1];
          if (a == b || (oa < 0x1000000 && oa == ob)) continue;
          if (tdiff++ < 6) log_fmt("   %s +%x: %x/%x\n", names[i], k, a, b);
        }
      }
    }
    ((void(__fastcall *)(u8 *))VT(reg)[7])(reg);   /* Clear: deletes the types */
    const u32 *al;
    used[s] = port_arena_end(&na[s], &nf[s], &al);
    if (!s) port_hooks_swap();
    if (pass == 1) for (u32 i = 0; i < 8192; i++) alog0[i] = al[i];
    else if (pass == 2) for (u32 i = 0; i < na[0] && i < 8192; i++) if (alog0[i] != al[i]) { bad++; log_fmt("  alloc %u: %x/%x\n", i, alog0[i], al[i]); break; }
  }
  g_DebrisFlag = dflag;
  /* The whole arena is not compared: appearance bitmaps and caches are
     global and outlive a pass, so even port against port differs there.
     Compared: the type objects, results and the allocation sequence. */
  int rd = 0;
  for (int i = 0; i < nres; i++) if (res[0][i] != res[1][i]) { if (!rd) log_fmt("  type %d: %x/%x\n", i, res[0][i], res[1][i]); rd = 1; }
  int d = rd || tdiff || used[0] != used[1] || na[0] != na[1] || nf[0] != nf[1];
  log_fmt("  %d types: %u bytes in %u allocs (%u frees)", nres, used[1], na[1], nf[1]);
  if (d) log_fmt(" DIFF: used %u, allocs %u, frees %u, %u type words\n", used[0], na[0], nf[0], tdiff);
  else log_fmt(" same\n");
  return bad + d;
}
const Test typereg_late_tests[] = {{"type load", t_tload}, {0}};
#else
const Test typereg_tests[] = {{0}};
const Test typereg_late_tests[] = {{0}};
#endif
