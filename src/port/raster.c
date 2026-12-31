/* Polygon fillers (WC3W.EXE 0x47d7b0-0x480950, hand-written assembly,
   cdecl), ported from the assembly.

   All of them scan-convert a convex polygon of RVert (0x18 bytes: x, y in
   pixels relative to the clip origin, then colour/u/v in 16.16) with the
   same skeleton:
   - the target is the clip box clamped to the surface, with its origin at
     (max(0,x0), max(0,y0)); w and h are its last column and row;
   - per-vertex outcodes: all vertices off one side -> nothing; any vertex
     left/right of the box -> spans are clipped (Remap and Textured always
     clip);
   - from the top vertex (the last one with the smallest y) the left edge
     walks backwards and the right edge forwards; the first edges skip
     those lying wholly above row 0 or flat; an edge going up aborts the
     whole polygon (not a first edge in FillGouraudDither, which keeps it);
     later edges count at least one row;
   - edge values start at v + 0x8000 (x: (x << 16) + 0x8000) and step by
     ((end - start) << 16) / (dy << 16) (idiv, faults like the original);
   - rows from max(miny, 0) to min(maxy, h); the last row is drawn with
     both edges stepped but their counters unchecked.
   Spans run from (left x >> 16) to (right x >> 16) after swapping the two
   ends if right <= left.

   Not called by the game, not ported: 0x47f306 (a FillRemap variant). */
#include "../port.h"
#include "../gfx.h"
#include "../win32.h"


#define Mem_Alloc ORIG(0x00480b0b, void *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define g_ColourMap ((u8 *)0x004a7824)                    /* Raster_SetColourMap's 256 bytes */

static s32 idiv64(s32 hi, u32 lo, s32 d) {                /* edx:eax / d, faults on overflow */
  __asm__ volatile("idivl %2" : "+a"(lo), "+d"(hi) : "rm"(d) : "cc");
  return (s32)lo;
}
/* the fillers' slope: (v << 16) / (n << 16) on 64 bits */
static s32 slope(s32 v, s32 n) { return idiv64(v >> 16, (u32)v << 16, (s32)((u32)n << 16)); }
/* bits 16..47 of step * (k << 16): step * k */
static s32 mulshift(s32 step, s32 k) { return (s32)(u32)((u64)((s64)step * (s32)((u32)k << 16)) >> 16); }

typedef struct Walk Walk;
typedef void (*SpanFn)(Walk *w, u8 *row, const s32 *L, const s32 *R, s32 r);
struct Walk {
  u8 *P32 origin;
  s32 pitch, w, h, k;                 /* k: rows cut off above row 0 */
  int xclip;
  const RVert *P32 base, *P32 end;
  int na;                             /* interpolants besides x */
  u8 off[2];                          /* their offsets in RVert */
  const void *P32 ctx;                    /* span data: colour, table, texture */
  s32 mode, dither;
  int keep_up;                        /* dither: a first edge going up is kept */
};
typedef struct { const RVert *P32 cur, *P32 nxt; s32 cnt; s32 val[4], stp[4]; } Edge;

static s32 attr(const RVert *v, u8 off) { return *(const s32 *)((const u8 *)v + off); }
static const RVert *step_v(const Walk *w, const RVert *v, int dir) {
  if (dir < 0) { v--; if (v < w->base) v = w->end - 1; }
  else { v++; if (v >= w->end) v = w->base; }
  return v;
}
static void edge_vals(const Walk *w, Edge *e, s32 dy) {
  const RVert *a = e->cur, *b = e->nxt;
  e->cnt = dy;
  e->stp[0] = slope((s32)((u32)(b->x - a->x) << 16), dy);
  e->val[0] = (s32)((u32)a->x << 16) + 0x8000;
  for (int i = 0; i < w->na; i++) {
    e->stp[i + 1] = slope(attr(b, w->off[i]) - attr(a, w->off[i]), dy);
    e->val[i + 1] = attr(a, w->off[i]) + 0x8000;
  }
}
static int edge_first(const Walk *w, Edge *e, int dir) {   /* e->nxt: where to start */
  for (;;) {
    e->cur = e->nxt; e->nxt = step_v(w, e->cur, dir);
    s32 sy = e->cur->y, ey = e->nxt->y;
    if (sy < 0 && ey <= 0) continue;
    s32 dy = ey - sy;
    if (!dy) continue;
    if (dy < 0 && !w->keep_up) return 0;   /* kept: its count runs negative, never 0 */
    edge_vals(w, e, dy);
    return 1;
  }
}
static int edge_next(const Walk *w, Edge *e, int dir) {
  e->cur = e->nxt; e->nxt = step_v(w, e->cur, dir);
  s32 dy = e->nxt->y - e->cur->y;
  if (dy < 0) return 0;
  edge_vals(w, e, dy ? dy : 1);
  return 1;
}
static void edge_add(const Walk *w, Edge *e) { for (int i = 0; i <= w->na; i++) e->val[i] += e->stp[i]; }

/* Sets up the target from the clip; 0 if the box is empty. */
static int target(Walk *w, const SurfaceClip *c) {
  const Surface *s = c->surface;
  w->pitch = s->max_x + 1;
  s32 x0 = c->x0 > 0 ? c->x0 : 0, y0 = c->y0 > 0 ? c->y0 : 0;
  w->w = (s->max_x < c->x1 ? s->max_x : c->x1) - x0;
  if (w->w < 0) return 0;
  w->h = (s->max_y < c->y1 ? s->max_y : c->y1) - y0;
  if (w->h < 0) return 0;
  w->origin = s->pixels + (u32)y0 * (u32)w->pitch + x0;
  return 1;
}

