/* Face lighting (WC3W.EXE Lights_* and the face vtable +0 reset / +0x20
   shade methods). Ported from the assembly.

   Lights (g_Lights 0x4b35c0): +4 list head (node: +4 next, +8 Light *),
   +0xc ambient, +0x10 brightness (percent -> 0..0x100), +0x14 scaled
   ambient, +0x18 extra (counted while +0x1c is set), +0x1c single light
   (g 0x4b35dc: Light_Intensity instead of Lights_Intensity). Light: +0
   directional, +4 position or direction, +0x10 intensity, +0x14 scaled
   intensity, +0x18 object-space direction (normalised).

   Intensities: per light, normal . direction > 0 adds intensity*dot >> 8
   (Lights_Intensity stops adding at 0xff and returns the low byte with
   the ambient; Light_Intensity clamps to 0xff). The normal is normalised
   in place (for Gouraud faces the mesh vertex normal itself).

   Faces cache their lighting per frame: Gouraud faces copy the vertex
   intensities (computed once per vertex, cache +0x14 lit / +0x18 value)
   into bytes ending in a flag byte (bit 0 done); lit faces compute one
   colour (lit struct: +0 colour, +2 intensity, +3 flags) with separate
   "computed" and "back side" bits (tri C=2 B=1, quad C=1 B=2): two-sided
   faces seen from behind light with the negated normal. The +0 reset
   clears the bit. Flat faces take Palette_DepthShade of the material
   colour. */
#include "../port.h"
#include "../gfx.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define g_Lights ((u8 *)0x004b35c0)
#define g_SingleLight GLOBAL(0x004b35dc, u8)
s32 __cdecl FixedDiv(s32 a, s32 b);
s32 *__cdecl Vec3_MulMatrix(s32 *v, const s32 *m);
s32 __cdecl Vec3_ApproxLength(s32 x, s32 y, s32 z);
s32 __cdecl Vec3_Dot(const s32 *a, const s32 *b);
u8 __fastcall Face_IsScreenBackFace(u8 *f);
#define Palette_DepthShade_ ORIG(0x00488bc0, u8(__stdcall *)(u32))

/* 0046dc20 */
s32 *__fastcall Vec3_NormalizeFast(s32 *v) {
  s32 len = Vec3_ApproxLength(v[0], v[1], v[2]);
  if (len) { v[0] = FixedDiv(v[0], len); v[1] = FixedDiv(v[1], len); v[2] = FixedDiv(v[2], len); }
  return v;
}
#define FOR_LIGHTS(L, n) for (u8 *n = PTR(L, 4); n; n = PTR(n, 4))
/* 004886a0 */
void __thiscall Lights_SetBrightness(u8 *L, s32 pc) { I32(L, 0x10) = pc > 100 ? 0x100 : (pc << 8) / 100; }
/* 00488830 */
void __fastcall Lights_Normalize(u8 *L) {
  s32 total = I32(L, 0xc);
  if (U8(L, 0x1c)) total += I32(L, 0x18);
  FOR_LIGHTS(L, n) total += I32(PTR(n, 8), 0x10);
  if (total) {
    FOR_LIGHTS(L, n) I32(PTR(n, 8), 0x14) = I32(PTR(n, 8), 0x10) * I32(L, 0x10) / total;
    I32(L, 0x14) = I32(L, 0x10) * I32(L, 0xc) / total;
  } else {
    FOR_LIGHTS(L, n) I32(PTR(n, 8), 0x14) = 0;
    I32(L, 0x14) = 0;
  }
}
/* 004886d0 */
void __thiscall Lights_SetAmbient(u8 *L, s32 a) { I32(L, 0xc) = a; Lights_Normalize(L); }
/* 00488620 */
void __fastcall Lights_Init(u8 *L) { U8(L, 0x1c) = 1; I32(L, 0xc) = 0; Lights_SetBrightness(L, 100); }
/* 004887b0: light directions into object space */
void __thiscall Lights_ToObjectSpace(u8 *L, const s32 *orient, const s32 *pos) {
  FOR_LIGHTS(L, n) {
    u8 *l = PTR(n, 8);
    s32 *d = (s32 *)(l + 0x18);
    d[0] = I32(l, 4); d[1] = I32(l, 8); d[2] = I32(l, 0xc);
    if (!U8(l, 0)) { d[0] -= pos[0]; d[1] -= pos[1]; d[2] -= pos[2]; }
    Vec3_MulMatrix(d, orient);
    Vec3_NormalizeFast(d);
  }
}
/* 004888c0 (pos unused) */
u8 __thiscall Lights_Intensity(u8 *L, const s32 *pos, s32 *normal) {
  (void)pos;
  s32 sum = 0;
  for (u8 *n = PTR(L, 4); n && sum < 0xff; n = PTR(n, 4)) {
    u8 *l = PTR(n, 8);
    s32 d = Vec3_Dot((s32 *)(l + 0x18), Vec3_NormalizeFast(normal));
    if (d > 0) sum += I32(l, 0x14) * d >> 8;
  }
  return (u8)(sum + I32(L, 0x14));
}
/* 00488930: the first light only */
s32 __thiscall Light_Intensity(u8 *L, s32 *normal) {
  u8 *l = PTR(PTR(L, 4), 8);
  s32 d = Vec3_Dot((s32 *)(l + 0x18), Vec3_NormalizeFast(normal));
  s32 v = d > 0 ? I32(l, 0x14) * d >> 8 : 0;
  v += I32(L, 0x14);
  return v > 0xff ? 0xff : v;
}
static u8 intensity(const s32 *pos, s32 *normal) {
  return g_SingleLight ? (u8)Light_Intensity(g_Lights, normal) : Lights_Intensity(g_Lights, pos, normal);
}

/* ---- the light list (Lights is an SList of nodes: +0 vtable 0x49d6ac,
   +8 Light *) */
