/* Draw items: the per-face polygons the 3D renderer puts in the render list
   each frame (WC3W.EXE PolyTri* / PolyQuad* / PolyTerrainTri Draw methods,
   MSVC C++, __thiscall: the item in ecx), ported from the assembly. Each
   picks a filler from port/raster.c by the display-mode flags and its own
   fields.

   Item layout (/WC3/Render/PolyTri, PolyQuad): vtable, depth, +0x08 a
   byte flag (U classes: draw textured even with texturing off), RVert
   v[] at +0x0c (tri: room for 6 after near clipping, quad: 7), then count
   (tri +0x9c, quad +0xb4) and the class fields from B = count + 4:

     plain classes (SUPR faces)       U classes (ordinary faces)
     B+0x00 texture pixels            B+0x00 perspective flag (byte)
     B+0x04 texture size (square)     B+0x01 fallback: draw mode 0x300
     B+0x08 texture width             B+0x04 texture pixels
     B+0x0c colour map / remap table  B+0x08 width, B+0x0c height
     B+0x10 perspective flag (byte)   B+0x10 colour map / remap table
     B+0x12 remap flag (byte)         B+0x14 remap flag (byte)
     B+0x14 row table                 B+0x18 row table
   Remap classes keep their table at B (plain) or B+4 (U).

   Untextured textured faces take one colour from the texture: the centre
   texel, or if that is 0, 0x11 or 0xff the first texel that is not; a
   texture of nothing but those (ending in 0xff) is not drawn.

   Original quirks kept: quad Gouraud with Gouraud off stores sum << 2
   (not the mean << 16) in v0-v2 and leaves v3; quad TexGouraud stores
   sum << 2 in all four; QuadUGouraud stores the mean unshifted; quad
   TexGouraud fills 3 vertices when the shades are equal, unshifted, as do
   the tri TexGouraud classes; plain TriTexGouraud tests the U wireframe
   flag; TriUTexGouraud never tests the Gouraud flag. */
#include "../port.h"
#include "../gfx.h"
#include "../win32.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PV(p) ((RVert *)((u8 *)(p) + 0xc))
#define SCREEN GLOBAL(0x0049f97c, SurfaceClip *P32)
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define S_NO_YTABLE ((const char *)0x004a80b0)    /* "Correct texture Y table is NULL" */

#define TRI_G GLOBAL(0x004a2fa0, u8)    /* plain tri: Gouraud, textured, wireframe */
#define TRI_T GLOBAL(0x004a2fa4, u8)
#define TRI_W GLOBAL(0x004a2fa8, u8)
#define QUAD_G GLOBAL(0x004a3cd0, u8)   /* plain quad */
#define QUAD_T GLOBAL(0x004a3cd4, u8)
#define QUAD_W GLOBAL(0x004a3cd8, u8)
#define UTRI_G GLOBAL(0x004a80a4, u8)   /* U tri */
#define UTRI_T GLOBAL(0x004a80a8, u8)
#define UTRI_W GLOBAL(0x004a80ac, u8)
#define UQUAD_G GLOBAL(0x004a8008, u8)  /* U quad */
#define UQUAD_T GLOBAL(0x004a800c, u8)
#define UQUAD_W GLOBAL(0x004a8010, u8)
#define TERR_G GLOBAL(0x004a493c, u8)   /* terrain: Gouraud, dither */
#define TERR_D GLOBAL(0x004a4940, u8)

/* g_RasterTexture (0x4b3a30): pixels, u_mask, v_mask, read as a Surface */
#define RTEX ((Surface *)0x004b3a30)
#define RT_PIX GLOBAL(0x004b3a30, u8 *P32)
#define RT_UM GLOBAL(0x004b3a34, s32)
#define RT_VM GLOBAL(0x004b3a38, s32)

void __cdecl Surface_DrawTriangleOutline(const s32 *a, const s32 *b, const s32 *c) {
  Surface_DrawLine(SCREEN, a[0], a[1], b[0], b[1], 0, 0xf);
  Surface_DrawLine(SCREEN, b[0], b[1], c[0], c[1], 0, 0xf);
  Surface_DrawLine(SCREEN, a[0], a[1], c[0], c[1], 0, 0xf);
}
void __cdecl Surface_DrawQuadOutline(const s32 *a, const s32 *b, const s32 *c, const s32 *d) {
  Surface_DrawLine(SCREEN, a[0], a[1], b[0], b[1], 0, 0xf);
  Surface_DrawLine(SCREEN, b[0], b[1], c[0], c[1], 0, 0xf);
  Surface_DrawLine(SCREEN, c[0], c[1], d[0], d[1], 0, 0xf);
  Surface_DrawLine(SCREEN, d[0], d[1], a[0], a[1], 0, 0xf);
}
static void outline3(void *p) { RVert *v = PV(p); Surface_DrawTriangleOutline(&v[0].x, &v[1].x, &v[2].x); }
static void outline4(void *p) { RVert *v = PV(p); Surface_DrawQuadOutline(&v[0].x, &v[1].x, &v[2].x, &v[3].x); }
static void lines(void *p, s32 n, u32 colour) {          /* wire: 0-1, 1-2, [2-3,] 0-last */
  RVert *v = PV(p);
  for (s32 i = 0; i + 1 < n; i++) Surface_DrawLine(SCREEN, v[i].x, v[i].y, v[i + 1].x, v[i + 1].y, 0, colour);
  Surface_DrawLine(SCREEN, v[0].x, v[0].y, v[n - 1].x, v[n - 1].y, 0, colour);
}
static void shl16(void *p, s32 n) { for (s32 i = 0; i < n; i++) PV(p)[i].c = (s32)((u32)PV(p)[i].c << 16); }

