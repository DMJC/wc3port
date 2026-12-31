/* Draw-item construction for ordinary faces (WC3W.EXE PolyTriU* /
   PolyQuadU* ctors, the Tri* / Quad* Create methods and the near clippers
   PolyTriU_ClipNear / PolyQuadU_ClipNear; MSVC C++), ported from the
   assembly. Each frame a visible face's Create method takes an item from
   the poly pool (allocated downwards) and builds it: screen x/y of its
   vertices, shading, texture fields (layouts in polydraw.c), and, when a
   vertex is behind the near plane, re-projects the polygon clipped to it.

   Face records (/WC3/Face, raw offsets; nv = 3 or 4 vertices):
     +0x04 material (+0x0c near-clip enable, +0x0d perspective enable,
           variant at +0x38 tri / +0x3c quad: byte 0 colour range, byte 1
           shade level; a remap table pointer for Remap faces)
     +0x08 ScreenVertex *sv[nv]  (sx +0, sy +4, view x/y/z +8, clip +0x17)
     E = 0x18 (tri) / 0x1c (quad):
       untextured: E colour (Wire/Flat; FlatLit Create writes it), E.. per
       vertex light (Gouraud), E+4.. lit colour (FlatLit: colour, level,
       light, flags);
       textured: E Bitmap * (pixels +4, width +0x12, height +0x14, row
       table +0x1c), E+4 nv u/v pairs (u16 texels), then L = E+4+4nv the
       shade level (>0 shade table, 0 by depth haze, <0 remap through
       shade table -level), L+4 per-vertex light (TexGouraud) or lit
       colour (TexLit).
   The face's vtable +0x10 returns its type (>5 textured); +0x20 (Wire)
   computes its colour.

   Near clipping (view y << 8 against g_View.near << 8): vertices in front
   are re-projected from view space; each edge crossing the plane gives a
   vertex at t = (near - y1) / (y0 - y1) (2.30) with x, z, shade (and for
   textured faces y for w, and u, v) interpolated, and sets the fallback
   flag (draw through ClipAndDrawPoly). Textured vertices get w =
   one / (y << 4) (one: tri 0xffff, quad 0x10000; 0x7ffffff8 when
   |y << 4| <= 0x8000), u, v scaled by w when perspective is on - always
   for the crossing vertices (sic). The shade of the source vertices is
   whatever the item held at the time: for TexGouraud/TexLit/TexRemap the
   ctor writes the shades after clipping, so new vertices beyond the
   first three keep values computed from stale pool memory. */
#include "../port.h"
#include "../gfx.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U16(p, o) (*(u16 *)((u8 *)(p) + (o)))
#define S16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define PV(p) ((RVert *)((u8 *)(p) + 0xc))

#define g_Palette (&GLOBAL(0x004b3648, Palette))
#define g_PolyPool GLOBAL(0x004a5a68, u8 *P32)
#define g_PolyPoolOffset GLOBAL(0x004a5a70, s32)
#define g_PolyCount GLOBAL(0x004a5a74, s32)
#define g_FaceSortDepth GLOBAL(0x004a7f9c, s32)
#define VIEW_NEAR GLOBAL(0x004b3548, s32)
#define VIEW_CX GLOBAL(0x004b3550, s16)
#define VIEW_CY GLOBAL(0x004b3552, s16)
#define VIEW_SX GLOBAL(0x004b3554, s32)
#define VIEW_SY GLOBAL(0x004b3558, s32)

u8 *__thiscall Palette_ShadeTable(Palette *p, s32 n);
s32 __thiscall Palette_DepthFadeLevel(Palette *p, s32 depth);
u8 *__thiscall Palette_ShadeByLight(Palette *p, s32 light, s32 depth);
s32 __thiscall Palette_ShadeColour(Palette *p, s32 idx, s32 light, s32 depth, s32 level);
void __thiscall Palette_SelectFadeLevel(Palette *p, s32 depth);
int palette_test_load(Palette *p, const char *file);
void __fastcall Palette_Free(Palette *p);
static void pcopy(Palette *d, const Palette *s) { u8 *a = (u8 *)d; const u8 *b = (const u8 *)s; for (u32 n = sizeof *d; n--;) *a++ = *b++; }

/* nv vertices; cnt vertex count, P perspective flag (fallback P+1), B
   first texture field of the item; E face colour / bitmap; one w
   numerator; var material variant; dshift Gouraud depth shift; supr:
   1 plain (SUPR) item, 2 terrain, with the sanity checks of their
   clippers; wshift: w = one / (view y << 8 >> wshift). */
typedef struct { s32 nv, cnt, P, B, E, one, var, dshift, supr, wshift; u32 vt[10]; } Shape;   /* vt: base, Wire .. TexRemap */
enum { VT_BASE, VT_WIRE, VT_FLAT, VT_REMAP, VT_FLATLIT, VT_GOURAUD, VT_TEX, VT_TEXLIT, VT_TEXGOURAUD, VT_TEXREMAP };
static const Shape TRI = {3, 0x9c, 0xa0, 0xa0, 0x18, 0xffff, 0x38, 0, 0, 4,
  {0x49cf90, 0x49ddfc, 0x49de00, 0x49de04, 0x49de08, 0x49de0c, 0x49de10, 0x49de14, 0x49de18, 0x49de1c}};
static const Shape QUAD = {4, 0xb4, 0xb8, 0xb8, 0x1c, 0x10000, 0x3c, 8, 0, 4,
  {0x49d9ac, 0x49d9b0, 0x49d9b4, 0x49d9b8, 0x49d9bc, 0x49d9c0, 0x49d9c4, 0x49d9c8, 0x49d9cc, 0x49d9d0}};
static const Shape STRI = {3, 0x9c, 0xb0, 0xa0, 0x1c, 0x10000, 0x40, 0, 1, 4,
  {0x49c690, 0x49c694, 0x49c698, 0x49c69c, 0x49c6a0, 0x49c6a4, 0x49c6a8, 0x49c6ac, 0x49c6b0, 0x49c6b4}};
static const Shape SQUAD = {4, 0xb4, 0xc8, 0xb8, 0x20, 0x10000, 0x44, 8, 1, 4,
  {0x49cd10, 0x49cd14, 0x49cd18, 0x49cd1c, 0x49cd20, 0x49cd24, 0x49cd28, 0x49cd2c, 0x49cd30, 0x49cd34}};
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *))

static u8 *SV(void *f, s32 i) { return PTR(f, 8 + 4 * i); }
static u8 *MAT(void *f) { return PTR(f, 4); }
static s32 vcall(void *f, s32 off) { return ((s32(__fastcall *)(void *))(*(void *P32 *P32 *)f)[off / 4])(f); }
static s32 abs_s(s32 a) { return (a ^ (a >> 31)) - (a >> 31); }
static s32 w_of(s32 a, s32 one) { return abs_s(a) > 0x8000 ? Fixed30_Div(one, a) : 0x7ffffff8; }

static void clip_near(void *f, void *it, const Shape *sh) {
  /* SUPR strings: tri / quad */
  const char *e_count = (const char *)(sh->nv == 3 ? 0x4a30e4 : 0x4a3e18), *e_unclipped = (const char *)(sh->nv == 3 ? 0x4a30a0 : 0x4a3dd4),
             *e_clipped = (const char *)(sh->nv == 3 ? 0x4a3060 : 0x4a3d94), *e_gone = (const char *)(sh->nv == 3 ? 0x4a3028 : 0x4a3d5c);
  if (sh->supr == 2) {   /* terrain strings */
    e_count = (const char *)0x4a4a14; e_unclipped = (const char *)0x4a49cc; e_clipped = (const char *)0x4a4988; e_gone = (const char *)0x4a494c;
  }
  if (sh->supr && I32(it, sh->cnt) != sh->nv) FatalError(e_count);
  s32 n = I32(it, sh->cnt);
  RVert copy[8];
  for (s32 i = 0; i < n; i++) copy[i] = PV(it)[i];
  s32 near8 = (s32)((u32)VIEW_NEAR << 8), prev = n - 1, out = 0;
  s32 type;   /* SUPR items clipped here are all textured; terrain: textured when the face has a bitmap */
  if (sh->supr == 2) { vcall(f, 0x10); type = PTR(f, 0x14) ? 6 : 0; }
  else type = sh->supr ? 6 : vcall(f, 0x10);
  for (s32 i = 0; i < n; i++, prev = i - 1) {
    u8 *p = SV(f, prev), *c = SV(f, i);
    s32 py8 = (s32)((u32)I32(p, 0xc) << 8), cy8 = (s32)((u32)I32(c, 0xc) << 8);
    if (py8 >= near8) {
      RVert *o = &PV(it)[out];
      o->x = VIEW_CX + (Int_MulDiv(I32(p, 8), VIEW_SX, py8 >> 8) >> 8);
      o->y = VIEW_CY - (Int_MulDiv(I32(p, 0x10), VIEW_SY, py8 >> 8) >> 8);
      o->c = copy[prev].c;
      if (type >= 6) {
        s32 w = w_of(py8 >> sh->wshift, sh->one);
        o->w = w;
        if (U8(it, sh->P)) { o->u = Fixed30_Mul(copy[prev].u, w); o->v = Fixed30_Mul(copy[prev].v, w); }
        else { o->u = copy[prev].u; o->v = copy[prev].v; }
      }
      out++;
      if (sh->supr && out > sh->nv + 2) FatalError(e_unclipped);
      if (cy8 >= near8) continue;
    } else if (cy8 < near8) continue;
    /* the edge crosses the plane */
    RVert *o = &PV(it)[out];
    s32 cx8 = (s32)((u32)I32(c, 8) << 8), cz8 = (s32)((u32)I32(c, 0x10) << 8);
    s32 px8 = (s32)((u32)I32(p, 8) << 8), pz8 = (s32)((u32)I32(p, 0x10) << 8);
    s32 t = Fixed30_Div(near8 - cy8, py8 - cy8);
    s32 X = (cx8 + Fixed30_Mul(px8 - cx8, t)) >> 8, Z = (cz8 + Fixed30_Mul(pz8 - cz8, t)) >> 8;
    o->x = (Int_MulDiv(X, VIEW_SX, near8 >> 8) >> 8) + VIEW_CX;
    o->y = VIEW_CY - (Int_MulDiv(Z, VIEW_SY, near8 >> 8) >> 8);
    o->c = Fixed30_Mul(copy[prev].c - copy[i].c, t) + copy[i].c;
    if (type >= 6) {
      s32 w = w_of((cy8 + Fixed30_Mul(py8 - cy8, t)) >> sh->wshift, sh->one);
      o->w = w;
      o->u = Fixed30_Mul(copy[i].u + Fixed30_Mul(copy[prev].u - copy[i].u, t), w);
      o->v = Fixed30_Mul(copy[i].v + Fixed30_Mul(copy[prev].v - copy[i].v, t), w);
    }
    out++;
    U8(it, sh->P + 1) = 1;
    if (sh->supr && out > sh->nv + 2) FatalError(e_clipped);
  }
  I32(it, sh->cnt) = out;
  if (sh->supr && !out) FatalError(e_gone);
}
void __cdecl PolyTriU_ClipNear(void *f, void *it) { clip_near(f, it, &TRI); }
void __cdecl PolyQuadU_ClipNear(void *f, void *it) { clip_near(f, it, &QUAD); }

