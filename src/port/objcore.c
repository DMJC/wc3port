/* The object core: object lists and buckets, the SpaceObject base, the
   watch list behind ObjRef, the type registry entries. Ported from the
   assembly.

   ObjectList: +0 first bucket, +4 last. ObjectBucket (0x18): name[8] +
   NUL, +0xc next bucket, +0x10 first object, +0x14 last; objects link
   through +0x10. Object (SpaceObject): Resource (+4 name), +0x10 next in
   bucket, +0x20 ApprInst *, +0x24 type, +0x28 position, +0x34 orientation
   (3x3). Object vtable: 0 deleting dtor, 1 draw, 2 update (al: keep),
   3 is-dead. WatchList (0x4b3958): +0 count, +4 capacity, +8 ObjRef *[]:
   every ObjRef holding an object is listed there so that deleting the
   object clears it (WatchList_RemoveTarget). */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(p) (*(void *P32 *P32 *)(p))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define FatalError ORIG(0x004702b0, u32(__cdecl *)(const char *))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define List_Append ORIG(0x004704a0, u32(__thiscall *)(u8 *, u8 *))
#define Matrix3_RotatePRY ORIG(0x0046e750, u32(__thiscall *)(s32 *, s32 *, s32 *, s32 *))
#define Resource_dtor ORIG(0x00486f70, void(__fastcall *)(u8 *))
#define TypeRegistry_Spawn ORIG(0x004553d0, u8 *(__thiscall *)(void *, const char *, u32))
#define g_WatchList ((u8 *)0x004b3958)
#define g_UpdateCount GLOBAL(0x004a7f04, s32)
#define g_UpdatePaused GLOBAL(0x004b35dc, u8)

#define L_FindBucket ORIG(0x00486a90, u8 *(__thiscall *)(u8 *, const char *))
#define L_AppendBucket ORIG(0x00486870, void(__thiscall *)(u8 *, u8 *))
#define L_UnlinkBucket ORIG(0x004867d0, void(__thiscall *)(u8 *, u8 *, u8 *))
#define L_GetBucket ORIG(0x00486800, u8 *(__thiscall *)(u8 *, const char *))
#define L_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define L_Init ORIG(0x00486760, void(__fastcall *)(u8 *))
#define L_Clear ORIG(0x00486930, void(__fastcall *)(u8 *))
#define B_Append ORIG(0x00486b30, u8 *(__thiscall *)(u8 *, u8 *))
#define B_Unlink ORIG(0x00486b60, void(__thiscall *)(u8 *, u8 *, u8 *))
#define B_DeleteAll ORIG(0x00486ba0, void(__fastcall *)(u8 *))
#define B_dtor ORIG(0x00486b20, void(__fastcall *)(u8 *))
#define B_RemoveAndDelete ORIG(0x00486c00, u8(__thiscall *)(u8 *, u8 *))
#define B_Remove ORIG(0x00486c40, u8(__thiscall *)(u8 *, u8 *))
#define B_UpdateAll ORIG(0x00486cc0, void(__fastcall *)(u8 *))
#define W_Add ORIG(0x0048ca20, u8 *(__thiscall *)(u8 *, u8 *))
#define W_Remove ORIG(0x0048caa0, u32(__thiscall *)(u8 *, u8 *))
#define W_RemoveTarget ORIG(0x0048ca50, u32(__thiscall *)(u8 *, u8 *))
#define W_ClearAll ORIG(0x0048caf0, void(__fastcall *)(u8 *))
#define R_Clear ORIG(0x0048cb20, void(__fastcall *)(u8 *P32 *))
#define O_ctor ORIG(0x0048c880, u32(__fastcall *)(u8 *))
#define O_dtor ORIG(0x0048c960, void(__fastcall *)(u8 *))

static void ddel(u8 *o) { ((void(__thiscall *)(u8 *, u32))VT(o)[0])(o, 1); }

/* ---- buckets */
u8 *__thiscall ObjectBucket_Append(u8 *b, u8 *o) {   /* 00486b30 */
  if (!o) return o;
  PTR(o, 0x10) = 0;
  if (!PTR(b, 0x14)) { PTR(b, 0x14) = o; PTR(b, 0x10) = o; return o; }
  PTR(PTR(b, 0x14), 0x10) = o;
  PTR(b, 0x14) = o;
  return o;
}
void __thiscall ObjectBucket_Unlink(u8 *b, u8 *prev, u8 *o) {   /* 00486b60 */
  if (PTR(b, 0x10) == o) PTR(b, 0x10) = PTR(o, 0x10);
  if (PTR(b, 0x14) == o) PTR(b, 0x14) = prev;
  if (prev) PTR(prev, 0x10) = PTR(o, 0x10);
  PTR(o, 0x10) = 0;
}
void __fastcall ObjectBucket_DeleteAll(u8 *b) {   /* 00486ba0 */
  for (u8 *o = PTR(b, 0x10); o;) { u8 *n = PTR(o, 0x10); ddel(o); o = n; }
  PTR(b, 0x14) = 0; PTR(b, 0x10) = 0;
}
void __fastcall ObjectBucket_UnlinkAll(u8 *b) {   /* 00486bd0 */
  for (u8 *o = PTR(b, 0x10); o;) { u8 *n = PTR(o, 0x10); B_Unlink(b, 0, o); o = n; }
  PTR(b, 0x14) = 0; PTR(b, 0x10) = 0;
}
u8 __thiscall ObjectBucket_RemoveAndDelete(u8 *b, u8 *obj) {   /* 00486c00 */
  u8 *prev = 0;
  for (u8 *o = PTR(b, 0x10); o; prev = o, o = PTR(o, 0x10))
    if (obj == o) { B_Unlink(b, prev, o); ddel(o); return 1; }
  return 0;
}
u8 __thiscall ObjectBucket_Remove(u8 *b, u8 *obj) {   /* 00486c40 */
  u8 *prev = 0;
  for (u8 *o = PTR(b, 0x10); o; prev = o, o = PTR(o, 0x10))
    if (o == obj) { B_Unlink(b, prev, o); return 1; }
  return 0;
}
/* 00486cc0: update each object (g_UpdateCount counts them); one that
   returns 0 and reports itself dead is unlinked and deleted */