#define op_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
void __thiscall SList_Append(u8 *l, u8 *n);
void __thiscall List_RemoveAndDelete(u8 *l, u8 *n, u8 *prev);
void __fastcall SList_DeleteAll(u8 *l);
s32 __fastcall List_Count(u8 *l);
/* 0046deb0 */
s32 __thiscall Vec3_Set(s32 *v, s32 x, s32 y, s32 z) { v[0] = x; v[1] = y; v[2] = z; return x; }
/* 004885f0: Light(intensity, x, y, z, directional) (returns x, sic) */
s32 __thiscall Light_ctor(u8 *l, s32 intensity, s32 x, s32 y, s32 z, u32 directional) {
  U8(l, 0) = (u8)directional;
  s32 r = Vec3_Set((s32 *)(l + 4), x, y, z);
  I32(l, 0x10) = intensity;
  return r;
}
/* 00488660: free every light and its node */
void __fastcall Lights_DeleteAll(u8 *L) {
  for (u8 *n; (n = PTR(L, 4));) { op_delete(PTR(n, 8)); List_RemoveAndDelete(L, n, 0); }
}
/* 00488640 */
void __fastcall Lights_dtor(u8 *L) {
  I32(L, 0) = 0x0049d6a8;
  Lights_DeleteAll(L);
  I32(L, 0) = 0x0049bd24;
  SList_DeleteAll(L);
}
/* 004885a0 */
u8 *__thiscall Lights_DeletingDtor(u8 *L, u32 flags) { Lights_dtor(L); if (flags & 1) op_delete(L); return L; }
/* 00488740: the node's deleting destructor (the light stays) */
u8 *__thiscall LightNode_DeletingDtor(u8 *n, u32 flags) { I32(n, 0) = 0x0049bd2c; if (flags & 1) op_delete(n); return n; }
/* 004886e0: more than one light clears the single-light flag */
void __thiscall Lights_Append(u8 *L, u8 *light) {
  u8 *n = op_new(0xc);
  if (n) { I32(n, 0) = 0x0049bd2c; I32(n, 4) = 0; I32(n, 0) = 0x0049d6ac; I32(n, 8) = (s32)light; }
  SList_Append(L, n);
  if ((u32)List_Count(L) > 1) U8(L, 0x1c) = 0;
  Lights_Normalize(L);
}
/* 00488760 */
void __thiscall Lights_Add(u8 *L, s32 intensity, s32 x, s32 y, s32 z, u32 directional) {
  u8 *l = op_new(0x24);
  if (l) Light_ctor(l, intensity, x, y, z, directional);
  Lights_Append(L, l);
}

/* lit colour of a flat-lit / tex-lit face (lit: +2 intensity, +3 flags) */
static void lit_compute(u8 *lit, u8 *f, u8 C, u8 B) {
  u8 *mat = PTR(f, 4);
  s32 c[3] = {I32(mat, 0x1c), I32(mat, 0x20), I32(mat, 0x24)}, n[3] = {I32(mat, 0x10), I32(mat, 0x14), I32(mat, 0x18)};
  if (I32(mat, 4)) {   /* two-sided (the dword is tested) */
    if (Face_IsScreenBackFace(f)) {
      if ((U8(lit, 3) & B) && (U8(lit, 3) & C)) return;
      s32 m[3] = {-n[0], -n[1], -n[2]};
      U8(lit, 3) |= B | C;
      U8(lit, 2) = intensity(c, m);
    } else {
      if (!(U8(lit, 3) & B) && (U8(lit, 3) & C)) return;
      U8(lit, 3) = (u8)((U8(lit, 3) & ~B) | C);
      U8(lit, 2) = intensity(c, n);
    }
  } else if (!(U8(lit, 3) & C)) {
    U8(lit, 2) = intensity(c, n);
    U8(lit, 3) |= C;
  }
}
void __thiscall TriLit_Compute(u8 *lit, u8 *f) { lit_compute(lit, f, 2, 1); }    /* 0048e9e0, 0042ca10 */
void __thiscall QuadLit_Compute(u8 *lit, u8 *f) { lit_compute(lit, f, 1, 2); }   /* 0048b030, 00440460 */

/* Gouraud: vertex intensities, each vertex lit once per frame */
static void gouraud_light_q(u8 *f, int nv, int out, int flag, int last_sv) {
  if (U8(f, flag) & 1) return;
  for (int i = 0; i < nv; i++) {
    u8 *sv = PTR(f, 8 + 4 * (i == 3 ? last_sv : i)), *mv = PTR(PTR(f, 4), 0x28 + 4 * i);
    if (!U8(sv, 0x14)) { U8(sv, 0x18) = intensity((s32 *)mv, (s32 *)(mv + 0xc)); U8(sv, 0x14) = 1; }
    U8(f, out + i) = U8(sv, 0x18);
  }
  U8(f, flag) |= 1;
}
static void gouraud_light(u8 *f, int nv, int out, int flag) { gouraud_light_q(f, nv, out, flag, 3); }
/* SUPR Gouraud: copy the vertex intensities (lit elsewhere) */
static void supr_gouraud_q(u8 *f, int nv, int out, int flag, int last_sv) {
  if (U8(f, flag) & 1) return;
  for (int i = 0; i < nv; i++) U8(f, out + i) = U8(PTR(f, 8 + 4 * (i == 3 ? last_sv : i)), 0x18);
  U8(f, flag) |= 1;
}
static void supr_gouraud(u8 *f, int nv, int out, int flag) { supr_gouraud_q(f, nv, out, flag, 3); }
static void flat_shade(u8 *f, int mat_at, int out) { U8(f, out) = Palette_DepthShade_(U8(PTR(f, 4), mat_at)); }