static int needs_clip(void *f, const Shape *sh) {
  u32 sum = 0;
  for (s32 i = 0; i < sh->nv; i++) sum += U8(SV(f, i), 0x17);
  return sum && U8(MAT(f), 0xc);
}
static void maybe_clip(void *f, void *it, const Shape *sh) { if (needs_clip(f, sh)) clip_near(f, it, sh); }

/* ---- ctors */
static void u_base(void *it, void *f, const Shape *sh) {
  I32(it, 0) = (s32)sh->vt[VT_BASE];
  if (!sh->supr) U8(it, 8) = 0;   /* force-texture flag: U items only */
  I32(it, 4) = g_FaceSortDepth;
  for (s32 i = 0; i < sh->nv; i++) { PV(it)[i].x = I32(SV(f, i), 0); PV(it)[i].y = I32(SV(f, i), 4); }
  I32(it, sh->cnt) = sh->nv;
}
static void u_wire(void *it, void *f, const Shape *sh) {
  u_base(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_WIRE];
  vcall(f, 0x20);
  for (s32 i = 0; i < sh->nv; i++) PV(it)[i].c = (s32)((u32)U8(f, sh->E) << 16);
}
static void u_flat(void *it, void *f, const Shape *sh) {
  u_wire(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_FLAT];
  U8(it, sh->P + 1) = 0;
  if (sh->nv == 4) U8(it, sh->P) = U8(MAT(f), 0xd);
  maybe_clip(f, it, sh);
}
static void u_flatlit(void *it, void *f, const Shape *sh) { u_flat(it, f, sh); I32(it, 0) = (s32)sh->vt[VT_FLATLIT]; }
static void u_remap(void *it, void *f, const Shape *sh) {
  u_base(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_REMAP];
  I32(it, sh->B + 4) = I32(MAT(f), sh->var);
  PV(it)[0].c = PV(it)[1].c = PV(it)[2].c = 0;
  if (sh->nv == 4) U8(it, sh->P) = U8(MAT(f), 0xd);
  U8(it, sh->P + 1) = 0;
  maybe_clip(f, it, sh);
}
static s32 depth_of(void *f, const Shape *sh, s32 i) { return I32(SV(f, i), 0xc) >> sh->dshift; }
static void shades(void *it, void *f, const Shape *sh, s32 lights) {
  u32 var = (u32)I32(MAT(f), sh->var);
  for (s32 i = 0; i < sh->nv; i++)
    PV(it)[i].c = Palette_ShadeColour(g_Palette, var & 0xff, U8(f, lights + i), depth_of(f, sh, i), var >> 8 & 0xff);
}
static void u_gouraud(void *it, void *f, const Shape *sh) {
  u_base(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_GOURAUD];
  shades(it, f, sh, sh->E);
  U8(it, sh->P + 1) = 0;
  if (sh->nv == 4) U8(it, sh->P) = U8(MAT(f), 0xd);
  maybe_clip(f, it, sh);
}
/* narrow: the tri "V" faces (u/v bytes from +0x1c, level +0x24, lights or
   lit block +0x28), which also keep perspective on with no texture rows */
static s32 u_level_at(const Shape *sh, int narrow) { return narrow ? 0x24 : sh->E + 4 + 4 * sh->nv; }
static void u_tex_n(void *it, void *f, const Shape *sh, int narrow) {
  s32 B = sh->B, E = sh->E;
  u_base(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_TEX];
  for (s32 i = 0; i < sh->nv; i++) {
    PV(it)[i].u = (s32)((u32)(narrow ? U8(f, E + 4 + 2 * i) : U16(f, E + 4 + 4 * i)) << 16);
    PV(it)[i].v = (s32)((u32)(narrow ? U8(f, E + 5 + 2 * i) : U16(f, E + 6 + 4 * i)) << 16);
  }
  u8 *bm = PTR(f, E);
  I32(it, B + 4) = I32(bm, 4);
  I32(it, B + 0x18) = I32(bm, 0x1c);
  I32(it, B + 8) = S16(bm, 0x12);
  U8(it, B + 0x14) = 0;
  I32(it, B + 0xc) = S16(bm, 0x14);
  s32 lvl = I32(f, u_level_at(sh, narrow));
  if (lvl < 0) {
    I32(it, B + 0x10) = -lvl < 0 ? 0 : (s32)(g_Palette->shade_tables + (u32)lvl * (u32)-0x100);
    U8(it, B + 0x14) = 1;
  } else {
    if (lvl == 0) {
      s32 fl = Palette_DepthFadeLevel(g_Palette, I32(it, 4));
      lvl = (fl * g_Palette->shade_levels + g_Palette->fade_half) >> (g_Palette->fade_shift & 31);
    }
    I32(it, B + 0x10) = (s32)Palette_ShadeTable(g_Palette, lvl);
  }
  int clip = needs_clip(f, sh);
  U8(it, B + 1) = 0;
  U8(it, B) = U8(MAT(f), 0xd);
  if (!narrow && !I32(it, B + 0x18) && U8(it, B)) U8(it, B) = 0;
  for (s32 i = 0; i < sh->nv; i++)
    if (I32(SV(f, i), 0xc) > 0x1fffff) { U8(it, B) = 0; break; }
  if (clip) { clip_near(f, it, sh); return; }
  if (!U8(it, B)) return;
  for (s32 i = 0; i < sh->nv; i++) {
    s32 w = Fixed30_Div(sh->one, (s32)((u32)I32(SV(f, i), 0xc) << 8) >> 4);
    PV(it)[i].u = Fixed30_Mul(PV(it)[i].u, w);
    PV(it)[i].v = Fixed30_Mul(PV(it)[i].v, w);
    PV(it)[i].w = w;
  }
}
static void u_tex(void *it, void *f, const Shape *sh) { u_tex_n(it, f, sh, 0); }
static void u_texlit_n(void *it, void *f, const Shape *sh, int narrow, u8 colour) {
  u_tex_n(it, f, sh, narrow);
  I32(it, 0) = (s32)sh->vt[VT_TEXLIT];
  for (s32 i = 0; i < sh->nv; i++) PV(it)[i].c = colour;
}
static void u_texlit(void *it, void *f, const Shape *sh, u8 colour) { u_texlit_n(it, f, sh, 0, colour); }
static void u_texgouraud_n(void *it, void *f, const Shape *sh, int narrow) {
  u_tex_n(it, f, sh, narrow);
  I32(it, 0) = (s32)sh->vt[VT_TEXGOURAUD];
  shades(it, f, sh, u_level_at(sh, narrow) + 4);
}
static void u_texgouraud(void *it, void *f, const Shape *sh) { u_texgouraud_n(it, f, sh, 0); }
static void u_texremap_n(void *it, void *f, const Shape *sh, int narrow) {
  u_tex_n(it, f, sh, narrow);
  I32(it, 0) = (s32)sh->vt[VT_TEXREMAP];
  for (s32 i = 0; i < sh->nv; i++) PV(it)[i].c = 0;
}
static void u_texremap(void *it, void *f, const Shape *sh) { u_texremap_n(it, f, sh, 0); }
static void u_texgouraud_v(void *it, void *f, const Shape *sh) { u_texgouraud_n(it, f, sh, 1); }
static void u_texremap_v(void *it, void *f, const Shape *sh) { u_texremap_n(it, f, sh, 1); }
static void u_tex_v(void *it, void *f, const Shape *sh) { u_tex_n(it, f, sh, 1); }

#define CTOR(name, fn, sh) void *__thiscall name(void *it, void *f) { fn(it, f, &sh); return it; }
CTOR(PolyTriU_ctor, u_base, TRI) CTOR(PolyTriUWire_ctor, u_wire, TRI) CTOR(PolyTriUFlat_ctor, u_flat, TRI)
CTOR(PolyTriURemap_ctor, u_remap, TRI) CTOR(PolyTriUFlatLit_ctor, u_flatlit, TRI) CTOR(PolyTriUGouraud_ctor, u_gouraud, TRI)
CTOR(PolyTriUTex_ctor, u_tex, TRI) CTOR(PolyTriUTexGouraud_ctor, u_texgouraud, TRI) CTOR(PolyTriUTexRemap_ctor, u_texremap, TRI)
CTOR(PolyQuadU_ctor, u_base, QUAD) CTOR(PolyQuadUWire_ctor, u_wire, QUAD) CTOR(PolyQuadUFlat_ctor, u_flat, QUAD)
CTOR(PolyQuadURemap_ctor, u_remap, QUAD) CTOR(PolyQuadUFlatLit_ctor, u_flatlit, QUAD) CTOR(PolyQuadUGouraud_ctor, u_gouraud, QUAD)
CTOR(PolyQuadUTex_ctor, u_tex, QUAD) CTOR(PolyQuadUTexGouraud_ctor, u_texgouraud, QUAD) CTOR(PolyQuadUTexRemap_ctor, u_texremap, QUAD)
void *__thiscall PolyTriUTexLit_ctor(void *it, void *f, u8 colour) { u_texlit(it, f, &TRI, colour); return it; }
/* the tri "V" (byte u/v) ctors: port-only names */
CTOR(PolyTriUTexV_ctor, u_tex_v, TRI) CTOR(PolyTriUTexGouraudV_ctor, u_texgouraud_v, TRI) CTOR(PolyTriUTexRemapV_ctor, u_texremap_v, TRI)
void *__thiscall PolyTriUTexLitV_ctor(void *it, void *f, u8 colour) { u_texlit_n(it, f, &TRI, 1, colour); return it; }
void *__thiscall PolyQuadUTexLit_ctor(void *it, void *f, u8 colour) { u_texlit(it, f, &QUAD, colour); return it; }

