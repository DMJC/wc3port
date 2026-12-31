/* The 8-bit 2D surface library (WC3W.EXE 0x470a28-0x475fff), ported from
   its hand-written assembly: pixels, clipped lines, ellipses, rectangle
   copy/fill, RLE shape frames and bitmap fonts. Only the routines the game
   calls are ported; the RLE encoder, remapped/transformed shape blits and
   the LBM/PCX/GIF readers in the same block are unused.

   Shape file: u32 ?, u32 count, then per frame {u32 offset, u32 palette
   offset}. Frame at shape+offset: u32 size, u32 hotspot, s32 x0,y0,x1,y1
   (bounding box relative to the draw point), then one RLE row per y:
   byte b, n = b>>1: b even, n>0: n copies of the next byte; b odd, n>0: n
   literal bytes; b == 1: skip the next byte's count of pixels; b == 0: end
   of row. Font: +8 height, +0x10 u32 offset per character to {u32 width,
   width*height pixels}. */
#include "../gfx.h"
#include "../win32.h"

typedef u32 __attribute__((aligned(1), may_alias)) u32u;
typedef struct { u8 *P32 buf; s32 pitch, x0, y0, x1, y1, ox, oy; } Clip;

/* the prologue shared by every routine */
static s32 clip_get(const SurfaceClip *c, Clip *k) {
  Surface *s = c->surface;
  k->pitch = s->max_x + 1;
  if (k->pitch <= 0) return -1;
  s32 h = s->max_y + 1;
  if (h <= 0) return -1;
  k->ox = c->x0; k->x0 = c->x0 > 0 ? c->x0 : 0;
  k->oy = c->y0; k->y0 = c->y0 > 0 ? c->y0 : 0;
  k->x1 = c->x1 < k->pitch - 1 ? c->x1 : k->pitch - 1;
  k->y1 = c->y1 < h - 1 ? c->y1 : h - 1;
  if (k->x1 < k->x0 || k->y1 < k->y0) return -2;
  k->buf = s->pixels;
  return 0;
}
static u8 *pix(const Clip *k, s32 x, s32 y) { return k->buf + y * k->pitch + x; }
static void fill(u8 *d, u8 v, s32 n) { while (n-- > 0) *d++ = v; }
static void copy(u8 *d, const u8 *s, s32 n) { while (n-- > 0) *d++ = *s++; }

/* 00470a28: returns the old pixel, or -3 outside the clip box */
s32 __cdecl Surface_PutPixel(SurfaceClip *c, s32 x, s32 y, u32 colour) {
  Clip k; s32 r = clip_get(c, &k);
  if (r) return r;
  x += k.ox; y += k.oy;
  if (x < k.x0 || x > k.x1 || y < k.y0 || y > k.y1) return -3;
  u8 *p = pix(&k, x, y), old = *p;
  *p = (u8)colour;
  return old;
}

/* 004735a8 */
s32 __cdecl Surface_Clear(SurfaceClip *c, u32 colour) {
  Clip k; s32 r = clip_get(c, &k);
  if (r) return r;
  for (s32 y = k.y0; y <= k.y1; y++) fill(pix(&k, k.x0, y), (u8)colour, k.x1 + 1 - k.x0);
  return 0;
}

/* ---- lines (00470bd9). Cohen-Sutherland clipping in 0.32 fixed point;
   mode 0 plots `colour`, mode 1 maps each pixel through the 256-byte table
   at `colour`, mode 2+ calls `colour` with registers (edi x, esi y relative
   to the clip origin; eax/ebx/ecx/edx the stepper's state, see below). */
static u32 div64(u32 hi, u32 lo, u32 dv, u32 *rem) {   /* faults on overflow, as the original */
  u32 q, r;
  __asm__ volatile("divl %4" : "=a"(q), "=d"(r) : "a"(lo), "d"(hi), "rm"(dv) : "cc");
  if (rem) *rem = r;
  return q;
}
static s32 ap(s32 v, s32 s) { return (v ^ s) - s; }      /* negate if s == -1 */
static s32 rmul(s32 d, u32 slope) { return (s32)(((u64)(u32)d * slope + 0x80000000u) >> 32); }
static s32 cdiv_a(s32 d, u32 slope) { u32 r, q = div64((u32)d - 1, 0x80000000u, slope, &r); return (s32)(q + (r != 0)); }
static s32 cdiv_b(s32 d, u32 slope) { u32 r, q = div64((u32)d, 0x80000000u, slope, &r); return (s32)(q - (r == 0)); }
static u32 outcode(const Clip *k, s32 x, s32 y) {
  return ((u32)(x - k->x0) >> 31) << 3 | ((u32)(k->x1 - x) >> 31) << 2 | ((u32)(y - k->y0) >> 31) << 1 | (u32)(k->y1 - y) >> 31;
}
static struct { u32 eax, ebx, ecx, edx, esi, edi; void *P32 fn; } g_lcb;
#if defined(__x86_64__)   /* (no caller uses a callback mode: only the original's code did) */
static void line_cb(void) { __builtin_trap(); }
#else
static void line_cb(void) {      /* pusha / call colour / popa */
  __asm__ volatile("pushal\n\t"
                   "movl %c0, %%eax\n\tmovl 4+%c0, %%ebx\n\tmovl 8+%c0, %%ecx\n\t"
                   "movl 12+%c0, %%edx\n\tmovl 16+%c0, %%esi\n\tmovl 20+%c0, %%edi\n\t"
                   "calll *24+%c0\n\t"
                   "popal" : : "i"(&g_lcb) : "memory", "cc");
}
#endif
#define PLOT(d) do { if (mode == 0) *(d) = (u8)colour; else *(d) = ((const u8 *)colour)[*(d)]; } while (0)

