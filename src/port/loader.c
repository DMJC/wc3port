/* Appearance loaders (FORM REAL / APPR files): Appearance_Load, the
   PolyAppr readers, texture sets, bitmaps. Ported from the assembly.

   Test (late, needs the archives open): load real model files through
   the whole original code (port_hooks_swap) and through the port, with
   every allocator (operator new / delete, Mem_Alloc / Mem_Free) pointed
   at one fixed arena, and compare the arenas byte for byte. */
#include "../port.h"
#include "../win32.h"
#ifndef MEM_COMMIT
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#endif

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))

#define FindForm(f, id) ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))(f, id, 0)
#define FindChunk(f, id) ORIG(0x00483830, s32(__thiscall *)(u8 *, u32, u32))(f, id, 0)
#define EnterForm(f) ORIG(0x00483710, s32(__fastcall *)(u8 *))(f)
#define ExitForm(f) ORIG(0x00483950, s32(__fastcall *)(u8 *))(f)
#define Fatal(m) ORIG(0x004702b0, void(__cdecl *)(const void *))(m)
#define op_new(n) ORIG(0x00491080, u8 *(__cdecl *)(u32))(n)
#define op_delete(p) ORIG(0x00490810, void(__cdecl *)(void *))(p)
#define Mem_Free(p) ORIG(0x00480c92, void(__cdecl *)(void *))(p)
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define CALL1(a, o, x) ORIG(a, s32(__thiscall *)(u8 *, void *))(o, x)
#define CALL2(a, o, x, y) ORIG(a, s32(__thiscall *)(u8 *, void *, void *))(o, x, y)
#define CALL0(a, o) ORIG(a, u32(__fastcall *)(u8 *))(o)

/* 00487b10: the appearance base fields; +4 0x3200 */
void __fastcall Appearance_InitBase(u8 *a) {
  U16(a, 0x18) = 0; I32(a, 0xc) = 0; U16(a, 0xa) = 0; I32(a, 0x28) = 0; I32(a, 0x84) = 0; U8(a, 8) = 0;
  U8(a, 0x88) = 0; I32(a, 4) = 0x3200;
}
/* 00463f00: a TextureSet's fields */
u8 *__fastcall TextureSet_Clear(u8 *t) { U16(t, 0) = 0; I32(t, 8) = 0; U16(t, 2) = 0; I32(t, 0xc) = 0; U16(t, 4) = 0; return t; }
/* 00463f20 */
u8 *__fastcall MeshAppr_ctor(u8 *a) {
  I32(a, 0) = 0x0049c680; I32(a, 0) = 0x0049c650; I32(a, 4) = 0;
  CALL0(0x00487b10, a);
  return a;
}
/* 00463f40 */
u8 *__fastcall PolyAppr_ctor(u8 *a) {
  I32(a, 0) = 0x0049c680; I32(a, 0) = 0x0049c650; I32(a, 4) = 0;
  CALL0(0x00487b10, a);
  U16(a, 0x94) = 0; I32(a, 0x9c) = 0; U16(a, 0x96) = 0; I32(a, 0xa0) = 0; U16(a, 0x98) = 0;
  I32(a, 0) = 0x0049c660; I32(a, 0xa8) = 0; I32(a, 0xac) = 0;
  return a;
}
/* 00464000 */
u8 *__fastcall Face_ctorThis(u8 *f) { ORIG(0x00488b90, s32(__fastcall *)(u8 *))(f); return f; }
/* 00487b50: free the 8 tables at +0x2c and +0x28 / +0x10 / +0x14 */
void __fastcall MeshAppr_dtor(u8 *a) {
  I32(a, 0) = 0x0049c650;
  for (int i = 0; i < 8; i++) { if (PTR(a, 0x2c + 4 * i)) Mem_Free(PTR(a, 0x2c + 4 * i)); I32(a, 0x2c + 4 * i) = 0; }
  Mem_Free(PTR(a, 0x28)); I32(a, 0x28) = 0;
  Mem_Free(PTR(a, 0x10));
  Mem_Free(PTR(a, 0x14)); I32(a, 0xc) = 0;
  I32(a, 0) = 0x0049c680;   /* Appr_dtor 0048d3b0 */
}
/* 0048d3b0 is a 7-byte store: hooked below */
void __fastcall Appr_dtor(u8 *a) { I32(a, 0) = 0x0049c680; }
/* 0048d3c0: a plain ApprInst (0x14 bytes) */
u8 *__thiscall Appr_CreateInstance(u8 *a, void *own) {
  u8 *m = op_new(0x14);
  if (!m) return 0;
  I32(m, 0) = 0x0049c0b0;
  CALL2(0x0048d350, m, a, own);
  return m;
}
/* 00464050 */
void __fastcall PolyAppr_dtor(u8 *a) {
  I32(a, 0) = 0x0049c660;
  op_delete(PTR(a, 0xa8));
  I32(a, 0xa8) = 0;
  CALL0(0x00487970, a + 0x94);   /* TextureSet_dtor (00487a10 jumps there) */
  CALL0(0x00487b50, a);
}
/* 00463fa0 / 00463fc0 / 00463fe0 / 00464030 and 00464010 (Appr_dtor) */
u8 *__thiscall PolyAppr_DeletingDtor(u8 *a, u32 fl) { CALL0(0x00464050, a); if (fl & 1) op_delete(a); return a; }
u8 *__thiscall LaserAppr_DeletingDtorA(u8 *a, u32 fl) { CALL0(0x0048d3b0, a); if (fl & 1) op_delete(a); return a; }
/* 00464090: advance the textures once per frame when the timer runs out
   (+0x80 counts down by the frame time from +0x7c); 1 when advanced */
s32 __fastcall PolyAppr_AnimateTextures(u8 *a) {
  if (I32(a, 0xa4) == GLOBAL(0x004a26f0, s32)) return 0;
  I32(a, 0xa4) = GLOBAL(0x004a26f0, s32);
  s32 t = I32(a, 0x80) - GLOBAL(0x004ab280, s32);
  if (t > 0) { I32(a, 0x80) = t; return 0; }
  CALL0(0x00487a20, a + 0x94);
  I32(a, 0x80) = I32(a, 0x7c);
  return 1;
}
/* 00464100 / 00464140: FORM LINS / SPRS with a VLIN / VSPR chunk; their
   readers (00464fa0 / 00464fb0) are empty */
void __thiscall PolyAppr_ReadLines(u8 *a, u8 *iff, u32 x) {
  (void)x;
  if (!FindForm(iff, 0x534e494c)) return;
  if (FindChunk(iff, 0x4e494c56)) CALL1(0x00464fa0, a, iff);
  ExitForm(iff);
}
void __thiscall PolyAppr_ReadSprites(u8 *a, u8 *iff, u32 x) {
  (void)x;
  if (!FindForm(iff, 0x53525053)) return;
  if (FindChunk(iff, 0x52505356)) CALL1(0x00464fb0, a, iff);
  ExitForm(iff);
}
/* 00464180: +0x8c / +0x90 from +0x14 / +0x10, +0x18 = 0; TXMS, TRIS,
   LINS, SPRS, QUAD, DETA, attributes */
void __thiscall PolyAppr_ReadParts(u8 *a, u8 *iff, void *x) {
  I32(a, 0x8c) = I32(a, 0x14);
  U16(a, 0x18) = 0;
  I32(a, 0x90) = I32(a, 0x10);
  if (FindForm(iff, 0x534d5854)) { CALL1(0x00464200, a, iff); ExitForm(iff); }
  CALL2(0x004655a0, a, iff, x);
  CALL2(0x00464100, a, iff, x);
  CALL2(0x00464140, a, iff, x);
  CALL2(0x00465a10, a, iff, x);
  CALL1(0x004656a0, a, iff);
  CALL1(0x00464440, a, iff);
}
/* the mesh kinds Appearance_Load builds */
static u8 *poly_like(u32 size, u32 vt) {
  u8 *a = op_new(size);
  if (!a) return 0;
  MeshAppr_ctor(a);
  TextureSet_Clear(a + 0x94);
  I32(a, 0) = 0x0049c660; I32(a, 0xa8) = 0; I32(a, 0xac) = 0;
  if (vt) I32(a, 0) = vt;
  return a;
}
static u8 *poly_ctor(u32 vt) {
  u8 *a = op_new(0xbc);
  if (!a) return 0;
  CALL0(0x00463f40, a);
  I32(a, 0) = vt; I32(a, 0xb0) = 0; I32(a, 0xb4) = 0; I32(a, 0xb8) = 0;
  return a;
}
/* 00463ba0: FORM APPR -> FILE (another file's appearance) or one of POLY
   (SUPR: SuprAppr), FLAT, SHLD, DFLT, LASR, AFTB; none (or no memory):
   the fatal message 0x4a5390 */
u8 *__cdecl Appearance_Load(u8 *iff) {
  u8 *a = 0;
  if (!FindForm(iff, 0x52505041)) return 0;
  if (FindChunk(iff, 0x454c4946)) {
    u8 name[0xc], sub[0xb0];
    ORIG(0x00489900, void(__thiscall *)(u8 *, u8 *))(name, iff);
    ORIG(0x004834e0, void(__fastcall *)(u8 *))(sub);
    ORIG(0x00483a00, s32(__thiscall *)(u8 *, const void *, s32, s32, s32))(sub, name, 1, 1, 0);
    if (I32(iff, 0x8c) == 0x52505041) { EnterForm(iff); a = ORIG(0x00463ba0, u8 *(__cdecl *)(u8 *))(iff); }
    else Fatal(name);
    ORIG(0x00484090, void(__fastcall *)(u8 *))(sub);
    ExitForm(iff);
    return a;
  }
  if (FindForm(iff, 0x594c4f50)) {
    int supr = FindChunk(iff, 0x52505553) != 0;
    a = poly_like(0xb0, supr ? 0x0049d4b8 : 0);
    if (a) CALL2(0x004657b0, a, iff, 0);
  } else if (FindForm(iff, 0x54414c46)) {
    a = poly_like(0xbc, 0x0049d4c8);
    if (a) { I32(a, 0xb0) = 0; I32(a, 0xb4) = 0; I32(a, 0xb8) = 0; CALL1(0x00406580, a, iff); }
  } else if (FindForm(iff, 0x444c4853)) {
    if ((a = poly_ctor(0x0049d4d8))) CALL1(0x004433d0, a, iff);
  } else if (FindForm(iff, 0x544c4644)) {
    if ((a = poly_ctor(0x0049d4e8))) CALL1(0x004368d0, a, iff);
  } else if (FindForm(iff, 0x5253414c)) {
    a = op_new(0x9c);
    if (a) {
      I32(a, 0) = 0x0049c680; I32(a, 4) = 0;
      CALL0(0x00464000, a + 0x1c);
      ORIG(0x00488b90, s32(__fastcall *)(u8 *))(a + 0x5c);
      I32(a, 0) = 0x0049d4f8;
      CALL1(0x00428050, a, iff);
    }
  } else if (FindForm(iff, 0x42544641)) {
    if ((a = poly_ctor(0x0049c8c8))) CALL1(0x00436df0, a, iff);
  }
  /* no kind matched, or no memory: a is 0 */
  if (!a) Fatal((const void *)0x004a5390);
  else ExitForm(iff);
  ExitForm(iff);
  return a;
}

#define ReadInt(f) ORIG(0x00483e70, s32(__fastcall *)(u8 *))(f)
#define ReadU16(f) ORIG(0x00483e50, u32(__fastcall *)(u8 *))(f)
#define ReadByte(f) ORIG(0x00483e30, u32(__fastcall *)(u8 *))(f)
#define IffRead(f, d, n) ORIG(0x00483c50, s32(__thiscall *)(u8 *, void *, u32))(f, d, n)
#define Mem_Alloc(n) ORIG(0x00480b0b, u8 *(__cdecl *)(u32))(n)
/* past the current chunk (data + even padding + its 8-byte header) */
static void skip_chunk(u8 *f) { I32(f, 0x60) = ((I32(f, 0x90) + 1) & ~1) + I32(f, 0x94) + 8; }