void __fastcall ObjectBucket_UpdateAll(u8 *b) {
  u8 *prev = 0, *o = 0;
  for (;;) {
    o = o ? PTR(o, 0x10) : PTR(b, 0x10);
    if (!o) return;
    g_UpdateCount++;
    void *P32 *vt = VT(o);
    if (!(u8)((u32(__fastcall *)(u8 *))vt[2])(o) && ((u32(__fastcall *)(u8 *))vt[3])(o)) {
      B_Unlink(b, prev, o);
      ((void(__thiscall *)(u8 *, u32))vt[0])(o, 1);
      o = prev;
      continue;
    }
    prev = o;
  }
}
void __fastcall ObjectBucket_dtor(u8 *b) { B_DeleteAll(b); }   /* 00486b20 */

/* ---- lists */
u8 *__thiscall ObjectList_FindBucket(u8 *l, const char *key) {   /* 00486a90: 8-byte name compare */
  u8 *b = PTR(l, 0);
  for (; b; b = PTR(b, 0xc))
    if (I32(b, 0) == I32(key, 0) && I32(b, 4) == I32(key, 4)) break;
  return b;
}
void __thiscall ObjectList_AppendBucket(u8 *l, u8 *b) {   /* 00486870 */
  if (!b) return;
  PTR(b, 0xc) = 0;
  if (!PTR(l, 4)) { PTR(l, 4) = b; PTR(l, 0) = b; return; }
  PTR(PTR(l, 4), 0xc) = b;
  PTR(l, 4) = b;
}
void __thiscall ObjectList_UnlinkBucket(u8 *l, u8 *prev, u8 *b) {   /* 004867d0 */
  if (PTR(l, 0) == b) PTR(l, 0) = PTR(b, 0xc);
  if (PTR(l, 4) == b) PTR(l, 4) = prev;
  if (prev) PTR(prev, 0xc) = PTR(b, 0xc);
}
u8 *__thiscall ObjectList_GetBucket(u8 *l, const char *key) {   /* 00486800 */
  u8 *b = L_FindBucket(l, key);
  if (b) return b;
  b = op_new(0x18);
  if (!b) return 0;
  I32(b, 0) = 0; I32(b, 4) = 0; U8(b, 8) = 0;
  crt_strncpy((char *)b, key, 8);
  U8(b, 8) = 0;
  PTR(b, 0xc) = 0; PTR(b, 0x14) = 0; PTR(b, 0x10) = 0;
  L_AppendBucket(l, b);
  return b;
}
void __fastcall ObjectList_Init(u8 *l) {   /* 00486760: the default bucket (name at 0x4a7ef8) */
  PTR(l, 0) = 0; PTR(l, 4) = 0;
  u8 *b = L_GetBucket(l, (const char *)0x004a7ef8);
  PTR(l, 4) = b; PTR(l, 0) = b;
}
u8 *__fastcall ObjectList_ctor(u8 *l) { L_Init(l); return l; }   /* 00486790 */
/* 004867b0: into the first bucket; al = added, the rest of eax the
   object's upper bytes as the original leaves them */