s32 __cdecl Surface_DrawLine(SurfaceClip *c, s32 x0, s32 y0, s32 x1, s32 y1, s32 mode, u32 colour) {
  Clip k; s32 r = clip_get(c, &k);
  if (r) return r;
  x0 += k.ox; x1 += k.ox; y0 += k.oy; y1 += k.oy;
  s32 dx = x1 - x0, sx = dx >> 31, adx = ap(dx, sx);
  s32 dy = y1 - y0, sy = dy >> 31, ady = ap(dy, sy);
  s32 X0 = x0, X1 = x1, Y0 = y0, Y1 = y1, ps = ap(k.pitch, sy), step, n, ret = 0;
  if (dx == 0 || dy == 0) {        /* vertical or horizontal: clamp the ends */
    if (dx == 0) {
      if (x0 < k.x0 || x0 > k.x1) return 2;
      if ((y0 > y1 ? y0 : y1) < k.y0 || (y0 < y1 ? y0 : y1) > k.y1) return 2;
      Y0 = y0 > k.y0 ? y0 : k.y0; Y0 = Y0 < k.y1 ? Y0 : k.y1;
      Y1 = y1 > k.y0 ? y1 : k.y0; Y1 = Y1 < k.y1 ? Y1 : k.y1;
      step = ps; n = ap(Y1 - Y0, (Y1 - Y0) >> 31) + 1;
    } else {
      if (y0 < k.y0 || y0 > k.y1) return 2;
      if ((x0 > x1 ? x0 : x1) < k.x0 || (x0 < x1 ? x0 : x1) > k.x1) return 2;
      X0 = x0 > k.x0 ? x0 : k.x0; X0 = X0 < k.x1 ? X0 : k.x1;
      X1 = x1 > k.x0 ? x1 : k.x0; X1 = X1 < k.x1 ? X1 : k.x1;
      step = (sx + 1) | sx; n = ap(X1 - X0, (X1 - X0) >> 31) + 1;
    }
    /* the original returns (uninitialised local >= 1) here; 0 is what the
       callers would most often have seen, and none of them reads it */
    goto simple;
  }
  s32 sg = sx ^ sy;
  u32 slope = adx == ady ? 0xffffffffu : adx < ady ? div64(adx, 0, ady, 0) : div64(ady, 0, adx, 0);
  u32 clipped = 0;
  for (;;) {
    u32 lo = outcode(&k, X0, Y0), hi = outcode(&k, X1, Y1);
    clipped |= lo | hi << 8;
    if (!(lo | hi)) break;
    if (lo & hi) return 2;
    if (adx >= ady) {
      if (lo & 8) { X0 = k.x0; Y0 = y0 + ap(rmul(k.x0 - x0, slope), sg); }
      else if (lo & 4) { X0 = k.x1; Y0 = y0 + ap(rmul(x0 - k.x1, slope), ~sg); }
      else if (lo & 2) { Y0 = k.y0; X0 = x0 + ap(cdiv_a(k.y0 - y0, slope), sg); }
      else if (lo & 1) { Y0 = k.y1; X0 = x0 + ap(cdiv_a(y0 - k.y1, slope), ~sg); }
      else if (hi & 8) { X1 = k.x0; Y1 = y0 + ap(rmul(x0 - k.x0, slope), ~sg); }
      else if (hi & 4) { X1 = k.x1; Y1 = y0 + ap(rmul(k.x1 - x0, slope), sg); }
      else if (hi & 2) { Y1 = k.y0; X1 = x0 + ap(cdiv_b(y0 - k.y0, slope), ~sg); }
      else { Y1 = k.y1; X1 = x0 + ap(cdiv_b(k.y1 - y0, slope), sg); }
    } else {
      if (lo & 8) { X0 = k.x0; Y0 = y0 + ap(cdiv_a(k.x0 - x0, slope), sg); }
      else if (lo & 4) { X0 = k.x1; Y0 = y0 + ap(cdiv_a(x0 - k.x1, slope), ~sg); }
      else if (lo & 2) { Y0 = k.y0; X0 = x0 + ap(rmul(k.y0 - y0, slope), sg); }
      else if (lo & 1) { Y0 = k.y1; X0 = x0 + ap(rmul(y0 - k.y1, slope), ~sg); }
      else if (hi & 8) { X1 = k.x0; Y1 = y0 + ap(cdiv_b(x0 - k.x0, slope), ~sg); }
      else if (hi & 4) { X1 = k.x1; Y1 = y0 + ap(cdiv_b(k.x1 - x0, slope), sg); }
      else if (hi & 2) { Y1 = k.y0; X1 = x0 + ap(rmul(y0 - k.y0, slope), ~sg); }
      else { Y1 = k.y1; X1 = x0 + ap(rmul(k.y1 - y0, slope), sg); }
    }
  }
  if (adx == ady) {                /* diagonal */
    step = ps + ((sx + 1) | sx);
    n = ap(X1 - X0, (X1 - X0) >> 31) + 1;
    ret = clipped != 0;
  } else {
    int xmaj = adx > ady;
    n = xmaj ? ap(X1 - X0, (X1 - X0) >> 31) + 1 : ap(Y1 - Y0, (Y1 - Y0) >> 31) + 1;
    s32 off = xmaj ? X0 - x0 : Y0 - y0;
    u32 frac = (u32)ap(off, off >> 31) * slope + 0x80000000u;
    u8 *d = pix(&k, X0, Y0);
    if (mode > 1) {
      g_lcb.fn = (void *)colour; g_lcb.edi = X0 - c->x0; g_lcb.esi = Y0 - c->y0;
      g_lcb.eax = (u32)(sy * 2 + 1); g_lcb.ebx = slope;
      do {
        g_lcb.ecx = n; g_lcb.edx = frac;
        line_cb();
        u32 f2 = frac + slope; int cy = f2 < frac; frac = f2;
        /* x-major steps y on the carry and x by the y direction (sic) */
        if (xmaj) { if (cy) g_lcb.esi += sx ? -1 : 1; g_lcb.edi += g_lcb.eax; }
        else { if (cy) g_lcb.edi += sx ? -1 : 1; g_lcb.esi += g_lcb.eax; }
      } while (--n);
    } else if (xmaj) {
      s32 xs = sx ? -1 : 1;
      do { PLOT(d); d += xs; u32 f2 = frac + slope; if (f2 < frac) d += ps; frac = f2; } while (--n);
    } else {
      do { PLOT(d); u32 f2 = frac + slope; s32 cy = f2 < frac; frac = f2; d += ps + (sx ? -cy : cy); } while (--n);
    }
    return clipped != 0;
  }
simple:;
  u8 *d = pix(&k, X0, Y0);
  if (mode > 1) {
    g_lcb.fn = (void *)colour; g_lcb.edi = X0 - c->x0; g_lcb.esi = Y0 - c->y0;
    g_lcb.eax = (u32)((dy != 0) | sy); g_lcb.ebx = (u32)((dx != 0) | sx);
    do { g_lcb.ecx = n; line_cb(); g_lcb.esi += g_lcb.eax; g_lcb.edi += g_lcb.ebx; } while (--n);
  } else {
    do { PLOT(d); d += step; } while (--n);
  }
  return ret;
}