static void walk(Walk *w, s32 n, const RVert *v, SpanFn fn) {
  w->base = v; w->end = v + n;
  u32 andc = 0xf, orx = 0;
  s32 miny = 0x7fff, maxy = -0x8000;
  const RVert *top = v, *p = v;
  do {
    u32 code = ((u32)p->x >> 31) << 1 | (u32)(w->w - p->x) >> 31;
    orx |= code;
    code = code << 2 | ((u32)p->y >> 31) << 1 | (u32)(w->h - p->y) >> 31;
    if (p->y <= miny) { miny = p->y; top = p; }
    if (p->y >= maxy) maxy = p->y;
    andc &= code;
  } while (++p != w->end);
  if (andc || maxy == miny) return;
  w->xclip = orx != 0;
  Edge L = {.nxt = top}, R = {.nxt = top};
  if (!edge_first(w, &L, -1) || !edge_first(w, &R, 1)) return;
  s32 rows = w->h - miny;
  if (maxy - w->h <= 0) rows += maxy - w->h;
  s32 y = miny;
  w->k = 0;
  if (y < 0) {
    w->k = -y;
    rows += y;
    y = 0;
    Edge *es[2] = {&L, &R};
    for (int j = 0; j < 2; j++) {
      s32 c = -es[j]->cur->y;
      es[j]->cnt -= c;
      for (int i = 0; i <= w->na; i++) es[j]->val[i] += mulshift(es[j]->stp[i], c);
    }
  }
  u8 *row = w->origin + (u32)y * (u32)w->pitch;
  for (s32 r = 0;; r++) {
    fn(w, row, L.val, R.val, r);
    row += w->pitch;
    if (--rows < 0) return;
    if (!rows) { edge_add(w, &L); edge_add(w, &R); continue; }
    if (--L.cnt == 0) { if (!edge_next(w, &L, -1)) return; }
    else edge_add(w, &L);
    if (--R.cnt == 0) { if (!edge_next(w, &R, 1)) return; }
    else edge_add(w, &R);
  }
}

/* span ends after the swap; 0 if the span lies outside a clipped target */
static int ends(const Walk *w, const s32 **L, const s32 **R, s32 *x0, s32 *x1, int clip) {
  if ((*R)[0] <= (*L)[0]) { const s32 *t = *L; *L = *R; *R = t; }
  *x0 = (*L)[0] >> 16; *x1 = (*R)[0] >> 16;
  return !clip || (*x0 <= w->w && *x1 >= 0);
}

/* ---- FillFlat: one colour, (v[0].c + 0x8000) >> 16 */
static void span_flat(Walk *w, u8 *row, const s32 *L, const s32 *R, s32 r) {
  s32 x0, x1;
  (void)r;
  if (!ends(w, &L, &R, &x0, &x1, w->xclip)) return;
  s32 n = x1 - x0 + 1;
  u8 *d = row + x0;
  if (w->xclip) {
    if (x0 < 0) { d -= x0; n += x0; }
    if (x1 > w->w) n -= x1 - w->w;
  }
  u8 col = (u8)(u32)w->ctx;
  while (n-- > 0) *d++ = col;
}
void __cdecl Raster_FillFlat(SurfaceClip *c, s32 n, const RVert *v) {
  Walk w = {.na = 0};
  if (!target(&w, c)) return;
  w.ctx = (const void *)(u32)(u8)((u32)(v->c + 0x8000) >> 16);
  walk(&w, n, v, span_flat);
}

/* ---- FillGouraud: colour (16.16) along the span, 8 bits kept */
static void span_gouraud(Walk *w, u8 *row, const s32 *L, const s32 *R, s32 r) {
  s32 x0, x1;
  (void)r;
  if (!ends(w, &L, &R, &x0, &x1, w->xclip)) return;
  s32 len = x1 - x0, n = len + 1, cl = L[1], dc = 0;
  if (len) dc = slope(R[1] - cl, len);
  u8 *d = row + x0;
  if (w->xclip) {
    if (x0 < 0) { d -= x0; n += x0; cl += mulshift(dc, -x0); }
    if (x1 > w->w) n -= x1 - w->w;
  }
  for (s32 i = 0; i < n; i++) d[i] = (u8)((u32)(cl + i * dc) >> 16);
}
void __cdecl Raster_FillGouraud(SurfaceClip *c, s32 n, const RVert *v) {
  Walk w = {.na = 1, .off = {8}};
  if (!target(&w, c)) return;
  walk(&w, n, v, span_gouraud);
}

/* ---- FillGouraudDither: two colour ramps offset by 0 and `dither`,
   alternating along the span (even pixels from the first) and swapping
   every row; each ramp steps once per pixel pair. Rows cut off above the
   box count for the alternation. */
static void span_dither(Walk *w, u8 *row, const s32 *L, const s32 *R, s32 r) {
  s32 x0, x1;
  if (!ends(w, &L, &R, &x0, &x1, w->xclip)) return;
  s32 len = x1 - x0, n = len + 1, cl = L[1], dc = 0, k = 0;
  if (len) { s32 pairs = len >> 1; dc = slope(R[1] - cl, pairs ? pairs : 1); }
  u8 *d = row + x0;
  if (w->xclip) {
    if (x0 < 0) { k = -x0; d += k; n -= k; cl += mulshift(dc, k >> 1); }
    if (x1 > w->w) n -= x1 - w->w;
  }
  int swap = (w->k + r) & 1;
  s32 d0 = swap ? 0 : w->dither, d1 = swap ? w->dither : 0;
  for (s32 j = 0; j < n; j++) {
    s32 i = k + j;
    d[j] = (u8)((u32)(cl + ((i & 1) ? d1 : d0) + ((i >> 1) - (k >> 1)) * dc) >> 16);
  }
}
void __cdecl Raster_FillGouraudDither(SurfaceClip *c, s32 dither, s32 n, const RVert *v) {
  Walk w = {.na = 1, .off = {8}, .dither = dither, .keep_up = 1};
  if (!target(&w, c)) return;
  walk(&w, n, v, span_dither);
}