/* 00487c10 (no Ghidra function): reset every face of an instance's list */
void __fastcall PolyApprInst_ResetFaces(u8 *inst) {
  u16 *list = (u16 *)PTR(PTR(inst, 4), 0x28);
  u8 *faces = PTR(inst, 0x18);
  for (s32 i = 0; i < *(s16 *)(inst + 0x14); i++) {
    u8 *f = faces + list[i];
    ((void(__fastcall *)(u8 *))(**(void *P32 *P32 *)f))(f);
  }
}
/* per-class methods: (address) offsets */
static void __fastcall L_42cbf0_SuprTriFlatLit_ResetFrame(u8 *f) { U8(f, 0x23) &= 0xfd; }
static void __fastcall L_42cdd0_SuprTriGouraud_ResetFrame(u8 *f) { U8(f, 0x1f) &= 0xfe; }
static void __fastcall L_42dc10_SuprTriTexLitV_ResetFrame(u8 *f) { U8(f, 0x2f) &= 0xfd; }
static void __fastcall L_42dd30_SuprTriTexLit_ResetFrame(u8 *f) { U8(f, 0x33) &= 0xfd; }
static void __fastcall L_42dfd0_SuprTriTexGouraudV_ResetFrame(u8 *f) { U8(f, 0x2f) &= 0xfe; }
static void __fastcall L_42e0a0_SuprTriTexGouraud_ResetFrame(u8 *f) { U8(f, 0x33) &= 0xfe; }
static void __fastcall L_42e3d0_SuprTriTexRemapV_ResetFrame(u8 *f) { U8(f, 0x2f) &= 0xfd; }
static void __fastcall L_42e450_SuprTriTexRemap_ResetFrame(u8 *f) { U8(f, 0x33) &= 0xfd; }
static void __fastcall L_440680_SuprQuadFlatLit_ResetFrame(u8 *f) { U8(f, 0x27) &= 0xfe; }
static void __fastcall L_440870_SuprQuadGouraud_ResetFrame(u8 *f) { U8(f, 0x24) &= 0xfe; }
static void __fastcall L_441500_SuprQuadTexLit_ResetFrame(u8 *f) { U8(f, 0x3b) &= 0xfe; }
static void __fastcall L_441780_SuprQuadTexGouraud_ResetFrame(u8 *f) { U8(f, 0x3c) &= 0xfe; }
static void __fastcall L_441a70_SuprQuadTexRemap_ResetFrame(u8 *f) { U8(f, 0x3b) &= 0xfe; }
static void __fastcall L_48b260_QuadFlatLit_ResetFrame(u8 *f) { U8(f, 0x23) &= 0xfe; }
static void __fastcall L_48b550_QuadGouraud_ResetLight(u8 *f) { U8(f, 0x20) &= 0xfe; }
static void __fastcall L_48bed0_QuadTexLit_ResetFrame(u8 *f) { U8(f, 0x37) &= 0xfe; }
static void __fastcall L_48c270_QuadTexGouraud_ResetLight(u8 *f) { U8(f, 0x38) &= 0xfe; }
static void __fastcall L_48c590_QuadTexRemap_ResetFrame(u8 *f) { U8(f, 0x37) &= 0xfe; }
static void __fastcall L_48ec00_TriFlatLit_ResetFrame(u8 *f) { U8(f, 0x1f) &= 0xfd; }
static void __fastcall L_48eea0_TriGouraud_ResetLight(u8 *f) { U8(f, 0x1b) &= 0xfe; }
static void __fastcall L_48fab0_TriTexLit_ResetFrame(u8 *f) { U8(f, 0x2f) &= 0xfd; }
static void __fastcall L_48ffc0_TriTexGouraud_ResetLight(u8 *f) { U8(f, 0x2f) &= 0xfe; }
static void __fastcall L_490390_TriTexRemap_ResetFrame(u8 *f) { U8(f, 0x2f) &= 0xfd; }
static void __fastcall L_48f980_FUN_0048f980(u8 *f) { U8(f, 0x2b) &= 0xfd; }
static void __fastcall L_48fe30_FUN_0048fe30(u8 *f) { U8(f, 0x2b) &= 0xfe; }
static void __fastcall L_490310_FUN_00490310(u8 *f) { U8(f, 0x2b) &= 0xfd; }
static void __fastcall L_48ec20_TriFlatLit_Shade(u8 *f) { TriLit_Compute(f + 0x1c, f); }
static void __fastcall L_48f9f0_TriTexLit_Shade(u8 *f) { TriLit_Compute(f + 0x2c, f); }
static void __fastcall L_490380_TriTexRemap_Shade(u8 *f) { TriLit_Compute(f + 0x2c, f); }
static void __fastcall L_48f8c0_FUN_0048f8c0(u8 *f) { TriLit_Compute(f + 0x28, f); }
static void __fastcall L_490300_FUN_00490300(u8 *f) { TriLit_Compute(f + 0x28, f); }
static void __fastcall L_42cc10_SuprTriFlatLit_Shade(u8 *f) { TriLit_Compute(f + 0x20, f); }
static void __fastcall L_42db60_SuprTriTexLitV_Shade(u8 *f) { TriLit_Compute(f + 0x2c, f); }
static void __fastcall L_42dc80_SuprTriTexLit_Shade(u8 *f) { TriLit_Compute(f + 0x30, f); }
static void __fastcall L_42e3c0_SuprTriTexRemapV_Shade(u8 *f) { TriLit_Compute(f + 0x2c, f); }
static void __fastcall L_42e440_SuprTriTexRemap_Shade(u8 *f) { TriLit_Compute(f + 0x30, f); }
static void __fastcall L_4406a0_SuprQuadFlatLit_Shade(u8 *f) { QuadLit_Compute(f + 0x24, f); }
static void __fastcall L_441450_SuprQuadTexLit_Shade(u8 *f) { QuadLit_Compute(f + 0x38, f); }
static void __fastcall L_441a60_SuprQuadTexRemap_Shade(u8 *f) { QuadLit_Compute(f + 0x38, f); }
static void __fastcall L_48b280_QuadFlatLit_Shade(u8 *f) { QuadLit_Compute(f + 0x20, f); }
static void __fastcall L_48be10_QuadTexLit_Shade(u8 *f) { QuadLit_Compute(f + 0x34, f); }
static void __fastcall L_48c580_QuadTexRemap_Shade(u8 *f) { QuadLit_Compute(f + 0x34, f); }
static void __fastcall L_48edb0_TriGouraud_Light(u8 *f) { gouraud_light(f, 3, 0x18, 0x1b); }
static void __fastcall L_48b420_QuadGouraud_Light(u8 *f) { gouraud_light(f, 4, 0x1c, 0x20); }
static void __fastcall L_48c140_QuadTexGouraud_Light(u8 *f) { gouraud_light_q(f, 4, 0x34, 0x38, 2); }   /* vertex 4 uses the cache entry of vertex 3 (sic) */
static void __fastcall L_48fed0_TriTexGouraud_Light(u8 *f) { gouraud_light(f, 3, 0x2c, 0x2f); }
static void __fastcall L_48fd40_FUN_0048fd40(u8 *f) { gouraud_light(f, 3, 0x28, 0x2b); }
static void __fastcall L_42cda0_SuprTriGouraud_Shade(u8 *f) { supr_gouraud(f, 3, 0x1c, 0x1f); }
static void __fastcall L_42dfa0_SuprTriTexGouraudV_Shade(u8 *f) { supr_gouraud(f, 3, 0x2c, 0x2f); }
static void __fastcall L_42e070_SuprTriTexGouraud_Shade(u8 *f) { supr_gouraud(f, 3, 0x30, 0x33); }
static void __fastcall L_440830_SuprQuadGouraud_Shade(u8 *f) { supr_gouraud(f, 4, 0x20, 0x24); }
static void __fastcall L_441740_SuprQuadTexGouraud_Shade(u8 *f) { supr_gouraud_q(f, 4, 0x38, 0x3c, 2); }   /* vertex 4 from vertex 3 (sic) */
static void __fastcall L_42c610_SuprTriFlat_Shade(u8 *f) { flat_shade(f, 0x40, 0x1c); }
static void __fastcall L_440080_SuprQuadFlat_Shade(u8 *f) { flat_shade(f, 0x44, 0x20); }
static void __fastcall L_48ab40_QuadFlat_Shade(u8 *f) { flat_shade(f, 0x3c, 0x1c); }
static void __fastcall L_48e570_TriFlat_Shade(u8 *f) { flat_shade(f, 0x38, 0x18); }