/* ---- Create: pool allocation (downwards; refused, with the offset still
   moved, unless size + 0xd2 bytes remain) */
static void *pool_alloc(s32 size) {
  g_PolyCount++;
  s32 old = g_PolyPoolOffset;
  g_PolyPoolOffset = old - size;
  return old - (size + 0xd2) >= 0 ? g_PolyPool + g_PolyPoolOffset : 0;
}
/* lit colour (L: colour, level, light, flags) at the face sort depth */
static u8 lit_colour(void *f, s32 L) {
  if (!(U8(f, L + 3) & 4)) {
    u8 *t = Palette_ShadeByLight(g_Palette, U8(f, L + 2), g_FaceSortDepth);
    return t ? t[U8(f, L)] : U8(f, L);
  }
  return (u8)Palette_ShadeColour(g_Palette, U8(f, L), U8(f, L + 2), g_FaceSortDepth, U8(f, L + 1));
}
#define CREATE(name, size, ctor) void *__fastcall name(void *f) { void *it = pool_alloc(size); return it ? ctor(it, f) : 0; }
CREATE(TriWire_Create, 0xa4, PolyTriUWire_ctor) CREATE(TriFlat_Create, 0xa4, PolyTriUFlat_ctor)
CREATE(TriRemap_Create, 0xa8, PolyTriURemap_ctor) CREATE(TriGouraud_Create, 0xa4, PolyTriUGouraud_ctor)
CREATE(TriTex_Create, 0xbc, PolyTriUTex_ctor) CREATE(TriTexGouraud_Create, 0xbc, PolyTriUTexGouraud_ctor)
CREATE(TriTexRemap_Create, 0xbc, PolyTriUTexRemap_ctor)
CREATE(QuadWire_Create, 0xbc, PolyQuadUWire_ctor) CREATE(QuadFlat_Create, 0xbc, PolyQuadUFlat_ctor)
CREATE(QuadRemap_Create, 0xc0, PolyQuadURemap_ctor) CREATE(QuadGouraud_Create, 0xbc, PolyQuadUGouraud_ctor)
CREATE(QuadTex_Create, 0xd4, PolyQuadUTex_ctor) CREATE(QuadTexGouraud_Create, 0xd4, PolyQuadUTexGouraud_ctor)
CREATE(QuadTexRemap_Create, 0xd4, PolyQuadUTexRemap_ctor)
void *__fastcall TriFlatLit_Create(void *f) {
  U8(f, 0x18) = lit_colour(f, 0x1c);
  void *it = pool_alloc(0xa4);
  return it ? PolyTriUFlatLit_ctor(it, f) : 0;
}
void *__fastcall QuadFlatLit_Create(void *f) {
  U8(f, 0x1c) = lit_colour(f, 0x20);
  void *it = pool_alloc(0xbc);
  return it ? PolyQuadUFlatLit_ctor(it, f) : 0;
}
void *__fastcall TriTexLit_Create(void *f) {
  u8 c = lit_colour(f, 0x2c);
  void *it = pool_alloc(0xbc);
  return it ? PolyTriUTexLit_ctor(it, f, c) : 0;
}
CREATE(TriTexV_Create, 0xbc, PolyTriUTexV_ctor) CREATE(TriTexGouraudV_Create, 0xbc, PolyTriUTexGouraudV_ctor)
CREATE(TriTexRemapV_Create, 0xbc, PolyTriUTexRemapV_ctor)
void *__fastcall TriTexLitV_Create(void *f) {
  u8 c = lit_colour(f, 0x28);
  void *it = pool_alloc(0xbc);
  return it ? PolyTriUTexLitV_ctor(it, f, c) : 0;
}
void *__fastcall QuadTexLit_Create(void *f) {
  u8 c = lit_colour(f, 0x34);
  void *it = pool_alloc(0xd4);
  return it ? PolyQuadUTexLit_ctor(it, f, c) : 0;
}

/* ---- plain (SUPR) faces: PolyTri* / PolyQuad* items built by the
   SuprTri* / SuprQuad* Create methods. Face: sv at +8, E colour / bitmap
   (0x1c tri, 0x20 quad), E+4 per-vertex lights or lit colour block;
   textured: E+4 u/v (bytes in the tri "V" classes, else u16), shade level
   after them (V 0x28, tri 0x2c, quad 0x34), lights / lit block at level+4.
   Item: B pixels, B+4 width, B+8 height, B+0xc map, B+0x10 perspective,
   B+0x11 fallback, B+0x12 remap, B+0x14 rows. Only textured items are
   near-clipped; the untextured ones never are. */
static void s_wire(void *it, void *f, const Shape *sh) {
  u_base(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_WIRE];
  for (s32 i = 0; i < sh->nv; i++) PV(it)[i].c = (s32)((u32)U8(f, sh->E) << 16);
}
static void s_flat(void *it, void *f, const Shape *sh) { s_wire(it, f, sh); I32(it, 0) = (s32)sh->vt[VT_FLAT]; }
static void s_flatlit(void *it, void *f, const Shape *sh) { s_flat(it, f, sh); I32(it, 0) = (s32)sh->vt[VT_FLATLIT]; }
static void s_remap(void *it, void *f, const Shape *sh) {
  u_base(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_REMAP];
  I32(it, sh->B) = I32(MAT(f), sh->var);
  PV(it)[0].c = PV(it)[1].c = PV(it)[2].c = 0;   /* (sic) not v[3] of a quad */
}
static void s_gouraud(void *it, void *f, const Shape *sh) {
  u_base(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_GOURAUD];
  shades(it, f, sh, sh->E);
}
static s32 s_level_at(const Shape *sh, int narrow) { return narrow ? 0x28 : sh->E + 4 + 4 * sh->nv; }
/* shade map from level L (B+0xc) and remap flag (B+0x12): L>0 shade table
   L; L<0 shade table -L used as a remap; L==0 haze table, or (TexRemap,
   light >= 0) the light's table at the item depth */