/* ---- FillRemap: each covered pixel replaced by table[pixel] */
static void span_remap(Walk *w, u8 *row, const s32 *L, const s32 *R, s32 r) {
  s32 x0, x1;
  (void)r;
  if (!ends(w, &L, &R, &x0, &x1, 1)) return;
  if (x1 != x0) {
    if (x0 < 0) x0 = 0;
    if (x1 > w->w) x1 = w->w;
  }
  const u8 *t = w->ctx;
  for (u8 *d = row + x0, *e = row + x1; d <= e; d++) *d = t[*d];
}
void __cdecl Raster_FillRemap(SurfaceClip *c, s32 n, const RVert *v, const u8 *table) {
  Walk w = {.na = 0, .ctx = table};
  if (!target(&w, c)) return;
  walk(&w, n, v, span_remap);
}

/* ---- FillTextured: affine u,v (16.16) from a Surface texture. The texel
   pointer steps by one of four offsets picked by the carries out of the
   u and v fractions (magnitudes, complemented for negative steps); the v
   step is pitch * dv's integer part on 16 bits, as the original's
   `imul dx`. mode 0: texel, 1: colour map, 2: texel with 0xff clear,
   3: colour map with 0xff (mapped) clear. One-pixel spans reuse the last
   span's steps (only past their pixel). */
static s32 g_tstep[4], g_du, g_dv, g_ul;
static void span_tex(Walk *w, u8 *row, const s32 *L, const s32 *R, s32 r) {
  s32 x0, x1;
  (void)r;
  if (!ends(w, &L, &R, &x0, &x1, 1)) return;
  const Surface *t = w->ctx;
  s32 tp = t->max_x + 1, vl = L[2];
  g_ul = L[1];
  if (x1 != x0) {
    s32 len = x1 - x0;
    g_du = slope(R[1] - L[1], len);
    u32 lo = (u32)g_du & 0xffff, ui = ((u32)g_du >> 16) & 0xffff;
    s32 uc = 1;
    if (ui & 0x8000) { ui |= 0xffff0000u; uc = -1; if (lo) ui++; }
    uc += (s32)ui;
    g_dv = slope(R[2] - vl, len);
    lo = (u32)g_dv & 0xffff;
    u32 vi = ((u32)g_dv >> 16) & 0xffff;
    s32 vc = tp;
    if (vi & 0x8000) { vc = -tp; if (lo) vi++; }
    s32 vs = (s16)(u16)((u32)tp * vi);
    g_tstep[0] = (s32)ui + vs; g_tstep[1] = g_tstep[0] + vc;
    g_tstep[2] = uc + vs; g_tstep[3] = g_tstep[2] + vc;
    if (x0 < 0) { s32 k = -x0; x0 = 0; g_ul += mulshift(g_du, k); vl += mulshift(g_dv, k); }
    if (x1 > w->w) x1 = w->w;
  }
  const u8 *s = t->pixels + ((u32)vl >> 16) * (u32)tp + ((u32)g_ul >> 16);
  u32 uf = (u32)g_ul, du = (u32)g_du, vf = (u32)vl, dv = (u32)g_dv;
  if ((s32)du < 0) { du = -du; uf = ~uf; }
  if ((s32)dv < 0) { dv = -dv; vf = ~vf; }
  uf <<= 16; du <<= 16; vf <<= 16; dv <<= 16;
  u8 *d = row + x0;
  for (s32 n = x1 - x0 + 1; n > 0; n--, d++) {
    u8 px = *s;
    switch (w->mode) {
    case 0: *d = px; break;
    case 1: *d = g_ColourMap[px]; break;
    case 2: if (px != 0xff) *d = px; break;
    default: px = g_ColourMap[px]; if (px != 0xff) *d = px; break;
    }
    u32 a = uf + du, b = vf + dv;
    s += g_tstep[(a < uf) << 1 | (b < vf)];
    uf = a; vf = b;
  }
}
void __cdecl Raster_FillTextured(SurfaceClip *c, s32 n, const RVert *v, const Surface *tex, s32 mode) {
  Walk w = {.na = 2, .off = {0xc, 0x10}, .ctx = tex, .mode = mode};
  if (!target(&w, c)) return;
  walk(&w, n, v, span_tex);
}

void __cdecl Raster_SetColourMap(const u8 *map) { for (int i = 0; i < 256; i++) g_ColourMap[i] = map[i]; }

/* 0x476000 / 0x476070: a heap-allocated clip box; none if either side is
   empty. */
SurfaceClip *__cdecl SurfaceClip_Create(Surface *s, s32 x0, s32 y0, s32 x1, s32 y1) {
  u32 dx = (u32)x1 - (u32)x0, sx = (u32)((s32)dx >> 31), dy = (u32)y1 - (u32)y0, sy = (u32)((s32)dy >> 31);
  if ((s32)((dx ^ sx) - sx) < 1 || (s32)((dy ^ sy) - sy) < 1) return 0;   /* wraps: |INT_MIN| < 1 */
  SurfaceClip *c = Mem_Alloc(sizeof *c);
  if (!c) return 0;
  c->surface = s; c->x0 = x0; c->y0 = y0; c->x1 = x1; c->y1 = y1;
  return c;
}
void __cdecl SurfaceClip_Free(SurfaceClip *c) { Mem_Free(c); }

/* ---- Raster_ClipAndDrawPoly (0x47cf88): Sutherland-Hodgman against the
   raw clip box (right, top, left, bottom, each pass only if some vertex is
   outside that side), then the span routine for `mode` from the table at
   0x476080 draws the result from globals. Passes alternate between the
   caller's array (which may be written past n) and the buffer at
   0x4a75c8; a new vertex gets the box coordinate, the other coordinate and
   only the fields the mode uses (u/v for 0x400, w for 0x600, colour for
   the shaded modes), the rest keeping what the slot held. Its parameter
   t = (bound - cur) / (prev - cur) is a 2.30 fraction rounded half up, and
   each field is cur + round((prev - cur) * t). */