/* ---- ellipses (00473c20, 00473f61): midpoint algorithm, semi-axes a, b.
   a or b zero draws a line instead. The result is a by-product (the last
   region-2 term); callers ignore it. */
static s32 ellipse(SurfaceClip *c, s32 X, s32 Y, s32 a, s32 b, u32 colour, int filled) {
  if (!a || !b) return Surface_DrawLine(c, X - a, Y - b, X + a, Y + b, 0, colour);
  Clip k; s32 r = clip_get(c, &k);
  if (r) return r;
  X += k.ox; Y += k.oy;
  u8 v = (u8)colour;
  s32 x = 0, y = b;
  u32 b2 = (u32)b * (u32)b, tb2 = b2 << 1, a2 = (u32)a * (u32)a, ta2 = a2 << 1;
  u32 px = 0, py = ta2 * (u32)b;
  u32 d = (a2 >> 2) + b2 - a2 * (u32)b;
  s32 cnt = b;
#define PT(xx, yy) do { s32 _x = (xx), _y = (yy); if (_x >= k.x0 && _x <= k.x1 && _y >= k.y0 && _y <= k.y1) *pix(&k, _x, _y) = v; } while (0)
#define SPANS() do {                                                            \
    if (!filled) { PT(X + x, Y + y); PT(X + x, Y - y); PT(X - x, Y + y); PT(X - x, Y - y); break; } \
    s32 R = X + x, L = X - x;                                                   \
    if (R < k.x0 || L > k.x1) break;                                            \
    if (R > k.x1) R = k.x1;                                                     \
    if (L < k.x0) L = k.x0;                                                     \
    if (Y + y < k.y0) break;                                                    \
    if (Y + y <= k.y1) fill(pix(&k, L, Y + y), v, R - L + 1);                   \
    if (Y - y < k.y0 || Y - y > k.y1) break;                                    \
    fill(pix(&k, L, Y - y), v, R - L + 1);                                      \
  } while (0)
  while ((s32)(px - py) < 0) {
    SPANS();
    if ((s32)d >= 0) { y--; cnt--; py -= ta2; d -= py; }
    x++; px += tb2; d += px + b2;
  }
  u32 t = a2 - b2;
  d += (u32)(((s32)(((s32)t >> 1) + t - px - py)) >> 1);
  u32 res;
  for (;;) {
    SPANS();
    if ((s32)d < 0) { x++; px += tb2; d += px; }
    y--; py -= ta2; res = py - a2; d -= res;
    if (--cnt < 0) break;
  }
  return (s32)res;