static int s_map_neg(void *it, const Shape *sh, s32 lvl) {
  if (lvl >= 0) return 0;
  I32(it, sh->B + 0xc) = -lvl < 0 ? 0 : (s32)(g_Palette->shade_tables + (u32)lvl * (u32)-0x100);
  U8(it, sh->B + 0x12) = 1;
  return 1;
}
static void s_tex(void *it, void *f, const Shape *sh, int narrow) {
  s32 B = sh->B, E = sh->E;
  u_base(it, f, sh);
  I32(it, 0) = (s32)sh->vt[VT_TEX];
  for (s32 i = 0; i < sh->nv; i++) {
    PV(it)[i].u = (s32)((u32)(narrow ? U8(f, E + 4 + 2 * i) : U16(f, E + 4 + 4 * i)) << 16);
    PV(it)[i].v = (s32)((u32)(narrow ? U8(f, E + 5 + 2 * i) : U16(f, E + 6 + 4 * i)) << 16);
  }
  u8 *bm = PTR(f, E);
  I32(it, B) = I32(bm, 4);
  I32(it, B + 0x14) = I32(bm, 0x1c);
  I32(it, B + 4) = S16(bm, 0x12);
  U8(it, B + 0x12) = 0;
  I32(it, B + 8) = S16(bm, 0x14);
  s32 lvl = I32(f, s_level_at(sh, narrow));
  if (!s_map_neg(it, sh, lvl)) {
    if (lvl == 0) {
      s32 fl = Palette_DepthFadeLevel(g_Palette, I32(it, 4));
      lvl = (fl * g_Palette->shade_levels + g_Palette->fade_half) >> (g_Palette->fade_shift & 31);
    }
    I32(it, B + 0xc) = (s32)Palette_ShadeTable(g_Palette, lvl);
  }
  int clip = needs_clip(f, sh);
  U8(it, sh->P) = U8(MAT(f), 0xd);
  U8(it, sh->P + 1) = 0;
  if (!narrow && !I32(it, B + 0x14) && U8(it, sh->P)) U8(it, sh->P) = 0;
  for (s32 i = 0; i < sh->nv; i++)
    if (I32(SV(f, i), 0xc) > 0x1fffff) { U8(it, sh->P) = 0; break; }
  if (clip) { clip_near(f, it, sh); return; }
  if (!U8(it, sh->P)) return;
  for (s32 i = 0; i < sh->nv; i++) {
    s32 w = Fixed30_Div(sh->one, (s32)((u32)I32(SV(f, i), 0xc) << 8) >> 4);
    PV(it)[i].u = Fixed30_Mul(PV(it)[i].u, w);
    PV(it)[i].v = Fixed30_Mul(PV(it)[i].v, w);
    PV(it)[i].w = w;
  }
}
static void s_texlit(void *it, void *f, const Shape *sh, int narrow, u8 colour) {
  s_tex(it, f, sh, narrow);
  I32(it, 0) = (s32)sh->vt[VT_TEXLIT];
  for (s32 i = 0; i < sh->nv; i++) PV(it)[i].c = colour;
}
static void s_texgouraud(void *it, void *f, const Shape *sh, int narrow) {
  s_tex(it, f, sh, narrow);
  I32(it, 0) = (s32)sh->vt[VT_TEXGOURAUD];
  shades(it, f, sh, s_level_at(sh, narrow) + 4);
}
static void s_texremap(void *it, void *f, const Shape *sh, int narrow) {
  s_tex(it, f, sh, narrow);
  I32(it, 0) = (s32)sh->vt[VT_TEXREMAP];
  for (s32 i = sh->nv - 1; i >= 0; i--) PV(it)[i].c = 0;
  U8(it, sh->B + 0x12) = 0;
  s32 L = s_level_at(sh, narrow), lvl = I32(f, L);
  if (lvl > 0) I32(it, sh->B + 0xc) = (s32)Palette_ShadeTable(g_Palette, lvl);
  else if (!s_map_neg(it, sh, lvl)) I32(it, sh->B + 0xc) = (s32)Palette_ShadeByLight(g_Palette, U8(f, L + 6), I32(it, 4));
}
void __thiscall PolyTriTex_ClipNear(void *it, void *f) { clip_near(f, it, &STRI); }
void __thiscall PolyQuadTex_ClipNear(void *it, void *f) { clip_near(f, it, &SQUAD); }
CTOR(PolyTri_ctor, u_base, STRI) CTOR(PolyTriWire_ctor, s_wire, STRI) CTOR(PolyTriFlat_ctor, s_flat, STRI)
CTOR(PolyTriRemap_ctor, s_remap, STRI) CTOR(PolyTriFlatLit_ctor, s_flatlit, STRI) CTOR(PolyTriGouraud_ctor, s_gouraud, STRI)
CTOR(PolyQuad_ctor, u_base, SQUAD) CTOR(PolyQuadWire_ctor, s_wire, SQUAD) CTOR(PolyQuadFlat_ctor, s_flat, SQUAD)
CTOR(PolyQuadRemap_ctor, s_remap, SQUAD) CTOR(PolyQuadFlatLit_ctor, s_flatlit, SQUAD) CTOR(PolyQuadGouraud_ctor, s_gouraud, SQUAD)
#define TCTOR(name, fn, sh, nar) void *__thiscall name(void *it, void *f) { fn(it, f, &sh, nar); return it; }
TCTOR(PolyTriTex_ctor, s_tex, STRI, 1) TCTOR(PolyTriTexW_ctor, s_tex, STRI, 0) TCTOR(PolyQuadTex_ctor, s_tex, SQUAD, 0)
TCTOR(PolyTriTexGouraud_ctor, s_texgouraud, STRI, 1) TCTOR(PolyTriTexGouraudW_ctor, s_texgouraud, STRI, 0)
TCTOR(PolyQuadTexGouraud_ctor, s_texgouraud, SQUAD, 0)
TCTOR(PolyTriTexRemap_ctor, s_texremap, STRI, 1) TCTOR(PolyTriTexRemapW_ctor, s_texremap, STRI, 0)
TCTOR(PolyQuadTexRemap_ctor, s_texremap, SQUAD, 0)
void *__thiscall PolyTriTexLit_ctor(void *it, void *f, u8 c) { s_texlit(it, f, &STRI, 1, c); return it; }
void *__thiscall PolyTriTexLitW_ctor(void *it, void *f, u8 c) { s_texlit(it, f, &STRI, 0, c); return it; }
void *__thiscall PolyQuadTexLit_ctor(void *it, void *f, u8 c) { s_texlit(it, f, &SQUAD, 0, c); return it; }
CREATE(SuprTriWire_Create, 0xa0, PolyTriWire_ctor) CREATE(SuprTriFlat_Create, 0xa0, PolyTriFlat_ctor)
CREATE(SuprTriRemap_Create, 0xa4, PolyTriRemap_ctor) CREATE(SuprTriGouraud_Create, 0xa0, PolyTriGouraud_ctor)
CREATE(SuprTriTexV_Create, 0xb8, PolyTriTex_ctor) CREATE(SuprTriTex_Create, 0xb8, PolyTriTexW_ctor)
CREATE(SuprTriTexGouraudV_Create, 0xb8, PolyTriTexGouraud_ctor) CREATE(SuprTriTexGouraud_Create, 0xb8, PolyTriTexGouraudW_ctor)
CREATE(SuprTriTexRemapV_Create, 0xb8, PolyTriTexRemap_ctor) CREATE(SuprTriTexRemap_Create, 0xb8, PolyTriTexRemapW_ctor)
CREATE(SuprQuadWire_Create, 0xb8, PolyQuadWire_ctor) CREATE(SuprQuadFlat_Create, 0xb8, PolyQuadFlat_ctor)
CREATE(SuprQuadRemap_Create, 0xbc, PolyQuadRemap_ctor) CREATE(SuprQuadGouraud_Create, 0xb8, PolyQuadGouraud_ctor)
CREATE(SuprQuadTex_Create, 0xd0, PolyQuadTex_ctor) CREATE(SuprQuadTexGouraud_Create, 0xd0, PolyQuadTexGouraud_ctor)
CREATE(SuprQuadTexRemap_Create, 0xd0, PolyQuadTexRemap_ctor)
void *__fastcall SuprTriFlatLit_Create(void *f) {
  U8(f, 0x1c) = lit_colour(f, 0x20);
  void *it = pool_alloc(0xa0);
  return it ? PolyTriFlatLit_ctor(it, f) : 0;
}
void *__fastcall SuprQuadFlatLit_Create(void *f) {
  U8(f, 0x20) = lit_colour(f, 0x24);
  void *it = pool_alloc(0xb8);
  return it ? PolyQuadFlatLit_ctor(it, f) : 0;
}
#define LCREATE(name, L, size, ctor) void *__fastcall name(void *f) { u8 c = lit_colour(f, L); void *it = pool_alloc(size); return it ? ctor(it, f, c) : 0; }
LCREATE(SuprTriTexLitV_Create, 0x2c, 0xb8, PolyTriTexLit_ctor) LCREATE(SuprTriTexLit_Create, 0x30, 0xb8, PolyTriTexLitW_ctor)
LCREATE(SuprQuadTexLit_Create, 0x38, 0xd0, PolyQuadTexLit_ctor)

/* ---- terrain (PolyTerrainTri, planet surfaces). Face (TerrainTri): sv
   +8.. (screen-vertex layout, plus +0x1c a data record: u16 height, +2
   light, +3 colour range, +4/+5 texture index for the two diagonals),
   +0x14 Bitmap * (SetupTexture), +0x18 three u16 u/v pairs, +0x25
   diagonal, +0x27 perspective, +0x29 item +0xb8 flag. Item (0xbc): shades
   by the highest vertex's colour range; +0xa0 perspective, +0xa1
   fallback, +0xa4 pixels, +0xa8 width, +0xac height, +0xb0 haze map,
   +0xb4 rows. Near clipping only when the OR of the clip bytes is exactly
   1: textured faces through a temporary ordinary TriTex face
   (ClipViaFace: its item goes on the render list, the terrain item is
   still returned), untextured ones by PolyTerrainTri_ClipNear (w = 0xffff
   / (view y << 8), no >> 4). */
static const Shape TERR = {3, 0x9c, 0xa0, 0xa4, 0, 0xffff, 0, 0, 2, 0, {0x49cf8c}};
#define g_TerrainTextures GLOBAL(0x004a4938, u8)
#define g_TerrTexCount GLOBAL(0x004b17f0, u16)
#define g_TerrTexTotal GLOBAL(0x004b17f4, u16)
#define g_TerrTexA GLOBAL(0x004b17f8, u8 *P32)
#define g_TerrTexB GLOBAL(0x004b17fc, u8 *P32)
#define g_RenderList GLOBAL(0x004a5a48, void *P32)
#define operator_new ORIG(0x00491080, void *(__cdecl *)(u32))
#define operator_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Face_ctor ORIG(0x00488b90, void *(__thiscall *)(void *))
#define RenderList_Add ORIG(0x0046fe80, void(__thiscall *)(void *, void *))

void __cdecl PolyTerrainTri_ClipNear(void *f, void *it) { clip_near(f, it, &TERR); }

/* 004538e0: colour range of the highest vertex (first wins ties) */
u8 __fastcall TerrainTri_PickRange(void *f) {
  u8 *d = PTR(SV(f, 0), 0x1c);
  u32 hi = U16(d, 0); u8 r = U8(d, 3);
  d = PTR(SV(f, 1), 0x1c);
  if ((s32)hi < (s32)(u32)U16(d, 0)) { r = U8(d, 3); hi = U16(d, 0); }
  d = PTR(SV(f, 2), 0x1c);
  if ((s32)(u32)U16(d, 0) > (s32)hi) r = U8(d, 3);
  return r;
}
/* 00453970: the face's texture from vertex 0's index for its diagonal
   (first table 0x24-byte bitmaps, then 0xe0-byte ones), and u/v inset
   from the bitmap edges */