/* 004645b0: is face id in the SUPR table (+0xa8, +0xac entries of 0xe) */
u32 __thiscall PolyAppr_FaceHasSupr(u8 *a, s32 id) {
  u8 *e = PTR(a, 0xa8);
  for (s32 i = 0; i < I32(a, 0xac); i++, e += 0xe) if (*(s16 *)e == id) return 1;
  return 0;
}
/* 004645f0: its entry, or 0 */
u8 *__thiscall PolyAppr_FindSupr(u8 *a, s32 id) {
  u8 *e = PTR(a, 0xa8);
  for (s32 i = 0; i < I32(a, 0xac); i++, e += 0xe) if (*(s16 *)e == id) return e;
  return 0;
}
/* 00464620: the SUPR chunk (id in 0x4a5468): entries of 0xe bytes */
void __thiscall PolyAppr_ReadSUPR(u8 *a, u8 *iff) {
  if (!FindChunk(iff, GLOBAL(0x004a5468, u32))) { I32(a, 0xa8) = 0; return; }
  I32(a, 0xac) = (s32)((u32)I32(iff, 0x90) / 0xe);
  u8 *e = op_new((u32)I32(a, 0xac) * 0xe);
  PTR(a, 0xa8) = e;
  for (s32 i = 0; I32(a, 0xac) > i; i++, e += 0xe) IffRead(iff, e, 0xe);
  skip_chunk(iff);
}
/* 004655a0: FORM TRIS: VTRI or FACE, MAPS, TXMS (form or chunk), UVXY */
void __thiscall PolyAppr_ReadTRIS(u8 *a, u8 *iff, void *x) {
  if (!FindForm(iff, 0x53495254)) return;
  if (FindChunk(iff, 0x49525456)) { CALL2(0x004646c0, a, iff, x); skip_chunk(iff); }
  else if (FindChunk(iff, 0x45434146)) { CALL2(0x004665e0, a, iff, x); skip_chunk(iff); }
  if (FindChunk(iff, 0x5350414d)) CALL1(0x00466f20, a, iff);
  if (FindForm(iff, 0x534d5854)) { CALL1(0x004653e0, a, iff); ExitForm(iff); }
  else if (FindChunk(iff, 0x534d5854)) { CALL1(0x004658d0, a, iff); ExitForm(iff); }   /* (sic: exits after a chunk too) */
  if (FindChunk(iff, 0x59585655)) CALL1(0x00465920, a, iff);
  ExitForm(iff);
}
/* 004656a0: FORM DETA: up to 8 LVLn chunks (a distance, then vertex
   indices remapped through +0x28) into +0x2c.. / +0x4c.. / +0x5c..;
   without it one level: all vertices */
void __thiscall PolyAppr_ReadDetail(u8 *a, u8 *iff) {
  for (int i = 0; i < 8; i++) { I32(a, 0x5c + 4 * i) = 0; I32(a, 0x2c + 4 * i) = 0; }
  if (!FindForm(iff, 0x41544544)) {
    U16(a, 0x4c) = U16(a, 0x18);
    I32(a, 0x5c) = 0;
    I32(a, 0x2c) = I32(a, 0x28);
    return;
  }
  u8 *tab = a + 0x2c, *cnt = a + 0x4c;
  u32 id = 0x304c564c;
  for (int k = 0; k < 8; k++, id += 0x1000000) {
    if (!FindChunk(iff, id)) continue;
    I32(tab, 0x30) = ReadInt(iff);
    u32 n = (u32)I32(iff, 0x90) - 4;
    s32 c = (s32)(n >> 1);
    U16(cnt, 0) = (u16)c;
    PTR(tab, 0) = Mem_Alloc((u32)c * 2);
    IffRead(iff, PTR(tab, 0), n);
    u16 *v = (u16 *)PTR(tab, 0);
    for (; c > 0; c--, v++) *v = ((u16 *)PTR(a, 0x28))[*v];
    tab += 4; cnt += 2;
  }
  ExitForm(iff);
}
/* 004657b0 */
void __thiscall PolyAppr_Load(u8 *a, u8 *iff, void *x) {
  CALL0(0x00487b10, a);
  if (FindChunk(iff, 0x4f464e49)) U8(a, 8) = (u8)ReadByte(iff);
  u8 dots = FindChunk(iff, 0x53544f44) ? (u8)ReadByte(iff) : GLOBAL(0x004a26f4, u8);
  I32(a, 0x7c) = 0x10;
  U8(a, 0x88) = dots;
  I32(a, 0x80) = I32(a, 0x7c);
  CALL1(0x00464620, a, iff);
  CALL1(0x00464fc0, a, iff);
  CALL1(0x00465840, a, iff);
  CALL2(0x00464180, a, iff, x);
}
/* 00465840: VERT: x, y, z per vertex (0x20 each at +0xc, count s16 +0xa) */
void __thiscall PolyAppr_ReadVerts(u8 *a, u8 *iff) {
  if (!FindChunk(iff, 0x54524556)) return;
  u8 *v = PTR(a, 0xc);
  for (s32 i = 0; *(s16 *)(a + 0xa) > i; i++, v += 0x20) {
    s32 x = ReadInt(iff), y = ReadInt(iff), z = ReadInt(iff);
    I32(v, 0x14) = 0; I32(v, 0x10) = 0; I32(v, 0xc) = 0; U8(v, 0x1c) = 0;
    ORIG(0x0046deb0, void(__thiscall *)(u8 *, s32, s32, s32))(v, x, y, z);
    I32(v, 0x18) = 0x004b35e8; I32(v, 0x14) = 0; I32(v, 0x10) = 0; I32(v, 0xc) = 0;
  }
}

#define Bitmap_Alloc(b, h, w, ht) ORIG(0x00486fe0, s32(__thiscall *)(u8 *, u8 *, u32, u32))(b, h, w, ht)
#define AnimTex_Read(t, f, b, x, y, z) ORIG(0x004872b0, void(__thiscall *)(u8 *, u8 *, u8 *, u32, u32, u32))(t, f, b, x, y, z)
#define AnimTexV_Read(t, f, b, x, y, z, w) ORIG(0x004873d0, void(__thiscall *)(u8 *, u8 *, u8 *, u32, u32, u32, u32))(t, f, b, x, y, z, w)
#define D32(p, o) (*(u32 *)((u8 *)(p) + (o)))
static int form_left(u8 *f) {
  u8 *o = PTR(f, 0x88);
  return o ? I32(o, 0x10) > I32(f, 0x60) : I32(f, 0x64) > I32(f, 0x60);
}
/* INFO: static and animated texture counts (the second only when the
   chunk has more than 2 bytes); the set's counts go through
   TextureSet_Init (its second argument: the original passes ebx with
   only bx set) */
static void tex_info(u8 *a, u8 *iff, u32 msg) {
  u16 ns = 0, na = 0;
  if (FindChunk(iff, 0x4f464e49)) {
    ns = (u16)ReadU16(iff);
    if (I32(iff, 0x90) > 2) na = (u16)ReadU16(iff);
    skip_chunk(iff);
  } else Fatal((const void *)msg);
  ORIG(0x004877d0, void(__thiscall *)(u8 *, u32, u32))(a + 0x94, ns, na);
}
/* 00464200: FORM TXMS: INFO, then TXMP (bitmap), TXMA / TXMV (animated)
   chunks */
void __thiscall PolyAppr_ReadTextures(u8 *a, u8 *iff) {
  u8 loc[0x30];   /* the original frame from its esp+0x20: TXMP header, TXMA at +0xc, TXMV at +0x1c */
  for (int i = 0; i < 0x30; i++) loc[i] = 0;
  tex_info(a, iff, 0x004a53e4);
  u8 *ts = a + 0x94, *st = PTR(a, 0x9c), *an = PTR(a, 0xa0);
  s32 nst = 0, nan = 0;
  while (form_left(iff)) {
    skip_chunk(iff);
    CALL0(0x004837a0, iff);
    u32 id = (u32)I32(iff, 0x8c);
    if (id == 0x504d5854) {
      IffRead(iff, loc, 0xc);
      if (!(U16(ts, 0) > nst)) Fatal((const void *)0x004a53d0);
      s32 n = (s32)(U16(loc, 8) * (u32)U16(loc, 0xa));
      if (n != Bitmap_Alloc(st, loc, D32(loc, 8), D32(loc, 0xa))) Fatal((const void *)0x004a53bc);
      IffRead(iff, PTR(st, 4), (u32)n);
      st += 0x24; nst++;
    } else if (id == 0x414d5854) {
      IffRead(iff, loc + 0xc, 0xe);
      if (!(U16(ts, 2) > nan)) Fatal((const void *)0x004a53a8);
      AnimTex_Read(an, iff, loc + 0xc, D32(loc, 0x14), D32(loc, 0x16), D32(loc, 0x18));
      an += 0xe0; nan++;
    } else if (id == 0x564d5854) {
      IffRead(iff, loc + 0x1c, 0x12);
      if (!(U16(ts, 2) > nan)) Fatal((const void *)0x004a53a8);
      AnimTexV_Read(an, iff, loc + 0x1c, D32(loc, 0x24), D32(loc, 0x26), D32(loc, 0x28), D32(loc, 0x2a));
      an += 0xe0; nan++;
    }
    skip_chunk(iff);
  }
}
/* 004653e0: the TXMS form of a TRIS form: TXMP / TXMA only, no header
   read ahead, no size check */
void __thiscall PolyAppr_ReadTXMS(u8 *a, u8 *iff) {
  u8 loc[0x1c];   /* esp+0x1c: TXMP header, TXMA at +0xc */
  for (int i = 0; i < 0x1c; i++) loc[i] = 0;
  tex_info(a, iff, 0x004a5500);
  u8 *ts = a + 0x94, *st = PTR(a, 0x9c), *an = PTR(a, 0xa0);
  s16 nst = 0, nan = 0;
  while (form_left(iff)) {
    u32 id = (u32)I32(iff, 0x8c);
    if (id == 0x504d5854) {
      IffRead(iff, loc, 0xc);
      if (!(U16(ts, 0) > nst)) Fatal((const void *)0x004a54e0);
      u32 n = U16(loc, 8) * (u32)U16(loc, 0xa);
      Bitmap_Alloc(st, loc, D32(loc, 8), D32(loc, 0xa));
      st += 0x24;
      IffRead(iff, PTR(st - 0x24, 4), n);
      nst++;
    } else if (id == 0x414d5854) {
      IffRead(iff, loc + 0xc, 0xe);
      if (!(U16(ts, 2) > nan)) Fatal((const void *)0x004a54c4);
      AnimTex_Read(an, iff, loc + 0xc, D32(loc, 0x14), D32(loc, 0x16), D32(loc, 0x18));
      an += 0xe0; nan++;
    }
    skip_chunk(iff);
  }
}
/* 004658d0: a TXMS chunk: 8-byte names, one per static texture */
void __thiscall PolyAppr_ReadTextureNames(u8 *a, u8 *iff) {
  u8 name[9];
  name[8] = 0;
  u8 *ts = a + 0x94;
  for (s32 i = 0; U16(ts, 0) > i; i++) {
    IffRead(iff, name, 8);
    ORIG(0x00487930, void(__thiscall *)(u8 *, s32, u8 *, s32))(ts, i, name, 0);
  }
}
/* 00465920: UVXY: per 8-byte record: face, texture, 6 bytes of mapping */
void __thiscall PolyAppr_ReadUVXY(u8 *a, u8 *iff) {
  s32 n = (s32)((u32)I32(iff, 0x90) >> 3);
  u8 *base = PTR(a, 0x14), *f = 0;   /* (f: an uninitialised local in the original) */
  for (; n > 0; n--) {
    u32 i = ReadByte(iff) & 0xff;
    if (*(s16 *)(a + 0x18) > (s32)i) f = base + ((u16 *)PTR(a, 0x28))[i];
    else Fatal((const void *)0x004a5538);
    u32 t = ReadByte(iff) & 0xff;
    if (U16(a, 0x98) > t) {
      if (U16(a, 0x94) > t) PTR(f, 0x18) = PTR(a, 0x9c) + t * 0x24;
      else PTR(f, 0x18) = PTR(a, 0xa0) + (t - U16(a, 0x94)) * 0xe0;
    } else Fatal((const void *)0x004a551c);
    IffRead(iff, f + 0x1c, 6);
  }
}
/* 00465a10: FORM QUAD: FACE, MAPS */
void __thiscall PolyAppr_ReadQUAD(u8 *a, u8 *iff, void *x) {
  if (!FindForm(iff, 0x44415551)) return;
  if (FindChunk(iff, 0x45434146)) { CALL2(0x00465a90, a, iff, x); skip_chunk(iff); }
  if (FindChunk(iff, 0x5350414d)) CALL1(0x00466480, a, iff);
  ExitForm(iff);
}
/* 00464440: two attribute chunks (ids in 0x4a5460 / 0x4a5428): per face
   9 or 4 bytes into its mat; a lit mat (bit 0 of +8) gets vt 0x54 */