u32 __thiscall ObjectList_Add(u8 *l, u8 *o) {
  u8 *b = PTR(l, 0);
  if (!b || !o) return 0;
  u32 r = (u32)B_Append(b, o);
  return (r & ~0xffu) | (r != 0);
}
u32 __fastcall ObjectList_Count(u8 *l) {   /* 004868a0 */
  u8 *P32 c = 0; u32 n = 0;
  for (;;) {
    if (c && PTR(c, 0x10)) { n++; c = PTR(c, 0x10); continue; }
    if (!L_Next(l, &c)) return n;
    n++;
  }
}
u8 __thiscall ObjectList_RemoveBucket(u8 *l, u8 *b) {   /* 004868f0 */
  if (!b) return 0;
  u8 *prev = 0;
  for (u8 *e = PTR(l, 0); e; prev = e, e = PTR(e, 0xc))
    if (e == b) { L_UnlinkBucket(l, prev, e); return 1; }
  return 0;
}
void __fastcall ObjectList_Clear(u8 *l) {   /* 00486930 (also the dtor, 004867a0) */
  if (PTR(l, 0)) {
    u8 *n;
    do {
      u8 *b = PTR(l, 0);
      /* (the original takes the next bucket before the dtor; but deleting a
         bucket's objects can unlink and free later buckets (the terrain's
         TERRnnnn cells, on the exit-time clear): the next one is taken after) */
      if (b) { B_dtor(b); n = PTR(b, 0xc); op_delete(b); }
      else n = 0;
      PTR(l, 0) = n;
    } while (n);
  }
  PTR(l, 4) = 0; PTR(l, 0) = 0;
}
u8 __thiscall ObjectList_RemoveAndDelete(u8 *l, u8 *o) {   /* 00486970 */
  for (u8 *b = PTR(l, 0); b; b = PTR(b, 0xc)) if (B_RemoveAndDelete(b, o)) return 1;
  return 0;
}
u8 __thiscall ObjectList_RemoveObject(u8 *l, u8 *o) {   /* 004869a0 */
  for (u8 *b = PTR(l, 0); b; b = PTR(b, 0xc)) if (B_Remove(b, o)) return 1;
  return 0;
}
/* 00486a40: the object after *cur across buckets (first one for 0) */
u8 *__thiscall ObjectList_Next(u8 *l, u8 *P32 *cur) {
  u8 *c = *cur, *r = c;
  if (c && (r = PTR(c, 0x10)) != 0) { *cur = r; return r; }
  u8 *b = PTR(l, 0);
  if (c) {
    if (!b) { *cur = r; return r; }
    for (;;) { u8 *t = PTR(b, 0x14); b = PTR(b, 0xc); if (t == c || !b) break; }
  }
  for (; b; b = PTR(b, 0xc)) if ((r = PTR(b, 0x10)) != 0) break;
  *cur = r;
  return r;
}
u8 *__thiscall ObjectList_FindByName(u8 *l, const char *name) {   /* 004869d0: object name at +4 */
  char key[12];
  crt_strncpy(key, name, 8);
  key[8] = 0;
  u8 *P32 c = 0;
  for (;;) {
    if (c && PTR(c, 0x10)) c = PTR(c, 0x10);
    else if (!L_Next(l, &c)) return c;
    if (I32(c, 4) == I32(key, 0) && I32(c, 8) == I32(key, 4)) return c;
  }
}
/* 00486ac0 (port name): the bucket holding o; the first bucket for 0 */
u8 *__thiscall ObjectList_FindBucketOf(u8 *l, u8 *obj) {
  u8 *b = PTR(l, 0), *o = 0;
  if (!obj) return b;
  while (b) {
    if (o) { if (obj == o) return b; o = PTR(o, 0x10); }
    else o = PTR(b, 0x10);
    if (!o) b = PTR(b, 0xc);
  }
  return 0;
}
void __fastcall ObjectList_UpdateAll(u8 *l) { g_UpdateCount = 0; B_UpdateAll(PTR(l, 0)); }   /* 00486b00: first bucket only */

/* ---- the object base */
/* 0048c880: clears +0x20..+0x30 and copies the identity rows (0x4b1908);
   eax is left holding the last row's first word */
u32 __fastcall Object_ctor(u8 *o) {
  I32(o, 0x20) = 0; I32(o, 0x24) = 0; I32(o, 0x30) = 0; I32(o, 0x2c) = 0; I32(o, 0x28) = 0;
  for (int i = 0; i < 9; i++) I32(o, 0x34 + 4 * i) = I32(0x004b1908, 4 * i + (i / 3) * 4);
  return (u32)I32(0x004b1928, 0);
}
u32 __thiscall Object_InitWithType(u8 *o, u32 type) { O_ctor(o); I32(o, 0x24) = (s32)type; return type; }   /* 0048c8e0 */
u32 __fastcall SpaceObject_GetType(u8 *o) { return (u32)I32(o, 0x24); }   /* 0048c900 */
/* 0048c920: the appearance's update (vt 4) and, unless paused, vt 5 */
u8 __fastcall SpaceObject_Update(u8 *o) {
  u8 *a = PTR(o, 0x20);
  if (!a) return 1;
  if (!((u32(__fastcall *)(u8 *))VT(a)[4])(a)) return 0;
  if (!g_UpdatePaused) { a = PTR(o, 0x20); ((void(__fastcall *)(u8 *))VT(a)[5])(a); }
  return 1;
}
u32 __fastcall SpaceObject_TargetClass(u8 *o) { (void)o; return 1; }   /* 0048c950 */
void __fastcall Object_dtor(u8 *o) {   /* 0048c960 */
  I32(o, 0) = 0x0049b460;
  u8 *a = PTR(o, 0x20);
  if (a) { ddel(a); PTR(o, 0x20) = 0; }
  W_RemoveTarget(g_WatchList, o);
  Resource_dtor(o);
}
u8 *__thiscall SpaceObject_DeletingDtor(u8 *o, u32 flags) {   /* 00408560 */
  O_dtor(o);
  if (flags & 1) op_delete(o);
  return o;
}
s32 *__thiscall SpaceObject_GetVelocity(u8 *o, s32 *out) { (void)o; out[0] = 0; out[1] = 0; out[2] = 0; return out; }   /* 0048c9a0 */
/* 00424ff0: the appearance's vt 5, then the orientation rotated */
u32 __thiscall Object_RotatePRY(u8 *o, s32 p, s32 r, s32 y) {
  u8 *a = PTR(o, 0x20);
  if (a) ((void(__fastcall *)(u8 *))VT(a)[5])(a);
  return Matrix3_RotatePRY((s32 *)(o + 0x34), &p, &r, &y);
}
u8 *__cdecl Object_Spawn(const char *name) { return TypeRegistry_Spawn((void *)0x004ab360, name, 1); }   /* 00434ec0 */