void __fastcall TerrainTri_SetupTexture(void *f) {
  I32(f, 0x14) = 0;
  if (!g_TerrainTextures) return;
  u8 *d = PTR(SV(f, 0), 0x1c);
  int diag = U8(f, 0x25) != 0;
  u32 idx = U8(d, diag ? 4 : 5);
  if (idx == 0xff) return;
  u32 na = g_TerrTexCount;
  u8 *bm = idx < na ? g_TerrTexA + idx * 0x24 : g_TerrTexTotal > idx ? g_TerrTexB + (idx - na) * 0xe0 : 0;
  I32(f, 0x14) = (s32)bm;
  s16 w = *(volatile s16 *)(bm + 0x12), h = *(volatile s16 *)(bm + 0x14);   /* read before the test (sic) */
  if (!bm) return;
  if (diag) {
    S16(f, 0x18) = 2; S16(f, 0x1a) = 1; S16(f, 0x1c) = (s16)(w - 1); S16(f, 0x1e) = 1; S16(f, 0x20) = (s16)(w - 1); S16(f, 0x22) = (s16)(h - 2);
  } else {
    S16(f, 0x18) = 0; S16(f, 0x1a) = 1; S16(f, 0x1c) = (s16)(w - 3); S16(f, 0x1e) = (s16)(h - 2); S16(f, 0x20) = 0; S16(f, 0x22) = (s16)(h - 2);
  }
}
static u8 *temp_sv(u8 *v) {
  u8 *s = operator_new(0x1c);
  if (s) { U8(s, 0x15) = U8(s, 0x16) = U8(s, 0x17) = U8(s, 0x14) = 0; }
  I32(s, 0) = I32(v, 0); I32(s, 4) = I32(v, 4);
  I32(s, 8) = I32(v, 8); I32(s, 0xc) = I32(v, 0xc); I32(s, 0x10) = I32(v, 0x10);
  U8(s, 0x14) = U8(s, 0x15) = U8(s, 0x16) = 1;
  U8(s, 0x17) = U8(v, 0x17);
  U8(s, 0x18) = 0;
  return s;
}
/* 00452fd0 */
void __cdecl PolyTerrainTri_ClipViaFace(void *f) {
  int tex = PTR(f, 0x14) != 0;
  u8 *mat = operator_new(0x38);
  if (mat) Face_ctor(mat);
  U8(mat, 0xc) = 1; U8(mat, 0xd) = 1;
  u8 *t = operator_new(tex ? 0x2c : 0x1c);
  if (t) {
    I32(t, 0) = tex ? 0x49cf30 : 0x49ced0;    /* TriTex / TriGouraud */
    if (tex) { I32(t, 0x18) = 0; I32(t, 0x28) = 0; }
  }
  for (s32 i = 0; i < 3; i++) I32(t, 8 + 4 * i) = (s32)temp_sv(SV(f, i));
  I32(t, 4) = (s32)mat;
  if (tex) {
    I32(t, 0x18) = I32(f, 0x14);
    for (s32 i = 0; i < 6; i++) U16(t, 0x1c + 2 * i) = U16(f, 0x18 + 2 * i);
  } else U8(t, 0x1b) |= 1;
  void *item = ((void *(__fastcall *)(void *))(*(void *P32 *P32 *)t)[0x18 / 4])(t);
  RenderList_Add(g_RenderList, item);
  operator_delete(PTR(t, 8)); operator_delete(PTR(t, 0xc)); operator_delete(PTR(t, 0x10));
  operator_delete(mat); operator_delete(t);
}
/* 00453b40 */
void *__thiscall PolyTerrainTri_ctor(void *it, void *f) {
  I32(it, 0) = 0x49cf8c;
  I32(it, 0x9c) = 3;
  I32(it, 4) = g_FaceSortDepth;
  U8(it, 0xb8) = U8(f, 0x29) != 0;
  for (s32 i = 0; i < 3; i++) { PV(it)[i].x = I32(SV(f, i), 0); PV(it)[i].y = I32(SV(f, i), 4); }
  u32 range = TerrainTri_PickRange(f);
  for (s32 i = 0; i < 3; i++)
    PV(it)[i].c = Palette_ShadeColour(g_Palette, range, U8(PTR(SV(f, i), 0x1c), 2), I32(SV(f, i), 0xc), 0);
  for (s32 i = 0; i < 3; i++) PV(it)[i].c = (s32)((u32)PV(it)[i].c << 16);
  TerrainTri_SetupTexture(f);
  u8 *bm = PTR(f, 0x14);
  if (bm) {
    for (s32 i = 0; i < 3; i++) {
      PV(it)[i].u = (s32)((u32)U16(f, 0x18 + 4 * i) << 16);
      PV(it)[i].v = (s32)((u32)U16(f, 0x1a + 4 * i) << 16);
    }
    I32(it, 0xa4) = I32(bm, 4);
    I32(it, 0xb4) = I32(bm, 0x1c);
    I32(it, 0xa8) = S16(bm, 0x12);
    I32(it, 0xac) = S16(bm, 0x14);
    s32 fl = Palette_DepthFadeLevel(g_Palette, I32(it, 4));
    I32(it, 0xb0) = (s32)Palette_ShadeTable(g_Palette, (fl * g_Palette->shade_levels + g_Palette->fade_half) >> (g_Palette->fade_shift & 31));
  } else {
    I32(it, 0xb4) = I32(it, 0xa8) = I32(it, 0xa4) = I32(it, 0xac) = I32(it, 0xb0) = 0;
  }
  u8 clip = U8(SV(f, 2), 0x17) | U8(SV(f, 0), 0x17) | U8(SV(f, 1), 0x17);
  U8(it, 0xa0) = U8(f, 0x27);
  U8(it, 0xa1) = 0;
  if (clip == 1) {
    if (I32(it, 0xa4)) PolyTerrainTri_ClipViaFace(f);
    else PolyTerrainTri_ClipNear(f, it);
    return it;
  }
  if (!U8(it, 0xa0) || !PTR(f, 0x14)) return it;
  for (s32 i = 0; i < 3; i++) {
    s32 y8 = (s32)((u32)I32(SV(f, i), 0xc) << 8);
    s32 w = w_of(y8, 0xffff);
    PV(it)[i].u = Fixed30_Mul(PV(it)[i].u, w);
    PV(it)[i].v = Fixed30_Mul(PV(it)[i].v, w);
    PV(it)[i].w = w;
  }
  return it;
}
/* 00453920 (no Ghidra function): pool item for a terrain face */
CREATE(TerrainTri_Create, 0xbc, PolyTerrainTri_ctor)