void __thiscall PolyAppr_ReadAttributes(u8 *a, u8 *iff) {
  u8 r[12];
  if (FindChunk(iff, GLOBAL(0x004a5460, u32))) {
    for (s32 n = (s32)((u32)I32(iff, 0x90) / 9); n > 0; n--) {
      IffRead(iff, r, 9);
      u8 *f = PTR(a, 0x14) + ((u16 *)PTR(a, 0x28))[U16(r, 0)];
      u8 *m = PTR(f, 4);
      if (m) {
        I32(m, 8) = r[3]; I32(m, 4) = r[4]; U8(m, 0xe) = r[6]; U8(m, 0xf) = r[5];
        if (U8(m, 8) & 1) ((void(__thiscall *)(u8 *))(*(void *P32 *P32 *)f)[0x54 / 4])(f);
      } else {
        ORIG(0x00490820, int(__cdecl *)(char *, const void *, ...))((char *)0x004aa2a8, (const void *)0x004a5430, iff);
        Fatal((const void *)0x004aa2a8);
      }
    }
    skip_chunk(iff);
  }
  if (FindChunk(iff, GLOBAL(0x004a5428, u32))) {
    for (s32 n = (s32)((u32)I32(iff, 0x90) >> 2); n > 0; n--) {
      IffRead(iff, r, 4);
      u8 *m = PTR(PTR(a, 0x14) + ((u16 *)PTR(a, 0x28))[U16(r, 0)], 4);
      if (m) { U8(m, 0xc) = r[2]; U8(m, 0xd) = r[3]; }
      else {
        ORIG(0x00490820, int(__cdecl *)(char *, const void *, ...))((char *)0x004aa2a8, (const void *)0x004a53f4, iff);
        Fatal((const void *)0x004aa2a8);
      }
    }
    skip_chunk(iff);
  }
}

/* 00464fc0: size the mesh from the face type bytes: per type the bytes
   of its material (mat) and of its per-instance face, for VTRI / FACE
   triangles (8-byte records) and FACE quads (10-byte records); then one
   block of mats + SUPR mats (8 bytes each) + vertices (0x20 each) at
   +0x10 (vertices from +0xc), the faces' bytes at +0x1c (+ 4 per SUPR),
   the face table at +0x14 and the index table at +0x28 */
static const u8 vtri_mat[10] = {0x3c, 0x3c, 0x3c, 0x3c, 0x3c, 0x3c, 0x38, 0x3c, 0x3c, 0x38};
static const u8 vtri_face[10] = {0x1c, 0x1c, 0x18, 0x1c, 0x20, 0x1c, 0x28, 0x2c, 0x2c, 0x2c};
static const u8 tri_mat[11] = {0x3c, 0x3c, 0x3c, 0x3c, 0x3c, 0x3c, 0x38, 0x3c, 0x3c, 0x38, 0x3c};
static const u8 tri_face[11] = {0x1c, 0x1c, 0x18, 0x1c, 0x20, 0x1c, 0x2c, 0x30, 0x30, 0x30, 0x30};
static const u8 quad_mat[11] = {0x40, 0x40, 0x40, 0x40, 0x40, 0x40, 0x3c, 0x40, 0x40, 0x3c, 0x40};
static const u8 quad_face[11] = {0x20, 0x20, 0x1c, 0x24, 0x24, 0x24, 0x34, 0x38, 0x3c, 0x38, 0x3c};
static u8 *read_whole(u8 *iff) {
  u8 *b = Mem_Alloc((u32)I32(iff, 0x90));
  I32(iff, 0x60) = I32(iff, 0x94) + 8;
  IffRead(iff, b, (u32)I32(iff, 0x90));
  return b;
}
void __thiscall PolyAppr_ReadPrimitives(u8 *a, u8 *iff) {
  u32 mt = 0, ft = 0, mq = 0, fq = 0;
  s32 ntri = 0, nquad = 0;
  if (FindChunk(iff, 0x54524556)) U16(a, 0xa) = (u16)((u32)I32(iff, 0x90) / 0xc);
  if (FindForm(iff, 0x53495254)) {
    int vtri = FindChunk(iff, 0x49525456) != 0;
    if (vtri || FindChunk(iff, 0x45434146)) {
      ntri = (s32)((u32)I32(iff, 0x90) >> 3);
      u8 *b = read_whole(iff), *r = b;
      for (s32 i = 0; i < ntri; i++, r += 8) {
        u32 t = (u32)(s32)(s8)r[0];
        if (vtri) { if (t > 9) t = 1; mt += vtri_mat[t]; ft += vtri_face[t]; }
        else { if (t > 10) t = 1; mt += tri_mat[t]; ft += tri_face[t]; }
      }
      Mem_Free(b);
    }
    ExitForm(iff);
  }
  if (FindForm(iff, 0x44415551)) {
    if (FindChunk(iff, 0x45434146)) {
      nquad = (s32)((u32)I32(iff, 0x90) / 10);
      u8 *b = read_whole(iff), *r = b;
      for (s32 i = 0; i < nquad; i++, r += 10) {
        u32 t = r[0];
        if (t > 10) t = 1;
        mq += quad_mat[t]; fq += quad_face[t];
      }
      Mem_Free(b);
    }
    ExitForm(iff);
  }
  u32 mats = mt + mq;
  if (I32(a, 0xac)) mats += (u32)I32(a, 0xac) * 8;
  u8 *m = Mem_Alloc(((u32)(s32)*(s16 *)(a + 0xa) << 5) + mats);
  PTR(a, 0x10) = m;
  I32(a, 0x1c) = (s32)(fq + ft);
  PTR(a, 0xc) = m + mats;
  if (I32(a, 0xac)) I32(a, 0x1c) = (s32)(fq + ft) + I32(a, 0xac) * 4;
  PTR(a, 0x14) = Mem_Alloc((u32)I32(a, 0x1c));
  PTR(a, 0x28) = Mem_Alloc((u32)(nquad + ntri) << 2);
  if (!PTR(a, 0x28)) Fatal((const void *)0x004a54a8);
}

/* texture t: a static bitmap (0x24 each) or an animated one (0xe0 each)
   after them, or 0 */
static u8 *tex_ptr(u8 *a, u32 t) {
  if (U16(a, 0x94) > t) return PTR(a, 0x9c) + t * 0x24;
  if (U16(a, 0x98) > t) return PTR(a, 0xa0) + (t - U16(a, 0x94)) * 0xe0;
  return 0;
}
/* 00466480: MAPS of a QUAD form: per 0x14-byte record a face (from the
   quad base +0x20), a texture, 16 bytes of mapping (SUPR faces keep them
   4 bytes later) */
void __thiscall PolyAppr_ReadQuadMaps(u8 *a, u8 *iff) {
  s32 n = (s32)((u32)I32(iff, 0x90) / 0x14);
  u8 *base = PTR(a, 0x14), *f = base;
  for (; n > 0; n--) {
    u32 i = (ReadU16(iff) & 0xffff) + (u32)I32(a, 0x20);
    if (*(s16 *)(a + 0x18) > (s32)i) f = base + ((u16 *)PTR(a, 0x28))[i];
    else Fatal((const void *)0x004a5568);
    u32 t = ReadU16(iff) & 0xffff;
    int sup = (u8)CALL1(0x004645b0, a, (void *)i) != 0;
    u8 *x = tex_ptr(a, t);
    PTR(f, sup ? 0x20 : 0x1c) = x;
    if (!x) Fatal((const void *)0x004a5550);
    IffRead(iff, f + (sup ? 0x24 : 0x20), 0x10);
  }
}
/* 00466f20: MAPS of a TRIS form: 0x10-byte records, faces from the
   triangle base +0x24, 12 bytes of mapping */
void __thiscall PolyAppr_ReadTriMaps(u8 *a, u8 *iff) {
  s32 n = (s32)((u32)I32(iff, 0x90) >> 4);
  u8 *base = PTR(a, 0x14), *f = 0;   /* (f: an uninitialised local in the original) */
  for (; n > 0; n--) {
    u32 i = (ReadU16(iff) & 0xffff) + (u32)I32(a, 0x24);
    if (*(s16 *)(a + 0x18) > (s32)i) f = base + ((u16 *)PTR(a, 0x28))[i];
    else Fatal((const void *)0x004a5598);
    u8 *x = tex_ptr(a, ReadU16(iff) & 0xffff);
    PTR(f, 0x18) = x;
    if (!x) Fatal((const void *)0x004a5580);
    IffRead(iff, f + 0x1c, 0xc);
  }
}

/* one face type: its mat ctor, prototype face (copied in dwords), Init,
   and how far the face (+0x8c) and mat (+0x90) write pointers move */
typedef struct { u32 ctor, proto, n, init, df, dm; } FaceKind;
typedef struct { FaceKind supr, plain; } FaceType;
/* quad types 0..10 (others: as 1) */
static const FaceType g_quad[11] = {
  {{0x440040, 0x4b0aa0, 9, 0x43f6b0, 0x24, 0x48}, {0x48ab10, 0x4b37c0, 8, 0x48a310, 0x20, 0x40}},
  {{0x4401f0, 0x4b0b40, 9, 0x43f6b0, 0x24, 0x48}, {0x48acc0, 0x4b3878, 8, 0x48a310, 0x20, 0x40}},
  {{0x4402e0, 0x4b0a58, 8, 0x43f6b0, 0x20, 0x48}, {0x48ae30, 0x4b3858, 7, 0x48a310, 0x1c, 0x40}},
  {{0x4407c0, 0x4b0a78, 10, 0x440800, 0x28, 0x48}, {0x48b3b0, 0x4b3908, 9, 0x48b3f0, 0x24, 0x40}},
  {{0x4405f0, 0x4b0b68, 10, 0x440630, 0x28, 0x48}, {0x48b1d0, 0x4b3930, 9, 0x48b210, 0x24, 0x40}},
  {{0x4407c0, 0x4b0a78, 10, 0x440800, 0x28, 0x48}, {0x48b3b0, 0x4b3908, 9, 0x48b3f0, 0x24, 0x40}},
  {{0x43f2a0, 0x4b0b08, 14, 0x43f6b0, 0x38, 0x44}, {0x48a250, 0x4b3898, 13, 0x48a310, 0x34, 0x3c}},
  {{0x4413c0, 0x4b09d8, 15, 0x441400, 0x3c, 0x48}, {0x48bd80, 0x4b38d0, 14, 0x48bdc0, 0x38, 0x40}},
  {{0x4416d0, 0x4b0a18, 16, 0x441710, 0x40, 0x48}, {0x48c0d0, 0x4b37e0, 15, 0x48c110, 0x3c, 0x40}},
  {{0x43f2a0, 0x4b0ac8, 15, 0x43f6b0, 0x3c, 0x44}, {0x48a250, 0x4b3820, 14, 0x48a310, 0x38, 0x3c}},
  {{0x4416d0, 0x4b0a18, 16, 0x441710, 0x40, 0x48}, {0x48c0d0, 0x4b37e0, 15, 0x48c110, 0x3c, 0x40}},
};
static void copy_proto(u8 *f, u32 proto, u32 n) { for (u32 i = 0; i < n; i++) ((u32 *)f)[i] = ((const u32 *)proto)[i]; }
/* 00465a90: FACE of a QUAD form: 10-byte records (type, -, 4 vertex
   indices); faces from the old count (base kept in +0x20) */