const Hook light_hooks[] = {
  {0x0046dc20, (void *)Vec3_NormalizeFast, "Vec3_NormalizeFast"},
  {0x004886a0, (void *)Lights_SetBrightness, "Lights_SetBrightness"},
  {0x00488830, (void *)Lights_Normalize, "Lights_Normalize"},
  {0x004886d0, (void *)Lights_SetAmbient, "Lights_SetAmbient"},
  {0x00488620, (void *)Lights_Init, "Lights_Init"},
  {0x004887b0, (void *)Lights_ToObjectSpace, "Lights_ToObjectSpace"},
  {0x004888c0, (void *)Lights_Intensity, "Lights_Intensity"},
  {0x00488930, (void *)Light_Intensity, "Light_Intensity"},
  {0x0048e9e0, (void *)TriLit_Compute, "Tri_ComputeLighting"},
  {0x0042ca10, (void *)TriLit_Compute, "SuprTri_ComputeLighting"},
  {0x0048b030, (void *)QuadLit_Compute, "Quad_ComputeLighting"},
  {0x00440460, (void *)QuadLit_Compute, "SuprQuad_ComputeLighting"},
  {0x0048a680, (void *)Face_IsScreenBackFace, "FUN_0048a680"},
  {0x00487c10, (void *)PolyApprInst_ResetFaces, "PolyApprInst_ResetFaces"},
  {0x0046deb0, (void *)Vec3_Set, "FUN_0046deb0"}, {0x004885f0, (void *)Light_ctor, "Light_ctor"},
  {0x00488660, (void *)Lights_DeleteAll, "Lights_DeleteAll"}, {0x00488640, (void *)Lights_dtor, "Lights_dtor"},
  {0x004885a0, (void *)Lights_DeletingDtor, "Lights_DeletingDtor"}, {0x00488740, (void *)LightNode_DeletingDtor, "FUN_00488740"},
  {0x004886e0, (void *)Lights_Append, "Lights_Append"}, {0x00488760, (void *)Lights_Add, "Lights_Add"},
  {0x0042cbf0, (void *)L_42cbf0_SuprTriFlatLit_ResetFrame, "SuprTriFlatLit_ResetFrame"},
  {0x0042cdd0, (void *)L_42cdd0_SuprTriGouraud_ResetFrame, "SuprTriGouraud_ResetFrame"},
  {0x0042dc10, (void *)L_42dc10_SuprTriTexLitV_ResetFrame, "SuprTriTexLitV_ResetFrame"},
  {0x0042dd30, (void *)L_42dd30_SuprTriTexLit_ResetFrame, "SuprTriTexLit_ResetFrame"},
  {0x0042dfd0, (void *)L_42dfd0_SuprTriTexGouraudV_ResetFrame, "SuprTriTexGouraudV_ResetFrame"},
  {0x0042e0a0, (void *)L_42e0a0_SuprTriTexGouraud_ResetFrame, "SuprTriTexGouraud_ResetFrame"},
  {0x0042e3d0, (void *)L_42e3d0_SuprTriTexRemapV_ResetFrame, "SuprTriTexRemapV_ResetFrame"},
  {0x0042e450, (void *)L_42e450_SuprTriTexRemap_ResetFrame, "SuprTriTexRemap_ResetFrame"},
  {0x00440680, (void *)L_440680_SuprQuadFlatLit_ResetFrame, "SuprQuadFlatLit_ResetFrame"},
  {0x00440870, (void *)L_440870_SuprQuadGouraud_ResetFrame, "SuprQuadGouraud_ResetFrame"},
  {0x00441500, (void *)L_441500_SuprQuadTexLit_ResetFrame, "SuprQuadTexLit_ResetFrame"},
  {0x00441780, (void *)L_441780_SuprQuadTexGouraud_ResetFrame, "SuprQuadTexGouraud_ResetFrame"},
  {0x00441a70, (void *)L_441a70_SuprQuadTexRemap_ResetFrame, "SuprQuadTexRemap_ResetFrame"},
  {0x0048b260, (void *)L_48b260_QuadFlatLit_ResetFrame, "QuadFlatLit_ResetFrame"},
  {0x0048b550, (void *)L_48b550_QuadGouraud_ResetLight, "QuadGouraud_ResetLight"},
  {0x0048bed0, (void *)L_48bed0_QuadTexLit_ResetFrame, "QuadTexLit_ResetFrame"},
  {0x0048c270, (void *)L_48c270_QuadTexGouraud_ResetLight, "QuadTexGouraud_ResetLight"},
  {0x0048c590, (void *)L_48c590_QuadTexRemap_ResetFrame, "QuadTexRemap_ResetFrame"},
  {0x0048ec00, (void *)L_48ec00_TriFlatLit_ResetFrame, "TriFlatLit_ResetFrame"},
  {0x0048eea0, (void *)L_48eea0_TriGouraud_ResetLight, "TriGouraud_ResetLight"},
  {0x0048fab0, (void *)L_48fab0_TriTexLit_ResetFrame, "TriTexLit_ResetFrame"},
  {0x0048ffc0, (void *)L_48ffc0_TriTexGouraud_ResetLight, "TriTexGouraud_ResetLight"},
  {0x00490390, (void *)L_490390_TriTexRemap_ResetFrame, "TriTexRemap_ResetFrame"},
  {0x0048f980, (void *)L_48f980_FUN_0048f980, "FUN_0048f980"},
  {0x0048fe30, (void *)L_48fe30_FUN_0048fe30, "FUN_0048fe30"},
  {0x00490310, (void *)L_490310_FUN_00490310, "FUN_00490310"},
  {0x0048ec20, (void *)L_48ec20_TriFlatLit_Shade, "TriFlatLit_Shade"},
  {0x0048f9f0, (void *)L_48f9f0_TriTexLit_Shade, "TriTexLit_Shade"},
  {0x00490380, (void *)L_490380_TriTexRemap_Shade, "TriTexRemap_Shade"},
  {0x0048f8c0, (void *)L_48f8c0_FUN_0048f8c0, "FUN_0048f8c0"},
  {0x00490300, (void *)L_490300_FUN_00490300, "FUN_00490300"},
  {0x0042cc10, (void *)L_42cc10_SuprTriFlatLit_Shade, "SuprTriFlatLit_Shade"},
  {0x0042db60, (void *)L_42db60_SuprTriTexLitV_Shade, "SuprTriTexLitV_Shade"},
  {0x0042dc80, (void *)L_42dc80_SuprTriTexLit_Shade, "SuprTriTexLit_Shade"},
  {0x0042e3c0, (void *)L_42e3c0_SuprTriTexRemapV_Shade, "SuprTriTexRemapV_Shade"},
  {0x0042e440, (void *)L_42e440_SuprTriTexRemap_Shade, "SuprTriTexRemap_Shade"},
  {0x004406a0, (void *)L_4406a0_SuprQuadFlatLit_Shade, "SuprQuadFlatLit_Shade"},
  {0x00441450, (void *)L_441450_SuprQuadTexLit_Shade, "SuprQuadTexLit_Shade"},
  {0x00441a60, (void *)L_441a60_SuprQuadTexRemap_Shade, "SuprQuadTexRemap_Shade"},
  {0x0048b280, (void *)L_48b280_QuadFlatLit_Shade, "QuadFlatLit_Shade"},
  {0x0048be10, (void *)L_48be10_QuadTexLit_Shade, "QuadTexLit_Shade"},
  {0x0048c580, (void *)L_48c580_QuadTexRemap_Shade, "QuadTexRemap_Shade"},
  {0x0048edb0, (void *)L_48edb0_TriGouraud_Light, "TriGouraud_Light"},
  {0x0048b420, (void *)L_48b420_QuadGouraud_Light, "QuadGouraud_Light"},
  {0x0048c140, (void *)L_48c140_QuadTexGouraud_Light, "QuadTexGouraud_Light"},
  {0x0048fed0, (void *)L_48fed0_TriTexGouraud_Light, "TriTexGouraud_Light"},
  {0x0048fd40, (void *)L_48fd40_FUN_0048fd40, "FUN_0048fd40"},
  {0x0042cda0, (void *)L_42cda0_SuprTriGouraud_Shade, "SuprTriGouraud_Shade"},
  {0x0042dfa0, (void *)L_42dfa0_SuprTriTexGouraudV_Shade, "SuprTriTexGouraudV_Shade"},
  {0x0042e070, (void *)L_42e070_SuprTriTexGouraud_Shade, "SuprTriTexGouraud_Shade"},
  {0x00440830, (void *)L_440830_SuprQuadGouraud_Shade, "SuprQuadGouraud_Shade"},
  {0x00441740, (void *)L_441740_SuprQuadTexGouraud_Shade, "SuprQuadTexGouraud_Shade"},
  {0x0042c610, (void *)L_42c610_SuprTriFlat_Shade, "SuprTriFlat_Shade"},
  {0x00440080, (void *)L_440080_SuprQuadFlat_Shade, "SuprQuadFlat_Shade"},
  {0x0048ab40, (void *)L_48ab40_QuadFlat_Shade, "QuadFlat_Shade"},
  {0x0048e570, (void *)L_48e570_TriFlat_Shade, "TriFlat_Shade"},
  {0},
};