const Hook polyface_hooks[] = {
  {0x0048d710, (void *)PolyTriU_ClipNear, "PolyTriU_ClipNear"}, {0x00489c50, (void *)PolyQuadU_ClipNear, "PolyQuadU_ClipNear"},
  {0x0048e4e0, (void *)PolyTriU_ctor, "PolyTriU_ctor"}, {0x0048e5f0, (void *)PolyTriUWire_ctor, "PolyTriUWire_ctor"},
  {0x0048e750, (void *)PolyTriUFlat_ctor, "PolyTriUFlat_ctor"}, {0x0048e8d0, (void *)PolyTriURemap_ctor, "PolyTriURemap_ctor"},
  {0x0048ece0, (void *)PolyTriUFlatLit_ctor, "PolyTriUFlatLit_ctor"}, {0x0048ef10, (void *)PolyTriUGouraud_ctor, "PolyTriUGouraud_ctor"},
  {0x0048f3c0, (void *)PolyTriUTex_ctor, "PolyTriUTex_ctor"}, {0x0048fb00, (void *)PolyTriUTexLit_ctor, "PolyTriUTexLit_ctor"},
  {0x004900d0, (void *)PolyTriUTexGouraud_ctor, "PolyTriUTexGouraud_ctor"}, {0x00490430, (void *)PolyTriUTexRemap_ctor, "PolyTriUTexRemap_ctor"},
  {0x0048aaa0, (void *)PolyQuadU_ctor, "PolyQuadU_ctor"}, {0x0048abc0, (void *)PolyQuadUWire_ctor, "PolyQuadUWire_ctor"},
  {0x0048ad50, (void *)PolyQuadUFlat_ctor, "PolyQuadUFlat_ctor"}, {0x0048aed0, (void *)PolyQuadURemap_ctor, "PolyQuadURemap_ctor"},
  {0x0048b340, (void *)PolyQuadUFlatLit_ctor, "PolyQuadUFlatLit_ctor"}, {0x0048b5c0, (void *)PolyQuadUGouraud_ctor, "PolyQuadUGouraud_ctor"},
  {0x0048b870, (void *)PolyQuadUTex_ctor, "PolyQuadUTex_ctor"}, {0x0048bef0, (void *)PolyQuadUTexLit_ctor, "PolyQuadUTexLit_ctor"},
  {0x0048c2e0, (void *)PolyQuadUTexGouraud_ctor, "PolyQuadUTexGouraud_ctor"}, {0x0048c600, (void *)PolyQuadUTexRemap_ctor, "PolyQuadUTexRemap_ctor"},
  {0x0048e590, (void *)TriWire_Create, "TriWire_Create"}, {0x0048e700, (void *)TriFlat_Create, "TriFlat_Create"},
  {0x0048e880, (void *)TriRemap_Create, "TriRemap_Create"}, {0x0048ec30, (void *)TriFlatLit_Create, "TriFlatLit_Create"},
  {0x0048eec0, (void *)TriGouraud_Create, "TriGouraud_Create"}, {0x0048f160, (void *)TriTex_Create, "TriTex_Create"},
  {0x0048fa00, (void *)TriTexLit_Create, "TriTexLit_Create"}, {0x0048ffd0, (void *)TriTexGouraud_Create, "TriTexGouraud_Create"},
  {0x004903b0, (void *)TriTexRemap_Create, "TriTexRemap_Create"},
  {0x0048f0f0, (void *)TriTexV_Create, "TriTexV_Create"}, {0x0048f8d0, (void *)TriTexLitV_Create, "TriTexLitV_Create"},
  {0x0048fe40, (void *)TriTexGouraudV_Create, "TriTexGouraudV_Create"}, {0x00490330, (void *)TriTexRemapV_Create, "TriTexRemapV_Create"},
  {0x0048f1c0, (void *)PolyTriUTexV_ctor, "PolyTriUTexV_ctor"}, {0x0048fad0, (void *)PolyTriUTexLitV_ctor, "PolyTriUTexLitV_ctor"},
  {0x00490030, (void *)PolyTriUTexGouraudV_ctor, "PolyTriUTexGouraudV_ctor"}, {0x00490400, (void *)PolyTriUTexRemapV_ctor, "PolyTriUTexRemapV_ctor"},
  {0x0048ab60, (void *)QuadWire_Create, "QuadWire_Create"}, {0x0048ad00, (void *)QuadFlat_Create, "QuadFlat_Create"},
  {0x0048ae80, (void *)QuadRemap_Create, "QuadRemap_Create"}, {0x0048b290, (void *)QuadFlatLit_Create, "QuadFlatLit_Create"},
  {0x0048b570, (void *)QuadGouraud_Create, "QuadGouraud_Create"}, {0x0048b810, (void *)QuadTex_Create, "QuadTex_Create"},
  {0x0048be20, (void *)QuadTexLit_Create, "QuadTexLit_Create"}, {0x0048c280, (void *)QuadTexGouraud_Create, "QuadTexGouraud_Create"},
  {0x0048c5b0, (void *)QuadTexRemap_Create, "QuadTexRemap_Create"},
  {0x0042d3d0, (void *)PolyTriTex_ClipNear, "PolyTriTex_ClipNear"}, {0x00440d20, (void *)PolyQuadTex_ClipNear, "PolyQuadTex_ClipNear"},
  {0x0042c580, (void *)PolyTri_ctor, "PolyTri_ctor"}, {0x0042c690, (void *)PolyTriWire_ctor, "PolyTriWire_ctor"},
  {0x0042c7e0, (void *)PolyTriFlat_ctor, "PolyTriFlat_ctor"}, {0x0042c8f0, (void *)PolyTriRemap_ctor, "PolyTriRemap_ctor"},
  {0x0042ccc0, (void *)PolyTriFlatLit_ctor, "PolyTriFlatLit_ctor"}, {0x0042ce40, (void *)PolyTriGouraud_ctor, "PolyTriGouraud_ctor"},
  {0x0042d000, (void *)PolyTriTex_ctor, "PolyTriTex_ctor"}, {0x0042d1e0, (void *)PolyTriTexW_ctor, "PolyTriTexW_ctor"},
  {0x0042dd50, (void *)PolyTriTexLit_ctor, "PolyTriTexLit_ctor"}, {0x0042dd80, (void *)PolyTriTexLitW_ctor, "PolyTriTexLitW_ctor"},
  {0x0042e110, (void *)PolyTriTexGouraud_ctor, "PolyTriTexGouraud_ctor"}, {0x0042e1a0, (void *)PolyTriTexGouraudW_ctor, "PolyTriTexGouraudW_ctor"},
  {0x0042e4c0, (void *)PolyTriTexRemap_ctor, "PolyTriTexRemap_ctor"}, {0x0042e560, (void *)PolyTriTexRemapW_ctor, "PolyTriTexRemapW_ctor"},
  {0x0043ffd0, (void *)PolyQuad_ctor, "PolyQuad_ctor"}, {0x00440100, (void *)PolyQuadWire_ctor, "PolyQuadWire_ctor"},
  {0x00440280, (void *)PolyQuadFlat_ctor, "PolyQuadFlat_ctor"}, {0x00440380, (void *)PolyQuadRemap_ctor, "PolyQuadRemap_ctor"},
  {0x00440750, (void *)PolyQuadFlatLit_ctor, "PolyQuadFlatLit_ctor"}, {0x004408e0, (void *)PolyQuadGouraud_ctor, "PolyQuadGouraud_ctor"},
  {0x00440b00, (void *)PolyQuadTex_ctor, "PolyQuadTex_ctor"}, {0x00441520, (void *)PolyQuadTexLit_ctor, "PolyQuadTexLit_ctor"},
  {0x004417f0, (void *)PolyQuadTexGouraud_ctor, "PolyQuadTexGouraud_ctor"}, {0x00441ae0, (void *)PolyQuadTexRemap_ctor, "PolyQuadTexRemap_ctor"},
  {0x0042c630, (void *)SuprTriWire_Create, "SuprTriWire_Create"}, {0x0042c790, (void *)SuprTriFlat_Create, "SuprTriFlat_Create"},
  {0x0042c8a0, (void *)SuprTriRemap_Create, "SuprTriRemap_Create"}, {0x0042cc20, (void *)SuprTriFlatLit_Create, "SuprTriFlatLit_Create"},
  {0x0042cdf0, (void *)SuprTriGouraud_Create, "SuprTriGouraud_Create"}, {0x0042cfa0, (void *)SuprTriTexV_Create, "SuprTriTexV_Create"},
  {0x0042da70, (void *)SuprTriTex_Create, "SuprTriTex_Create"}, {0x0042db70, (void *)SuprTriTexLitV_Create, "SuprTriTexLitV_Create"},
  {0x0042dc90, (void *)SuprTriTexLit_Create, "SuprTriTexLit_Create"}, {0x0042dfe0, (void *)SuprTriTexGouraudV_Create, "SuprTriTexGouraudV_Create"},
  {0x0042e0b0, (void *)SuprTriTexGouraud_Create, "SuprTriTexGouraud_Create"}, {0x0042e3f0, (void *)SuprTriTexRemapV_Create, "SuprTriTexRemapV_Create"},
  {0x0042e470, (void *)SuprTriTexRemap_Create, "SuprTriTexRemap_Create"},
  {0x004400a0, (void *)SuprQuadWire_Create, "SuprQuadWire_Create"}, {0x00440230, (void *)SuprQuadFlat_Create, "SuprQuadFlat_Create"},
  {0x00440330, (void *)SuprQuadRemap_Create, "SuprQuadRemap_Create"}, {0x004406b0, (void *)SuprQuadFlatLit_Create, "SuprQuadFlatLit_Create"},
  {0x00440890, (void *)SuprQuadGouraud_Create, "SuprQuadGouraud_Create"}, {0x00440aa0, (void *)SuprQuadTex_Create, "SuprQuadTex_Create"},
  {0x00441460, (void *)SuprQuadTexLit_Create, "SuprQuadTexLit_Create"}, {0x00441790, (void *)SuprQuadTexGouraud_Create, "SuprQuadTexGouraud_Create"},
  {0x00441a90, (void *)SuprQuadTexRemap_Create, "SuprQuadTexRemap_Create"},
  {0x00453440, (void *)PolyTerrainTri_ClipNear, "PolyTerrainTri_ClipNear"}, {0x00452fd0, (void *)PolyTerrainTri_ClipViaFace, "PolyTerrainTri_ClipViaFace"},
  {0x004538e0, (void *)TerrainTri_PickRange, "TerrainTri_PickRange"}, {0x00453970, (void *)TerrainTri_SetupTexture, "TerrainTri_SetupTexture"},
  {0x00453b40, (void *)PolyTerrainTri_ctor, "PolyTerrainTri_ctor"}, {0x00453920, (void *)TerrainTri_Create, "TerrainTri_Create"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test (late: needs the world palette): each Create against the
   original (this table unhooked while the original runs) on random faces:
   random face, material and screen-vertex bytes, a fake vtable (+0x10
   type, +0x20 marks the face), view-space vertices in front of and
   behind the near plane (the clip bytes and the material's near-clip
   flag set to match, as the game's are; in-front depths above 1100 so
   the unclipped perspective path stays in range, as in the original),
   a random pool offset (refusals too) over identical random pool bytes.
   Compared: the pool, offset, count, result, face bytes and the depth
   fade cache. */
static s32 g_ftype;
static s32 __fastcall fake_type(void *f) { (void)f; return g_ftype; }
static s32 __fastcall fake_colour(void *f) { U8(f, 0x3f) ^= 0x5a; return 0; }
static void *g_fake_vt[16];
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
typedef struct { u32 addr; void *(__fastcall *P32 fn)(void *); u8 quad, tex; const char *P32 name; u8 supr; } FaceCase;
static const FaceCase g_fcases[] = {
  {0x0048e590, TriWire_Create, 0, 0, "TriWire"}, {0x0048e700, TriFlat_Create, 0, 0, "TriFlat"},
  {0x0048e880, TriRemap_Create, 0, 0, "TriRemap"}, {0x0048ec30, TriFlatLit_Create, 0, 0, "TriFlatLit"},
  {0x0048eec0, TriGouraud_Create, 0, 0, "TriGouraud"}, {0x0048f160, TriTex_Create, 0, 1, "TriTex"},
  {0x0048fa00, TriTexLit_Create, 0, 1, "TriTexLit"}, {0x0048ffd0, TriTexGouraud_Create, 0, 1, "TriTexGouraud"},
  {0x004903b0, TriTexRemap_Create, 0, 1, "TriTexRemap"},
  {0x0048f0f0, TriTexV_Create, 0, 1, "TriTexV"}, {0x0048f8d0, TriTexLitV_Create, 0, 1, "TriTexLitV"},
  {0x0048fe40, TriTexGouraudV_Create, 0, 1, "TriTexGouraudV"}, {0x00490330, TriTexRemapV_Create, 0, 1, "TriTexRemapV"},
  {0x0048ab60, QuadWire_Create, 1, 0, "QuadWire"}, {0x0048ad00, QuadFlat_Create, 1, 0, "QuadFlat"},
  {0x0048ae80, QuadRemap_Create, 1, 0, "QuadRemap"}, {0x0048b290, QuadFlatLit_Create, 1, 0, "QuadFlatLit"},
  {0x0048b570, QuadGouraud_Create, 1, 0, "QuadGouraud"}, {0x0048b810, QuadTex_Create, 1, 1, "QuadTex"},
  {0x0048be20, QuadTexLit_Create, 1, 1, "QuadTexLit"}, {0x0048c280, QuadTexGouraud_Create, 1, 1, "QuadTexGouraud"},
  {0x0048c5b0, QuadTexRemap_Create, 1, 1, "QuadTexRemap"},
  {0x0042c630, SuprTriWire_Create, 0, 0, "SuprTriWire", 1}, {0x0042c790, SuprTriFlat_Create, 0, 0, "SuprTriFlat", 1},
  {0x0042c8a0, SuprTriRemap_Create, 0, 0, "SuprTriRemap", 1}, {0x0042cc20, SuprTriFlatLit_Create, 0, 0, "SuprTriFlatLit", 1},
  {0x0042cdf0, SuprTriGouraud_Create, 0, 0, "SuprTriGouraud", 1}, {0x0042cfa0, SuprTriTexV_Create, 0, 1, "SuprTriTexV", 1},
  {0x0042da70, SuprTriTex_Create, 0, 1, "SuprTriTex", 1}, {0x0042db70, SuprTriTexLitV_Create, 0, 1, "SuprTriTexLitV", 1},
  {0x0042dc90, SuprTriTexLit_Create, 0, 1, "SuprTriTexLit", 1}, {0x0042dfe0, SuprTriTexGouraudV_Create, 0, 1, "SuprTriTexGouraudV", 1},
  {0x0042e0b0, SuprTriTexGouraud_Create, 0, 1, "SuprTriTexGouraud", 1}, {0x0042e3f0, SuprTriTexRemapV_Create, 0, 1, "SuprTriTexRemapV", 1},
  {0x0042e470, SuprTriTexRemap_Create, 0, 1, "SuprTriTexRemap", 1},
  {0x004400a0, SuprQuadWire_Create, 1, 0, "SuprQuadWire", 1}, {0x00440230, SuprQuadFlat_Create, 1, 0, "SuprQuadFlat", 1},
  {0x00440330, SuprQuadRemap_Create, 1, 0, "SuprQuadRemap", 1}, {0x004406b0, SuprQuadFlatLit_Create, 1, 0, "SuprQuadFlatLit", 1},
  {0x00440890, SuprQuadGouraud_Create, 1, 0, "SuprQuadGouraud", 1}, {0x00440aa0, SuprQuadTex_Create, 1, 1, "SuprQuadTex", 1},
  {0x00441460, SuprQuadTexLit_Create, 1, 1, "SuprQuadTexLit", 1}, {0x00441790, SuprQuadTexGouraud_Create, 1, 1, "SuprQuadTexGouraud", 1},
  {0x00441a90, SuprQuadTexRemap_Create, 1, 1, "SuprQuadTexRemap", 1},
};
#define NFC (int)(sizeof g_fcases / sizeof g_fcases[0])
#define FPOOL 0x1000
static u8 g_fpool[2][FPOOL], g_face[2][0x40], g_fmat[0x48], g_fsv[4][0x1c], g_fbm[0x24];
static int t_polyface(void) {
  static u32 count[NFC], fails[NFC];
  for (int i = 0; i < NFC; i++) count[i] = fails[i] = 0;
  for (int i = 0; i < 16; i++) g_fake_vt[i] = (void *)fake_type;
  g_fake_vt[4] = (void *)fake_type; g_fake_vt[8] = (void *)fake_colour;
  s32 sv_near = VIEW_NEAR, sv_sx = VIEW_SX, sv_sy = VIEW_SY, sv_depth = g_FaceSortDepth;
  s16 sv_cx = VIEW_CX, sv_cy = VIEW_CY;
  u8 *sv_pool = g_PolyPool; s32 sv_off = g_PolyPoolOffset, sv_cnt = g_PolyCount;
  s32 fc0[3], fc1[3];
  for (int i = 0; i < 3; i++) fc0[i] = I32(0x004a7fa0, 4 * i);
  log_fmt("  view: near %d scale %d,%d centre %d,%d\n", sv_near, sv_sx, sv_sy, sv_cx, sv_cy);
  /* the world palette is not loaded yet at this point: use PALETTE.IFF */
  static Palette pal, saved_pal;
  pcopy(&saved_pal, g_Palette);
  if (!palette_test_load(&pal, "..\\..\\DATA\\PALETTE\\PALETTE.IFF")) { log_fmt("  PALETTE.IFF: load failed\n"); return 1; }
  pcopy(g_Palette, &pal);
  Palette_SelectFadeLevel(g_Palette, 0);
  log_fmt("  palette: haze %d..%d shade levels %d tables %x ranges %d fade one %d shift %d\n", g_Palette->haze_near, g_Palette->haze_far,
          g_Palette->shade_levels, (u32)g_Palette->shade_tables, g_Palette->range_count, g_Palette->fade_one, g_Palette->fade_shift);
  s32 hfar = g_Palette->haze_far > 0 ? g_Palette->haze_far : 1;
  int bad = 0;
  for (int it = 0; it < 60000; it++) {
    int ci = fr(0, NFC - 1);
    const FaceCase *fc = &g_fcases[ci];
    s32 nv = fc->quad ? 4 : 3, E = (fc->quad ? 0x1c : 0x18) + (fc->supr ? 4 : 0);
    s32 near = fr(0, 3) ? sv_near : fr(16, 2048);
    VIEW_NEAR = near;
    VIEW_SX = fr(0, 3) ? sv_sx : fr(0x4000, 0x40000); VIEW_SY = fr(0, 3) ? sv_sy : fr(0x4000, 0x40000);
    VIEW_CX = (s16)fr(0, 640); VIEW_CY = (s16)fr(0, 480);
    if (fr(0, 7) == 0) { Palette_SelectFadeLevel(g_Palette, fr(0, g_Palette->level_limit + 50)); fc0[0] = -1; hfar = g_Palette->haze_far > 0 ? g_Palette->haze_far : 1; }
    { int k = fr(0, 3);   /* depths across the haze range (in 24.8), beyond it, and wild */
      g_FaceSortDepth = k < 2 ? fr(0, hfar * 0x140) : k == 2 ? fr(0, 1 << 20) : (s32)rng_next(); }
    g_ftype = fc->tex ? fr(6, 10) : fr(0, 5);
    for (int i = 0; i < 0x40; i++) g_face[0][i] = (u8)rng_next();
    for (int i = 0; i < 0x48; i++) g_fmat[i] = (u8)rng_next();
    for (int i = 0; i < 0x24; i++) g_fbm[i] = (u8)rng_next();
    I32(g_face[0], 0) = (s32)g_fake_vt;
    I32(g_face[0], 4) = (s32)g_fmat;
    if (fr(0, 3) == 0) I32(g_fbm, 0x1c) = 0;
    int behind_any = 0, mode = fr(0, 3);             /* 0: all in front, else some behind */
    s32 lim = fr(0, 1) ? 0x1fffff : 0x300000;
    for (s32 i = 0; i < nv; i++) {
      u8 *s = g_fsv[i];
      for (int k = 0; k < 0x1c; k++) s[k] = (u8)rng_next();
      I32(g_face[0], 8 + 4 * i) = (s32)s;
      int behind = mode && fr(0, 1) && !(fc->supr && i == nv - 1 && behind_any == (1 << i) - 1);   /* SUPR: one in front */
      s32 y = behind ? fr(-4 * near - 64, near - 1) : fr(near > 1100 ? near : 1100, lim);
      I32(s, 0xc) = y;
      s32 span = (y > 0 ? y : near) * 2;
      I32(s, 8) = fr(-span, span); I32(s, 0x10) = fr(-span, span);
      U8(s, 0x17) = behind ? (u8)fr(1, 255) : 0;
      behind_any |= behind << i;
    }
    if (behind_any) U8(g_fmat, 0xc) = (u8)fr(1, 255);
    else if (fr(0, 3) == 0) U8(g_fsv[fr(0, nv - 1)], 0x17) = (u8)fr(1, 255);   /* flagged, all in front */
    if (fc->tex) I32(g_face[0], E) = (s32)g_fbm;
    if (fc->tex) {   /* shade level: 0 (haze / light), small +-, or random */
      const char *nm = fc->name; while (nm[1]) nm++;
      s32 lo = *nm == 'V' ? (fc->supr ? 0x28 : 0x24) : E + 4 + 4 * nv, k = fr(0, 3);
      if (k == 0) I32(g_face[0], lo) = 0;
      else if (k == 1) I32(g_face[0], lo) = fr(-40, 40);
    }
    for (int i = 0; i < 0x40; i++) g_face[1][i] = g_face[0][i];
    s32 off = fr(0, 3) ? fr(0x200, FPOOL) : fr(0, 0x200);
    for (int i = 0; i < FPOOL; i++) g_fpool[1][i] = g_fpool[0][i] = (u8)rng_next();
    void *r[2]; s32 offs[2], cnts[2];
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < 3; i++) I32(0x004a7fa0, 4 * i) = fc0[i];
      g_PolyPool = g_fpool[s]; g_PolyPoolOffset = off; g_PolyCount = 7;
      if (s == 0) {
        port_set_hooks(polyface_hooks, 0);
        r[0] = ORIG(fc->addr, void *(__fastcall *)(void *))(g_face[0]);
        port_set_hooks(polyface_hooks, 1);
        for (int i = 0; i < 3; i++) fc1[i] = I32(0x004a7fa0, 4 * i);
      } else {
        /* point the screen vertices' owner at this copy: the faces share them */
        for (s32 i = 0; i < nv; i++) I32(g_face[1], 8 + 4 * i) = (s32)g_fsv[i];
        r[1] = NAT(fc->fn)(g_face[1]);
      }
      offs[s] = g_PolyPoolOffset; cnts[s] = g_PolyCount;
    }
    count[ci]++;
    const char *what = 0; s32 at = 0;
    if ((r[0] ? (u8 *)r[0] - g_fpool[0] : -1) != (r[1] ? (u8 *)r[1] - g_fpool[1] : -1)) what = "result";
    if (!what && (offs[0] != offs[1] || cnts[0] != cnts[1])) what = "pool offset/count";
    for (s32 i = 0; i < FPOOL && !what; i += 4) if (I32(g_fpool[0], i) != I32(g_fpool[1], i)) { what = "item"; at = i - (offs[0] > 0 ? offs[0] : 0); }
    for (s32 i = 4; i < 0x40 && !what; i++) if (g_face[0][i] != g_face[1][i]) { what = "face"; at = i; }
    for (int i = 0; i < 3 && !what; i++) if (fc1[i] != I32(0x004a7fa0, 4 * i)) what = "fade cache";
    if (what) {
      if (fails[ci]++ < 3) {
        log_fmt("  %s step %d: %s at %x; near %d type %d off %x behind %d persp-en %d\n", fc->name, it, what, at, near,
                g_ftype, off, behind_any, U8(g_fmat, 0xd));
        if (offs[0] >= 0 && offs[0] < FPOOL - 0xd4) {
          for (s32 i = 0; i < 0xd4; i += 4) log_fmt(" %x/%x", I32(g_fpool[0] + offs[0], i), I32(g_fpool[1] + offs[0], i));
          log_fmt("\n");
        }
      }
      bad++;
    }
    fc0[0] = fc1[0]; fc0[1] = fc1[1]; fc0[2] = fc1[2];
  }
  pcopy(g_Palette, &saved_pal);
  Palette_Free(&pal);
  for (int i = 0; i < 3; i++) I32(0x004a7fa0, 4 * i) = i ? 0 : -1;   /* fade cache: invalid */
  VIEW_NEAR = sv_near; VIEW_SX = sv_sx; VIEW_SY = sv_sy; VIEW_CX = sv_cx; VIEW_CY = sv_cy; g_FaceSortDepth = sv_depth;
  g_PolyPool = sv_pool; g_PolyPoolOffset = sv_off; g_PolyCount = sv_cnt;
  for (int i = 0; i < NFC; i++) if (fails[i] || i % 4 == 0)
    log_fmt("  %s: %u calls%s\n", g_fcases[i].name, count[i], fails[i] ? " DIFFER" : "");
  return bad;
}