void __thiscall PolyAppr_ReadQuadFaces(u8 *a, u8 *iff, u8 *x) {
  s32 n = (s32)((u32)I32(iff, 0x90) / 10);
  I32(a, 0x20) = *(s16 *)(a + 0x18);
  U16(a, 0x18) = (u16)(U16(a, 0x18) + n);
  u8 *buf = read_whole(iff), *r = buf;
  u8 *verts = PTR(a, 0xc), *cache = x ? PTR(x, 4) : GLOBAL(0x004b35e4, u8 *P32), *base = PTR(a, 0x14);
  for (s32 i = *(s16 *)(a + 0x18) - n; *(s16 *)(a + 0x18) > i; i++, r += 10) {
    u32 v[4];
    u8 *c[4], *p[4];
    for (int k = 0; k < 4; k++) { v[k] = U16(r, 2 + 2 * k); c[k] = cache + v[k] * 0x1c; p[k] = verts + (v[k] << 5); }
    ((u16 *)PTR(a, 0x28))[i] = (u16)(PTR(a, 0x8c) - base);
    s32 lim = GLOBAL(0x004a2728, s32);
    if ((s32)v[0] > lim || (s32)v[1] > lim || (s32)v[2] > lim || (s32)v[3] > lim)
      ORIG(0x004702b0, void(__cdecl *)(const void *, void *))((const void *)0x004a5470, iff);
    u32 t = r[0];
    const FaceType *ft = &g_quad[t > 10 ? 1 : t];
    const FaceKind *k;
    int sp = (u8)CALL1(0x004645b0, a, (void *)i) != 0;
    if (sp) {
      k = &ft->supr;
      u8 *e = (u8 *)CALL1(0x004645f0, a, (void *)i);
      ORIG(k->ctor, void(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(PTR(a, 0x90), p[0], p[1], p[2], p[3], r, e);
    } else {
      k = &ft->plain;
      ORIG(k->ctor, void(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(PTR(a, 0x90), p[0], p[1], p[2], p[3], r);
    }
    copy_proto(PTR(a, 0x8c), k->proto, k->n);
    ORIG(k->init, void(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(PTR(a, 0x8c), PTR(a, 0x90), c[0], c[1], c[2], c[3]);
    I32(a, 0x8c) += (s32)k->df;
    I32(a, 0x90) += (s32)k->dm;
  }
  Mem_Free(buf);
}

/* triangle types for TRIS FACE (0..10) and VTRI (0..9); others: as 1 */
static const FaceType g_tri[11] = {
  {{0x42c5e0, 0x4ab520, 8, 0x42bca0, 0x20, 0x44}, {0x48e540, 0x4b3b18, 7, 0x48ddc0, 0x1c, 0x3c}},
  {{0x42c750, 0x4ab4a8, 8, 0x42bca0, 0x20, 0x44}, {0x48e6d0, 0x4b3a48, 7, 0x48ddc0, 0x1c, 0x3c}},
  {{0x42c840, 0x4ab488, 7, 0x42bca0, 0x1c, 0x44}, {0x48e820, 0x4b3b98, 6, 0x48ddc0, 0x18, 0x3c}},
  {{0x42cd30, 0x4ab608, 8, 0x42cd70, 0x20, 0x44}, {0x48ed50, 0x4b3a98, 7, 0x48ed80, 0x1c, 0x3c}},
  {{0x42c970, 0x4ab4c8, 9, 0x42cba0, 0x24, 0x44}, {0x48eb80, 0x4b39b0, 8, 0x48ebb0, 0x20, 0x3c}},
  {{0x42cd30, 0x4ab608, 8, 0x42cd70, 0x20, 0x44}, {0x48ed50, 0x4b3a98, 7, 0x48ed80, 0x1c, 0x3c}},
  {{0x42b870, 0x4ab5d8, 12, 0x42bca0, 0x30, 0x40}, {0x48dd00, 0x4b3ae8, 11, 0x48ddc0, 0x2c, 0x38}},
  {{0x42dad0, 0x4ab5a0, 13, 0x42dc30, 0x34, 0x44}, {0x48f840, 0x4b3b38, 12, 0x48f9a0, 0x30, 0x3c}},
  {{0x42df30, 0x4ab450, 13, 0x42e040, 0x34, 0x44}, {0x48fce0, 0x4b3b68, 12, 0x48fea0, 0x30, 0x3c}},
  {{0x42b870, 0x4ab3e8, 13, 0x42bca0, 0x34, 0x40}, {0x48dd00, 0x4b3ab8, 12, 0x48ddc0, 0x30, 0x38}},
  {{0x42df30, 0x4ab450, 13, 0x42e040, 0x34, 0x44}, {0x48fce0, 0x4b3b68, 12, 0x48fea0, 0x30, 0x3c}},
};
static const FaceType g_vtri[10] = {
  {{0x42c5e0, 0x4ab520, 8, 0x42bca0, 0x20, 0x44}, {0x48e540, 0x4b3b18, 7, 0x48ddc0, 0x1c, 0x3c}},
  {{0x42c750, 0x4ab4a8, 8, 0x42bca0, 0x20, 0x44}, {0x48e6d0, 0x4b3a48, 7, 0x48ddc0, 0x1c, 0x3c}},
  {{0x42c840, 0x4ab488, 7, 0x42bca0, 0x1c, 0x44}, {0x48e820, 0x4b3b98, 6, 0x48ddc0, 0x18, 0x3c}},
  {{0x42cd30, 0x4ab608, 8, 0x42cd70, 0x20, 0x44}, {0x48ed50, 0x4b3a98, 7, 0x48ed80, 0x1c, 0x3c}},
  {{0x42c970, 0x4ab4c8, 9, 0x42cba0, 0x24, 0x44}, {0x48eb80, 0x4b39b0, 8, 0x48ebb0, 0x20, 0x3c}},
  {{0x42cd30, 0x4ab608, 8, 0x42cd70, 0x20, 0x44}, {0x48ed50, 0x4b3a98, 7, 0x48ed80, 0x1c, 0x3c}},
  {{0x42b870, 0x4ab4f0, 11, 0x42bca0, 0x2c, 0x40}, {0x48dd00, 0x4b3988, 10, 0x48ddc0, 0x28, 0x38}},
  {{0x42dad0, 0x4ab570, 12, 0x42db10, 0x30, 0x44}, {0x48f840, 0x4b39d0, 11, 0x48f870, 0x2c, 0x3c}},
  {{0x42df30, 0x4ab540, 12, 0x42df70, 0x30, 0x44}, {0x48fce0, 0x4b3a00, 11, 0x48fd10, 0x2c, 0x3c}},
  {{0x42b870, 0x4ab420, 11, 0x42bca0, 0x30, 0x40}, {0x48dd00, 0x4b3a68, 11, 0x48ddc0, 0x2c, 0x38}},
};
/* one triangle: face index i, vertices v[3], 8-byte record rec */
static void make_tri(u8 *a, const FaceType *ft, s32 i, const u32 *v, u8 *verts, u8 *cache, u8 *rec) {
  u8 *p[3], *c[3];
  for (int k = 0; k < 3; k++) { p[k] = verts + (v[k] << 5); c[k] = cache + v[k] * 0x1c; }
  const FaceKind *k;
  if ((u8)CALL1(0x004645b0, a, (void *)i)) {
    k = &ft->supr;
    u8 *e = (u8 *)CALL1(0x004645f0, a, (void *)i);
    ORIG(k->ctor, void(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(PTR(a, 0x90), p[0], p[1], p[2], rec, e);
  } else {
    k = &ft->plain;
    ORIG(k->ctor, void(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *))(PTR(a, 0x90), p[0], p[1], p[2], rec);
  }
  copy_proto(PTR(a, 0x8c), k->proto, k->n);
  ORIG(k->init, void(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *))(PTR(a, 0x8c), PTR(a, 0x90), c[0], c[1], c[2]);
  I32(a, 0x8c) += (s32)k->df;
  I32(a, 0x90) += (s32)k->dm;
}
/* 004665e0: FACE of a TRIS form: 8-byte records (type, flags, 3 u16
   vertices), passed on as a VTRI-style record {type, low bytes of the
   vertices, flags}; base kept in +0x24 */
void __thiscall PolyAppr_ReadTriFaces(u8 *a, u8 *iff, u8 *x) {
  s32 n = (s32)((u32)I32(iff, 0x90) >> 3);
  I32(a, 0x24) = *(s16 *)(a + 0x18);
  U16(a, 0x18) = (u16)(U16(a, 0x18) + n);
  u8 *buf = read_whole(iff), *r = buf;
  u8 *verts = PTR(a, 0xc), *cache = x ? PTR(x, 4) : GLOBAL(0x004b35e4, u8 *P32), *base = PTR(a, 0x14);
  for (s32 i = *(s16 *)(a + 0x18) - n; *(s16 *)(a + 0x18) > i; i++, r += 8) {
    u32 v[3] = {U16(r, 2), U16(r, 4), U16(r, 6)};
    ((u16 *)PTR(a, 0x28))[i] = (u16)(PTR(a, 0x8c) - base);
    u8 rec[8] = {r[0], r[2], r[4], r[6], r[1], 0, 0, 0};
    s32 lim = GLOBAL(0x004a2728, s32);
    if ((s32)v[0] > lim || (s32)v[1] > lim || (s32)v[2] > lim)
      ORIG(0x004702b0, void(__cdecl *)(const void *, void *))((const void *)0x004a5470, iff);
    u32 t = (u32)(s32)(s8)r[0];
    make_tri(a, &g_tri[t > 10 ? 1 : t], i, v, verts, cache, rec);
  }
  Mem_Free(buf);
}
/* 004646c0: VTRI: 8-byte records (type, 3 byte vertices, ...) passed on
   as they are */
void __thiscall PolyAppr_ReadVTRI(u8 *a, u8 *iff, u8 *x) {
  s32 n = (s32)((u32)I32(iff, 0x90) >> 3);
  U16(a, 0x18) = (u16)(U16(a, 0x18) + n);
  u8 *buf = read_whole(iff), *r = buf;
  u8 *verts = PTR(a, 0xc), *cache = x ? PTR(x, 4) : GLOBAL(0x004b35e4, u8 *P32), *base = PTR(a, 0x14);
  for (s32 i = *(s16 *)(a + 0x18) - n; *(s16 *)(a + 0x18) > i; i++, r += 8) {
    u32 v[3] = {r[1], r[2], r[3]};
    ((u16 *)PTR(a, 0x28))[i] = (u16)(PTR(a, 0x8c) - base);
    s32 lim = GLOBAL(0x004a2728, s32);
    if ((s32)v[0] > lim || (s32)v[1] > lim || (s32)v[2] > lim)
      ORIG(0x004702b0, void(__cdecl *)(const void *, void *))((const void *)0x004a5470, iff);
    u32 t = (u32)(s32)(s8)r[0];
    make_tri(a, &g_vtri[t > 9 ? 1 : t], i, v, verts, cache, r);
  }
  Mem_Free(buf);
}

/* ---- bitmaps (0x24: vt, +4 pixels, +8 name[8], +0x12 w, +0x14 h, +0x1c
   view {rows, w-1, h-1}, +0x20 row table), animated textures (0xe0: a
   bitmap, +0x24 frames, +0x28 count, +0x2a current, +0x2c TXMV data,
   +0x30 stream, +0xd4 stream open, +0xd8 / +0xdc decoder views) and the
   texture set (+0 statics, +2 animated, +4 total, +8 / +0xc arrays) ---- */
#define strncpy_(d, s, n) ORIG(0x00490b20, char *(__cdecl *)(void *, const void *, u32))(d, s, n)
#define Fatal2(m, x) ORIG(0x004702b0, void(__cdecl *)(const void *, s32))(m, x)
/* 00486fe0: pixels w*h (+w spare), the name, a view and a row table with
   20 rows wrapping round; returns w*h */
s32 __thiscall Bitmap_Alloc_(u8 *b, const u8 *name, u32 w_, u32 h_) {
  s32 h = (s16)h_, w = (s16)w_, n = w * h;
  PTR(b, 4) = Mem_Alloc((u32)(n + w));
  strncpy_(b + 8, name, 8);
  U8(b, 0x10) = 0;
  U16(b, 0x12) = (u16)w_;
  U16(b, 0x14) = (u16)h_;
  PTR(b, 0x1c) = op_new(0xc);
  PTR(b, 0x20) = Mem_Alloc((u32)(h * 4 + 0x50));
  u8 *row = PTR(b, 4);
  for (s32 i = 0; *(s16 *)(b + 0x14) + 20 > i; i++) {
    if (*(s16 *)(b + 0x14) == i) row = PTR(b, 4);
    ((u8 *P32 *)PTR(b, 0x20))[i] = row;
    row += w;
  }
  u8 *v = PTR(b, 0x1c);
  PTR(v, 0) = PTR(b, 0x20);
  I32(PTR(b, 0x1c), 8) = h - 1;
  I32(PTR(b, 0x1c), 4) = w - 1;
  return n;
}
static void bitmap_release(u8 *b) {
  Mem_Free(PTR(b, 4)); PTR(b, 4) = 0;
  op_delete(PTR(b, 0x1c)); PTR(b, 0x1c) = 0;
  op_delete(PTR(b, 0x20)); PTR(b, 0x20) = 0;
  strncpy_(b + 8, (const void *)0x004a0848, 8);
  U8(b, 0x10) = 0;
}
/* 00487230 */
void __fastcall Bitmap_Free(u8 *b) { if (PTR(b, 4)) bitmap_release(b); }
/* 00487290 */
void __fastcall Bitmap_dtor(u8 *b) { I32(b, 0) = 0x0049d674; Bitmap_Free(b); }
/* 00487390 */
u8 *__fastcall Bitmap_ctor(u8 *b) {
  I32(b, 8) = 0; I32(b, 0xc) = 0; U8(b, 0x10) = 0;
  I32(b, 0) = 0x0049d674; I32(b, 4) = 0; I32(b, 0x1c) = 0; I32(b, 0x20) = 0;
  return b;
}
/* 004870b0: a bitmap file (u16 w, u16 h, pixels): the path given, or the
   name + the extension at 0x4a2cac; returns 1 if it had pixels */
u32 __thiscall Bitmap_Load(u8 *b, const char *name, const char *path) {
  u8 iff[0x200];
  char buf[0x100];
  u16 wh[2];
  for (int i = 0; i < 0x200; i++) iff[i] = 0;
  if (!path) {
    int n = 0;
    for (; name[n]; n++) buf[n] = name[n];
    for (const char *e = (const char *)0x004a2cac; (buf[n] = *e) != 0; e++) n++;
    path = buf;
  }
  ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))(iff, path, 1, 1, 0);
  IffRead(iff, &wh[0], 2);
  IffRead(iff, &wh[1], 2);
  s32 n = ORIG(0x00486fe0, s32(__thiscall *)(u8 *, const char *, u32, u32))(b, name, wh[0], wh[1]);
  if (n) IffRead(iff, PTR(b, 4), (u32)n);
  ORIG(0x00484090, void(__fastcall *)(u8 *))(iff);
  return n != 0;
}
/* 004873b0: rand() % n (the quotient's high half stays in eax) */
u32 __cdecl Rand_Mod(u32 n_) {
  s32 r = ORIG(0x00491050, s32(__cdecl *)(void))(), n = (s16)n_;
  return ((u32)(r / n) & 0xffff0000u) | (u16)(r % n);
}
static u8 *bitmaps_new(s32 n) {
  u8 *a = op_new((u32)(n * 0x24 + 4));
  if (!a) return 0;
  I32(a, 0) = n;
  for (s32 i = 0; i < n; i++) ORIG(0x00487390, u8 *(__fastcall *)(u8 *))(a + 4 + i * 0x24);
  return a + 4;
}
static void bitmaps_delete(u8 *a) {
  for (s32 i = I32(a, -4) - 1; i >= 0; i--) ORIG(0x00487290, void(__fastcall *)(u8 *))(a + i * 0x24);
  op_delete(a - 4);
}
/* 004872b0: TXMA: n frames of w x h pixels, a random first frame */
void __thiscall AnimTex_ReadFrames(u8 *t, u8 *iff, const u8 *name, u32 w, u32 h, u32 n) {
  s32 sz = (s16)h * (s16)w;
  U16(t, 0x28) = (u16)n;
  PTR(t, 0x24) = bitmaps_new((s16)n);
  if (!PTR(t, 0x24)) Fatal2((const void *)0x004a7f18, -1);
  u8 *f = PTR(t, 0x24);
  for (s32 i = 0; *(s16 *)(t + 0x28) > i; i++, f += 0x24) {
    ORIG(0x00486fe0, s32(__thiscall *)(u8 *, const u8 *, u32, u32))(f, name, w, h);
    IffRead(iff, PTR(f, 4), (u32)sz);
  }
  U16(t, 0x2a) = (u16)ORIG(0x004873b0, u32(__cdecl *)(u32))(U16(t, 0x28));
  CALL0(0x004876c0, t);
}
/* 004873d0: TXMV: n frames of compressed video (size bytes) decoded into
   one w x h bitmap */
void __thiscall AnimTex_ReadVideo(u8 *t, u8 *iff, const u8 *name, u32 w, u32 h, u32 n, u32 size) {
  U16(t, 0x28) = (u16)n;
  PTR(t, 0x2c) = Mem_Alloc(size);
  IffRead(iff, PTR(t, 0x2c), size);
  U16(t, 0x2a) = (u16)ORIG(0x004873b0, u32(__cdecl *)(u32))(U16(t, 0x28));
  ORIG(0x00486fe0, s32(__thiscall *)(u8 *, const u8 *, u32, u32))(t, name, w, h);
  PTR(t, 0xd8) = op_new(0x14);
  PTR(t, 0xdc) = op_new(0x14);
  u8 *v = PTR(t, 0xdc);
  PTR(v, 0) = PTR(t, 4);
  I32(PTR(t, 0xdc), 4) = *(s16 *)(t + 0x12) - 1;
  I32(PTR(t, 0xdc), 8) = *(s16 *)(t + 0x14) - 1;
  I32(PTR(t, 0xdc), 0xc) = 0;
  I32(PTR(t, 0xdc), 0x10) = 0;
  PTR(PTR(t, 0xd8), 0) = PTR(t, 0xdc);
  I32(PTR(t, 0xd8), 4) = 0;
  I32(PTR(t, 0xd8), 8) = 0;
  I32(PTR(t, 0xd8), 0xc) = *(s16 *)(t + 0x12);
  I32(PTR(t, 0xd8), 0x10) = *(s16 *)(t + 0x14);
  CALL0(0x004876c0, t);
}
/* 004875a0 */
void __fastcall AnimTex_dtor(u8 *t) {
  I32(t, 0) = 0x0049d678;
  if (PTR(t, 0x2c)) bitmap_release(t);   /* (TXMV: the pixels are its own) */
  else PTR(t, 4) = 0;
  if (PTR(t, 0x24)) { bitmaps_delete(PTR(t, 0x24)); PTR(t, 0x24) = 0; }
  if (I32(t, 0xd4)) { CALL0(0x00483b10, t + 0x30); I32(t, 0xd4) = 0; }
  Mem_Free(PTR(t, 0x2c)); PTR(t, 0x2c) = 0;
  op_delete(PTR(t, 0xd8)); PTR(t, 0xd8) = 0;
  op_delete(PTR(t, 0xdc)); PTR(t, 0xdc) = 0;
  ORIG(0x00484090, void(__fastcall *)(u8 *))(t + 0x30);
  ORIG(0x00487290, void(__fastcall *)(u8 *))(t);
}
/* 004876c0: next frame: show a frame bitmap, or decode the next video
   frame */
void __fastcall AnimTex_Advance(u8 *t) {
  s16 n = *(s16 *)(t + 0x28);
  if (n <= 0) return;
  U16(t, 0x2a)++;
  if (!(n > *(s16 *)(t + 0x2a))) U16(t, 0x2a) = 0;
  if (!PTR(t, 0x2c)) {
    u8 *f = PTR(t, 0x24) + *(s16 *)(t + 0x2a) * 0x24;
    PTR(t, 4) = PTR(f, 4);
    U16(t, 0x12) = U16(f, 0x12);
    U16(t, 0x14) = U16(f, 0x14);
    PTR(t, 0x20) = PTR(f, 0x20);
    if (PTR(t, 0x1c)) {
      PTR(PTR(t, 0x1c), 0) = PTR(f, 0x20);
      I32(PTR(t, 0x1c), 8) = *(s16 *)(f + 0x14) - 1;
      I32(PTR(t, 0x1c), 4) = *(s16 *)(f + 0x12) - 1;
    }
    return;
  }
  s32 k = *(s16 *)(t + 0x2a);
  if (I32(t, 0xd4)) {
    CALL1(0x004846c0, t + 0x30, (void *)k);
    if (I32(t, 0xcc) > I32(t, 0xd4)) Fatal((const void *)0x004a7f64);
    CALL2(0x004844f0, t + 0x30, (void *)(s32)*(s16 *)(t + 0x2a), PTR(t, 0x2c));
    k = 0;
  }
  u32 sz = (u32)(*(s16 *)(t + 0x14) * *(s16 *)(t + 0x12));
  for (u32 i = 0; i < sz; i++) PTR(t, 4)[i] = 0xff;
  ORIG(0x00471714, void(__cdecl *)(void *, void *, s32, s32, s32))(PTR(t, 0xd8), PTR(t, 0x2c), k, 0, 0);
}
/* 004878d0 */
u8 *__fastcall AnimTex_ctor(u8 *t) {
  I32(t, 8) = 0; I32(t, 0xc) = 0; U8(t, 0x10) = 0;
  I32(t, 0) = 0x0049d674; I32(t, 4) = 0; I32(t, 0x1c) = 0; I32(t, 0x20) = 0;
  CALL0(0x00484230, t + 0x30);
  I32(t, 0) = 0x0049d678;
  I32(t, 0xd8) = 0; U16(t, 0x28) = 0; I32(t, 0xdc) = 0; U16(t, 0x2a) = 0;
  I32(t, 0x2c) = 0; I32(t, 0x24) = 0; I32(t, 0xd4) = 0;
  return t;
}
/* 004877d0 */
void __thiscall TextureSet_Init(u8 *ts, u32 ns, u32 na) {
  U16(ts, 2) = (u16)na;
  U16(ts, 0) = (u16)ns;
  U16(ts, 4) = (u16)(na + ns);
  if ((u16)ns) {
    PTR(ts, 8) = bitmaps_new((u16)ns);
    if (!PTR(ts, 8)) Fatal2((const void *)0x004a7f18, 2);
  }
  u32 m = U16(ts, 2);
  if (m) {
    u8 *a = op_new(m * 0xe0 + 4);
    if (a) {
      I32(a, 0) = (s32)m;
      for (u32 i = 0; i < m; i++) ORIG(0x004878d0, u8 *(__fastcall *)(u8 *))(a + 4 + i * 0xe0);
      PTR(ts, 0xc) = a + 4;
    } else PTR(ts, 0xc) = 0;
    if (!PTR(ts, 0xc)) Fatal2((const void *)0x004a7f18, 2);
  }
}
/* 00487930 */
u32 __thiscall TextureSet_LoadBitmap(u8 *ts, s32 i, const char *name, const char *path) {
  if (U16(ts, 0) > i)
    return ORIG(0x004870b0, u32(__thiscall *)(u8 *, const char *, const char *))(PTR(ts, 8) + i * 0x24, name, path);
  Fatal2((const void *)0x004a7f18, 3);
  return 0;
}
/* 00487970: returns 0 */
u32 __fastcall TextureSet_dtor(u8 *ts) {
  if (PTR(ts, 8)) { bitmaps_delete(PTR(ts, 8)); PTR(ts, 8) = 0; }
  if (PTR(ts, 0xc)) {
    u8 *a = PTR(ts, 0xc);
    for (s32 i = I32(a, -4) - 1; i >= 0; i--) ORIG(0x004875a0, void(__fastcall *)(u8 *))(a + i * 0xe0);
    op_delete(a - 4);
    PTR(ts, 0xc) = 0;
  }
  U16(ts, 4) = 0; U16(ts, 2) = 0; U16(ts, 0) = 0;
  return 0;
}
/* 00487a20: advance every animated texture; returns the count */
u32 __fastcall TextureSet_AdvanceAll(u8 *ts) {
  for (u32 i = 0; U16(ts, 2) > i; i++) CALL0(0x004876c0, PTR(ts, 0xc) + i * 0xe0);
  return U16(ts, 2);
}
/* 00487a80 */
u8 *__thiscall PolyAppr_CreateInstance(u8 *a, void *owner) {
  u8 *p = op_new(0xa8);
  if (!p) return 0;
  return ORIG(0x004884d0, u8 *(__thiscall *)(u8 *, u8 *, void *))(p, a, owner);
}

/* ---- SUPR faces: a face whose detail is a sub-model file (FORM REAL /
   APPR / POLY loaded into a SuprFaceAppr, 0xbc bytes), and for a negative
   distance an explosion list (FORM OBJT / EXTE) ---- */
#define sprintf_ ORIG(0x00490820, int(__cdecl *)(char *, const void *, ...))
static void supr_fail(u32 msg, u8 *iff) {
  if (iff) sprintf_((char *)0x004aa2a8, (const void *)msg, iff);
  else sprintf_((char *)0x004aa2a8, (const void *)msg);
  Fatal((const void *)0x004aa2a8);
}
/* nv vertices at m+0x28; the sub-appearance at m+ap, the distance at
   m+ap+4; quad: File_Open checked, messages with the file */
static u32 supr_mat(u8 *m, s32 nv, u32 ap, const u8 *e, int quad) {
  for (s32 k = 0; k < nv; k++) {
    u8 *v = PTR(m, 0x28 + 4 * k);
    I32(v, 0xc) += I32(m, 0x10); I32(v, 0x10) += I32(m, 0x14); I32(v, 0x14) += I32(m, 0x18);
  }
  I32(m, ap + 4) = *(const s32 *)(e + 0xa);
  I32(m, ap) = 0;
  u8 iff[0x200];
  char nm[12], path[0x90];
  ORIG(0x004834e0, void(__fastcall *)(u8 *))(iff);
  strncpy_(nm, e + 2, 8);
  nm[8] = 0;
  CALL0(0x00489930, (u8 *)nm);
  const char *dir = GLOBAL(0x0049f708, u8) ? (const char *)0x004aa430 : (const char *)0x004a0df8;
  ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))(path, dir, nm, (const char *)0x004a3020);
  s32 ok = ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))(iff, path, 1, 1, 0);
  if (quad && !ok) supr_fail(0x004a3d44, iff);
  if (!FindForm(iff, 0x4c414552)) { supr_fail(quad ? 0x004a3cdc : 0x004a2fac, quad ? iff : 0); goto done; }
  if (!FindForm(iff, 0x52505041)) { supr_fail(quad ? 0x004a3d10 : 0x004a2fac, quad ? iff : 0); goto done; }
  if (!FindForm(iff, 0x594c4f50)) { supr_fail(0x004a2fd0, quad ? iff : 0); goto done; }
  u8 *a = op_new(0xbc);
  if (a) {
    I32(a, 0) = 0x0049c680; I32(a, 4) = 0; I32(a, 0) = 0x0049c650;
    CALL0(0x00487b10, a);
    U16(a, 0x94) = 0; U16(a, 0x96) = 0; U16(a, 0x98) = 0; I32(a, 0x9c) = 0; I32(a, 0xa0) = 0;
    I32(a, 0) = 0x0049c660;
    I32(a, 0xa8) = 0; I32(a, 0xac) = 0; I32(a, 0xb4) = 0; I32(a, 0xb8) = 0;
    I32(a, 0) = 0x0049c670; I32(a, 0xb0) = 0;
    CALL1(0x00488a60, a + 0xb4, (void *)0x100);
    CALL2(0x004657b0, a, iff, a + 0xb4);
    PTR(m, ap) = a;
  } else PTR(m, ap) = 0;
  if (I32(m, ap + 4) < 0) {
    ExitForm(iff);
    ExitForm(iff);
    if (!FindForm(iff, 0x544a424f) || !FindChunk(iff, 0x45545845)) { supr_fail(0x004a2ff4, 0); goto done; }
    u8 *o = op_new(0x1c);
    if (o) {
      I32(o, 0x10) = 0x5dc00;
      I32(o, 4) = 0; I32(o, 0) = 0; I32(o, 0xc) = 0; I32(o, 8) = 0; I32(o, 0x14) = 0; U8(o, 0x18) = 0;
      PTR(PTR(m, ap), 0xb0) = o;
    } else PTR(PTR(m, ap), 0xb0) = 0;
    I32(PTR(PTR(m, ap), 0xb0), 0x10) = ReadInt(iff);
    u32 n = ReadU16(iff) & 0xffff;
    U8(PTR(PTR(m, ap), 0xb0), 0x18) = (u8)ReadByte(iff);
    I32(PTR(PTR(m, ap), 0xb0), 0x14) = 0;
    for (; n; n--) {
      u8 *it = ORIG(0x0040d2e0, u8 *(__cdecl *)(u8 *))(iff);
      u8 *l = PTR(PTR(m, ap), 0xb0);
      if (!it) continue;
      I32(l, 0x14)++;
      if (!PTR(l, 4)) { PTR(l, 4) = it; PTR(l, 0) = it; }
      else { PTR(PTR(l, 4), 4) = it; PTR(l, 4) = it; }
    }
  }
done:
  return ORIG(0x00484090, u32(__fastcall *)(u8 *))(iff);   /* (eax as the original leaves it) */
}
/* 0042b870: SuprTriMat_ctor(p0, p1, p2, rec, supr) */
u32 __thiscall SuprTriMat_ctor(u8 *m, u8 *p0, u8 *p1, u8 *p2, const u8 *rec, const u8 *e) {
  ORIG(0x00488b90, u32(__fastcall *)(u8 *))(m);
  PTR(m, 0x28) = p0; PTR(m, 0x2c) = p1; PTR(m, 0x30) = p2;
  I32(m, 4) = (s8)rec[7];
  U8(m, 0x34) = rec[5];
  U8(m, 0x35) = 0;
  CALL0(0x0042b740, m);
  CALL0(0x0042b7e0, m);
  return supr_mat(m, 3, 0x38, e, 0);
}
/* 0043f2a0: SuprQuadMat_ctor(p0, p1, p2, p3, rec (unused), supr) */
u32 __thiscall SuprQuadMat_ctor(u8 *m, u8 *p0, u8 *p1, u8 *p2, u8 *p3, const u8 *rec, const u8 *e) {
  (void)rec;
  ORIG(0x00488b90, u32(__fastcall *)(u8 *))(m);
  PTR(m, 0x28) = p0; PTR(m, 0x2c) = p1; PTR(m, 0x30) = p2; PTR(m, 0x34) = p3;
  U8(m, 0x39) = 0;
  CALL0(0x0043f130, m);
  CALL0(0x0043f1e0, m);
  return supr_mat(m, 4, 0x3c, e, 1);
}
/* 00431440: SuprFaceAppr_dtor: the explosion list, the vertex cache (freed
   twice, as in the original), then PolyAppr_dtor */
void __fastcall SuprFaceAppr_dtor(u8 *a) {
  u8 *o = PTR(a, 0xb0);
  I32(a, 0) = 0x0049c670;
  if (o) { CALL0(0x0040d990, o); op_delete(o); }
  CALL0(0x00488ae0, a + 0xb4);
  CALL0(0x00488ae0, a + 0xb4);
  CALL0(0x00464050, a);
}
/* 00431490 */
u8 *__thiscall SuprFaceAppr_CreateInstance(u8 *a, void *owner) {
  u8 *p = op_new(0xa8);
  if (!p) return 0;
  return ORIG(0x004314e0, u8 *(__thiscall *)(u8 *, u8 *, void *))(p, a, owner);
}
/* 004314e0 */
u8 *__thiscall SuprFaceApprInst_ctor(u8 *p, u8 *a, void *owner) {
  ORIG(0x004884d0, u8 *(__thiscall *)(u8 *, u8 *, void *))(p, a, owner);
  I32(p, 0) = 0x0049c798;
  return p;
}
/* 0043e550 */
u8 *__thiscall SuprAppr_CreateInstance(u8 *a, void *owner) {
  u8 *p = op_new(0xa8);
  if (!p) return 0;
  return ORIG(0x0043e5a0, u8 *(__thiscall *)(u8 *, u8 *, void *))(p, a, owner);
}
/* the scalar deleting dtors: dtor, then op_delete if bit 0 */
#define DELDTOR(name, dtor) \
  u8 *__thiscall name(u8 *p, u32 fl) { ORIG(dtor, void(__fastcall *)(u8 *))(p); if (fl & 1) op_delete(p); return p; }
DELDTOR(SuprFaceApprInst_DeletingDtor, 0x00488550)
DELDTOR(Appr_DeletingDtor_42bbe0, 0x0048d3b0)
DELDTOR(MeshAppr_DeletingDtor_42bc00, 0x00487b50)
DELDTOR(PolyAppr_DeletingDtor_42bc20, 0x00464050)
DELDTOR(SuprFaceAppr_DeletingDtor, 0x00431440)
DELDTOR(SuprApprInst_DeletingDtor, 0x0043ef30)
/* 0043e5a0: SuprApprInst_ctor: a PolyApprInst whose SUPR faces each make
   their sub-instance (face vt 0x2c, given the owner at +8) */
u8 *__thiscall SuprApprInst_ctor(u8 *p, u8 *a, void *owner) {
  ORIG(0x004884d0, u8 *(__thiscall *)(u8 *, u8 *, void *))(p, a, owner);
  I32(p, 0) = 0x0049c9d0;
  if (!I32(a, 0xac)) { Fatal((const void *)0x004a3c8c); return p; }
  u8 *e = PTR(a, 0xa8);
  for (s32 i = 0; I32(a, 0xac) > i; i++, e += 0xe) {
    u8 *f = PTR(a, 0x14) + ((u16 *)PTR(a, 0x28))[*(s16 *)e];
    ((void(__thiscall *)(u8 *, void *))(*(void *P32 *P32 *)f)[0x2c / 4])(f, PTR(p, 8));
  }
  return p;
}
/* 0043ef30: SuprApprInst_dtor: release the sub-instances (face vt 0x24) */
void __fastcall SuprApprInst_dtor(u8 *p) {
  u8 *a = PTR(p, 4);
  I32(p, 0) = 0x0049c9d0;
  u16 *l = (u16 *)PTR(a, 0x2c);
  u8 *fs = PTR(p, 0x18);
  s32 n = *(s16 *)(a + 0x4c);
  if (l && n > 0)
    for (; n; n--, l++) { u8 *f = fs + *l; ((void(__fastcall *)(u8 *))(*(void *P32 *P32 *)f)[0x24 / 4])(f); }
  ORIG(0x00488550, void(__fastcall *)(u8 *))(p);
}

const Hook loader_hooks[] = {
  {0x0042b870, (void *)SuprTriMat_ctor, "SuprTriMat_ctor"}, {0x0043f2a0, (void *)SuprQuadMat_ctor, "SuprQuadMat_ctor"},
  {0x00431440, (void *)SuprFaceAppr_dtor, "SuprFaceAppr_dtor"}, {0x00431490, (void *)SuprFaceAppr_CreateInstance, "SuprFaceAppr_CreateInstance"},
  {0x004314e0, (void *)SuprFaceApprInst_ctor, "SuprFaceApprInst_ctor"}, {0x004314c0, (void *)SuprFaceApprInst_DeletingDtor, "SuprFaceApprInst_DeletingDtor"},
  {0x0042bbe0, (void *)Appr_DeletingDtor_42bbe0, "Appr_DeletingDtor_42bbe0"}, {0x0042bc00, (void *)MeshAppr_DeletingDtor_42bc00, "MeshAppr_DeletingDtor_42bc00"},
  {0x0042bc20, (void *)PolyAppr_DeletingDtor_42bc20, "PolyAppr_DeletingDtor_42bc20"}, {0x0042bc40, (void *)SuprFaceAppr_DeletingDtor, "SuprFaceAppr_DeletingDtor"},
  {0x0043e550, (void *)SuprAppr_CreateInstance, "SuprAppr_CreateInstance"}, {0x0043e580, (void *)SuprApprInst_DeletingDtor, "SuprApprInst_DeletingDtor"},
  {0x0043e5a0, (void *)SuprApprInst_ctor, "SuprApprInst_ctor"}, {0x0043ef30, (void *)SuprApprInst_dtor, "SuprApprInst_dtor"},
  {0x00486fe0, (void *)Bitmap_Alloc_, "Bitmap_Alloc"}, {0x00487230, (void *)Bitmap_Free, "Bitmap_Free"},
  {0x00487290, (void *)Bitmap_dtor, "Bitmap_dtor"}, {0x00487390, (void *)Bitmap_ctor, "Bitmap_ctor"},
  {0x004870b0, (void *)Bitmap_Load, "Bitmap_Load"}, {0x004873b0, (void *)Rand_Mod, "Rand_Mod"},
  {0x004872b0, (void *)AnimTex_ReadFrames, "AnimTex_ReadFrames"}, {0x004873d0, (void *)AnimTex_ReadVideo, "AnimTex_ReadVideo"},
  {0x004875a0, (void *)AnimTex_dtor, "AnimTex_dtor"}, {0x004876c0, (void *)AnimTex_Advance, "AnimTex_Advance"},
  {0x004878d0, (void *)AnimTex_ctor, "AnimTex_ctor"}, {0x004877d0, (void *)TextureSet_Init, "TextureSet_Init"},
  {0x00487930, (void *)TextureSet_LoadBitmap, "TextureSet_LoadBitmap"}, {0x00487970, (void *)TextureSet_dtor, "TextureSet_dtor"},
  {0x00487a20, (void *)TextureSet_AdvanceAll, "TextureSet_AdvanceAll"}, {0x00487a80, (void *)PolyAppr_CreateInstance, "PolyAppr_CreateInstance"},
  {0x004665e0, (void *)PolyAppr_ReadTriFaces, "PolyAppr_ReadTriFaces"}, {0x004646c0, (void *)PolyAppr_ReadVTRI, "PolyAppr_ReadVTRI"},
  {0x00465a90, (void *)PolyAppr_ReadQuadFaces, "PolyAppr_ReadQuadFaces"},
  {0x00466480, (void *)PolyAppr_ReadQuadMaps, "PolyAppr_ReadQuadMaps"}, {0x00466f20, (void *)PolyAppr_ReadTriMaps, "PolyAppr_ReadTriMaps"},
  {0x00464fc0, (void *)PolyAppr_ReadPrimitives, "PolyAppr_ReadPrimitives"},
  {0x00464200, (void *)PolyAppr_ReadTextures, "PolyAppr_ReadTextures"}, {0x004653e0, (void *)PolyAppr_ReadTXMS, "PolyAppr_ReadTXMS"},
  {0x004658d0, (void *)PolyAppr_ReadTextureNames, "PolyAppr_ReadTextureNames"}, {0x00465920, (void *)PolyAppr_ReadUVXY, "PolyAppr_ReadUVXY"},
  {0x00465a10, (void *)PolyAppr_ReadQUAD, "PolyAppr_ReadQUAD"}, {0x00464440, (void *)PolyAppr_ReadAttributes, "PolyAppr_ReadAttributes"},
  {0x004645b0, (void *)PolyAppr_FaceHasSupr, "PolyAppr_FaceHasSupr"}, {0x004645f0, (void *)PolyAppr_FindSupr, "PolyAppr_FindSupr"},
  {0x00464620, (void *)PolyAppr_ReadSUPR, "PolyAppr_ReadSUPR"}, {0x004655a0, (void *)PolyAppr_ReadTRIS, "PolyAppr_ReadTRIS"},
  {0x004656a0, (void *)PolyAppr_ReadDetail, "PolyAppr_ReadDetail"}, {0x004657b0, (void *)PolyAppr_Load, "PolyAppr_Load"},
  {0x00465840, (void *)PolyAppr_ReadVerts, "PolyAppr_ReadVerts"},
  {0x00463ba0, (void *)Appearance_Load, "Appearance_Load"}, {0x00487b10, (void *)Appearance_InitBase, "Appearance_InitBase"},
  {0x00463f00, (void *)TextureSet_Clear, "FUN_00463f00"}, {0x00463f20, (void *)MeshAppr_ctor, "MeshAppr_ctor"},
  {0x00463f40, (void *)PolyAppr_ctor, "PolyAppr_ctor"}, {0x00464000, (void *)Face_ctorThis, "FUN_00464000"},
  {0x00487b50, (void *)MeshAppr_dtor, "MeshAppr_dtor"}, {0x0048d3b0, (void *)Appr_dtor, "Appr_dtor"},
  {0x0048d3c0, (void *)Appr_CreateInstance, "Appr_CreateInstance"}, {0x00464050, (void *)PolyAppr_dtor, "PolyAppr_dtor"},
  {0x00463fa0, (void *)PolyAppr_DeletingDtor, "FlatAppr_DeletingDtor"}, {0x00463fc0, (void *)PolyAppr_DeletingDtor, "ShieldAppr_DeletingDtor"},
  {0x00463fe0, (void *)PolyAppr_DeletingDtor, "DfltAppr_DeletingDtor"}, {0x00464030, (void *)PolyAppr_DeletingDtor, "SuprAppr_DeletingDtor"},
  {0x00464010, (void *)LaserAppr_DeletingDtorA, "LaserAppr_DeletingDtor"}, {0x00464090, (void *)PolyAppr_AnimateTextures, "PolyAppr_AnimateTextures"},
  {0x00464100, (void *)PolyAppr_ReadLines, "PolyAppr_ReadLines"}, {0x00464140, (void *)PolyAppr_ReadSprites, "PolyAppr_ReadSprites"},
  {0x00464180, (void *)PolyAppr_ReadParts, "PolyAppr_ReadParts"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- the arena: never reused (opened files stay linked into the game's
   lists and caches), each side gets a fresh region; a word that differs
   is still equal when both sides point to the same offset in their own
   region */
#define ARENA_SIZE (400u << 20)
static u8 *g_arena;
static u32 g_used, g_base, g_nalloc, g_nfree;
static u32 g_alog[4096];   /* allocation sizes and frees, in order */
static void *arena_get(u32 n) {
  if (g_nalloc < 4096) g_alog[g_nalloc] = n;
  g_nalloc++;
  n = (n + 15) & ~15u;
  if (g_used + n > ARENA_SIZE) return 0;
  void *p = g_arena + g_used;
  g_used += n;
  return p;
}
static void *__cdecl a_new(u32 n) { return arena_get(n); }
static void *__cdecl a_alloc(u32 n) { return arena_get(n); }
static void *__cdecl a_calloc(u32 n, u32 m) {   /* (the port's thunk and calloc call its Mem_Alloc directly: redirected too) */
  u64 sz = (u64)n * m;
  if (sz >> 32) return 0;
  u8 *p = arena_get((u32)sz);
  if (p) for (u32 i = 0; i < (u32)sz; i++) p[i] = 0;
  return p;
}
static void __cdecl a_free(void *p) {
  u32 o = (u8 *)p - g_arena;
  if (g_nalloc < 4096) g_alog[g_nalloc] = 0x80000000u | (p && o >= g_base && o < g_used ? o - g_base : 0xffffff);
  g_nalloc++; g_nfree++;
}
static u8 g_sv[6][5];
static void arena_on(int on) {
  static const u32 at[6] = {0x491080, 0x490810, 0x480b0b, 0x480c92, 0x480afb, 0x480dae};
  static void *const fn[6] = {(void *)a_new, (void *)a_free, (void *)a_alloc, (void *)a_free, (void *)a_alloc, (void *)a_calloc};
  for (int i = 0; i < 6; i++) port_redirect(at[i], on ? fn[i] : 0, g_sv[i]);
}
/* for other files' late tests: a fresh arena region with the allocators
   redirected (begin returns its start), then the bytes used, allocation and
   free counts and the allocation log */
u8 *port_arena_begin(void) {
  if (!g_arena) {
    g_arena = VirtualAlloc(0, ARENA_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!g_arena) return 0;
    for (u32 i = 0; i < ARENA_SIZE; i += 4) *(u32 *)(g_arena + i) = 0xcdcdcdcd;
  }
  g_base = g_used; g_nalloc = 0; g_nfree = 0;
  arena_on(1);
  return g_arena + g_used;
}
u32 port_arena_end(u32 *nalloc, u32 *nfree, const u32 **alog) {
  arena_on(0);
  u32 used = g_used - g_base;
  *nalloc = g_nalloc; *nfree = g_nfree; *alog = g_alog;
  g_used = (g_used + 0xffff) & ~0xffffu;
  return used;
}
/* words equal, or pointers to the same offset of their region */
static int same_word(u32 a, u32 b, u32 ba, u32 bb, u32 n) { return a == b || (a - ba < n && a - ba == b - bb); }

/* open name.iff the way SuprTriMat_ctor does, enter FORM REAL, and run
   Appearance_Load; returns the appearance or 0 */
static u32 load_model(const char *name, u8 *iff) {
  char nm[16], path[0x90];
  for (int i = 0; i < 16; i++) nm[i] = 0;
  for (int i = 0; i < 8 && name[i]; i++) nm[i] = name[i];
  ORIG(0x004834e0, void(__fastcall *)(u8 *))(iff);
  const char *dir = GLOBAL(0x0049f708, u8) ? (const char *)0x004aa430 : (const char *)0x004a0df8;
  ORIG(0x00489980, void(__thiscall *)(char *, const char *, const char *, const char *))(path, dir, nm, (const char *)0x004a3020);
  ORIG(0x00483a00, s32(__thiscall *)(u8 *, const char *, s32, s32, s32))(iff, path, 1, 1, 0);
  u32 r = 0;
  if (ORIG(0x004835b0, s32(__thiscall *)(u8 *, u32, u32))(iff, 0x4c414552, 0))
    r = (u32)ORIG(0x00463ba0, void *(__cdecl *)(u8 *))(iff);
  ORIG(0x00484090, void(__fastcall *)(u8 *))(iff);
  return r;
}
static const char *const g_models[] = {
  "F013", "LSTAR", "PLASGUN", "BOLT", "STMECH1", "AFBURN2", "NEBULA1", "MISTANK", "SHLDFX",
  "EXPLODE", "ARROW", "DEPOT", "BEHEMOTH", "CARGO", "BLOODFNG", "EXCAL", "JKRU",
  "RAPTORQ", "TCUBE", "TRNTST", "MISSILE", "BARRKD", "KCARRIER", "KDREAD", "VICTORY",
  "TBASE", "KASBASE", "BAB6", "L8XZ", 0};
static u32 g_inst_off[2];
static int t_loadmodels(void) {
  int bad = 0;
  if (!g_arena) {
    g_arena = VirtualAlloc(0, ARENA_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!g_arena) { log_fmt("  arena: VirtualAlloc failed\n"); return 1; }
    for (u32 i = 0; i < ARENA_SIZE; i += 4) *(u32 *)(g_arena + i) = 0xcdcdcdcd;
  }
  static u32 alog0[4096];
  static u8 iff[2][0x200];
  for (int m = 0; g_models[m]; m++) {
    u32 r[2], st[2], used[2], na[2], nf[2];
    u32 seed = GLOBAL(0x004a834c, u32);
    {   /* warm the file caches: a load in its own region (the game heap runs out after a few big models) */
      static u8 wiff[0x200];
      for (int k = 0; k < 0x200; k++) wiff[k] = 0;
      g_base = g_used; g_nalloc = 0; g_nfree = 0;
      arena_on(1);
      u32 w = load_model(g_models[m], wiff);
      if (w) ((void(__thiscall *)(void *, u32))(*(void *P32 *P32 *)w)[0])((void *)w, 1);
      arena_on(0);
      g_used = (g_used + 0xffff) & ~0xffffu;
    }
    GLOBAL(0x004a834c, u32) = seed;
    for (int s = 0; s < 2; s++) {
      g_base = st[s] = g_used; g_nalloc = 0; g_nfree = 0;
      for (int k = 0; k < 0x200; k++) iff[s][k] = 0;
      GLOBAL(0x004a834c, u32) = seed;
      if (!s) port_hooks_swap();
      arena_on(1);
      r[s] = load_model(g_models[m], iff[s]);
      if (r[s]) {   /* an instance, then delete both (vt 4 CreateInstance, vt 0 deleting dtor) */
        static u8 own[0x100];   /* one owner for both sides: the instance stores its address */
        for (int k = 0; k < 0x100; k++) own[k] = 0;
        void **vt = *(void *P32 *P32 *)r[s];
        u8 *in = ((u8 *(__thiscall *)(void *, void *))vt[1])((void *)r[s], own);
        g_inst_off[s] = in ? (u32)(in - g_arena) - st[s] : 0xffffffff;
        if (in) ((void(__thiscall *)(void *, u32))(*(void *P32 *P32 *)in)[0])(in, 1);
        ((void(__thiscall *)(void *, u32))vt[0])((void *)r[s], 1);
      }
      arena_on(0);
      if (!s) port_hooks_swap();
      used[s] = g_used - st[s]; na[s] = g_nalloc; nf[s] = g_nfree;
      if (!s) for (u32 i = 0; i < 4096; i++) alog0[i] = g_alog[i];
      g_used = (g_used + 0xffff) & ~0xffffu;
    }
    u32 ba = (u32)g_arena + st[0], bb = (u32)g_arena + st[1], n = used[0];
    int d = !same_word(r[0], r[1], ba, bb, n) || used[0] != used[1] || na[0] != na[1] || nf[0] != nf[1];
    u32 first = 0xffffffff, ndiff = 0;
    for (u32 i = 0; i + 4 <= used[0] && i + 4 <= used[1]; i += 4)
      if (!same_word(*(u32 *)(g_arena + st[0] + i), *(u32 *)(g_arena + st[1] + i), ba, bb, n)) { if (first == 0xffffffff) first = i; ndiff++; }
    for (u32 i = 0; i < na[0] && i < 4096; i++) if (alog0[i] != g_alog[i]) { d = 1; break; }
    /* (the closed IffFile structs hold different OS file handles: not compared) */
    if (ndiff) d = 1;
    log_fmt("  %s: appr +%x / +%x, %u bytes in %u allocs (%u frees)", g_models[m], r[0] - ba, r[1] - bb, used[0], na[0], nf[0]);
    if (d && bad < 3) {
      log_fmt("\n    allocs:");
      for (u32 i = 0; i < 12 && i < na[0]; i++) log_fmt(" %x/%x", alog0[i], g_alog[i]);
    }
    if (first != 0xffffffff) log_fmt(" [inst +%x, word at inst+%x]", g_inst_off[0], first - g_inst_off[0]);
    if (first != 0xffffffff) log_fmt(" [%x vs %x]", *(u32 *)(g_arena + st[0] + first), *(u32 *)(g_arena + st[1] + first));
    if (d) log_fmt(" DIFF: used %u, allocs %u, frees %u, %u words differ from +%x\n", used[1], na[1], nf[1], ndiff, first);
    else log_fmt(" same\n");
    bad += d;
  }
  return bad;
}
/* the SUPR mat ctors on real SUPR entries (the triangle one has no user
   in the shipped models), then the sub-appearance released; each side in
   its own arena region, compared as in "load models" */
static int t_suprmats(void) {
  static const struct { const char *P32 nm; s32 dist; } ent[] = {{"BESUP", -256}, {"ASSUPER", 6400}, {"DEPOSUPE", -256}, {"BABHNG", 128000}, {"KHANG", -256}};
  static u8 e[16], rec[8];
  static u32 alog0[4096];
  static u8 pre[1u << 20];
  u32 pre_n = 0;
  int bad = 0, pre_d = 0;
  if (!g_arena) {
    g_arena = VirtualAlloc(0, ARENA_SIZE, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
    if (!g_arena) { log_fmt("  arena: VirtualAlloc failed\n"); return 1; }
    for (u32 i = 0; i < ARENA_SIZE; i += 4) *(u32 *)(g_arena + i) = 0xcdcdcdcd;
  }
  for (int c = 0; c < 10; c++) {
    int quad = c & 1;
    for (int k = 0; k < 16; k++) e[k] = 0;
    for (int k = 0; k < 8 && ent[c >> 1].nm[k]; k++) e[2 + k] = (u8)ent[c >> 1].nm[k];
    *(s32 *)(e + 0xa) = ent[c >> 1].dist;
    for (int k = 0; k < 8; k++) rec[k] = (u8)(0x35 * k + c);
    u32 r[2], st[2], used[2], na[2], nf[2], mo[2];
    u32 seed = GLOBAL(0x004a834c, u32);
    for (int s = -1; s < 2; s++) {   /* -1: a warm-up (the file cache), not compared */
      g_base = g_used; if (s >= 0) st[s] = g_used;
      g_nalloc = 0; g_nfree = 0;
      GLOBAL(0x004a834c, u32) = seed;
      if (!s) port_hooks_swap();
      arena_on(1);
      u8 *m = arena_get(0x48), *v = arena_get(4 * 0x20);
      for (int k = 0; k < 0x48; k++) m[k] = (u8)(0x11 * k + 3);
      for (int k = 0; k < 4 * 0x20; k += 4) *(s32 *)(v + k) = (s32)(((u32)(k + 7) * (u32)(k + 7) * 0x9e3779b1u) >> 14) - 0x20000;   /* a real triangle: a non-zero normal */
      if (s >= 0) mo[s] = (u32)(m - g_arena) - st[s];
      u32 rr;
      if (quad) rr = ORIG(0x0043f2a0, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(m, v, v + 0x20, v + 0x40, v + 0x60, rec, e);
      else rr = ORIG(0x0042b870, u32(__thiscall *)(u8 *, u8 *, u8 *, u8 *, u8 *, u8 *))(m, v, v + 0x20, v + 0x40, rec, e);
      /* the state before the release too (the release clears what it frees) */
      if (s == 0) { pre_n = g_used - st[0]; for (u32 i = 0; i < pre_n && i < sizeof pre; i++) pre[i] = g_arena[st[0] + i]; }
      if (s == 1) {
        u32 n1 = g_used - st[1], ba = (u32)g_arena + st[0], bb = (u32)g_arena + st[1];
        pre_d = n1 != pre_n;
        for (u32 i = 0; i + 4 <= n1 && i + 4 <= pre_n && i + 4 <= sizeof pre; i += 4)
          if (!same_word(*(u32 *)(pre + i), *(u32 *)(g_arena + st[1] + i), ba, bb, pre_n)) { pre_d = 1; break; }
      }
      CALL0(quad ? 0x0043f1d0 : 0x0042b730, m);   /* release the sub-appearance */
      arena_on(0);
      if (!s) port_hooks_swap();
      if (s < 0) { g_used = (g_used + 0xffff) & ~0xffffu; continue; }
      r[s] = rr;
      used[s] = g_used - st[s]; na[s] = g_nalloc; nf[s] = g_nfree;
      if (!s) for (u32 i = 0; i < 4096; i++) alog0[i] = g_alog[i];
      g_used = (g_used + 0xffff) & ~0xffffu;
    }
    u32 ba = (u32)g_arena + st[0], bb = (u32)g_arena + st[1], n = used[0], first = 0xffffffff, ndiff = 0;
    int d = used[0] != used[1] || na[0] != na[1] || nf[0] != nf[1] || mo[0] != mo[1];
    for (u32 i = 0; i + 4 <= used[0] && i + 4 <= used[1]; i += 4)
      if (!same_word(*(u32 *)(g_arena + st[0] + i), *(u32 *)(g_arena + st[1] + i), ba, bb, n)) { if (first == 0xffffffff) first = i; ndiff++; }
    for (u32 i = 0; i < na[0] && i < 4096; i++) if (alog0[i] != g_alog[i]) { d = 1; break; }
    /* (eax: the IffFile dtor's, compared too) */
    if (r[0] != r[1]) d = 1;
    if (ndiff || pre_d) d = 1;
    if (pre_d) log_fmt("  (differs before the release)\n");
    log_fmt("  %s %s: %u bytes in %u allocs (%u frees), eax %x / %x", quad ? "quad" : "tri", ent[c >> 1].nm, used[0], na[0], nf[0], r[0], r[1]);
    if (d) {
      u32 j = 0;
      while (j < na[0] && j < 4096 && alog0[j] == g_alog[j]) j++;
      log_fmt(" DIFF: used %u, allocs %u, %u words differ from +%x (mat +%x); allocs from %u:", used[1], na[1], ndiff, first, mo[0], j);
      for (u32 i = j > 2 ? j - 2 : 0; i < j + 6 && i < 4096; i++) log_fmt(" %x/%x", alog0[i], g_alog[i]);
      log_fmt("\n");
    }
    else log_fmt(" same\n");
    bad += d;
  }
  return bad;
}
const Test loader_late_tests[] = {{"load models", t_loadmodels}, {"supr mats", t_suprmats}, {0}};
#else
const Test loader_late_tests[] = {{0}};
#endif