#define g_ClipBuf ((RVert *)0x004a75c8)
#define g_RasterPitch GLOBAL(0x004a74c4, s32)
#define g_RasterPixels GLOBAL(0x004a74cc, u8 *P32)
#define g_RasterVerts GLOBAL(0x004a74d0, RVert *P32)
#define g_RasterVertsEnd GLOBAL(0x004a74d4, RVert *P32)
#define g_RasterArg5 GLOBAL(0x004a7554, s32)
#define g_RasterArg6 GLOBAL(0x004a75bc, s32)
#define g_RasterArg7 GLOBAL(0x004a75c0, s32)
#define g_RasterArg8 GLOBAL(0x004a75c4, s32)
#define g_ClipUV GLOBAL(0x004a7748, u32)
#define g_ClipW GLOBAL(0x004a774c, u32)
#define g_ClipColour GLOBAL(0x004a7750, u32)
#define g_SpanTable ((void *P32 *)0x00476080)

static s32 clip_t(s32 num, s32 den) {
  int neg = 0;
  u32 n = (u32)num, d = (u32)den, q, r;
  if (num < 0) { neg++; n = -n; }
  if (den < 0) { neg--; d = -d; }
  u32 hi = (u32)((s32)n >> 2), lo = n << 30;
  __asm__ volatile("divl %4" : "=a"(q), "=d"(r) : "a"(lo), "d"(hi), "rm"(d) : "cc");
  if ((d >> 1) + (d & 1) - 1 < r) q++;
  return neg ? -(s32)q : (s32)q;
}
static s32 lerp(s32 prev, s32 cur, s32 t) { return cur + (s32)(u32)((u64)((s64)(prev - cur) * t + 0x20000000) >> 30); }

static s32 clip_pass(const RVert *in, s32 n, RVert *out, int axis, s32 bound, int keep_le) {
  const RVert *prev = in + n - 1, *cur = in;
  s32 m = 0;
  for (s32 i = 0; i < n; i++, prev = cur, cur++) {
    s32 pv = axis ? prev->y : prev->x, cv = axis ? cur->y : cur->x;
    int pin = keep_le ? pv <= bound : pv >= bound, cin = keep_le ? cv <= bound : cv >= bound;
    if (pin) out[m++] = *prev;
    if (pin == cin) continue;
    s32 t = clip_t(bound - cv, pv - cv);
    RVert *o = &out[m++];
    if (axis) { o->y = bound; o->x = lerp(prev->x, cur->x, t); }
    else { o->x = bound; o->y = lerp(prev->y, cur->y, t); }
    if (g_ClipUV) { o->u = lerp(prev->u, cur->u, t); o->v = lerp(prev->v, cur->v, t); }
    if (g_ClipW) o->w = lerp(prev->w, cur->w, t);
    if (g_ClipColour) o->c = lerp(prev->c, cur->c, t);
  }
  return m;
}

static void *g_spanfn;
static void call_span(void *fn) {     /* the original span routines keep no registers */
  g_spanfn = fn;
#if defined(__x86_64__)   /* (an unported span routine: the trap in the original's code) */
  ((void (*)(void))fn)();
#else
  __asm__ volatile("pushl %%ebp\n\tcalll *%0\n\tpopl %%ebp" : : "m"(g_spanfn) : "eax", "ebx", "ecx", "edx", "esi", "edi", "memory", "cc");
#endif
}


/* ---- span routines behind Raster_ClipAndDrawPoly (table 0x476080, only
   modes 0x080, 0x300, 0x601 and 0x681 are used). They take the polygon
   from g_RasterVerts..End, already clipped, and share a simpler walker:
   top vertex = last with the smallest y; both first edges skip flat ones
   only (an upward one is kept, its count never reaching 0); x starts at
   (x << 16) + 0x8000, other values as stored; rows miny..maxy, the last
   one with both edges stepped unchecked; g_RasterPixels is advanced to
   the current row (miny * pitch, then a pitch per row) and left there. */
typedef struct WalkB WalkB;
typedef void (*SpanB)(WalkB *w, u8 *row, const s32 *L, const s32 *R, s32 r);
struct WalkB { int na; u8 off[3]; int map; };
static void edgeB_vals(const WalkB *w, Edge *e, s32 dy) {
  const RVert *a = e->cur, *b = e->nxt;
  e->cnt = dy;
  e->stp[0] = slope((s32)((u32)(b->x - a->x) << 16), dy);
  e->val[0] = (s32)((u32)a->x << 16) + 0x8000;
  for (int i = 0; i < w->na; i++) {
    e->stp[i + 1] = slope(attr(b, w->off[i]) - attr(a, w->off[i]), dy);
    e->val[i + 1] = attr(a, w->off[i]);
  }
}
static const RVert *stepB(const RVert *v, int dir) {
  if (dir < 0) { v--; if (v < g_RasterVerts) v = g_RasterVertsEnd - 1; }
  else { v++; if (v >= g_RasterVertsEnd) v = g_RasterVerts; }
  return v;
}
static int edgeB_next(const WalkB *w, Edge *e, int dir) {
  e->cur = e->nxt; e->nxt = stepB(e->cur, dir);
  s32 dy = e->nxt->y - e->cur->y;
  if (dy < 0) return 0;
  edgeB_vals(w, e, dy ? dy : 1);
  return 1;
}
static void edgeB_add(const WalkB *w, Edge *e) { for (int i = 0; i <= w->na; i++) e->val[i] += e->stp[i]; }
static void walkB(WalkB *w, SpanB fn) {
  const RVert *p = g_RasterVerts, *top = p;
  s32 miny = 0x7fffffff, maxy = (s32)0x80000000;
  do {
    if (p->y <= miny) { miny = p->y; top = p; }
    if (p->y >= maxy) maxy = p->y;
  } while (++p != g_RasterVertsEnd);
  s32 rows = maxy - miny;
  if (!rows) return;
  Edge L = {.nxt = top}, R = {.nxt = top};
  Edge *es[2] = {&L, &R};
  for (int j = 0; j < 2; j++) {
    s32 dy;
    do { es[j]->cur = es[j]->nxt; es[j]->nxt = stepB(es[j]->cur, j ? 1 : -1); dy = es[j]->nxt->y - es[j]->cur->y; } while (!dy);
    edgeB_vals(w, es[j], dy);
  }
  s32 pitch = g_RasterPitch;
  g_RasterPixels += (u32)miny * (u32)pitch;
  for (s32 r = 0;; r++) {
    fn(w, g_RasterPixels, L.val, R.val, r);
    g_RasterPixels += pitch;
    if (--rows < 0) return;
    if (!rows) { edgeB_add(w, &L); edgeB_add(w, &R); continue; }
    if (--L.cnt == 0) { if (!edgeB_next(w, &L, -1)) return; }
    else edgeB_add(w, &L);
    if (--R.cnt == 0) { if (!edgeB_next(w, &R, 1)) return; }
    else edgeB_add(w, &R);
  }
}
static void endsB(const s32 **L, const s32 **R, s32 *x0, s32 *x1) {
  if ((*R)[0] <= (*L)[0]) { const s32 *t = *L; *L = *R; *R = t; }
  *x0 = (*L)[0] >> 16; *x1 = (*R)[0] >> 16;
}

