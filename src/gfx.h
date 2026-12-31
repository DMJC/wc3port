/* 2D drawing: the game's 8-bit surface library (WC3W.EXE 0x470a28-0x47625f,
   hand-written assembly, cdecl). A Surface is a pixel buffer whose pitch is
   max_x+1; a SurfaceClip is a window on one: drawing coordinates are relative
   to (x0,y0), and (x0,y0)-(x1,y1) clamped to the surface is the clip box.
   Errors: -1 empty surface, -2 empty clip box, -3 nothing visible, -4 empty
   shape frame. */
#pragma once
#include "port.h"

#pragma pack(push, 4)
typedef struct Surface { u8 *P32 pixels; s32 max_x, max_y, unk_0c; u8 *P32 unk_10; } Surface;   /* /WC3/Gfx/Surface */
typedef struct SurfaceClip { Surface *P32 surface; s32 x0, y0, x1, y1; } SurfaceClip;
#pragma pack(pop)

s32 __cdecl Surface_PutPixel(SurfaceClip *c, s32 x, s32 y, u32 colour);
s32 __cdecl Surface_DrawLine(SurfaceClip *c, s32 x0, s32 y0, s32 x1, s32 y1, s32 mode, u32 colour);
s32 __cdecl Surface_Clear(SurfaceClip *c, u32 colour);
s32 __cdecl Surface_Blit(SurfaceClip *src, s32 sx, s32 sy, SurfaceClip *dst, s32 dx, s32 dy, u32 colour);
s32 __cdecl Surface_DrawEllipse(SurfaceClip *c, s32 x, s32 y, s32 a, s32 b, u32 colour);
s32 __cdecl Surface_FillEllipse(SurfaceClip *c, s32 x, s32 y, s32 a, s32 b, u32 colour);
s32 __cdecl Shape_Blit(SurfaceClip *c, const u8 *shape, s32 frame, s32 x, s32 y);
s32 __cdecl Shape_FrameCount(const u8 *shape);
u32 __cdecl Shape_FrameDims(const u8 *shape, s32 frame);
s32 __cdecl Font_DrawString(SurfaceClip *c, s32 x, s32 y, const u8 *font, const u8 *s, const u8 *remap);
Surface *__cdecl Surface_Create(s32 w, s32 h);
void __cdecl Surface_Free(Surface *s);

/* Polygon fillers (port/raster.c). RVert: x, y in pixels relative to the
   clip origin, then colour/u/v (16.16) and w (perspective). */
typedef struct RVert { s32 x, y, c, u, v, w; } RVert;
void __cdecl Raster_FillFlat(SurfaceClip *c, s32 n, const RVert *v);
void __cdecl Raster_FillGouraud(SurfaceClip *c, s32 n, const RVert *v);
void __cdecl Raster_FillGouraudDither(SurfaceClip *c, s32 dither, s32 n, const RVert *v);
void __cdecl Raster_FillRemap(SurfaceClip *c, s32 n, const RVert *v, const u8 *table);
void __cdecl Raster_FillTextured(SurfaceClip *c, s32 n, const RVert *v, const Surface *tex, s32 mode);
void __cdecl Raster_SetColourMap(const u8 *map);
void __cdecl Raster_ClipAndDrawPoly(SurfaceClip *c, RVert *v, s32 n, u32 mode, s32 a5, s32 a6, s32 a7, s32 a8);
SurfaceClip *__cdecl SurfaceClip_Create(Surface *s, s32 x0, s32 y0, s32 x1, s32 y1);
void __cdecl SurfaceClip_Free(SurfaceClip *c);

/* Palette (/WC3/Palette/Palette, 0x174): the PALT form loaded by the world,
   its fade-to-colour state, depth-haze tables and shade tables. */
#pragma pack(push, 4)
typedef struct PaletteRange {      /* /WC3/Palette/PaletteRange: a shading ramp */
  struct Palette *P32 palette;
  u8 unk_04[4];
  s32 first;
  u8 colour[3], pad0f;
  s32 level, length;
} PaletteRange;
typedef struct Palette {
  s16 count, first;          /* 0x00 entries in rgb, first index */
  u8 *P32 rgb;                   /* 0x04 current colours (6-bit) */
  s32 palt_size;             /* 0x08 PALT chunk bytes */
  u8 *P32 blwh;                  /* 0x0c BLWH chunk (fade-to-white target) */
  u8 *P32 fade_delta;            /* 0x10 per-byte target - base */
  s16 fade_max_delta;        /* 0x14 */
  u8 fade_delta_valid, pad17;
  s32 fade_mode;             /* 0x18 -1 none, 0 base, 1 BLWH, 2 colour */
  u8 fade_r, fade_g, fade_b, pad1f;
  s32 *P32 haze_tables;          /* 0x20 D_HZ: haze_levels rows of haze_steps depths */
  s32 haze_levels;
  s32 *P32 haze_row;             /* 0x28 row picked by SelectFadeLevel */
  s32 haze_steps, haze_bits; /* 0x2c */
  s32 shade_half;            /* 0x34 shade_levels << 8 */
  s32 shade_levels;          /* 0x38 */
  u8 *P32 palt;                  /* 0x3c PALT chunk (u16 first, u16 count, rgb) */
  s32 unk_40, shade_levels2; /* 0x40 */
  s32 range_count;           /* 0x48 */
  PaletteRange *P32 ranges;      /* 0x4c */
  s32 shade_table_count;     /* 0x50 */
  u8 *P32 shade_tables;          /* 0x54 FADE: 256-byte maps */
  s32 fade_shift, fade_one, fade_half;   /* 0x58 */
  s32 haze_near, haze_far;   /* 0x64 depth range of haze_row */
  s32 level_shift, level_limit;          /* 0x6c */
  char dir[256];             /* 0x74 directory of the PALT file */
} Palette;
#pragma pack(pop)
_Static_assert(sizeof(Palette) == 0x174, "Palette");
_Static_assert(sizeof(PaletteRange) == 0x18, "PaletteRange");
_Static_assert(__builtin_offsetof(Palette, ranges) == 0x4c, "Palette.ranges");
_Static_assert(__builtin_offsetof(Palette, dir) == 0x74, "Palette.dir");