/* the untextured stand-in colour; 0: draw nothing */
static int texel_colour(const u8 *px, s32 centre, s32 total, u32 *out) {
  u32 c = px[centre];
  if (c == 0 || c == 0x11 || c == 0xff) {
    for (s32 i = 0; (c == 0xff || c == 0 || c == 0x11) && i < total; i++) c = px[i];
    if (c == 0xff) return 0;
  }
  *out = c;
  return 1;
}
static void untextured(void *p, s32 cnt_off, const u8 *px, s32 centre, s32 total, int fallback) {
  u32 c;
  if (!texel_colour(px, centre, total, &c)) return;
  for (s32 i = 0; i < I32(p, cnt_off); i++) PV(p)[i].c = (s32)(c << 16);
  if (fallback) Raster_ClipAndDrawPoly(SCREEN, PV(p), I32(p, cnt_off), 0x300, 0, 0, 0, 0);
  else Raster_FillFlat(SCREEN, I32(p, cnt_off), PV(p));
}
static void textured(void *p, s32 n, const u8 *map) {   /* RTEX already set */
  if (map) { Raster_SetColourMap(map); Raster_FillTextured(SCREEN, n, PV(p), RTEX, 3); }
  else Raster_FillTextured(SCREEN, n, PV(p), RTEX, 2);
}
static void persp(void *p, s32 n, s32 rows, s32 map) {
  Raster_ClipAndDrawPoly(SCREEN, PV(p), n, map ? 0x681 : 0x601, 0, rows, map, 0);
}

/* ---- plain classes (B: tri 0xa0, quad 0xb8) ---- */
static void plain_tex(void *p, s32 B, int remap) {
  u8 *px = (u8 *)I32(p, B);
  s32 n = I32(p, B - 4);
  if (!px) return;
  if (remap && U8(p, B + 0x12)) { Raster_FillRemap(SCREEN, n, PV(p), (u8 *)I32(p, B + 0xc)); return; }
  if (U8(p, B + 0x10)) { persp(p, n, I32(p, B + 0x14), I32(p, B + 0xc)); return; }
  RT_PIX = px;
  RT_VM = RT_UM = I32(p, B + 4) - 1;
  textured(p, n, (u8 *)I32(p, B + 0xc));
}
static void plain_untex(void *p, s32 B) {
  s32 size = I32(p, B + 4), w = I32(p, B + 8);
  untextured(p, B - 4, (u8 *)I32(p, B), (w >> 1) * (size >> 1), size * w, U8(p, B + 0x10));
}
static void mean3(void *p) {
  RVert *v = PV(p);
  s32 m = (s32)((u32)((v[0].c + v[1].c + v[2].c) / 3) << 16);
  v[0].c = v[1].c = v[2].c = m;
}

void __fastcall PolyTriWire_Draw(void *p) { lines(p, 3, (u32)(PV(p)[0].c >> 16)); }
void __fastcall PolyTriFlat_Draw(void *p) { if (TRI_W) outline3(p); else Raster_FillFlat(SCREEN, 3, PV(p)); }
void __fastcall PolyTriRemap_Draw(void *p) {
  if (TRI_W) outline3(p); else Raster_FillRemap(SCREEN, 3, PV(p), (u8 *)I32(p, 0xa0));
}
void __fastcall PolyTriGouraud_Draw(void *p) {
  RVert *v = PV(p);
  if (!TRI_G) {
    if (TRI_W) { outline3(p); return; }
    mean3(p);
    Raster_FillFlat(SCREEN, 3, v);
    return;
  }
  int flat = v[0].c == v[1].c && v[0].c == v[2].c;
  shl16(p, 3);
  if (flat) Raster_FillFlat(SCREEN, 3, v); else Raster_FillGouraud(SCREEN, 3, v);
}
void __fastcall PolyTriTex_Draw(void *p) {      /* also PolyTriTexRemap_Draw */
  if (!I32(p, 0x9c)) return;
  if (TRI_T) { plain_tex(p, 0xa0, 1); return; }
  if (TRI_W) { outline3(p); return; }
  plain_untex(p, 0xa0);
}
void __fastcall PolyTriTexLit_Draw(void *p) {
  if (!I32(p, 0x9c)) return;
  if (TRI_W) outline3(p); else Raster_FillFlat(SCREEN, 3, PV(p));
  if (TRI_T) plain_tex(p, 0xa0, 0);
}
void __fastcall PolyTriTexGouraud_Draw(void *p) {
  RVert *v = PV(p);
  if (!I32(p, 0x9c)) return;
  if (TRI_G) {
    if (v[0].c == v[1].c && v[2].c == v[0].c) Raster_FillFlat(SCREEN, 3, v);
    else { shl16(p, 3); Raster_FillGouraud(SCREEN, 3, v); }
  } else if (UTRI_W) outline3(p);
  else { mean3(p); Raster_FillFlat(SCREEN, 3, v); }
  if (TRI_T) plain_tex(p, 0xa0, 0);
}