/* 0x300: dithered Gouraud, two ramps offset by the pair at 0x4a74b4
   (0x8000, 0: set only by the uncalled 0x47cef9), swapped every row */
#define g_SpanDither ((const s32 *)0x004a74b4)
static void span_300(WalkB *w, u8 *row, const s32 *L, const s32 *R, s32 r) {
  s32 x0, x1;
  endsB(&L, &R, &x0, &x1);
  s32 len = x1 - x0, cl = L[1], dc = 0;
  if (len) { s32 pairs = len >> 1; dc = slope(R[1] - cl, pairs ? pairs : 1); }
  s32 d0 = g_SpanDither[r & 1], d1 = g_SpanDither[~r & 1];
  u8 *d = row + x0;
  for (s32 i = 0; i <= len; i++) d[i] = (u8)((u32)(cl + ((i & 1) ? d1 : d0) + (i >> 1) * dc) >> 16);
}
/* 0x080: each pixel through the table in argument 7 */
static void span_080(WalkB *w, u8 *row, const s32 *L, const s32 *R, s32 r) {
  s32 x0, x1;
  endsB(&L, &R, &x0, &x1);
  const u8 *t = (const u8 *)g_RasterArg7;
  for (u8 *d = row + x0, *e = row + x1; d <= e; d++) *d = t[*d];
}


/* 0x601 / 0x681: perspective-correct texture. u/w, v/w and w (fields u,
   v, w) step linearly along the span in 16-pixel segments (slopes over
   the pixel count, times 16); at each segment end the texel coordinates
   are (value << 30) / w, and inside it they step affinely (16.16) from
   where the last segment's stepping left them. A final partial segment
   aims at the right end's own values. The texel is row[v][u] with the row
   table at *argument 6 (the original patches it into its code); 0xff is
   clear. 0x681 maps each texel through the table in argument 7 first. */
static s32 persp(s32 a, s32 w) { return idiv64(a >> 2, (u32)a << 30, w); }
static void persp_run(u8 *d, s32 n, s32 *u, s32 *v, s32 du, s32 dv, u32 rows, const u8 *map) {
  u32 ui = (u32)*u >> 16, uf = (u32)*u << 16, vi = (u32)*v >> 16, vf = (u32)*v << 16;
  u32 duf = (u32)du << 16, dui = (u32)(du >> 16), dvf = (u32)dv << 16, dvi = (u32)(dv >> 16);
  for (s32 i = 0; i < n; i++) {
    u32 rp = *(const u32 *)(rows + vi * 4);
    u32 t = vf + dvf;
    u8 px = *(const u8 *)(ui + rp);
    vi += dvi + (t < vf); vf = t;
    if (map) px = map[px];
    if (px != 0xff) d[i] = px;
    t = uf + duf;
    ui += dui + (t < uf); uf = t;
  }
  *u = (s32)(ui << 16 | uf >> 16); *v = (s32)(vi << 16 | vf >> 16);
}
static void span_persp(WalkB *w, u8 *row, const s32 *L, const s32 *R, s32 r) {
  s32 x0, x1;
  endsB(&L, &R, &x0, &x1);
  s32 count = x1 - x0 + 1;
  s32 U = L[1], V = L[2], W = L[3];
  s32 du = slope(R[1] - U, count) << 4, dv = slope(R[2] - V, count) << 4, dw = slope(R[3] - W, count) << 4;
  s32 u = persp(U, W), v = persp(V, W);
  u32 rows = *(const u32 *)g_RasterArg6;
  const u8 *map = w->map ? (const u8 *)g_RasterArg7 : 0;
  u8 *d = row + x0;
  for (u32 segs = (u32)count >> 4; segs; segs--, d += 16) {
    U += du; V += dv; W += dw;
    s32 sv = (persp(V, W) - v) >> 4;
    s32 su = (persp(U, W) - u) >> 4;
    persp_run(d, 16, &u, &v, su, sv, rows, map);
  }
  s32 rem = count & 15;
  if (rem) {
    s32 su = slope(persp(R[1], R[3]) - u, rem);
    s32 sv = slope(persp(R[2], R[3]) - v, rem);
    persp_run(d, rem, &u, &v, su, sv, rows, map);
  }
}