/* ---- the watch list */
void __thiscall WatchList_Init(u8 *w, s32 cap) { I32(w, 4) = cap; PTR(w, 8) = Mem_Alloc((u32)cap << 2); }   /* 0048c9e0 */
void __fastcall WatchList_Free(u8 *w) { W_ClearAll(w); Mem_Free(PTR(w, 8)); PTR(w, 8) = 0; }   /* 0048ca00 */
u8 *__thiscall WatchList_Add(u8 *w, u8 *ref) {   /* 0048ca20 */
  s32 n = I32(w, 0);
  if (I32(w, 4) <= n) return (u8 *)FatalError((const char *)0x004a8034);   /* eax: what FatalError left */
  ((u8 *P32 *)PTR(w, 8))[n] = ref;
  I32(w, 0) = n + 1;
  return ref;
}
u32 __thiscall WatchList_RemoveTarget(u8 *w, u8 *obj) {   /* 0048ca50: clears every ref to obj */
  u32 removed = 0;
  if (!obj) return 0;
  s32 i = 0;
  while (I32(w, 0) > i) {
    u8 *P32 *a = (u8 *P32 *)PTR(w, 8), *P32 *ref = (u8 *P32 *)a[i];
    if (*ref == obj) {
      removed++;
      *ref = 0;
      s32 n = --I32(w, 0);
      a[i] = a[n];
    } else i++;
  }
  return removed;
}
u32 __thiscall WatchList_Remove(u8 *w, u8 *ref) {   /* 0048caa0 */
  u8 *P32 *a = (u8 *P32 *)PTR(w, 8);
  for (s32 i = 0; i < I32(w, 0); i++)
    if (a[i] == ref) {
      *(u8 *P32 *)a[i] = 0;
      s32 n = --I32(w, 0);
      a = (u8 *P32 *)PTR(w, 8);
      a[i] = a[n];
      return 1;
    }
  return 0;
}
void __fastcall WatchList_ClearAll(u8 *w) {   /* 0048caf0 */
  for (s32 i = 0; I32(w, 0) > i; i++) { u8 *P32 *r = ((u8 *P32 *P32 *)PTR(w, 8))[i]; if (r) *r = 0; }
  I32(w, 0) = 0;
}
void __fastcall ObjRef_Clear(u8 *P32 *ref) { if (*ref) { W_Remove(g_WatchList, (u8 *)ref); *ref = 0; } }   /* 0048cb20 */
u8 *__thiscall ObjRef_Set(u8 *P32 *ref, u8 *o) {   /* 0048cb40 */
  R_Clear(ref);
  *ref = o;
  if (!o) return 0;
  return W_Add(g_WatchList, (u8 *)ref);
}

/* 0048ceb0: a registry entry (0x10: vtable 0x49d9dc, +8 the item, +0xc the
   flag byte as a word, +0xe 0) appended to the registry's list */
u32 __thiscall TypeRegistry_Add(u8 *reg, u8 *item, u32 flag) {
  u8 *e = op_new(0x10);
  if (e) {
    I32(e, 0) = 0x0049bd2c; I32(e, 4) = 0; I32(e, 0) = 0x0049d9dc;
    PTR(e, 8) = item; I16(e, 0xc) = 1; I16(e, 0xe) = 0;
  }
  I16(e, 0xc) = (s16)(u8)flag;
  return List_Append(reg, e);
}