void __fastcall PolyQuadWire_Draw(void *p) { lines(p, 4, (u32)PV(p)[0].c); }
void __fastcall PolyQuadFlat_Draw(void *p) { if (QUAD_W) outline4(p); else Raster_FillFlat(SCREEN, 4, PV(p)); }
void __fastcall PolyQuadRemap_Draw(void *p) {
  if (QUAD_W) outline4(p); else Raster_FillRemap(SCREEN, 4, PV(p), (u8 *)I32(p, 0xb8));
}
void __fastcall PolyQuadGouraud_Draw(void *p) {
  RVert *v = PV(p);
  if (!QUAD_G) {
    if (QUAD_W) { outline4(p); return; }
    v[0].c = v[1].c = v[2].c = (s32)((u32)(v[3].c + v[0].c + v[1].c + v[2].c) << 2);
    Raster_FillFlat(SCREEN, 4, v);
    return;
  }
  int flat = v[0].c == v[1].c && v[0].c == v[2].c;
  shl16(p, 4);
  if (flat) Raster_FillFlat(SCREEN, 4, v); else Raster_FillGouraud(SCREEN, 4, v);
}
static void quad_tex(void *p, int white) {      /* PolyQuadTex / PolyQuadTexRemap */
  if (QUAD_T) { plain_tex(p, 0xb8, 1); return; }
  if (QUAD_W) {
    if (white) for (int i = 0; i < 4; i++) PV(p)[i].c = 0xf;
    outline4(p);
    return;
  }
  plain_untex(p, 0xb8);
}
void __fastcall PolyQuadTex_Draw(void *p) { quad_tex(p, 1); }
void __fastcall PolyQuadTexRemap_Draw(void *p) { quad_tex(p, 0); }
void __fastcall PolyQuadTexLit_Draw(void *p) {
  if (QUAD_W) outline4(p); else Raster_FillFlat(SCREEN, 4, PV(p));
  if (QUAD_T) plain_tex(p, 0xb8, 0);
}
void __fastcall PolyQuadTexGouraud_Draw(void *p) {
  RVert *v = PV(p);
  if (QUAD_G) {
    if (v[0].c == v[1].c && v[2].c == v[0].c) Raster_FillFlat(SCREEN, 3, v);
    else { shl16(p, 4); Raster_FillGouraud(SCREEN, 4, v); }
  } else if (QUAD_W) outline4(p);
  else {
    v[0].c = v[1].c = v[2].c = v[3].c = (s32)((u32)(v[3].c + v[0].c + v[1].c + v[2].c) << 2);
    Raster_FillFlat(SCREEN, 4, v);
  }
  if (QUAD_T) plain_tex(p, 0xb8, 0);
}

/* ---- U classes (B: tri 0xa0, quad 0xb8) ---- */
static void u_tex_masks(void *p, s32 B, int own_v) {
  RT_PIX = (u8 *)I32(p, B + 4);
  RT_UM = I32(p, B + 8) - 1;
  RT_VM = own_v ? I32(p, B + 0xc) - 1 : RT_UM;
}
/* UTex / UTexRemap: texturing on (or forced) */
static void u_tex(void *p, s32 B, int own_v, int remap_mode, int check_rows) {
  s32 n = I32(p, B - 4), map = I32(p, B + 0x10);
  if (!I32(p, B + 4)) return;
  if (U8(p, B + 0x14)) {
    if (remap_mode) Raster_ClipAndDrawPoly(SCREEN, PV(p), n, 0x80, 0, 0, map, 0);
    else Raster_FillRemap(SCREEN, n, PV(p), (u8 *)map);
    return;
  }
  if (!U8(p, B)) { u_tex_masks(p, B, own_v); textured(p, n, (u8 *)map); return; }
  if (check_rows && !I32(p, B + 0x18)) FatalError(S_NO_YTABLE);
  persp(p, n, I32(p, B + 0x18), map);
}
/* UTexLit / UTexGouraud tail */
static void u_tex_tail(void *p, s32 B, int need_fallback) {
  s32 n = I32(p, B - 4), map = I32(p, B + 0x10);
  if (!I32(p, B + 4)) return;
  if (U8(p, B) && (!need_fallback || U8(p, B + 1))) { persp(p, n, I32(p, B + 0x18), map); return; }
  u_tex_masks(p, B, 0);
  textured(p, n, (u8 *)map);
}
static void u_untex(void *p, s32 B, int centred) {
  s32 w = I32(p, B + 8), h = I32(p, B + 0xc);
  untextured(p, B - 4, (u8 *)I32(p, B + 4), centred ? (h >> 1) * w + (w >> 1) : (w >> 1) * (h >> 1), h * w, U8(p, B));
}
static void u_base(void *p, s32 n) {             /* UTexLit / UTexGouraud first pass, Flat/Lit */
  if (U8(p, n == 3 ? 0xa1 : 0xb9)) Raster_ClipAndDrawPoly(SCREEN, PV(p), I32(p, n == 3 ? 0x9c : 0xb4), 0x300, 0, 0, 0, 0);
  else Raster_FillFlat(SCREEN, n, PV(p));
}
static void u_gouraud_base(void *p, s32 n) {
  RVert *v = PV(p);
  if (U8(p, n == 3 ? 0xa1 : 0xb9)) { Raster_ClipAndDrawPoly(SCREEN, v, I32(p, n == 3 ? 0x9c : 0xb4), 0x300, 0, 0, 0, 0); return; }
  if (v[0].c == v[1].c && v[2].c == v[0].c) Raster_FillFlat(SCREEN, n, v);
  else { shl16(p, n); Raster_FillGouraud(SCREEN, n, v); }
}