void __cdecl Raster_ClipAndDrawPoly(SurfaceClip *c, RVert *v, s32 n, u32 mode, s32 a5, s32 a6, s32 a7, s32 a8) {
  s32 bound[4] = {c->x1, c->y0, c->x0, c->y1};          /* right, top, left, bottom */
  g_RasterPitch = c->surface->max_x + 1;
  g_RasterPixels = c->surface->pixels;
  u32 code = 0;
  s32 i = 0;
  do {
    const RVert *p = &v[i];
    code |= (u32)(bound[0] - p->x) >> 31 << 3 | (u32)(p->x - bound[2]) >> 31 << 2 |
            (u32)(bound[3] - p->y) >> 31 << 1 | (u32)(p->y - bound[1]) >> 31;
  } while (++i != n);
  RVert *in = v;
  if (code) {
    g_ClipUV = mode & 0x400;
    g_ClipW = (mode & 0x600) == 0x600;
    u32 sh = mode & 0x1c0, lo = mode & 7;
    g_ClipColour = sh == 0x40 || sh == 0xc0 || sh == 0x100 || lo == 7 || lo == 4;
    static const u8 bit[4] = {8, 1, 4, 2}, axis[4] = {0, 1, 0, 1}, le[4] = {1, 0, 0, 1};
    for (int k = 0; k < 4; k++) {
      if (!(code & bit[k])) continue;
      RVert *out = in == v ? g_ClipBuf : v;
      n = clip_pass(in, n, out, axis[k], bound[k], le[k]);
      if (!n) return;
      in = out;
    }
  }
  if (n < 3) return;
  g_RasterVerts = in; g_RasterVertsEnd = in + n;
  g_RasterArg6 = a6; g_RasterArg7 = a7; g_RasterArg8 = a8; g_RasterArg5 = a5;
  switch (mode) {
  case 0x300: { WalkB w = {.na = 1, .off = {8}}; walkB(&w, span_300); break; }
  case 0x080: { WalkB w = {.na = 0}; walkB(&w, span_080); break; }
  case 0x601: { WalkB w = {.na = 3, .off = {0xc, 0x10, 0x14}}; walkB(&w, span_persp); break; }
  case 0x681: { WalkB w = {.na = 3, .off = {0xc, 0x10, 0x14}, .map = 1}; walkB(&w, span_persp); break; }
  default: { void *fn = g_SpanTable[mode]; if (fn) call_span(fn); }
  }
}