/* terrain: TerrainTri_Create against the original on random faces (fake
   texture tables, both diagonals, clip bytes OR 0 / 1 / other, textures
   on and off); RenderList_Add redirected to a recorder (ClipViaFace's
   item). Compared: pool, offset, count, result, face bytes (SetupTexture
   writes them), render-list records, fade cache. */
static u32 g_rl_n; static s32 g_rl[4];
static void __thiscall rec_renderlist(void *list, void *item) { (void)list; if (g_rl_n < 4) g_rl[g_rl_n] = item ? (s32)((u8 *)item - g_PolyPool) : -1; g_rl_n++; }
static s32 __fastcall terr_type(void *f) { U8(f, 0x2b) ^= 0x33; return 0; }
static void *g_tvt[16];
static u8 g_tbmA[8][0x24], g_tbmB[4][0xe0], g_tpix[64], g_tface[2][0x30], g_tsv[3][0x20], g_tdat[3][8];
static int t_terrain(void) {
  static Palette pal, saved_pal;
  static u8 save[5];
  pcopy(&saved_pal, g_Palette);
  if (!palette_test_load(&pal, "..\\..\\DATA\\PALETTE\\PALETTE.IFF")) { log_fmt("  PALETTE.IFF: load failed\n"); return 1; }
  pcopy(g_Palette, &pal);
  Palette_SelectFadeLevel(g_Palette, 0);
  for (int i = 0; i < 16; i++) g_tvt[i] = (void *)terr_type;
  u8 sv_flag = g_TerrainTextures; u16 sv_na = g_TerrTexCount, sv_nt = g_TerrTexTotal; u8 *sv_ta = g_TerrTexA, *sv_tb = g_TerrTexB;
  s32 sv_near = VIEW_NEAR, sv_sx = VIEW_SX, sv_sy = VIEW_SY, sv_depth = g_FaceSortDepth;
  s16 sv_cx = VIEW_CX, sv_cy = VIEW_CY;
  u8 *sv_pool = g_PolyPool; s32 sv_off = g_PolyPoolOffset, sv_cnt = g_PolyCount;
  s32 fc0[3] = {-1, 0, 0}, fc1[3];
  s32 hfar = g_Palette->haze_far > 0 ? g_Palette->haze_far : 1;
  g_TerrTexA = &g_tbmA[0][0]; g_TerrTexB = &g_tbmB[0][0];
  port_redirect(0x46fe80, (void *)rec_renderlist, save);
  u32 count[4] = {0}, fails[4] = {0};   /* untextured unclipped, textured unclipped, ClipNear, ClipViaFace */
  int bad = 0;
  for (int it = 0; it < 40000; it++) {
    for (int k = 0; k < 8; k++) { for (int b = 0; b < 0x24; b++) g_tbmA[k][b] = (u8)rng_next();
      I32(g_tbmA[k], 4) = (s32)g_tpix; S16(g_tbmA[k], 0x12) = (s16)fr(4, 256); S16(g_tbmA[k], 0x14) = (s16)fr(4, 256);
      if (fr(0, 3) == 0) I32(g_tbmA[k], 0x1c) = 0; }
    for (int k = 0; k < 4; k++) { for (int b = 0; b < 0x24; b++) g_tbmB[k][b] = (u8)rng_next();
      I32(g_tbmB[k], 4) = (s32)g_tpix; S16(g_tbmB[k], 0x12) = (s16)fr(4, 256); S16(g_tbmB[k], 0x14) = (s16)fr(4, 256); }
    g_TerrainTextures = (u8)(fr(0, 3) ? fr(1, 255) : 0);
    g_TerrTexCount = (u16)fr(0, 8); g_TerrTexTotal = (u16)(g_TerrTexCount + fr(0, 4));
    s32 near = fr(0, 3) ? sv_near : fr(16, 2048);
    VIEW_NEAR = near;
    VIEW_SX = fr(0, 3) ? sv_sx : fr(0x4000, 0x40000); VIEW_SY = fr(0, 3) ? sv_sy : fr(0x4000, 0x40000);
    VIEW_CX = (s16)fr(0, 640); VIEW_CY = (s16)fr(0, 480);
    if (fr(0, 7) == 0) { Palette_SelectFadeLevel(g_Palette, fr(0, g_Palette->level_limit + 50)); fc0[0] = -1; hfar = g_Palette->haze_far > 0 ? g_Palette->haze_far : 1; }
    { int k = fr(0, 3); g_FaceSortDepth = k < 2 ? fr(0, hfar * 0x140) : k == 2 ? fr(0, 1 << 20) : (s32)rng_next(); }
    for (int i = 0; i < 0x30; i++) g_tface[0][i] = (u8)rng_next();
    I32(g_tface[0], 0) = (s32)g_tvt;
    int mode = fr(0, 3), behind_any = 0;
    for (s32 i = 0; i < 3; i++) {
      u8 *v = g_tsv[i];
      for (int k = 0; k < 0x20; k++) v[k] = (u8)rng_next();
      for (int k = 0; k < 8; k++) g_tdat[i][k] = (u8)rng_next();
      if (i && fr(0, 2) == 0) U16(g_tdat[i], 0) = U16(g_tdat[fr(0, i - 1)], 0);   /* height ties */
      if (fr(0, 7)) U8(g_tdat[i], 3) = (u8)fr(0, 11);   /* colour range, mostly valid */
      { int k = fr(0, 5); if (k < 4) { U8(g_tdat[i], 4) = (u8)fr(0, 12); U8(g_tdat[i], 5) = (u8)fr(0, 12); } else if (k == 4) U8(g_tdat[i], 4 + fr(0, 1)) = 0xff; }
      if (U8(g_tdat[i], 4) != 0xff && U8(g_tdat[i], 4) >= g_TerrTexTotal) U8(g_tdat[i], 4) = 0xff;   /* index past the tables: */
      if (U8(g_tdat[i], 5) != 0xff && U8(g_tdat[i], 5) >= g_TerrTexTotal) U8(g_tdat[i], 5) = 0xff;   /* null bitmap read (sic) */
      I32(v, 0x1c) = (s32)g_tdat[i];
      I32(g_tface[0], 8 + 4 * i) = (s32)v;
      int behind = mode && fr(0, 1) && !(i == 2 && behind_any == 3);
      s32 y = behind ? fr(-4 * near - 64, near - 1) : fr(near, fr(0, 1) ? 0x1fffff : 0x7fffff);
      I32(v, 0xc) = y;
      s32 span = (y > 0 ? y : near) * 2;
      if (span > 0x7fffff) span = 0x7fffff;   /* the clip shifts x/z left by 8 in 32 bits: |x| < 2^23 (wider wraps and its Int_MulDiv faults, original too) */
      I32(v, 8) = fr(-span, span); I32(v, 0x10) = fr(-span, span);
      U8(v, 0x17) = behind ? 1 : 0;
      if (fr(0, 7) == 0) U8(v, 0x17) |= (u8)(fr(1, 127) << 1);   /* other planes: no near clip */
      behind_any |= behind << i;
    }
    for (int i = 0; i < 0x30; i++) g_tface[1][i] = g_tface[0][i];
    s32 off = fr(0, 3) ? fr(0x200, FPOOL) : fr(0, 0x200);
    for (int i = 0; i < FPOOL; i++) g_fpool[1][i] = g_fpool[0][i] = (u8)rng_next();
    void *r[2]; s32 offs[2], cnts[2], rl[2][4]; u32 rln[2];
    for (int sd = 0; sd < 2; sd++) {
      for (int i = 0; i < 3; i++) I32(0x004a7fa0, 4 * i) = fc0[i];
      g_PolyPool = g_fpool[sd]; g_PolyPoolOffset = off; g_PolyCount = 7; g_rl_n = 0;
      if (sd == 0) {
        port_set_hooks(polyface_hooks, 0);
        r[0] = ORIG(0x453920, void *(__fastcall *)(void *))(g_tface[0]);
        port_set_hooks(polyface_hooks, 1);
        for (int i = 0; i < 3; i++) fc1[i] = I32(0x004a7fa0, 4 * i);
      } else r[1] = TerrainTri_Create(g_tface[1]);
      offs[sd] = g_PolyPoolOffset; cnts[sd] = g_PolyCount; rln[sd] = g_rl_n;
      for (int i = 0; i < 4; i++) rl[sd][i] = g_rl[i];
    }
    u8 orc = U8(g_tsv[0], 0x17) | U8(g_tsv[1], 0x17) | U8(g_tsv[2], 0x17);
    int cls = orc == 1 ? (rln[0] ? 3 : 2) : PTR(g_tface[0], 0x14) != 0;
    count[cls]++;
    const char *what = 0; s32 at = 0;
    if ((r[0] ? (u8 *)r[0] - g_fpool[0] : -1) != (r[1] ? (u8 *)r[1] - g_fpool[1] : -1)) what = "result";
    if (!what && (offs[0] != offs[1] || cnts[0] != cnts[1])) what = "pool offset/count";
    if (!what && rln[0] != rln[1]) what = "render list count";
    for (u32 i = 0; i < rln[0] && i < 4 && !what; i++) if (rl[0][i] != rl[1][i]) what = "render list item";
    for (s32 i = 0; i < FPOOL && !what; i += 4) if (I32(g_fpool[0], i) != I32(g_fpool[1], i)) { what = "item"; at = i - (offs[0] > 0 ? offs[0] : 0); }
    for (s32 i = 4; i < 0x30 && !what; i++) if (g_tface[0][i] != g_tface[1][i]) { what = "face"; at = i; }
    for (int i = 0; i < 3 && !what; i++) if (fc1[i] != I32(0x004a7fa0, 4 * i)) what = "fade cache";
    if (what) {
      if (fails[cls]++ < 3) {
        log_fmt("  terrain class %d step %d: %s at %x; near %d off %x behind %d clip-or %x tex %x\n", cls, it, what, at, near, off, behind_any, orc,
                (u32)PTR(g_tface[0], 0x14));
        if (offs[0] >= 0 && offs[0] < FPOOL - 0x180) {
          for (s32 i = 0; i < 0x178; i += 4) log_fmt(" %x/%x", I32(g_fpool[0] + offs[0], i), I32(g_fpool[1] + offs[0], i));
          log_fmt("\n");
        }
      }
      bad++;
    }
    fc0[0] = fc1[0]; fc0[1] = fc1[1]; fc0[2] = fc1[2];
  }
  port_redirect(0x46fe80, 0, save);
  g_TerrainTextures = sv_flag; g_TerrTexCount = sv_na; g_TerrTexTotal = sv_nt; g_TerrTexA = sv_ta; g_TerrTexB = sv_tb;
  VIEW_NEAR = sv_near; VIEW_SX = sv_sx; VIEW_SY = sv_sy; VIEW_CX = sv_cx; VIEW_CY = sv_cy; g_FaceSortDepth = sv_depth;
  g_PolyPool = sv_pool; g_PolyPoolOffset = sv_off; g_PolyCount = sv_cnt;
  pcopy(g_Palette, &saved_pal);
  Palette_Free(&pal);
  for (int i = 0; i < 3; i++) I32(0x004a7fa0, 4 * i) = i ? 0 : -1;
  static const char *cn[] = {"untextured", "textured", "ClipNear", "ClipViaFace"};
  for (int i = 0; i < 4; i++) log_fmt("  terrain %s: %u calls%s\n", cn[i], count[i], fails[i] ? " DIFFER" : "");
  return bad;
}
const Test polyface_tests[] = {{"face items (U Create/ctor/ClipNear)", t_polyface}, {"terrain items", t_terrain}, {0}};
#else
const Test polyface_tests[] = {{0}};
#endif