/* for the tests: (address, port) of every face method above */
typedef struct { u32 addr; void (__fastcall *P32 fn)(u8 *); u8 kind; } FaceM;   /* kind 0 reset, 1 lit, 2 gouraud, 3 supr gouraud, 4 flat */
static const FaceM g_facem[] = {
  {0x42cbf0, L_42cbf0_SuprTriFlatLit_ResetFrame, 0},
  {0x42cdd0, L_42cdd0_SuprTriGouraud_ResetFrame, 0},
  {0x42dc10, L_42dc10_SuprTriTexLitV_ResetFrame, 0},
  {0x42dd30, L_42dd30_SuprTriTexLit_ResetFrame, 0},
  {0x42dfd0, L_42dfd0_SuprTriTexGouraudV_ResetFrame, 0},
  {0x42e0a0, L_42e0a0_SuprTriTexGouraud_ResetFrame, 0},
  {0x42e3d0, L_42e3d0_SuprTriTexRemapV_ResetFrame, 0},
  {0x42e450, L_42e450_SuprTriTexRemap_ResetFrame, 0},
  {0x440680, L_440680_SuprQuadFlatLit_ResetFrame, 0},
  {0x440870, L_440870_SuprQuadGouraud_ResetFrame, 0},
  {0x441500, L_441500_SuprQuadTexLit_ResetFrame, 0},
  {0x441780, L_441780_SuprQuadTexGouraud_ResetFrame, 0},
  {0x441a70, L_441a70_SuprQuadTexRemap_ResetFrame, 0},
  {0x48b260, L_48b260_QuadFlatLit_ResetFrame, 0},
  {0x48b550, L_48b550_QuadGouraud_ResetLight, 0},
  {0x48bed0, L_48bed0_QuadTexLit_ResetFrame, 0},
  {0x48c270, L_48c270_QuadTexGouraud_ResetLight, 0},
  {0x48c590, L_48c590_QuadTexRemap_ResetFrame, 0},
  {0x48ec00, L_48ec00_TriFlatLit_ResetFrame, 0},
  {0x48eea0, L_48eea0_TriGouraud_ResetLight, 0},
  {0x48fab0, L_48fab0_TriTexLit_ResetFrame, 0},
  {0x48ffc0, L_48ffc0_TriTexGouraud_ResetLight, 0},
  {0x490390, L_490390_TriTexRemap_ResetFrame, 0},
  {0x48f980, L_48f980_FUN_0048f980, 0},
  {0x48fe30, L_48fe30_FUN_0048fe30, 0},
  {0x490310, L_490310_FUN_00490310, 0},
  {0x48ec20, L_48ec20_TriFlatLit_Shade, 1},
  {0x48f9f0, L_48f9f0_TriTexLit_Shade, 1},
  {0x490380, L_490380_TriTexRemap_Shade, 1},
  {0x48f8c0, L_48f8c0_FUN_0048f8c0, 1},
  {0x490300, L_490300_FUN_00490300, 1},
  {0x42cc10, L_42cc10_SuprTriFlatLit_Shade, 1},
  {0x42db60, L_42db60_SuprTriTexLitV_Shade, 1},
  {0x42dc80, L_42dc80_SuprTriTexLit_Shade, 1},
  {0x42e3c0, L_42e3c0_SuprTriTexRemapV_Shade, 1},
  {0x42e440, L_42e440_SuprTriTexRemap_Shade, 1},
  {0x4406a0, L_4406a0_SuprQuadFlatLit_Shade, 1},
  {0x441450, L_441450_SuprQuadTexLit_Shade, 1},
  {0x441a60, L_441a60_SuprQuadTexRemap_Shade, 1},
  {0x48b280, L_48b280_QuadFlatLit_Shade, 1},
  {0x48be10, L_48be10_QuadTexLit_Shade, 1},
  {0x48c580, L_48c580_QuadTexRemap_Shade, 1},
  {0x48edb0, L_48edb0_TriGouraud_Light, 2},
  {0x48b420, L_48b420_QuadGouraud_Light, 2},
  {0x48c140, L_48c140_QuadTexGouraud_Light, 2},
  {0x48fed0, L_48fed0_TriTexGouraud_Light, 2},
  {0x48fd40, L_48fd40_FUN_0048fd40, 2},
  {0x42cda0, L_42cda0_SuprTriGouraud_Shade, 3},
  {0x42dfa0, L_42dfa0_SuprTriTexGouraudV_Shade, 3},
  {0x42e070, L_42e070_SuprTriTexGouraud_Shade, 3},
  {0x440830, L_440830_SuprQuadGouraud_Shade, 3},
  {0x441740, L_441740_SuprQuadTexGouraud_Shade, 3},
  {0x42c610, L_42c610_SuprTriFlat_Shade, 4},
  {0x440080, L_440080_SuprQuadFlat_Shade, 4},
  {0x48ab40, L_48ab40_QuadFlat_Shade, 4},
  {0x48e570, L_48e570_TriFlat_Shade, 4},
};
#define NFACEM (sizeof g_facem / sizeof g_facem[0])

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early): one world buffer plus the global light set,
   snapshot -> original -> result; snapshot -> port -> compare */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u8 g_lw[0x400], g_lw0[0x400], g_lwr[0x400];