#undef PT
#undef SPANS
}
s32 __cdecl Surface_DrawEllipse(SurfaceClip *c, s32 x, s32 y, s32 a, s32 b, u32 colour) { return ellipse(c, x, y, a, b, colour, 0); }
s32 __cdecl Surface_FillEllipse(SurfaceClip *c, s32 x, s32 y, s32 a, s32 b, u32 colour) { return ellipse(c, x, y, a, b, colour, 1); }

/* ---- rectangle copy (00473687): the overlap of the source clip box at
   (sx,sy) and the destination clip box at (dx,dy) is copied, choosing the
   row and column order that is safe when both are the same surface. A
   colour below 256 fills the destination area instead. */
s32 __cdecl Surface_Blit(SurfaceClip *sc, s32 sx, s32 sy, SurfaceClip *dc, s32 dx, s32 dy, u32 colour) {
  Clip a, b; s32 r;
  if ((r = clip_get(sc, &a))) return r;
  s32 sl = a.x0 - a.ox, st = a.y0 - a.oy, sr = a.x1 - a.ox, sb = a.y1 - a.oy;
  if ((r = clip_get(dc, &b))) return r;
  s32 dl = b.x0 - b.ox, dt = b.y0 - b.oy, dr = b.x1 - b.ox, db = b.y1 - b.oy;
  s32 ox = sx - dx, oy = sy - dy;
#define MAX(p, q) ((p) > (q) ? (p) : (q))
#define MIN(p, q) ((p) < (q) ? (p) : (q))
  s32 L = MAX(sl, dl + ox), T = MAX(st, dt + oy), R = MIN(sr, dr + ox), B = MIN(sb, db + oy);
  if (R < L || B < T) return -3;
  s32 DL = MAX(dl, sl - ox), DT = MAX(dt, st - oy), DR = MIN(dr, sr - ox), DB = MIN(db, sb - oy);
  s32 w = R + 1 - L, h = B + 1 - T, ss, ds;
  u8 *s = a.buf + a.oy * a.pitch + a.ox, *d = b.buf + b.oy * b.pitch + b.ox;
  if (T > DT) { s += T * a.pitch; d += DT * b.pitch; ss = a.pitch; ds = b.pitch; }
  else { s += B * a.pitch; d += DB * b.pitch; ss = -a.pitch; ds = -b.pitch; }
  int back = !(L > DL);
  if (!back) { s += L; d += DL; ss -= w; ds -= w; }
  else { s += R; d += DR; ss += w; ds += w; }
  u32 v4 = (colour & 0xff) * 0x01010101u;
  int fillmode = !(colour & 0xffffff00);
  do {
    s32 i;
    if (!back) {
      for (i = w & 3; i; i--) { *d++ = fillmode ? (u8)colour : *s++; }
      for (i = w >> 2; i; i--) { *(u32u *)d = fillmode ? v4 : *(u32u *)s; d += 4; if (!fillmode) s += 4; }
    } else {           /* std: bytes then dwords, downwards */
      for (i = w & 3; i; i--) { *d-- = fillmode ? (u8)colour : *s--; }
      d -= 3; if (!fillmode) s -= 3;
      for (i = w >> 2; i; i--) { *(u32u *)d = fillmode ? v4 : *(u32u *)s; d -= 4; if (!fillmode) s -= 4; }
      d += 3; if (!fillmode) s += 3;
    }
    if (!fillmode) s += ss;
    d += ds;
  } while (--h);
  return 0;
#undef MAX
#undef MIN
}

/* ---- RLE shape frames (00471714 clipped, 00471b18 unclipped) */
static const u8 *rle_row(u8 *d, const u8 *s, u8 *lp, u8 *rp, int lc, int rc) {
  for (;;) {
    u8 b = *s++;
    s32 n = b >> 1;
    if (!n) {
      if (!(b & 1)) return s;               /* end of row */
      d += *s++;                            /* skip */
      continue;
    }
    int lit = b & 1;
    if (lc) {
      s32 t = (s32)(lp - d);
      if (t >= n) { d += n; s += lit ? n : 1; continue; }
      if (t >= 0) { d += t; n -= t; if (lit) s += t; }
    }
    s32 e = 0;
    if (rc) {
      if ((s32)d > (s32)rp) { d += n; s += lit ? n : 1; continue; }
      e = (s32)(d + n - 1 - rp);
      if (e < 0) e = 0;
      n -= e;
    }
    if (lit) { copy(d, s, n); s += n + e; }
    else { fill(d, *s++, n); }
    d += n + e;
  }
}
static const u8 *frame_of(const u8 *shape, s32 n) { return shape + *(const u32 *)(shape + 8 + n * 8); }