void __fastcall PolyTriUWire_Draw(void *p) { lines(p, 3, (u32)(PV(p)[0].c >> 16) & 0xff); }
void __fastcall PolyTriUFlat_Draw(void *p) { if (UTRI_W) outline3(p); else u_base(p, 3); }
void __fastcall PolyTriURemap_Draw(void *p) {
  if (UTRI_W) outline3(p); else Raster_FillRemap(SCREEN, 3, PV(p), (u8 *)I32(p, 0xa4));
}
void __fastcall PolyTriUGouraud_Draw(void *p) {
  RVert *v = PV(p);
  if (!UTRI_G) {
    if (UTRI_W) { outline3(p); return; }
    mean3(p);
    Raster_FillFlat(SCREEN, 3, v);
    return;
  }
  shl16(p, 3);
  if (U8(p, 0xa1)) Raster_ClipAndDrawPoly(SCREEN, v, I32(p, 0x9c), 0x300, 0, 0, 0, 0);
  else if (v[0].c == v[1].c && v[0].c == v[2].c) Raster_FillFlat(SCREEN, 3, v);
  else Raster_FillGouraud(SCREEN, 3, v);
}
void __fastcall PolyTriUTex_Draw(void *p) {
  if (!I32(p, 0x9c)) return;
  if (UTRI_T || U8(p, 8)) { u_tex(p, 0xa0, 1, 0, 1); return; }
  if (UTRI_W) { outline3(p); return; }
  u_untex(p, 0xa0, 1);
}
void __fastcall PolyTriUTexRemap_Draw(void *p) {
  if (!I32(p, 0x9c)) return;
  if (UTRI_T || U8(p, 8)) { u_tex(p, 0xa0, 0, 0, 0); return; }
  if (UTRI_W) { outline3(p); return; }
  u_untex(p, 0xa0, 0);
}
void __fastcall PolyTriUTexLit_Draw(void *p) {
  if (!I32(p, 0x9c)) return;
  if (UTRI_W) outline3(p); else u_base(p, 3);
  if (UTRI_T) u_tex_tail(p, 0xa0, 1);
}
void __fastcall PolyTriUTexGouraud_Draw(void *p) {
  if (!I32(p, 0x9c)) return;
  if (UTRI_W) outline3(p); else u_gouraud_base(p, 3);
  if (UTRI_T) u_tex_tail(p, 0xa0, 0);
}

void __fastcall PolyQuadUWire_Draw(void *p) { lines(p, 4, (u8)PV(p)[0].c); }
void __fastcall PolyQuadUFlat_Draw(void *p) { if (UQUAD_W) outline4(p); else u_base(p, 4); }
void __fastcall PolyQuadURemap_Draw(void *p) {
  if (UQUAD_W) outline4(p);
  else if (U8(p, 0xb9)) Raster_ClipAndDrawPoly(SCREEN, PV(p), I32(p, 0xb4), 0x80, 0, 0, I32(p, 0xbc), 0);
  else Raster_FillRemap(SCREEN, 4, PV(p), (u8 *)I32(p, 0xbc));
}
void __fastcall PolyQuadUGouraud_Draw(void *p) {
  RVert *v = PV(p);
  if (!UQUAD_G) {
    if (UQUAD_W) { outline4(p); return; }
    v[0].c = v[1].c = v[2].c = v[3].c = (v[0].c + v[3].c + v[1].c + v[2].c) >> 2;
    Raster_FillFlat(SCREEN, 4, v);
    return;
  }
  shl16(p, 4);
  if (U8(p, 0xb9)) Raster_ClipAndDrawPoly(SCREEN, v, I32(p, 0xb4), 0x300, 0, 0, 0, 0);
  else if (v[0].c == v[1].c && v[0].c == v[2].c) Raster_FillFlat(SCREEN, 4, v);
  else Raster_FillGouraud(SCREEN, 4, v);
}
void __fastcall PolyQuadUTex_Draw(void *p) {
  s32 n = I32(p, 0xb4);
  if (!n) return;
  if (UQUAD_T || U8(p, 8)) { u_tex(p, 0xb8, 1, 1, 0); return; }
  if (!UQUAD_W) { u_untex(p, 0xb8, 1); return; }
  RVert *v = PV(p);                            /* the clipped outline in colour 0xe */
  for (s32 i = 0; i < I32(p, 0xb4); i++) {
    const RVert *q = I32(p, 0xb4) - i == 1 ? &v[0] : &v[i + 1];
    Surface_DrawLine(SCREEN, v[i].x, v[i].y, q->x, q->y, 0, 0xe);
  }
}
void __fastcall PolyQuadUTexRemap_Draw(void *p) {
  if (!I32(p, 0xb4)) return;
  if (UQUAD_T || U8(p, 8)) { u_tex(p, 0xb8, 0, 1, 0); return; }
  if (UQUAD_W) { outline4(p); return; }
  u_untex(p, 0xb8, 0);
}
void __fastcall PolyQuadUTexLit_Draw(void *p) {
  if (!I32(p, 0xb4)) return;
  if (UQUAD_W) outline4(p); else u_base(p, 4);
  if (UQUAD_T) u_tex_tail(p, 0xb8, 0);
}
void __fastcall PolyQuadUTexGouraud_Draw(void *p) {
  if (!I32(p, 0xb4)) return;
  if (UQUAD_W) outline4(p); else u_gouraud_base(p, 4);
  if (UQUAD_T) u_tex_tail(p, 0xb8, 0);
}

void __fastcall PolyTerrainTri_Draw(void *p) {
  RVert *v = PV(p);
  s32 n = I32(p, 0x9c);
  if (U8(p, 0xa1)) { Raster_ClipAndDrawPoly(SCREEN, v, n, 0x300, 0, 0, 0, 0); return; }
  if ((v[1].c != v[0].c || v[2].c != v[0].c) && TERR_G) {
    if (TERR_D) Raster_FillGouraudDither(SCREEN, 0x5398, n, v);
    else Raster_FillGouraud(SCREEN, n, v);
    return;
  }
  Raster_FillFlat(SCREEN, n, v);
}