static u8 g_lg0[0x20], g_lgr[0x20];
#define LW_FACE (g_lw)
#define LW_MAT (g_lw + 0x80)
#define LW_MV(i) (g_lw + 0x100 + 0x20 * (i))
#define LW_SV(i) (g_lw + 0x180 + 0x20 * (i))
#define LW_NODE(i) (g_lw + 0x200 + 0x10 * (i))
#define LW_LIGHT(i) (g_lw + 0x240 + 0x30 * (i))
#define LW_LIST (g_lw + 0x300)   /* a second light set (for the Lights_* tests) */
static void lw_snap(void) { for (int i = 0; i < 0x400; i++) g_lw0[i] = g_lw[i]; for (int i = 0; i < 0x20; i++) g_lg0[i] = g_Lights[i]; }
static void lw_restore(void) { for (int i = 0; i < 0x400; i++) g_lw[i] = g_lw0[i]; for (int i = 0; i < 0x20; i++) g_Lights[i] = g_lg0[i]; }
static void lw_keep(void) { for (int i = 0; i < 0x400; i++) g_lwr[i] = g_lw[i]; for (int i = 0; i < 0x20; i++) g_lgr[i] = g_Lights[i]; }
static int lw_diff(void) { int d = 0; for (int i = 0; i < 0x400; i++) d |= g_lw[i] != g_lwr[i]; for (int i = 0; i < 0x20; i++) d |= g_Lights[i] != g_lgr[i]; return d; }
static s32 rv(int bits) { return fr(-(1 << bits), 1 << bits); }
/* a random world: face with 4 vertices, two light sets with 0..3 lights */
static void lw_random(void) {
  for (int i = 0; i < 0x400; i++) g_lw[i] = (u8)rng_next();
  I32(LW_FACE, 4) = (s32)LW_MAT;
  for (int i = 0; i < 4; i++) {
    I32(LW_FACE, 8 + 4 * i) = (s32)LW_SV(i); I32(LW_MAT, 0x28 + 4 * i) = (s32)LW_MV(i);
    for (int c = 0; c < 6; c++) I32(LW_MV(i), 4 * c) = rv(fr(0, 1) ? 8 : 18);
    U8(LW_SV(i), 0x14) = fr(0, 2) == 0;
    I32(LW_SV(i), 0) = fr(-20, 20); I32(LW_SV(i), 4) = fr(-20, 20);
  }
  I32(LW_MAT, 4) = fr(0, 1) ? 0 : fr(0, 3) ? 1 : (s32)rng_next() & 0x100;
  for (int c = 0; c < 6; c++) I32(LW_MAT, 0x10 + 4 * c) = rv(fr(0, 1) ? 8 : 18);
  int nl = fr(0, 3), nl2 = fr(0, 3);
  for (int i = 0; i < 3; i++) {
    u8 *l = LW_LIGHT(i);
    U8(l, 0) = (u8)fr(0, 1);
    for (int c = 0; c < 3; c++) { I32(l, 4 + 4 * c) = rv(16); I32(l, 0x18 + 4 * c) = rv(fr(0, 1) ? 8 : 16); }
    I32(l, 0x10) = fr(0, 3) ? fr(0, 0x200) : (s32)rng_next() >> 8; I32(l, 0x14) = fr(0, 0x180);
    I32(LW_NODE(i), 8) = (s32)l;
  }
  /* global set: nodes 0.., second set: nodes from the end, sharing lights */
  for (int i = 0; i < 3; i++) I32(LW_NODE(i), 4) = i + 1 < nl ? (s32)LW_NODE(i + 1) : 0;
  I32(g_Lights, 4) = nl ? (s32)LW_NODE(0) : 0;
  I32(LW_NODE(3), 8) = (s32)LW_LIGHT(fr(0, 2)); I32(LW_NODE(3), 4) = nl2 > 1 ? (s32)LW_NODE(1) : 0;
  I32(LW_LIST, 4) = nl2 ? (s32)LW_NODE(3) : 0;
  for (u8 *L = g_Lights; L; L = L == g_Lights ? LW_LIST : 0) {
    I32(L, 0xc) = fr(0, 3) ? fr(0, 0x100) : (s32)rng_next() >> 8; I32(L, 0x10) = fr(0, 0x100); I32(L, 0x14) = fr(0, 0x100);
    I32(L, 0x18) = fr(0, 0x100); U8(L, 0x1c) = (u8)fr(0, 1);
  }
  g_SingleLight = nl && fr(0, 1);
  if (fr(0, 7) == 0) {   /* nothing to divide by */
    for (int i = 0; i < 3; i++) I32(LW_LIGHT(i), 0x10) = 0;
    I32(LW_LIST, 0xc) = 0; I32(LW_LIST, 0x18) = fr(0, 1) ? 0 : fr(1, 9); I32(g_Lights, 0xc) = 0;
  }
  if (fr(0, 3) == 0) for (int i = 0; i < 3; i++) I32(LW_LIGHT(i), 0x14) = fr(0x100, 0x600);   /* past 0xff */
  if (fr(0, 5) == 0) {   /* exactly 0xff after one light: normals and directions along x */
    for (int i = 0; i < 3; i++) { I32(LW_LIGHT(i), 0x18) = 0x100; I32(LW_LIGHT(i), 0x1c) = 0; I32(LW_LIGHT(i), 0x20) = 0; I32(LW_LIGHT(i), 0x14) = 0xff; }
    for (int i = 0; i < 4; i++) { s32 k = fr(1, 0x10000); I32(LW_MV(i), 0xc) = k; I32(LW_MV(i), 0x10) = 0; I32(LW_MV(i), 0x14) = 0; I32(LW_MV(i), 0) = k; I32(LW_MV(i), 4) = 0; I32(LW_MV(i), 8) = 0; }
    I32(LW_MAT, 0x10) = fr(1, 0x10000); I32(LW_MAT, 0x14) = 0; I32(LW_MAT, 0x18) = 0;
  }
}
static u32 g_pds;
static u8 __stdcall rec_depthshade(u32 c) { g_pds = g_pds * 31 + (c & 0xff); return (u8)(c * 7 + 3); }
static void __fastcall rec_reset(u8 *f) { g_pds = g_pds * 17 + (u32)(f - g_lw); }
static void *g_rvt[1] = {(void *)rec_reset};
static int t_light(void) {
  u8 keep[0x20]; for (int i = 0; i < 0x20; i++) keep[i] = g_Lights[i];
  u8 ksl = g_SingleLight;
  u8 save[5];
  port_redirect(0x488bc0, (void *)rec_depthshade, save);
  int bad = 0;
  for (int it = 0; it < 60000; it++) {
    lw_random();
    int k = fr(0, (s32)NFACEM + 9);
    s32 arg = fr(-5, 120);
    s32 orient[9]; for (int i = 0; i < 9; i++) orient[i] = rv(9);
    lw_snap();
    u32 r[2], p[2];
    for (int s = 0; s < 2; s++) {
      if (s) lw_restore();
      g_pds = 0;
      if (k < (int)NFACEM) {
        if (g_facem[k].kind == 2 && !I32(g_Lights, 4) && g_SingleLight) g_SingleLight = 0;   /* single light needs one */
        (s ? g_facem[k].fn : ORIG(g_facem[k].addr, void(__fastcall *)(u8 *)))(LW_FACE); r[s] = 0;
      } else switch (k - NFACEM) {
        case 0: r[s] = (u32)(s ? Vec3_NormalizeFast((s32 *)LW_MV(0)) : ORIG(0x46dc20, s32 *(__fastcall *)(s32 *))((s32 *)LW_MV(0))); break;
        case 1: if (s) Lights_SetBrightness(LW_LIST, arg); else ORIG(0x4886a0, void(__thiscall *)(u8 *, s32))(LW_LIST, arg); r[s] = 0; break;
        case 2: if (s) Lights_Normalize(LW_LIST); else ORIG(0x488830, void(__fastcall *)(u8 *))(LW_LIST); r[s] = 0; break;
        case 3: if (s) Lights_SetAmbient(LW_LIST, arg); else ORIG(0x4886d0, void(__thiscall *)(u8 *, s32))(LW_LIST, arg); r[s] = 0; break;
        case 4: if (s) Lights_Init(LW_LIST); else ORIG(0x488620, void(__fastcall *)(u8 *))(LW_LIST); r[s] = 0; break;
        case 5: if (s) Lights_ToObjectSpace(LW_LIST, orient, (s32 *)LW_MV(1)); else ORIG(0x4887b0, void(__thiscall *)(u8 *, const s32 *, const s32 *))(LW_LIST, orient, (s32 *)LW_MV(1)); r[s] = 0; break;
        case 6: r[s] = (s ? Lights_Intensity(LW_LIST, (s32 *)LW_MV(1), (s32 *)LW_MV(2)) : ORIG(0x4888c0, u8(__thiscall *)(u8 *, const s32 *, s32 *))(LW_LIST, (s32 *)LW_MV(1), (s32 *)LW_MV(2))) & 0xff; break;
        case 7: if (!I32(LW_LIST, 4)) I32(LW_LIST, 4) = (s32)LW_NODE(3);
                r[s] = (u32)(s ? Light_Intensity(LW_LIST, (s32 *)LW_MV(2)) : ORIG(0x488930, s32(__thiscall *)(u8 *, s32 *))(LW_LIST, (s32 *)LW_MV(2))); break;
        case 8: r[s] = (s ? Face_IsScreenBackFace(LW_FACE) : ORIG(0x48a680, u8(__fastcall *)(u8 *))(LW_FACE)) & 0xff; break;
        default: r[s] = 0; break;   /* reset-faces: its own loop below */
      }
      p[s] = g_pds;
      if (!s) lw_keep();
    }
    if (k == NFACEM + 9) continue;   /* below */
    int d = r[0] != r[1] || p[0] != p[1] || lw_diff();
    if (d) { if (bad < 5) log_fmt("  light method %d (%x) case %d: %x vs %x\n", k, k < (int)NFACEM ? g_facem[k].addr : 0, it, r[0], r[1]); bad++; }
  }
  /* reset-faces */
  for (int it = 0; it < 3000; it++) {
    static u8 inst[0x1c], appr[0x2c]; static u16 list[6];
    I32(inst, 4) = (s32)appr; I32(appr, 0x28) = (s32)list; I32(inst, 0x18) = (s32)g_lw;
    *(s16 *)(inst + 0x14) = (s16)fr(-1, 6);
    for (int i = 0; i < 6; i++) { list[i] = (u16)(0x20 * fr(0, 7)); I32(g_lw, list[i]) = (s32)g_rvt; }
    u32 q[2];
    for (int s = 0; s < 2; s++) { g_pds = 0; if (s) PolyApprInst_ResetFaces(inst); else ORIG(0x487c10, void(__fastcall *)(u8 *))(inst); q[s] = g_pds; }
    if (q[0] != q[1]) { if (bad < 5) log_fmt("  reset faces case %d\n", it); bad++; }
  }
  port_redirect(0x488bc0, 0, save);
  for (int i = 0; i < 0x20; i++) g_Lights[i] = keep[i];
  g_SingleLight = ksl;
  return bad;
}