s32 __cdecl Shape_BlitUnclipped(SurfaceClip *c, const u8 *f, s32 x, s32 y, s32 scratch) {
  Surface *sf = c->surface;
  x += c->x0; y += c->y0;
  s32 pitch = sf->max_x + 1;
  if (pitch <= 0) return 0;
  const s32 *fb = (const s32 *)f;
  u8 *d = sf->pixels + (fb[2] + x) + (u32)(fb[3] + y) * (u32)pitch;
  s32 rows = fb[5] + 1 - fb[3];
  if (rows <= 0) return 0;
  const u8 *s = f + 0x18;
  do { s = rle_row(d, s, 0, 0, 0, 0); d += pitch; } while (--rows);
  return 0;
}

s32 __cdecl Shape_Blit(SurfaceClip *c, const u8 *shape, s32 frame, s32 x, s32 y) {
  Clip k; s32 r = clip_get(c, &k);
  if (r) return r;
  x += k.ox; y += k.oy;
  const u8 *f = frame_of(shape, frame);
  const s32 *fb = (const s32 *)f;
  s32 L = fb[2] + x, T = fb[3] + y, R = fb[4] + x, B = fb[5] + y;
  const u8 *s = f + 0x18;
  if (R < L || B < T) return -4;
  u32 lo = outcode(&k, L, T), hi = outcode(&k, R, B);
  if (lo & hi) return -3;
  if (!(lo | hi)) { Shape_BlitUnclipped(c, f, x - c->x0, y - c->y0, k.pitch); return 0; }
  u8 *row = pix(&k, L, T);
  s32 yy = T;
  for (; yy < k.y0; yy++, row += k.pitch)       /* rows above the clip box */
    for (;;) {
      u8 b = *s++;
      if (b >> 1) { s += (b & 1) ? b >> 1 : 1; continue; }
      if (b & 1) { s++; continue; }
      break;
    }
  for (; yy <= B; yy++, row += k.pitch) {
    if (yy > k.y1) break;
    s = rle_row(row, s, row - L + k.x0, row - L + k.x1, lo & 8, hi & 4);
  }
  return 0;
}

/* ---- frame queries (00475c7e-00475e10) */
u32 __cdecl Shape_FrameSize(const u8 *shape, s32 n) { return *(const u32 *)frame_of(shape, n); }
u32 __cdecl Shape_FrameHotspot(const u8 *shape, s32 n) { return ((const u32 *)frame_of(shape, n))[1]; }
u32 __cdecl Shape_FrameDims(const u8 *shape, s32 n) {     /* width << 16 | height */
  const s32 *f = (const s32 *)frame_of(shape, n);
  return (u32)(f[4] - f[2] + 1) << 16 | (u16)(f[5] - f[3] + 1);
}
u32 __cdecl Shape_FrameOrigin(const u8 *shape, s32 n) {   /* x0 << 16 | y0 */
  const s32 *f = (const s32 *)frame_of(shape, n);
  return (u32)f[2] << 16 | (u16)f[3];
}
s32 __cdecl Shape_FrameCount(const u8 *shape) { return ((const s32 *)shape)[1]; }

/* ---- fonts (00475218-00475417) */
s32 __cdecl Font_Height(const u8 *font) { return ((const s32 *)font)[2]; }        /* 00475218 */
s32 __cdecl Font_GetGlyph(const u8 *font, u32 ch) {                               /* 0047522b: glyph width */
  return *(const s32 *)(font + ((const u32 *)(font + 0x10))[ch & 0xff]);
}
/* 0047524e: draws one glyph; a remap table maps pixels, 0xff after mapping
   is transparent. Returns the glyph width (even when clipped away). */
s32 __cdecl Font_DrawChar(SurfaceClip *c, s32 x, s32 y, const u8 *font, u32 ch, const u8 *remap) {
  Clip k; s32 r = clip_get(c, &k);
  if (r) return r;
  x += k.ox; y += k.oy;
  s32 h = ((const s32 *)font)[2];
  const u8 *g = font + ((const u32 *)(font + 0x10))[ch];
  s32 width = *(const s32 *)g, n = width, t;
  if (!width) return 0;
  const u8 *s = g + 4;
  if ((t = k.x1 + 1 - n - x) < 0 && (n += t) <= 0) return width;
  if ((t = x - k.x0) < 0) { if ((n += t) <= 0) return width; s -= t; x -= t; }
  if ((t = k.y1 + 1 - h - y) < 0 && (h += t) <= 0) return width;
  if ((t = y - k.y0) < 0) { if ((h += t) <= 0) return width; y -= t; s -= t * width; }
  u8 *d = pix(&k, x, y);
  do {
    if (!remap) copy(d, s, n);
    else for (s32 i = 0; i < n; i++) { u8 v = remap[s[i]]; if (v != 0xff) d[i] = v; }
    s += width; d += k.pitch;
  } while (--h);
  return width;
}
/* 004753e1: draws at least one character (the first, even if NUL); returns
   the last character's result */
s32 __cdecl Font_DrawString(SurfaceClip *c, s32 x, s32 y, const u8 *font, const u8 *str, const u8 *remap) {
  s32 r;
  do { r = Font_DrawChar(c, x, y, font, *str, remap); x += r; str++; } while (*str);
  return r;
}