const Hook objcore_hooks[] = {
  {0x00486b30, (void *)ObjectBucket_Append, "ObjectBucket_Append"}, {0x00486b60, (void *)ObjectBucket_Unlink, "ObjectBucket_Unlink"},
  {0x00486ba0, (void *)ObjectBucket_DeleteAll, "ObjectBucket_DeleteAll"}, {0x00486bd0, (void *)ObjectBucket_UnlinkAll, "ObjectBucket_UnlinkAll"},
  {0x00486c00, (void *)ObjectBucket_RemoveAndDelete, "ObjectBucket_RemoveAndDelete"}, {0x00486c40, (void *)ObjectBucket_Remove, "ObjectBucket_Remove"},
  {0x00486cc0, (void *)ObjectBucket_UpdateAll, "ObjectBucket_UpdateAll"},
  {0x00486a90, (void *)ObjectList_FindBucket, "ObjectList_FindBucket"}, {0x00486870, (void *)ObjectList_AppendBucket, "ObjectList_AppendBucket"},
  {0x004867d0, (void *)ObjectList_UnlinkBucket, "ObjectList_UnlinkBucket"}, {0x00486800, (void *)ObjectList_GetBucket, "ObjectList_GetBucket"},
  {0x00486760, (void *)ObjectList_Init, "ObjectList_Init"}, {0x00486790, (void *)ObjectList_ctor, "ObjectList_ctor"},
  {0x004867b0, (void *)ObjectList_Add, "ObjectList_Add"}, {0x004868a0, (void *)ObjectList_Count, "ObjectList_Count"},
  {0x004868f0, (void *)ObjectList_RemoveBucket, "ObjectList_RemoveBucket"}, {0x00486930, (void *)ObjectList_Clear, "ObjectList_Clear"},
  {0x00486970, (void *)ObjectList_RemoveAndDelete, "ObjectList_RemoveAndDelete"}, {0x004869a0, (void *)ObjectList_RemoveObject, "ObjectList_RemoveObject"},
  {0x00486a40, (void *)ObjectList_Next, "ObjectList_Next"}, {0x004869d0, (void *)ObjectList_FindByName, "ObjectList_FindByName"},
  {0x00486ac0, (void *)ObjectList_FindBucketOf, "FUN_00486ac0"}, {0x00486b00, (void *)ObjectList_UpdateAll, "ObjectList_UpdateAll"},
  {0x0048c880, (void *)Object_ctor, "Object_ctor"}, {0x0048c8e0, (void *)Object_InitWithType, "Object_InitWithType"},
  {0x0048c900, (void *)SpaceObject_GetType, "SpaceObject_GetType"}, {0x0048c920, (void *)SpaceObject_Update, "SpaceObject_Update"},
  {0x0048c950, (void *)SpaceObject_TargetClass, "SpaceObject_TargetClass"}, {0x0048c960, (void *)Object_dtor, "Object_dtor"},
  {0x00408560, (void *)SpaceObject_DeletingDtor, "SpaceObject_DeletingDtor"}, {0x0048c9a0, (void *)SpaceObject_GetVelocity, "SpaceObject_GetVelocity"},
  {0x00424ff0, (void *)Object_RotatePRY, "Object_RotatePRY"}, {0x00434ec0, (void *)Object_Spawn, "Object_Spawn"},
  {0x0048c9e0, (void *)WatchList_Init, "WatchList_Init"}, {0x0048ca00, (void *)WatchList_Free, "WatchList_Free"},
  {0x0048ca20, (void *)WatchList_Add, "WatchList_Add"}, {0x0048ca50, (void *)WatchList_RemoveTarget, "WatchList_RemoveTarget"},
  {0x0048caa0, (void *)WatchList_Remove, "WatchList_Remove"}, {0x0048caf0, (void *)WatchList_ClearAll, "WatchList_ClearAll"},
  {0x0048cb20, (void *)ObjRef_Clear, "ObjRef_Clear"}, {0x0048cb40, (void *)ObjRef_Set, "ObjRef_Set"},
  {0x0048ceb0, (void *)TypeRegistry_Add, "TypeRegistry_Add"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early): random lists, buckets, objects and watch lists
   in a per-side arena; one random operation on both; arena (pointers as
   offsets), return value, call log and globals compared. */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define NB 6
#define NO 24
#define NR 16
typedef struct {
  u8 list[2][8]; u8 bkt[NB][0x18]; u8 obj[NO][0x60]; u8 appr[4][0x10];
  u8 *P32 refs[NR]; u8 *P32 warr[NR + 2]; u8 wl[12]; u8 heap[0x400]; s32 vec[4];
} OSide;
static OSide g_os[2];
static int g_oside;
static u32 g_olog[2][256], g_oln[2];
static void olog(u32 v) { if (g_oln[g_oside] < 256) g_olog[g_oside][g_oln[g_oside]] = v; g_oln[g_oside]++; }
static u32 ooff(const void *p) {
  const u8 *b = (const u8 *)&g_os[g_oside];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(OSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static u32 g_oheap[2], g_ofail;
static u8 g_upd[NO], g_dead[NO], g_apr4;
static u8 *__cdecl orec_new(u32 n) {
  olog(0x100); olog(n);
  if (g_ofail) return 0;
  u32 at = (g_oheap[g_oside] + 3) & ~3u;
  if (at + n > sizeof g_os[0].heap) return 0;
  g_oheap[g_oside] = at + n;
  return g_os[g_oside].heap + at;
}
static void __cdecl orec_delete(void *p) { olog(0x110); olog(ooff(p)); }
static u8 *__cdecl orec_alloc(u32 n) { olog(0x120); olog(n); return g_ofail ? 0 : (u8 *)g_os[g_oside].warr; }
static void __cdecl orec_free(void *p) { olog(0x130); olog(ooff(p)); }
static u32 __cdecl orec_fatal(const char *m) { olog(0x140); olog((u32)m); return 0x4321; }
static u32 __thiscall orec_append(u8 *l, u8 *e) { olog(0x150); olog(ooff(l)); olog(ooff(e)); return 0x1234; }
static u8 *__thiscall orec_spawn(void *r, const char *n, u32 k) { olog(0x160); olog((u32)r); olog((u32)n); olog(k); return (u8 *)0x777; }
static u32 __thiscall orec_rot(s32 *m, s32 *p, s32 *r, s32 *y) { olog(0x170); olog(ooff(m)); olog((u32)*p); olog((u32)*r); olog((u32)*y); return 0x55; }
static void __fastcall orec_resdtor(u8 *o) { olog(0x180); olog(ooff(o)); }
static int oidx(u8 *o) { return (int)((o - g_os[g_oside].obj[0]) / 0x60); }
static void __thiscall ovt_ddel(u8 *o, u32 f) { olog(0x200); olog(ooff(o)); olog(f); }
static u32 __fastcall ovt_draw(u8 *o) { olog(0x210); olog(ooff(o)); return 0; }
static u32 __fastcall ovt_upd(u8 *o) { olog(0x220); olog(ooff(o)); return 0x12345600u | g_upd[oidx(o) % NO]; }
static u32 __fastcall ovt_dead(u8 *o) { olog(0x230); olog(ooff(o)); return g_dead[oidx(o) % NO]; }
static void *g_ovt2[8] = {(void *)ovt_ddel, (void *)ovt_draw, (void *)ovt_upd, (void *)ovt_dead};
static u32 __fastcall avt_4(u8 *a) { olog(0x300); olog(ooff(a)); return g_apr4; }
static void __fastcall avt_5(u8 *a) { olog(0x310); olog(ooff(a)); }
static void *g_avt[8] = {(void *)ovt_ddel, 0, 0, 0, (void *)avt_4, (void *)avt_5};

static void o_build(OSide *s) {
  rng_fill(s, sizeof(OSide));
  static const char *names[4] = {"default", "aster", "fighter", "capship"};
  int used = 0;
  for (int l = 0; l < 2; l++) {
    int nb = fr(0, 3);
    u8 *prevb = 0;
    PTR(s->list[l], 0) = PTR(s->list[l], 4) = 0;
    for (int bi = 0; bi < nb && used < NB; bi++) {
      u8 *b = s->bkt[used++];
      const char *n = names[fr(0, 3)];
      for (int k = 0; k < 8; k++) b[k] = 0;
      for (int k = 0; k < 8 && n[k]; k++) b[k] = (u8)n[k];
      b[8] = 0;
      PTR(b, 0xc) = 0; PTR(b, 0x10) = PTR(b, 0x14) = 0;
      if (prevb) PTR(prevb, 0xc) = b; else PTR(s->list[l], 0) = b;
      PTR(s->list[l], 4) = b; prevb = b;
    }
  }
  for (int b = used; b < NB; b++) { PTR(s->bkt[b], 0xc) = 0; PTR(s->bkt[b], 0x10) = PTR(s->bkt[b], 0x14) = 0; }
  for (int i = 0; i < NO; i++) {
    u8 *o = s->obj[i];
    *(void *P32 *P32 *)o = g_ovt2;
    PTR(o, 0x10) = 0;
    static const char *on[4] = {"astroid1", "arrow", "hellcat", "x"};
    const char *n = on[fr(0, 3)];
    for (int k = 0; k < 8; k++) o[4 + k] = 0;
    for (int k = 0; k < 8 && n[k]; k++) o[4 + k] = (u8)n[k];
    int k = fr(0, 2);
    PTR(o, 0x20) = k == 0 ? 0 : s->appr[fr(0, 3)];
    if (fr(0, 2) && used) {   /* into a random used bucket */
      u8 *b = s->bkt[fr(0, used - 1)];
      if (PTR(b, 0x14)) PTR(PTR(b, 0x14), 0x10) = o; else PTR(b, 0x10) = o;
      PTR(b, 0x14) = o;
    }
  }
  for (int i = 0; i < 4; i++) *(void *P32 *P32 *)s->appr[i] = g_avt;
  for (int i = 0; i < NR; i++) s->refs[i] = fr(0, 2) ? s->obj[fr(0, NO - 1)] : 0;
  int n = 0;
  for (int i = 0; i < NR; i++) if (s->refs[i] && fr(0, 3)) s->warr[n++] = (u8 *)&s->refs[i];
  I32(s->wl, 0) = n; I32(s->wl, 4) = fr(0, 3) ? NR : n; PTR(s->wl, 8) = (u8 *)s->warr;
}
static void o_copy(void) {
  const u8 *a = (const u8 *)&g_os[0]; u8 *b = (u8 *)&g_os[1];
  for (u32 i = 0; i + 4 <= sizeof(OSide); i += 4) {
    u32 v = *(const u32 *)(a + i);
    if (v >= (u32)a && v < (u32)a + sizeof(OSide)) v = v - (u32)a + (u32)b;
    *(u32 *)(b + i) = v;
  }
}
static int o_diff(void) {
  const u8 *x = (const u8 *)&g_os[0], *y = (const u8 *)&g_os[1];
  for (u32 i = 0; i + 4 <= sizeof(OSide); i += 4) {
    u32 a = *(const u32 *)(x + i), b = *(const u32 *)(y + i);
    if (a == b) continue;
    if (a >= (u32)x && a < (u32)x + sizeof(OSide) && a - (u32)x == b - (u32)y) continue;
    return (int)i + 1;
  }
  return 0;
}
#define NOP 41
static u32 o_call(int op, int s, OSide *S, u32 a0, u32 a1, u32 a2) {
  u8 *L = S->list[a0 & 1], *B = S->bkt[a0 % NB], *O = S->obj[a1 % NO], *P = (a2 & 0x80) ? 0 : S->obj[a2 % NO];
  u8 *Ox = (a1 & 0x40) ? 0 : O, *Bx = (a2 & 0x40) ? 0 : S->bkt[a2 % NB];
  u8 **R = &S->refs[a1 % NR], *W = S->wl;
  static const char *keys[4] = {"default\0", "aster\0\0\0", "fighter\0", "nothere\0"};
  static const char *names[4] = {"astroid1", "arrow", "hellcat", "nobody"};
  const char *K = keys[a2 & 3], *N = names[a2 & 3];
#define O1(a, T, f, ...) (s ? (u32)f(__VA_ARGS__) : (u32)ORIG(a, T)(__VA_ARGS__))
#define V1(a, T, f, ...) do { if (s) f(__VA_ARGS__); else ORIG(a, T)(__VA_ARGS__); } while (0)
  switch (op) {
    case 0: V1(0x00486760, void(__fastcall *)(u8 *), ObjectList_Init, L); return 0;
    case 1: return 0xff & O1(0x004867b0, u32(__thiscall *)(u8 *, u8 *), ObjectList_Add, L, Ox);   /* upper bytes: the object address */
    case 2: V1(0x004867d0, void(__thiscall *)(u8 *, u8 *, u8 *), ObjectList_UnlinkBucket, L, Bx, B); return 0;
    case 3: return ooff((u8 *)O1(0x00486800, u8 *(__thiscall *)(u8 *, const char *), ObjectList_GetBucket, L, K));
    case 4: V1(0x00486870, void(__thiscall *)(u8 *, u8 *), ObjectList_AppendBucket, L, (a2 & 1) ? 0 : B); return 0;
    case 5: return O1(0x004868a0, u32(__fastcall *)(u8 *), ObjectList_Count, L);
    case 6: return 0xff & O1(0x004868f0, u8(__thiscall *)(u8 *, u8 *), ObjectList_RemoveBucket, L, Bx);
    case 7: V1(0x00486930, void(__fastcall *)(u8 *), ObjectList_Clear, L); return 0;
    case 8: return 0xff & O1(0x00486970, u8(__thiscall *)(u8 *, u8 *), ObjectList_RemoveAndDelete, L, Ox);
    case 9: return 0xff & O1(0x004869a0, u8(__thiscall *)(u8 *, u8 *), ObjectList_RemoveObject, L, Ox);
    case 10: return ooff((u8 *)O1(0x004869d0, u8 *(__thiscall *)(u8 *, const char *), ObjectList_FindByName, L, N));
    case 11: { u8 *c = Ox; u32 r = ooff((u8 *)O1(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *), ObjectList_Next, L, &c)); return r ^ (ooff(c) * 3); }
    case 12: return ooff((u8 *)O1(0x00486a90, u8 *(__thiscall *)(u8 *, const char *), ObjectList_FindBucket, L, K));
    case 13: return ooff((u8 *)O1(0x00486ac0, u8 *(__thiscall *)(u8 *, u8 *), ObjectList_FindBucketOf, L, Ox));
    case 14: if (!PTR(L, 0)) return 0;   /* the original faults on a list with no bucket */
      V1(0x00486b00, void(__fastcall *)(u8 *), ObjectList_UpdateAll, L); return 0;
    case 15: return ooff((u8 *)O1(0x00486b30, u8 *(__thiscall *)(u8 *, u8 *), ObjectBucket_Append, B, Ox));
    case 16: V1(0x00486b60, void(__thiscall *)(u8 *, u8 *, u8 *), ObjectBucket_Unlink, B, P, O); return 0;
    case 17: V1(0x00486ba0, void(__fastcall *)(u8 *), ObjectBucket_DeleteAll, B); return 0;
    case 18: V1(0x00486bd0, void(__fastcall *)(u8 *), ObjectBucket_UnlinkAll, B); return 0;
    case 19: return 0xff & O1(0x00486c00, u8(__thiscall *)(u8 *, u8 *), ObjectBucket_RemoveAndDelete, B, Ox);
    case 20: return 0xff & O1(0x00486c40, u8(__thiscall *)(u8 *, u8 *), ObjectBucket_Remove, B, Ox);
    case 21: V1(0x00486cc0, void(__fastcall *)(u8 *), ObjectBucket_UpdateAll, B); return 0;
    case 22: return O1(0x0048c880, u32(__fastcall *)(u8 *), Object_ctor, O);
    case 23: return O1(0x0048c8e0, u32(__thiscall *)(u8 *, u32), Object_InitWithType, O, a2);
    case 24: return O1(0x0048c900, u32(__fastcall *)(u8 *), SpaceObject_GetType, O);
    case 25: return 0xff & O1(0x0048c920, u8(__fastcall *)(u8 *), SpaceObject_Update, O);
    case 26: return O1(0x0048c950, u32(__fastcall *)(u8 *), SpaceObject_TargetClass, O);
    case 27: V1(0x0048c960, void(__fastcall *)(u8 *), Object_dtor, O); return 0;
    case 28: return ooff((u8 *)O1(0x00408560, u8 *(__thiscall *)(u8 *, u32), SpaceObject_DeletingDtor, O, a2));
    case 29: return ooff((u8 *)O1(0x0048c9a0, s32 *(__thiscall *)(u8 *, s32 *), SpaceObject_GetVelocity, O, S->vec));
    case 30: return O1(0x00424ff0, u32(__thiscall *)(u8 *, s32, s32, s32), Object_RotatePRY, O, (s32)a0, (s32)a1, (s32)a2);
    case 31: return O1(0x00434ec0, u8 *(__cdecl *)(const char *), Object_Spawn, N);
    case 32: V1(0x0048c9e0, void(__thiscall *)(u8 *, s32), WatchList_Init, W, (s32)(a2 % 20)); return 0;
    case 33: V1(0x0048ca00, void(__fastcall *)(u8 *), WatchList_Free, W); return 0;
    case 34: return ooff((u8 *)O1(0x0048ca20, u8 *(__thiscall *)(u8 *, u8 *), WatchList_Add, W, (u8 *)R));
    case 35: return O1(0x0048ca50, u32(__thiscall *)(u8 *, u8 *), WatchList_RemoveTarget, W, Ox);
    case 36: return O1(0x0048caa0, u32(__thiscall *)(u8 *, u8 *), WatchList_Remove, W, (u8 *)R);
    case 37: V1(0x0048caf0, void(__fastcall *)(u8 *), WatchList_ClearAll, W); return 0;
    case 38: V1(0x0048cb20, void(__fastcall *)(u8 *P32 *), ObjRef_Clear, R); return 0;
    case 39: return ooff((u8 *)O1(0x0048cb40, u8 *(__thiscall *)(u8 *P32 *, u8 *), ObjRef_Set, R, Ox));
    case 40: return O1(0x0048ceb0, u32(__thiscall *)(u8 *, u8 *, u32), TypeRegistry_Add, L, O, a2);
  }
  return 0;
}
static int t_olists(void) {
  static const u32 at[10] = {0x491080, 0x490810, 0x480b0b, 0x480c92, 0x4702b0, 0x4704a0, 0x4553d0, 0x46e750, 0x486f70, 0};
  static void *const fn[9] = {(void *)orec_new, (void *)orec_delete, (void *)orec_alloc, (void *)orec_free, (void *)orec_fatal,
                              (void *)orec_append, (void *)orec_spawn, (void *)orec_rot, (void *)orec_resdtor};
  u8 sv[9][5], wsave[12];
  for (int i = 0; i < 12; i++) wsave[i] = g_WatchList[i];
  s32 ucnt = g_UpdateCount; u8 paused = g_UpdatePaused;
  /* Resource_dtor is a hook of ours (rmisc.c): redirect it to a recorder too */
  for (int i = 0; i < 9; i++) port_redirect(at[i], fn[i], sv[i]);
  int bad = 0; static u32 cnt[NOP];
  for (int it = 0; it < 40000; it++) {
    int op = it % NOP;
    o_build(&g_os[0]);
    g_ofail = op != 40 && fr(0, 9) == 0;   /* TypeRegistry_Add writes through a failed allocation */
    for (int i = 0; i < NO; i++) { g_upd[i] = (u8)(fr(0, 2) ? 1 : 0); g_dead[i] = (u8)fr(0, 1); }
    g_apr4 = (u8)fr(0, 1);
    u32 a0 = rng_next(), a1 = rng_next(), a2 = rng_next();
    u32 r[2], uc[2], gw[2][3];
    o_copy();
    for (int s = 0; s < 2; s++) {
      g_oside = s; g_oln[s] = 0; g_oheap[s] = 0;
      OSide *S = &g_os[s];
      for (int i = 0; i < 12; i++) g_WatchList[i] = S->wl[i];
      g_UpdateCount = 5; g_UpdatePaused = (u8)(a0 >> 8 & 1);
      if (!s) port_set_hooks(objcore_hooks, 0);
      r[s] = o_call(op, s, S, a0, a1, a2);
      if (!s) port_set_hooks(objcore_hooks, 1);
      uc[s] = (u32)g_UpdateCount;
      for (int i = 0; i < 3; i++) gw[s][i] = ooff((u8 *)I32(g_WatchList, 4 * i));
      gw[s][1] = (u32)I32(g_WatchList, 0) * 7 + (u32)I32(g_WatchList, 4);
    }
    int ld = g_oln[0] != g_oln[1];
    for (u32 i = 0; !ld && i < g_oln[0] && i < 256; i++) ld = g_olog[0][i] != g_olog[1][i];
    int d = o_diff() || ld || r[0] != r[1] || uc[0] != uc[1] || gw[0][1] != gw[1][1] || gw[0][2] != gw[1][2];
    cnt[op]++;
    if (d && bad < 8) log_fmt("  op %d step %d: byte %d log %d ret %x/%x upd %u/%u\n", op, it, o_diff(), ld, r[0], r[1], uc[0], uc[1]);
    bad += d;
  }
  for (int i = 0; i < 9; i++) port_redirect(at[i], 0, sv[i]);
  for (int i = 0; i < 12; i++) g_WatchList[i] = wsave[i];
  g_UpdateCount = ucnt; g_UpdatePaused = paused;
  return bad;
}
const Test objcore_tests[] = {{"object lists / refs", t_olists}, {0}};
#else
const Test objcore_tests[] = {{0}};
#endif