/* the light list: twin heap-built light sets through random operations */
static int t_lightlist(void) {
  int bad = 0;
  static u8 L[2][0x20];
  for (int it = 0; it < 3000; it++) {
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < 0x20; i++) L[s][i] = 0;
      I32(L[s], 0) = 0x0049d6a8;
      Lights_Init(L[s]);
    }
    int ops = fr(1, 12);
    for (int k = 0; k < ops; k++) {
      int op = fr(0, 5);
      s32 a[5] = {fr(0, 0x200), (s32)rng_next() >> 8, (s32)rng_next() >> 8, (s32)rng_next() >> 8, fr(0, 1) ? 0 : (s32)rng_next()};
      s32 r[2] = {0, 0};
      int del = fr(0, 3) == 0;
      for (int s = 0; s < 2; s++) {
        u8 *l = L[s];
        switch (op) {
          case 0: case 1: case 2:
            if (s) Lights_Add(l, a[0], a[1], a[2], a[3], (u32)a[4]);
            else ORIG(0x488760, void(__thiscall *)(u8 *, s32, s32, s32, s32, u32))(l, a[0], a[1], a[2], a[3], (u32)a[4]);
            break;
          case 3: {
            u8 *lt = op_new(0x24);
            for (int i = 0; i < 0x24; i++) lt[i] = (u8)(a[i % 5] >> (i & 3));
            if (s) Lights_Append(l, lt); else ORIG(0x4886e0, void(__thiscall *)(u8 *, u8 *))(l, lt);
            break; }
          case 4: if (del) { if (s) Lights_DeleteAll(l); else ORIG(0x488660, void(__fastcall *)(u8 *))(l); } break;
          default: if (s) Lights_SetBrightness(l, a[0] & 0x7f); else ORIG(0x4886a0, void(__thiscall *)(u8 *, s32))(l, a[0] & 0x7f); break;
        }
        (void)r;
      }
      /* the op_new above ran per side: the light contents match, the pointers differ */
      int d = 0;
      for (int i = 0x0; i < 0x20; i++) if ((i & ~3) != 4 && (i & ~3) != 8 && L[0][i] != L[1][i]) { if (bad < 3) log_fmt("    lights byte %x: %x vs %x\n", i, L[0][i], L[1][i]); d = 1; }
      u8 *p = PTR(L[0], 4), *q = PTR(L[1], 4);
      for (; p && q; p = PTR(p, 4), q = PTR(q, 4)) {
        d |= I32(p, 0) != I32(q, 0);
        for (int i = 0; i < 0x18; i++) if ((i == 0 || i > 3) && U8(PTR(p, 8), i) != U8(PTR(q, 8), i))   /* 1..3: padding */ { if (bad < 3) log_fmt("    light byte %x: %x vs %x\n", i, U8(PTR(p, 8), i), U8(PTR(q, 8), i)); d = 1; }
      }
      d |= (p != 0) != (q != 0);
      d |= (PTR(L[0], 8) == 0) != (PTR(L[1], 8) == 0);
      if (d) { if (bad < 5) log_fmt("  light list case %d op %d (%d)\n", it, k, op); bad++; break; }
    }
    for (int s = 0; s < 2; s++) {
      if (s) Lights_DeletingDtor(L[s], 0); else ORIG(0x4885a0, u8 *(__thiscall *)(u8 *, u32))(L[s], 0);
      bad += I32(L[s], 4) != 0 || I32(L[s], 8) != 0 || I32(L[s], 0) != 0x0049bd24;
    }
  }
  return bad;
}
const Test light_tests[] = {{"face lighting", t_light}, {"light list", t_lightlist}, {0}};
#else
const Test light_tests[] = {{0}};
#endif