const Hook polydraw_hooks[] = {
  {0x0048d690, (void *)Surface_DrawTriangleOutline, "Surface_DrawTriangleOutline"}, {0x00489bb0, (void *)Surface_DrawQuadOutline, "Surface_DrawQuadOutline"},
  {0x0042c6d0, (void *)PolyTriWire_Draw, "PolyTriWire_Draw"}, {0x0042c800, (void *)PolyTriFlat_Draw, "PolyTriFlat_Draw"}, {0x0042c930, (void *)PolyTriRemap_Draw, "PolyTriRemap_Draw"},
  {0x0042ced0, (void *)PolyTriGouraud_Draw, "PolyTriGouraud_Draw"}, {0x0042d830, (void *)PolyTriTex_Draw, "PolyTriTex_Draw"}, {0x0042ddb0, (void *)PolyTriTexLit_Draw, "PolyTriTexLit_Draw"},
  {0x0042e230, (void *)PolyTriTexGouraud_Draw, "PolyTriTexGouraud_Draw"}, {0x0042e600, (void *)PolyTriTex_Draw, "PolyTriTexRemap_Draw"},
  {0x00440150, (void *)PolyQuadWire_Draw, "PolyQuadWire_Draw"}, {0x004402a0, (void *)PolyQuadFlat_Draw, "PolyQuadFlat_Draw"}, {0x004403c0, (void *)PolyQuadRemap_Draw, "PolyQuadRemap_Draw"},
  {0x004409c0, (void *)PolyQuadGouraud_Draw, "PolyQuadGouraud_Draw"}, {0x00441180, (void *)PolyQuadTex_Draw, "PolyQuadTex_Draw"}, {0x00441550, (void *)PolyQuadTexLit_Draw, "PolyQuadTexLit_Draw"},
  {0x004418d0, (void *)PolyQuadTexGouraud_Draw, "PolyQuadTexGouraud_Draw"}, {0x00441b80, (void *)PolyQuadTexRemap_Draw, "PolyQuadTexRemap_Draw"},
  {0x0048e640, (void *)PolyTriUWire_Draw, "PolyTriUWire_Draw"}, {0x0048e7b0, (void *)PolyTriUFlat_Draw, "PolyTriUFlat_Draw"}, {0x0048e940, (void *)PolyTriURemap_Draw, "PolyTriURemap_Draw"},
  {0x0048eff0, (void *)PolyTriUGouraud_Draw, "PolyTriUGouraud_Draw"}, {0x0048f5d0, (void *)PolyTriUTex_Draw, "PolyTriUTex_Draw"}, {0x0048fb30, (void *)PolyTriUTexLit_Draw, "PolyTriUTexLit_Draw"},
  {0x00490170, (void *)PolyTriUTexGouraud_Draw, "PolyTriUTexGouraud_Draw"}, {0x00490460, (void *)PolyTriUTexRemap_Draw, "PolyTriUTexRemap_Draw"},
  {0x0048ac10, (void *)PolyQuadUWire_Draw, "PolyQuadUWire_Draw"}, {0x0048adc0, (void *)PolyQuadUFlat_Draw, "PolyQuadUFlat_Draw"}, {0x0048af50, (void *)PolyQuadURemap_Draw, "PolyQuadURemap_Draw"},
  {0x0048b700, (void *)PolyQuadUGouraud_Draw, "PolyQuadUGouraud_Draw"}, {0x0048baf0, (void *)PolyQuadUTex_Draw, "PolyQuadUTex_Draw"}, {0x0048bf20, (void *)PolyQuadUTexLit_Draw, "PolyQuadUTexLit_Draw"},
  {0x0048c3d0, (void *)PolyQuadUTexGouraud_Draw, "PolyQuadUTexGouraud_Draw"}, {0x0048c630, (void *)PolyQuadUTexRemap_Draw, "PolyQuadUTexRemap_Draw"},
  {0x00453aa0, (void *)PolyTerrainTri_Draw, "PolyTerrainTri_Draw"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: each Draw method against the original on twin 320x200
   screens (guarded, clip box inside the surface). Items are random bytes
   with valid fields where the class reads pointers: convex vertex fans
   (texel coordinates safe for the perspective spans), the texture in the
   middle of a larger buffer (sometimes a "dull" one of 0 / 0x11 / 0xff
   texels for the stand-in colour scan), a remap table, a colour map or
   NULL, and always a row table (a NULL one is fatal in TriUTex). The
   display-mode flags are random. Compared: the screens, the item, the
   texture global, the colour map and the clip buffer at 0x4a75c8.
   Count 0 only for the classes that test it: a 0 reaching a filler or
   ClipAndDrawPoly runs its outcode loop through memory (the original's
   as well); the game never builds such an item. */
#define PW 320
#define PH 200
#define PGUARD 4096
#define PARENA (PW * PH + 2 * PGUARD)
#define g_ClipBuf ((RVert *)0x004a75c8)
#define g_ColourMap ((u8 *)0x004a7824)
static u8 g_par[2][PARENA], g_ptex[3 * 256 * 256], g_pdull[3 * 256 * 256], g_ptab[256], g_pmap[256];
static s32 pr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
enum { K_NONE, K_PLAIN, K_U, K_PREMAP, K_UREMAP };
typedef struct { u32 addr; void(__fastcall *P32 fn)(void *); u8 kind, quad; const char *P32 name; } DrawCase;
static const DrawCase g_cases[] = {
  {0x0042c6d0, PolyTriWire_Draw, K_NONE, 0, "TriWire"}, {0x0042c800, PolyTriFlat_Draw, K_NONE, 0, "TriFlat"},
  {0x0042c930, PolyTriRemap_Draw, K_PREMAP, 0, "TriRemap"}, {0x0042ced0, PolyTriGouraud_Draw, K_NONE, 0, "TriGouraud"},
  {0x0042d830, PolyTriTex_Draw, K_PLAIN, 0, "TriTex"}, {0x0042ddb0, PolyTriTexLit_Draw, K_PLAIN, 0, "TriTexLit"},
  {0x0042e230, PolyTriTexGouraud_Draw, K_PLAIN, 0, "TriTexGouraud"}, {0x0042e600, PolyTriTex_Draw, K_PLAIN, 0, "TriTexRemap"},
  {0x00440150, PolyQuadWire_Draw, K_NONE, 1, "QuadWire"}, {0x004402a0, PolyQuadFlat_Draw, K_NONE, 1, "QuadFlat"},
  {0x004403c0, PolyQuadRemap_Draw, K_PREMAP, 1, "QuadRemap"}, {0x004409c0, PolyQuadGouraud_Draw, K_NONE, 1, "QuadGouraud"},
  {0x00441180, PolyQuadTex_Draw, K_PLAIN, 1, "QuadTex"}, {0x00441550, PolyQuadTexLit_Draw, K_PLAIN, 1, "QuadTexLit"},
  {0x004418d0, PolyQuadTexGouraud_Draw, K_PLAIN, 1, "QuadTexGouraud"}, {0x00441b80, PolyQuadTexRemap_Draw, K_PLAIN, 1, "QuadTexRemap"},
  {0x0048e640, PolyTriUWire_Draw, K_NONE, 0, "TriUWire"}, {0x0048e7b0, PolyTriUFlat_Draw, K_NONE, 0, "TriUFlat"},
  {0x0048e940, PolyTriURemap_Draw, K_UREMAP, 0, "TriURemap"}, {0x0048eff0, PolyTriUGouraud_Draw, K_NONE, 0, "TriUGouraud"},
  {0x0048f5d0, PolyTriUTex_Draw, K_U, 0, "TriUTex"}, {0x0048fb30, PolyTriUTexLit_Draw, K_U, 0, "TriUTexLit"},
  {0x00490170, PolyTriUTexGouraud_Draw, K_U, 0, "TriUTexGouraud"}, {0x00490460, PolyTriUTexRemap_Draw, K_U, 0, "TriUTexRemap"},
  {0x0048ac10, PolyQuadUWire_Draw, K_NONE, 1, "QuadUWire"}, {0x0048adc0, PolyQuadUFlat_Draw, K_NONE, 1, "QuadUFlat"},
  {0x0048af50, PolyQuadURemap_Draw, K_UREMAP, 1, "QuadURemap"}, {0x0048b700, PolyQuadUGouraud_Draw, K_NONE, 1, "QuadUGouraud"},
  {0x0048baf0, PolyQuadUTex_Draw, K_U, 1, "QuadUTex"}, {0x0048bf20, PolyQuadUTexLit_Draw, K_U, 1, "QuadUTexLit"},
  {0x0048c3d0, PolyQuadUTexGouraud_Draw, K_U, 1, "QuadUTexGouraud"}, {0x0048c630, PolyQuadUTexRemap_Draw, K_U, 1, "QuadUTexRemap"},
  {0x00453aa0, PolyTerrainTri_Draw, K_NONE, 0, "TerrainTri"},
};
#define NCASES (int)(sizeof g_cases / sizeof g_cases[0])
static const u32 g_flag_addr[14] = {0x4a2fa0, 0x4a2fa4, 0x4a2fa8, 0x4a3cd0, 0x4a3cd4, 0x4a3cd8, 0x4a80a4,
                                    0x4a80a8, 0x4a80ac, 0x4a8008, 0x4a800c, 0x4a8010, 0x4a493c, 0x4a4940};
/* texel coordinates (u << 30) / w inside the texture; one narrow w range,
   so u, v and w from different vertices (a clip pass in mode 0x300 leaves
   u, v, w stale, and a TexLit/TexGouraud item then draws its texture from
   them) still give texels 4..480 */
static void persp_uvw(RVert *v) {
  s32 W = pr(1 << 26, 1 << 27);
  v->w = W;
  v->u = (s32)(((s64)pr(8 << 16, 240 << 16) * W) >> 30);
  v->v = (s32)(((s64)pr(8 << 16, 240 << 16) * W) >> 30);
}
static void make_item(u8 *it, const DrawCase *dc, u32 rows, const SurfaceClip *clip) {
  static const s16 sn[16] = {0, 98, 181, 237, 256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98};
  s32 B = dc->quad ? 0xb8 : 0xa0, nv = dc->quad ? 4 : 3, slots = dc->quad ? 7 : 6;
  for (int i = 0; i < 0xd8; i++) it[i] = (u8)rng_next();
  int checks = dc->kind == K_U || (dc->kind == K_PLAIN && !dc->quad);   /* returns on count 0 */
  s32 cnt = pr(0, 9) || !checks ? (pr(0, 2) ? nv : pr(nv, slots)) : 0;
  I32(it, B - 4) = cnt;
  s32 n = cnt > nv ? cnt : nv;
  s32 q0 = pr(0, 15);
  int rev = pr(0, 1), equal = pr(0, 3) == 0, small = pr(0, 1);
  for (int tries = 0;; tries++) {             /* ClipAndDrawPoly writes its 2nd/4th pass into the item:  */
    s32 cx = pr(-60, PW + 60), cy = pr(-60, PH + 60), rad = pr(1, tries > 20 ? 20 : 200);   /* keep n + sides within the slots */
    if (tries > 50) { cx = (clip->x0 + clip->x1) / 2; cy = (clip->y0 + clip->y1) / 2; rad = 0; }   /* tiny clip boxes */
    u32 code = 0;
    for (s32 i = 0; i < n; i++) {
      RVert *v = &PV(it)[i];
      s32 q = (q0 + (rev ? -i : i) * 16 / n) & 15;
      v->x = cx + sn[q] * rad / 256;
      v->y = cy + sn[(q + 4) & 15] * rad / 256;
      code |= (v->x > clip->x1) << 3 | (v->y < clip->y0) | (v->x < clip->x0) << 2 | (v->y > clip->y1) << 1;
    }
    s32 sides = (code & 1) + (code >> 1 & 1) + (code >> 2 & 1) + (code >> 3 & 1);
    if (sides < 2 || n + sides <= slots) break;
  }
  s32 c0 = small ? pr(0, 255) : (pr(0, 1) ? pr(0, 255 << 16) : (s32)rng_next());
  for (s32 i = 0; i < n; i++) {
    RVert *v = &PV(it)[i];
    v->c = equal ? c0 : small ? pr(0, 255) : (pr(0, 1) ? pr(0, 255 << 16) : (s32)rng_next());
    persp_uvw(v);
  }
  for (s32 i = n; i < slots; i++) persp_uvw(&PV(it)[i]);
  u8 *tex = (pr(0, 3) ? g_ptex : g_pdull) + 256 * 256 + pr(0, 255);
  s32 map = pr(0, 2) ? (s32)g_pmap : 0;
  int flagbyte = pr(0, 3);
  u8 fb = (u8)(flagbyte == 0 ? 0 : flagbyte == 1 ? 1 : rng_next());
  switch (dc->kind) {
  case K_PLAIN:
    I32(it, B) = (s32)tex; I32(it, B + 4) = 1 << pr(1, 8); I32(it, B + 8) = pr(0, 3) ? I32(it, B + 4) : pr(1, 256);
    I32(it, B + 0xc) = map; U8(it, B + 0x10) = fb; U8(it, B + 0x12) = (u8)(pr(0, 2) ? 0 : rng_next());
    I32(it, B + 0x14) = (s32)rows;
    if (U8(it, B + 0x12)) I32(it, B + 0xc) = (s32)g_ptab;
    break;
  case K_U:
    U8(it, B) = fb; U8(it, B + 1) = (u8)(pr(0, 1) ? 0 : rng_next());
    I32(it, B + 4) = (s32)tex; I32(it, B + 8) = pr(0, 3) ? 1 << pr(1, 8) : pr(1, 256);
    I32(it, B + 0xc) = pr(0, 3) ? 1 << pr(1, 8) : pr(1, 256);
    I32(it, B + 0x10) = map; U8(it, B + 0x14) = (u8)(pr(0, 2) ? 0 : rng_next()); I32(it, B + 0x18) = (s32)rows;
    if (U8(it, B + 0x14)) I32(it, B + 0x10) = (s32)g_ptab;
    U8(it, 8) = (u8)(pr(0, 2) ? 0 : rng_next());
    break;
  case K_PREMAP: I32(it, B) = (s32)g_ptab; break;
  case K_UREMAP: I32(it, B + 4) = (s32)g_ptab; U8(it, B + 1) = (u8)(pr(0, 1) ? 0 : rng_next()); break;
  default: U8(it, B + 1) = (u8)(pr(0, 1) ? 0 : rng_next()); break;
  }
  if ((dc->kind == K_PLAIN || dc->kind == K_U) && pr(0, 15) == 0) {   /* no texture: textured path only */
    I32(it, dc->kind == K_PLAIN ? B : B + 4) = 0;
    for (int i = 0; i < 12; i += 3) GLOBAL(g_flag_addr[i + 1], u8) = 1;
    U8(it, 8) = 1;
  }
}
static int t_polydraw(void) {
  static u32 count[NCASES], fails[NCASES];
  for (int i = 0; i < NCASES; i++) count[i] = fails[i] = 0;
  int bad = 0;
  static u32 rowtab[1024], rowbase;
  for (int i = 0; i < 1024; i++) rowtab[i] = (u32)(g_ptex + 256 * 256 + (i - 512) * 64);
  rowbase = (u32)&rowtab[512];
  for (u32 i = 0; i < sizeof g_ptex; i++) {
    g_ptex[i] = (u8)(pr(0, 7) ? rng_next() : 0xff);
    static const u8 dull[3] = {0, 0x11, 0xff};
    g_pdull[i] = pr(0, 4000) ? dull[pr(0, 2)] : (u8)rng_next();
  }
  for (int i = 0; i < 256; i++) { g_ptab[i] = (u8)rng_next(); g_pmap[i] = (u8)(pr(0, 7) ? rng_next() : 0xff); }
  DWORD old;
  VirtualProtect((void *)0x476080, 0x772e, PAGE_EXECUTE_READWRITE, &old);   /* App_MakeRasterCodeWritable */
  u8 saveflags[14], savemap[256], savert[12];
  RVert saveclip[16], clipbuf[16], clip0[16];
  SurfaceClip *savescreen = SCREEN;
  for (int i = 0; i < 14; i++) saveflags[i] = GLOBAL(g_flag_addr[i], u8);
  for (int i = 0; i < 256; i++) savemap[i] = g_ColourMap[i];
  for (int i = 0; i < 12; i++) savert[i] = ((u8 *)RTEX)[i];
  for (int i = 0; i < 16; i++) saveclip[i] = g_ClipBuf[i];
  Surface sf[2];
  for (int s = 0; s < 2; s++) {
    for (u32 i = 0; i < PARENA; i++) g_par[s][i] = (u8)i;
    sf[s] = (Surface){g_par[s] + PGUARD, PW - 1, PH - 1, 0, 0};
  }
  static u8 item[2][0xd8], item_in[0xd8];
  for (int it = 0; it < 60000; it++) {
    int ci = pr(0, NCASES - 1);
    const DrawCase *dc = &g_cases[ci];
    for (int i = 0; i < 14; i++) GLOBAL(g_flag_addr[i], u8) = (u8)(pr(0, 15) ? pr(0, 1) : rng_next());
    s32 x0 = pr(0, PW - 1), y0 = pr(0, PH - 1), x1 = pr(x0, PW - 1), y1 = pr(y0, PH - 1);
    if (pr(0, 2) == 0) { x0 = 0; y0 = 0; x1 = PW - 1; y1 = PH - 1; }
    SurfaceClip c[2] = {{&sf[0], x0, y0, x1, y1}, {&sf[1], x0, y0, x1, y1}};
    make_item(item[0], dc, (u32)&rowbase, &c[0]);
    for (int i = 0; i < 0xd8; i++) item[1][i] = item_in[i] = item[0][i];
    u8 map0[256], rt0[12], map1[256], rt1[12];
    for (int i = 0; i < 256; i++) map0[i] = (u8)rng_next();
    for (int i = 0; i < 12; i++) rt0[i] = (u8)rng_next();
    for (int i = 0; i < 16 * 6; i++) ((s32 *)clip0)[i] = (s32)rng_next();
    for (int i = 0; i < 16; i++) persp_uvw(&clip0[i]);
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < 256; i++) g_ColourMap[i] = map0[i];
      for (int i = 0; i < 12; i++) ((u8 *)RTEX)[i] = rt0[i];
      for (int i = 0; i < 16; i++) g_ClipBuf[i] = clip0[i];
      SCREEN = &c[s];
      if (s == 0) ORIG(dc->addr, void(__fastcall *)(void *))(item[0]);
      else NAT(dc->fn)(item[1]);
      if (s == 0) {
        for (int i = 0; i < 256; i++) map1[i] = g_ColourMap[i];
        for (int i = 0; i < 12; i++) rt1[i] = ((u8 *)RTEX)[i];
        for (int i = 0; i < 16; i++) clipbuf[i] = g_ClipBuf[i];
      }
    }
    count[ci]++;
    const char *what = 0;
    s32 at = 0, a = 0, b = 0;
#define DIFF(cond, name, x, y) if (!what && (cond)) { what = name; at = i; a = (s32)(x); b = (s32)(y); }
    for (s32 i = 0; i < PARENA && !what; i++) DIFF(g_par[0][i] != g_par[1][i], "pixels", g_par[0][i], g_par[1][i])
    for (s32 i = 0; i < 0xd8 && !what; i += 4) DIFF(I32(item[0], i) != I32(item[1], i), "item", I32(item[0], i), I32(item[1], i))
    for (s32 i = 0; i < 12 && !what; i += 4) DIFF(I32(rt1, i) != I32(RTEX, i), "texture global", I32(rt1, i), I32(RTEX, i))
    for (s32 i = 0; i < 256 && !what; i++) DIFF(map1[i] != g_ColourMap[i], "colour map", map1[i], g_ColourMap[i])
    for (s32 i = 0; i < 16 * 6 && !what; i++) DIFF(((s32 *)clipbuf)[i] != ((s32 *)g_ClipBuf)[i], "clip buffer", ((s32 *)clipbuf)[i], ((s32 *)g_ClipBuf)[i])
#undef DIFF
    if (what) {
      if (fails[ci]++ < 3) {
        log_fmt("  %s step %d: %s at %x: %x/%x; count %d clip %d,%d-%d,%d flags", dc->name, it, what, at, a, b,
                I32(item[0], dc->quad ? 0xb4 : 0x9c), x0, y0, x1, y1);
        for (int i = 0; i < 14; i++) log_fmt(" %x", GLOBAL(g_flag_addr[i], u8));
        log_fmt("\n   fields");
        for (s32 i = dc->quad ? 0xb4 : 0x9c; i < 0xd8; i += 4) log_fmt(" %x", I32(item[1], i));
        log_fmt(" b8 %x\n", I32(item[1], 8));
        for (s32 i = 0; i < (dc->quad ? 7 : 6); i++)
          for (int k = 0; k < 3; k++) {
            RVert *v = &PV(k == 0 ? item_in : item[k - 1])[i];
            log_fmt("    %s v %d %d c %x u %x v %x w %x\n", k == 0 ? "in  " : k == 1 ? "orig" : "port", v->x, v->y, v->c, v->u, v->v, v->w);
          }
      }
      bad++;
      for (u32 i = 0; i < PARENA; i++) g_par[1][i] = g_par[0][i];
    }
    if (pr(0, 63) == 0) for (int s = 0; s < 2; s++) for (u32 i = 0; i < PARENA; i++) g_par[s][i] = (u8)(i * 7);
  }
  SCREEN = savescreen;
  for (int i = 0; i < 14; i++) GLOBAL(g_flag_addr[i], u8) = saveflags[i];
  for (int i = 0; i < 256; i++) g_ColourMap[i] = savemap[i];
  for (int i = 0; i < 12; i++) ((u8 *)RTEX)[i] = savert[i];
  for (int i = 0; i < 16; i++) g_ClipBuf[i] = saveclip[i];
  for (int i = 0; i < NCASES; i++) if (fails[i] || i % 6 == 0)
    log_fmt("  %s: %u calls%s\n", g_cases[i].name, count[i], fails[i] ? " DIFFER" : "");
  return bad;
}
const Test polydraw_tests[] = {{"draw items (PolyTri/PolyQuad/PolyTerrainTri Draw)", t_polydraw}, {0}};
#else
const Test polydraw_tests[] = {{0}};
#endif