const Hook raster_hooks[] = {
  {0x0047cf88, (void *)Raster_ClipAndDrawPoly, "Raster_ClipAndDrawPoly"},
  {0x00476000, (void *)SurfaceClip_Create, "SurfaceClip_Create"},
  {0x00476070, (void *)SurfaceClip_Free, "SurfaceClip_Free"},
  {0x0047d7b0, (void *)Raster_FillFlat, "Raster_FillFlat"},
  {0x0047dc76, (void *)Raster_FillGouraud, "Raster_FillGouraud"},
  {0x0047e4da, (void *)Raster_FillGouraudDither, "Raster_FillGouraudDither"},
  {0x0047ed98, (void *)Raster_FillRemap, "Raster_FillRemap"},
  {0x0047fbd0, (void *)Raster_SetColourMap, "Raster_SetColourMap"},
  {0x0047fbf0, (void *)Raster_FillTextured, "Raster_FillTextured"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test: each filler against the original on twin 320x200
   surfaces (guarded) with random clip boxes and polygons: mostly convex
   ones in either winding, some arbitrary vertex lists (the abort paths),
   coordinates up to 150 pixels outside the surface. The texture sits in
   the middle of a larger buffer so stray texel reads stay in memory. */
#define RW 320
#define RH 200
#define GUARD 4096
#define ARENA (RW * RH + 2 * GUARD)
static u8 g_rar[2][ARENA], g_rtexbuf[3 * 256 * 256], g_rtab[256], g_rmap[256];
static s32 rr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 g_lastd;
static void make_poly(RVert *v, s32 n) {
  s32 cx = rr(-100, RW + 100), cy = rr(-100, RH + 100), rad = rr(1, rr(0, 3) ? 120 : 400);
  int arbitrary = rr(0, 9) == 0, rev = rr(0, 1);
  s32 ang[8];
  for (s32 i = 0; i < n; i++) ang[i] = rr(0, 1023);
  for (s32 i = 0; i < n; i++)               /* sort angles: a convex-ish fan */
    for (s32 j = i + 1; j < n; j++)
      if (ang[j] < ang[i]) { s32 t = ang[i]; ang[i] = ang[j]; ang[j] = t; }
  static const s16 sn[16] = {0, 98, 181, 237, 256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98};
  for (s32 i = 0; i < n; i++) {
    s32 a = rev ? ang[n - 1 - i] : ang[i], q = a >> 6;
    RVert *p = &v[i];
    if (arbitrary) { p->x = rr(-150, RW + 150); p->y = rr(-150, RH + 150); }
    else { p->x = cx + sn[q] * rad / 256; p->y = cy + sn[(q + 4) & 15] * rad / 256; }
    p->c = rr(0, 1) ? rr(0, 255 << 16) : (s32)rng_next();
    p->u = rr(0, 255 << 16); p->v = rr(0, 255 << 16); p->w = (s32)rng_next();
    if (rr(0, 7) == 0 && i) p->y = v[i - 1].y;       /* flat edges */
  }
}
static int t_raster(void) {
  static const char *names[] = {"FillFlat", "FillGouraud", "FillGouraudDither", "FillRemap", "FillTextured",
                                "SetColourMap", "SurfaceClip_Create"};
  u32 count[7] = {0}, fails[7] = {0};
  int bad = 0;
  Surface sf[2], tex = {g_rtexbuf + 256 * 256, 255, 255, 0, 0};
  SurfaceClip cl[2];
  for (u32 i = 0; i < sizeof g_rtexbuf; i++) g_rtexbuf[i] = (u8)(rr(0, 7) ? rng_next() : 0xff);
  for (int i = 0; i < 256; i++) { g_rtab[i] = (u8)rng_next(); g_rmap[i] = (u8)(rr(0, 7) ? rng_next() : 0xff); }
  u8 savemap[256];
  for (int i = 0; i < 256; i++) savemap[i] = g_ColourMap[i];
  for (int s = 0; s < 2; s++) {
    for (u32 i = 0; i < ARENA; i++) g_rar[s][i] = (u8)i;
    sf[s] = (Surface){g_rar[s] + GUARD, RW - 1, RH - 1, 0, 0};
  }
  for (int it = 0; it < 40000; it++) {
    int op = rr(0, 6);
    RVert v[2][8];
    s32 n = rr(0, 15) ? rr(3, 8) : rr(1, 2);
    make_poly(v[0], n);
    for (s32 i = 0; i < n; i++) v[1][i] = v[0][i];
    SurfaceClip c = {&sf[0], rr(-50, RW), rr(-50, RH), rr(-10, RW + 50), rr(-10, RH + 50)};
    if (rr(0, 3) == 0) { c.x0 = rr(-5, 5); c.y0 = rr(-5, 5); c.x1 = RW + rr(-5, 5); c.y1 = RH + rr(-5, 5); }
    cl[0] = c; cl[1] = c; cl[1].surface = &sf[1];
    s32 r0 = 0, r1 = 0;
    switch (op) {
    case 0: ORIG(0x47d7b0, void(__cdecl *)(SurfaceClip *, s32, RVert *))(&cl[0], n, v[0]); Raster_FillFlat(&cl[1], n, v[1]); break;
    case 1: ORIG(0x47dc76, void(__cdecl *)(SurfaceClip *, s32, RVert *))(&cl[0], n, v[0]); Raster_FillGouraud(&cl[1], n, v[1]); break;
    case 2: { s32 d = rr(0, 1) ? 0x5398 : rr(-0x20000, 0x20000); r0 = r1 = 0; g_lastd = d;
      ORIG(0x47e4da, void(__cdecl *)(SurfaceClip *, s32, s32, RVert *))(&cl[0], d, n, v[0]); Raster_FillGouraudDither(&cl[1], d, n, v[1]); break; }
    case 3: ORIG(0x47ed98, void(__cdecl *)(SurfaceClip *, s32, RVert *, u8 *))(&cl[0], n, v[0], g_rtab); Raster_FillRemap(&cl[1], n, v[1], g_rtab); break;
    case 4: { s32 m = rr(0, 3);
      Raster_SetColourMap(g_rmap);
      ORIG(0x47fbf0, void(__cdecl *)(SurfaceClip *, s32, RVert *, Surface *, s32))(&cl[0], n, v[0], &tex, m);
      Raster_FillTextured(&cl[1], n, v[1], &tex, m); break; }
    case 5: { u8 m[256], a[256];
      for (int i = 0; i < 256; i++) m[i] = (u8)rng_next();
      ORIG(0x47fbd0, void(__cdecl *)(const u8 *))(m);
      for (int i = 0; i < 256; i++) a[i] = g_ColourMap[i];
      for (int i = 0; i < 256; i++) g_ColourMap[i] = 0;
      Raster_SetColourMap(m);
      for (int i = 0; i < 256; i++) if (a[i] != g_ColourMap[i]) r1 = 1;
      break; }
    case 6: { s32 a = rr(-3, 3), b = rr(-3, 3), x = rr(-3, 3), y = rr(-3, 3);
      if (!rr(0, 7)) x = a + (s32)0x80000000u;
      SurfaceClip *p0 = ORIG(0x476000, SurfaceClip *(__cdecl *)(Surface *, s32, s32, s32, s32))(&sf[0], a, b, x, y);
      SurfaceClip *p1 = SurfaceClip_Create(&sf[0], a, b, x, y);
      if (!p0 != !p1 || (p0 && (p0->surface != p1->surface || p0->x0 != p1->x0 || p0->y0 != p1->y0 ||
                                 p0->x1 != p1->x1 || p0->y1 != p1->y1))) {
        r1 = 1;
      }
      if (p0) ORIG(0x476070, void(__cdecl *)(SurfaceClip *))(p0);
      if (p1) SurfaceClip_Free(p1);
      break; }
    }
    count[op]++;
    u32 at = 0;
    int same = 1;
    for (u32 i = 0; i < ARENA; i++) if (g_rar[0][i] != g_rar[1][i]) { at = i; same = 0; break; }
    for (s32 i = 0; i < n * 6; i++) if (((s32 *)v[0])[i] != ((s32 *)v[1])[i]) same = 0;
    if (r0 != r1 || !same) {
      if (fails[op]++ < 3) {
        log_fmt("  %s step %d: n %d clip %d,%d-%d,%d", names[op], it, n, c.x0, c.y0, c.x1, c.y1);
        if (!same) {
          log_fmt(" pixel %d,%d: %x/%x d %x\n   ", (s32)(at - GUARD) % RW, ((s32)at - GUARD) / RW, g_rar[0][at], g_rar[1][at], g_lastd);
          for (s32 q = -4; q <= 6; q++) log_fmt(" %x/%x", g_rar[0][at + q], g_rar[1][at + q]);
        }
        log_fmt("\n");
        for (s32 i = 0; i < n; i++) log_fmt("    v %d %d c %x u %x v %x\n", v[0][i].x, v[0][i].y, v[0][i].c, v[0][i].u, v[0][i].v);
      }
      bad++;
      for (u32 i = 0; i < ARENA; i++) g_rar[1][i] = g_rar[0][i];
    }
    if (rr(0, 63) == 0) for (int s = 0; s < 2; s++) for (u32 i = 0; i < ARENA; i++) g_rar[s][i] = (u8)(i * 7);
  }
  for (int i = 0; i < 256; i++) g_ColourMap[i] = savemap[i];
  for (int i = 0; i < 7; i++) log_fmt("  %s: %u calls%s\n", names[i], count[i], fails[i] ? " DIFFER" : "");
  return bad;
}

/* ClipAndDrawPoly: twin surfaces as above, clip boxes inside the surface
   (the spans draw in surface coordinates); the caller's array (written
   past n), the buffer at 0x4a75c8 and g_RasterPixels are compared too.
   Arbitrary vertex lists only up to 4 vertices: longer non-convex ones can
   overflow 0x4a75c8 in the original as well. */
static int t_clipdraw(void) {
  static const u32 modes[] = {0x300, 0x080, 0x601, 0x681, 0x001};
  static const char *names[] = {"mode 300", "mode 080", "mode 601", "mode 681", "mode 001 (none)"};
  u32 count[5] = {0}, fails[5] = {0};
  static u32 rowtab[1024], rowbase;
  for (int i = 0; i < 1024; i++) rowtab[i] = (u32)(g_rtexbuf + 256 * 256 + (i - 512) * 64);
  rowbase = (u32)&rowtab[512];
  for (u32 i = 0; i < sizeof g_rtexbuf; i++) g_rtexbuf[i] = (u8)(rr(0, 7) ? rng_next() : 0xff);
  for (int i = 0; i < 256; i++) g_rmap[i] = (u8)(rr(0, 7) ? rng_next() : 0xff);
  int bad = 0;
  DWORD old;
  VirtualProtect((void *)0x476080, 0x772e, PAGE_EXECUTE_READWRITE, &old);   /* App_MakeRasterCodeWritable */
  Surface sf[2];
  static RVert va[2][64], buf0[16], bufsave[16];
  for (int s = 0; s < 2; s++) {
    for (u32 i = 0; i < ARENA; i++) g_rar[s][i] = (u8)i;
    sf[s] = (Surface){g_rar[s] + GUARD, RW - 1, RH - 1, 0, 0};
  }
  for (int i = 0; i < 256; i++) g_rtab[i] = (u8)rng_next();
  for (int i = 0; i < 16; i++) bufsave[i] = g_ClipBuf[i];
  for (int it = 0; it < 30000; it++) {
    int mi = rr(0, 19) ? rr(0, 3) : 4;
    u32 mode = modes[mi];
    s32 n = rr(3, 8);
    make_poly(va[0], n);
    for (s32 i = n; i < 64; i++) { va[0][i].x = (s32)rng_next(); va[0][i].y = (s32)rng_next(); va[0][i].c = (s32)rng_next(); }
    if (n > 4) {                                   /* keep long lists convex: re-make until make_poly gave a fan */
      s32 cx = rr(-60, RW + 60), cy = rr(-60, RH + 60), rad = rr(1, 200);
      static const s16 sn[16] = {0, 98, 181, 237, 256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98};
      s32 q0 = rr(0, 15);
      for (s32 i = 0; i < n; i++) { s32 q = (q0 + i * 16 / n) & 15; va[0][i].x = cx + sn[q] * rad / 256; va[0][i].y = cy + sn[(q + 4) & 15] * rad / 256; }
    }
    for (s32 i = 0; i < n; i++) {                 /* texel coordinates (u << 30) / w inside the texture */
      s32 W = rr(0, 1) ? rr(1 << 16, 1 << 30) : rr(1 << 26, 1 << 28);
      va[0][i].w = W;
      va[0][i].u = (s32)(((s64)rr(8 << 16, 240 << 16) * W) >> 30);
      va[0][i].v = (s32)(((s64)rr(8 << 16, 240 << 16) * W) >> 30);
    }
    for (s32 i = 0; i < 64; i++) va[1][i] = va[0][i];
    s32 x0 = rr(0, RW - 1), y0 = rr(0, RH - 1), x1 = rr(x0, RW - 1), y1 = rr(y0, RH - 1);
    if (rr(0, 3) == 0) { x0 = 0; y0 = 0; x1 = RW - 1; y1 = RH - 1; }
    SurfaceClip c0 = {&sf[0], x0, y0, x1, y1}, c1 = {&sf[1], x0, y0, x1, y1};
    for (int i = 0; i < 16; i++) { buf0[i].x = (s32)rng_next(); buf0[i].y = (s32)rng_next(); buf0[i].c = (s32)rng_next();
                                   buf0[i].u = (s32)rng_next(); buf0[i].v = (s32)rng_next(); buf0[i].w = (s32)rng_next(); }
    for (int i = 0; i < 16; i++) g_ClipBuf[i] = buf0[i];
    g_RasterPixels = 0;
    ORIG(0x47cf88, void(__cdecl *)(SurfaceClip *, RVert *, s32, u32, s32, s32, s32, s32))(&c0, va[0], n, mode, 0, (s32)&rowbase, (s32)(mode == 0x681 ? g_rmap : g_rtab), 0);
    RVert after[16];
    for (int i = 0; i < 16; i++) after[i] = g_ClipBuf[i];
    s32 pix0 = (s32)(g_RasterPixels - g_rar[0]);
    for (int i = 0; i < 16; i++) g_ClipBuf[i] = buf0[i];
    g_RasterPixels = 0;
    Raster_ClipAndDrawPoly(&c1, va[1], n, mode, 0, (s32)&rowbase, (s32)(mode == 0x681 ? g_rmap : g_rtab), 0);
    s32 pix1 = (s32)(g_RasterPixels - g_rar[1]);
    count[mi]++;
    const char *what = 0;
    for (u32 i = 0; i < ARENA && !what; i++) if (g_rar[0][i] != g_rar[1][i]) what = "pixels";
    for (s32 i = 0; i < 64 * 6 && !what; i++) if (((s32 *)va[0])[i] != ((s32 *)va[1])[i]) what = "caller's vertices";
    for (s32 i = 0; i < 16 * 6 && !what; i++) if (((s32 *)after)[i] != ((s32 *)g_ClipBuf)[i]) what = "clip buffer";
    if (!what && pix0 != pix1) what = "g_RasterPixels";
    if (what) {
      if (fails[mi]++ < 3) {
        log_fmt("  %s step %d: n %d clip %d,%d-%d,%d: %s\n", names[mi], it, n, x0, y0, x1, y1, what);
        for (s32 i = 0; i < n; i++) log_fmt("    v %d %d c %x u %x v %x w %x\n", va[0][i].x, va[0][i].y, va[0][i].c, va[0][i].u, va[0][i].v, va[0][i].w);
      }
      bad++;
      for (u32 i = 0; i < ARENA; i++) g_rar[1][i] = g_rar[0][i];
    }
    if (rr(0, 63) == 0) for (int s = 0; s < 2; s++) for (u32 i = 0; i < ARENA; i++) g_rar[s][i] = (u8)(i * 7);
  }
  for (int i = 0; i < 16; i++) g_ClipBuf[i] = bufsave[i];
  for (int i = 0; i < 5; i++) log_fmt("  %s: %u calls%s\n", names[i], count[i], fails[i] ? " DIFFER" : "");
  return bad;
}
const Test raster_tests[] = {{"polygon fillers (flat, gouraud, dither, remap, textured)", t_raster},
                             {"polygon clip and spans", t_clipdraw}, {0}};
#else
const Test raster_tests[] = {{0}};
#endif