/* ---- surfaces (00475f70, 00475fe0; compiled C, not part of the asm) */
#define Mem_Alloc ORIG(0x00480b0b, void *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
Surface *__cdecl Surface_Create(s32 w, s32 h) {
  if (w < 1 || h < 1) return 0;
  Surface *s = Mem_Alloc(0x14);
  if (!s) return 0;
  s->pixels = Mem_Alloc(w * h);
  if (!s->pixels) { Mem_Free(s); return 0; }
  s->max_x = w - 1; s->max_y = h - 1; s->unk_0c = 0; s->unk_10 = 0;
  return s;
}
void __cdecl Surface_Free(Surface *s) { Mem_Free(s->pixels); Mem_Free(s); }

const Hook gfx2d_hooks[] = {
  {0x00470a28, (void *)Surface_PutPixel, "Surface_PutPixel"},
  {0x00470bd9, (void *)Surface_DrawLine, "Surface_DrawLine"},
  {0x00471714, (void *)Shape_Blit, "Shape_Blit"},
  {0x00471b18, (void *)Shape_BlitUnclipped, "Shape_BlitUnclipped"},
  {0x004735a8, (void *)Surface_Clear, "Surface_Clear"},
  {0x00473687, (void *)Surface_Blit, "Surface_Blit"},
  {0x00473c20, (void *)Surface_DrawEllipse, "Surface_DrawEllipse"},
  {0x00473f61, (void *)Surface_FillEllipse, "Surface_FillEllipse"},
  {0x00475218, (void *)Font_Height, "Font_Height"},
  {0x0047522b, (void *)Font_GetGlyph, "Font_GetGlyph"},
  {0x0047524e, (void *)Font_DrawChar, "Font_DrawChar"},
  {0x004753e1, (void *)Font_DrawString, "Font_DrawString"},
  {0x00475c7e, (void *)Shape_FrameSize, "Shape_FrameSize"},
  {0x00475ca0, (void *)Shape_FrameHotspot, "Shape_FrameHotspot"},
  {0x00475cc3, (void *)Shape_FrameDims, "Shape_FrameDims"},
  {0x00475cf7, (void *)Shape_FrameOrigin, "Shape_FrameOrigin"},
  {0x00475dfe, (void *)Shape_FrameCount, "Shape_FrameCount"},
  {0x00475f70, (void *)Surface_Create, "Surface_Create"},
  {0x00475fe0, (void *)Surface_Free, "Surface_Free"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: every routine against the original on twin surfaces
   (random clip windows, many partly or wholly off the surface; generated
   RLE shapes and fonts; overlapping same-surface copies). Each call's
   result and both whole arenas, guard bytes included, are compared. */
#define GW 300
#define GH 200
#define GUARD 4096
#define AREA (GW * GH)
#define ARENA (GUARD + AREA + GUARD + AREA + GUARD)
u32 g_cbrec[2048], g_cbn;
__asm__(".text\n.globl " SYM(gfx_line_rec) "\n" SYM(gfx_line_rec) ":\n"
        "movl " SYM(g_cbn) ", %ecx\n"
        "movl %edi, " SYM(g_cbrec) "(,%ecx,8)\n"
        "movl %esi, " SYM(g_cbrec) "+4(,%ecx,8)\n"
        "incl %ecx\nandl $1023, %ecx\nmovl %ecx, " SYM(g_cbn) "\nret\n");
void gfx_line_rec(void);
static u8 *g_ar[2];
static Surface g_sf[2][2];
static SurfaceClip g_cl[2][3];
static u8 g_shape[0x8000], g_font[0x10000], g_remap[256], g_table[256];
static s32 rr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static u32 g_frames;

static void make_shape(void) {
  u32 *h = (u32 *)g_shape; u32 off = 8 + 8 * 8;
  h[0] = 0; h[1] = g_frames = 8;
  for (u32 f = 0; f < 8; f++) {
    h[2 + f * 2] = off; h[3 + f * 2] = 0;
    s32 *fb = (s32 *)(g_shape + off);
    s32 w = rr(1, 90), ht = rr(1, 70), x0 = rr(-60, 20), y0 = rr(-50, 20);
    fb[0] = rng_next(); fb[1] = rng_next(); fb[2] = x0; fb[3] = y0; fb[4] = x0 + w - 1; fb[5] = y0 + ht - 1;
    if (rr(0, 30) == 0) fb[4] = x0 - 2;                 /* empty frame */
    u8 *p = g_shape + off + 0x18;
    for (s32 y = 0; y < ht; y++) {
      s32 rem = w;
      while (rem > 0 && rr(0, 12)) {
        s32 n = rr(1, rem < 127 ? rem : 127), t = rr(0, 2);
        if (t == 0) { *p++ = (u8)(n << 1); *p++ = (u8)rng_next(); }
        else if (t == 1) { *p++ = (u8)(n << 1 | 1); for (s32 i = 0; i < n; i++) *p++ = (u8)rng_next(); }
        else { *p++ = 1; *p++ = (u8)n; }
        rem -= n;
      }
      *p++ = 0;
    }
    off = (u32)(p - g_shape);
  }
}
static void make_font(void) {
  u32 *h = (u32 *)g_font; s32 ht = rr(1, 24);
  h[0] = 0; h[1] = 0; h[2] = ht; h[3] = 0;
  u32 off = 0x10 + 256 * 4;
  for (int c = 0; c < 256; c++) {
    s32 w = rr(0, 3) ? rr(1, 16) : 0;
    if (off + 4 + w * ht > sizeof g_font) w = 0;
    h[4 + c] = off; *(s32 *)(g_font + off) = w;
    for (s32 i = 0; i < w * ht; i++) g_font[off + 4 + i] = (u8)rng_next();
    off += 4 + w * ht;
  }
  for (int i = 0; i < 256; i++) { g_remap[i] = rr(0, 4) ? (u8)rng_next() : 0xff; g_table[i] = (u8)rng_next(); }
}
static void rand_clip(SurfaceClip *a, SurfaceClip *b, int s) {
  s32 x0 = rr(-80, GW), y0 = rr(-80, GH);
  a->surface = &g_sf[0][s]; b->surface = &g_sf[1][s];
  a->x0 = b->x0 = x0; a->y0 = b->y0 = y0;
  a->x1 = b->x1 = rr(0, 8) ? x0 + rr(0, GW + 80) : x0 - rr(1, 5);
  a->y1 = b->y1 = rr(0, 8) ? y0 + rr(0, GH + 80) : y0 - rr(1, 5);
}
static int same(u32 *at) { for (u32 i = 0; i < ARENA; i++) if (g_ar[0][i] != g_ar[1][i]) { *at = i; return 0; } return 1; }

static int t_gfx2d(void) {
  int bad = 0;
  static const char *names[] = {"PutPixel", "Clear", "DrawLine", "DrawLine/table", "DrawLine/callback", "DrawEllipse",
                                "FillEllipse", "Blit", "Blit/fill", "Blit/same", "Shape_Blit", "DrawChar", "DrawString",
                                "font/frame queries"};
  u32 count[14] = {0}, fails[14] = {0};
  g_ar[0] = VirtualAlloc(0, ARENA, 0x1000, 4); g_ar[1] = VirtualAlloc(0, ARENA, 0x1000, 4);
  for (int k = 0; k < 2; k++) {
    g_sf[k][0] = (Surface){g_ar[k] + GUARD, GW - 1, GH - 1, 0, 0};
    g_sf[k][1] = (Surface){g_ar[k] + GUARD + AREA + GUARD, GW - 1, GH - 1, 0, 0};
  }
  for (u32 i = 0; i < ARENA; i++) g_ar[0][i] = g_ar[1][i] = (u8)rng_next();
  for (int it = 0; it < 30000; it++) {
    if (it % 2000 == 0) { make_shape(); make_font(); }
    SurfaceClip *A = &g_cl[0][0], *B = &g_cl[1][0], *A2 = &g_cl[0][1], *B2 = &g_cl[1][1];
    rand_clip(A, B, 0);
    rand_clip(A2, B2, rr(0, 1));
    int op = rr(0, 13);
    s32 r0 = 0, r1 = 0, cmp_ret = 1;
    u32 col = rr(0, 6) ? (u32)rng_next() & 0xff : (u32)rng_next();
    switch (op) {
    case 0: { s32 x = rr(-100, 400), y = rr(-100, 300);
      r0 = ORIG(0x470a28, s32(__cdecl *)(SurfaceClip *, s32, s32, u32))(A, x, y, col); r1 = Surface_PutPixel(B, x, y, col); break; }
    case 1: r0 = ORIG(0x4735a8, s32(__cdecl *)(SurfaceClip *, u32))(A, col); r1 = Surface_Clear(B, col); break;
    case 2: case 3: case 4: {
      s32 x0 = rr(-500, 800), y0 = rr(-500, 700), x1 = rr(-500, 800), y1 = rr(-500, 700);
      if (rr(0, 3) == 0) x1 = x0; else if (rr(0, 3) == 0) y1 = y0; else if (rr(0, 5) == 0) y1 = y0 + (x1 - x0) * (rr(0, 1) ? 1 : -1);
      s32 mode = op - 2; u32 c = op == 2 ? col : op == 3 ? (u32)g_table : (u32)gfx_line_rec;
      u32 rec[2][256], n[2];
      g_cbn = 0; r0 = ORIG(0x470bd9, s32(__cdecl *)(SurfaceClip *, s32, s32, s32, s32, s32, u32))(A, x0, y0, x1, y1, mode, c);
      n[0] = g_cbn; for (int i = 0; i < 256; i++) rec[0][i] = g_cbrec[i];
      g_cbn = 0; r1 = Surface_DrawLine(B, x0, y0, x1, y1, mode, c);
      n[1] = g_cbn; for (int i = 0; i < 256; i++) rec[1][i] = g_cbrec[i];
      if (n[0] != n[1]) r1 = r0 + 1000;
      for (int i = 0; i < 256; i++) if (rec[0][i] != rec[1][i]) r1 = r0 + 2000;
      if ((x0 == x1 || y0 == y1) && r0 >= 0 && r0 < 2 && r1 < 1000) cmp_ret = 0;   /* uninitialised in the original */
      break; }
    case 5: case 6: {
      s32 x = rr(-150, 450), y = rr(-150, 350), a = rr(0, 9) ? rr(1, 200) : 0, b = rr(0, 9) ? rr(1, 150) : 0;
      u32 o = op == 5 ? 0x473c20 : 0x473f61;
      r0 = ORIG(o, s32(__cdecl *)(SurfaceClip *, s32, s32, s32, s32, u32))(A, x, y, a, b, col);
      r1 = (op == 5 ? Surface_DrawEllipse : Surface_FillEllipse)(B, x, y, a, b, col);
      if (!a || !b) cmp_ret = 0;
      break; }
    case 7: case 8: case 9: {
      s32 sx = rr(-100, 350), sy = rr(-100, 250), dx = rr(-100, 350), dy = rr(-100, 250);
      u32 c = op == 8 ? col & 0xff : 0xffffffff;
      SurfaceClip *sa = A2, *sb = B2;
      if (op == 9) {                    /* same surface, often overlapping by a few pixels */
        sa = &g_cl[0][2]; sb = &g_cl[1][2]; rand_clip(sa, sb, 0);
        if (rr(0, 1)) { *sa = *A; *sb = *B; }
        if (rr(0, 2)) { dy = sy + rr(-3, 3); dx = sx + rr(-9, 9); }
      }
      r0 = ORIG(0x473687, s32(__cdecl *)(SurfaceClip *, s32, s32, SurfaceClip *, s32, s32, u32))(sa, sx, sy, A, dx, dy, c);
      r1 = Surface_Blit(sb, sx, sy, B, dx, dy, c);
      break; }
    case 10: { s32 f = rr(0, g_frames - 1), x = rr(-100, 400), y = rr(-100, 300);
      r0 = ORIG(0x471714, s32(__cdecl *)(SurfaceClip *, const u8 *, s32, s32, s32))(A, g_shape, f, x, y);
      r1 = Shape_Blit(B, g_shape, f, x, y); break; }
    case 11: { s32 x = rr(-30, 330), y = rr(-30, 230); u32 ch = (u32)rng_next() & 0xff; const u8 *rm = rr(0, 1) ? g_remap : 0;
      r0 = ORIG(0x47524e, s32(__cdecl *)(SurfaceClip *, s32, s32, const u8 *, u32, const u8 *))(A, x, y, g_font, ch, rm);
      r1 = Font_DrawChar(B, x, y, g_font, ch, rm); break; }
    case 12: { s32 x = rr(-100, 330), y = rr(-30, 230); u8 str[24]; int n = rr(0, 20);
      for (int i = 0; i < n; i++) str[i] = (u8)rr(1, 255);
      str[n] = 0; const u8 *rm = rr(0, 1) ? g_remap : 0;
      r0 = ORIG(0x4753e1, s32(__cdecl *)(SurfaceClip *, s32, s32, const u8 *, const u8 *, const u8 *))(A, x, y, g_font, str, rm);
      r1 = Font_DrawString(B, x, y, g_font, str, rm); break; }
    default: { u32 ch = rng_next(); s32 f = rr(0, g_frames - 1);
      r0 = ORIG(0x475218, s32(__cdecl *)(const u8 *))(g_font) ^ ORIG(0x47522b, s32(__cdecl *)(const u8 *, u32))(g_font, ch) * 3 ^
           ORIG(0x475c7e, u32(__cdecl *)(const u8 *, s32))(g_shape, f) * 5 ^ ORIG(0x475ca0, u32(__cdecl *)(const u8 *, s32))(g_shape, f) * 7 ^
           ORIG(0x475cc3, u32(__cdecl *)(const u8 *, s32))(g_shape, f) * 11 ^ ORIG(0x475cf7, u32(__cdecl *)(const u8 *, s32))(g_shape, f) * 13 ^
           ORIG(0x475dfe, s32(__cdecl *)(const u8 *))(g_shape) * 17;
      r1 = Font_Height(g_font) ^ Font_GetGlyph(g_font, ch) * 3 ^ Shape_FrameSize(g_shape, f) * 5 ^ Shape_FrameHotspot(g_shape, f) * 7 ^
           Shape_FrameDims(g_shape, f) * 11 ^ Shape_FrameOrigin(g_shape, f) * 13 ^ Shape_FrameCount(g_shape) * 17;
      break; }
    }
    count[op]++;
    u32 at = 0;
    int ok = same(&at) && (!cmp_ret || r0 == r1);
    if (!ok) {
      if (fails[op]++ < 3) log_fmt("  %s (step %d): result %x/%x, first byte difference %x\n", names[op], it, r0, r1, at);
      bad++;
      for (u32 i = 0; i < ARENA; i++) g_ar[1][i] = g_ar[0][i];
    }
  }
  for (int i = 0; i < 14; i++) log_fmt("  %s: %u calls%s\n", names[i], count[i], fails[i] ? " DIFFER" : "");
  VirtualFree(g_ar[0], 0, 0x8000); VirtualFree(g_ar[1], 0, 0x8000);
  return bad;
}
const Test gfx2d_tests[] = {{"2D surface library (lines, ellipses, shapes, fonts, copies)", t_gfx2d}, {0}};
#else
const Test gfx2d_tests[] = {{0}};
#endif
