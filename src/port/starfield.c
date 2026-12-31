/* The star field resource (load, generate, destroy), the gun-sight lens
   (a fish-eye remap of a square of the screen), the rectangle blit and
   Flight_Begin. Ported from the assembly. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define Resource_ctor ORIG(0x00486f10, u8 *(__fastcall *)(u8 *))
#define Resource_dtor ORIG(0x00486f70, void(__fastcall *)(u8 *))
#define sf_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, void(__thiscall *)(u8 *, void *, s32))
#define Mem_Alloc ORIG(0x00480b0b, u8 *(__cdecl *)(u32))
#define Mem_Free ORIG(0x00480c92, void(__cdecl *)(void *))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define Random_Int ORIG(0x0046fc30, s32(__cdecl *)(s32))
#define Random_Chance ORIG(0x0046fc70, u8(__cdecl *)(s32))
#define FixedDiv ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define FixedMul ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define FixedSqrt ORIG(0x0046fbf0, s32 *(__cdecl *)(s32 *, const s32 *))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *))
#define Palette_ApplyToScreen ORIG(0x00488c60, void(__fastcall *)(u8 *))
#define FUN_0048ccd0 ORIG(0x0048ccd0, s32(__fastcall *)(u8 *))
/* same-file callees by address, so the test can stub them */
#define X_Generate ORIG(0x004192e0, void(__fastcall *)(u8 *))
#define X_BuildTable ORIG(0x00419740, s32 *(__stdcall *)(s32, s32))
#define X_Remap ORIG(0x0043e4d0, void(__cdecl *)(u8 *, u8 *, s32, s32, const s32 *, u8 *))
#define X_SfDtor ORIG(0x00418bd0, void(__fastcall *)(u8 *))
#define g_Screen GLOBAL(0x0049f97c, u32 *P32)        /* the screen's clip: {surface, x0, y0, x1, y1}; surface {pixels, max_x, ...} */

/* 004192e0: the four star sets (count +0x20 + 4k, stars +0x38 + 4k, 16
   bytes each): x, y = +-Random(0x100); z the same, or +-Random(+0x34) at a
   +0x30 percent chance; each / 100.0 (fixed); word 3 is 0, 1, -1, -1 */
static s32 rnd_signed(s32 n) { s32 v = Random_Int(n); if (Random_Chance(0x32)) v = -v; return v; }
void __fastcall StarField_Generate(u8 *sf) {
  static const s32 kind[4] = {0, 1, -1, -1};
  for (int k = 0; k < 4; k++) {
    s32 *s = (s32 *)PTR(sf, 0x38 + 4 * k);
    for (u32 n = U32(sf, 0x20 + 4 * k); n; n--, s += 4) {
      s[0] = rnd_signed(0x100);
      s[1] = rnd_signed(0x100);
      s32 z = Random_Int(Random_Chance(I32(sf, 0x30)) ? I32(sf, 0x34) : 0x100);
      if (Random_Chance(0x32)) z = -z;
      s[2] = z;
      s[0] = FixedMul(s[0], 0x6400);   /* (x 100.0) */
      s[1] = FixedMul(s[1], 0x6400);
      s[2] = FixedMul(s[2], 0x6400);
      s[3] = kind[k];
    }
  }
}

/* 00418a00: STAR form: the six counts / settings, the rest of the chunk
   kept at +0x48; the star arrays allocated (0 when the count is 0 or the
   allocation fails) and generated */
u8 *__thiscall StarField_Load(u8 *sf, u8 *f) {
  Resource_ctor(sf);
  sf_strncpy((char *)sf + 4, (const char *)0x004a21fc, 8);
  I32(sf, 0) = 0x0049bc10;
  I32(sf, 0x18) = 0;
  U8(sf, 0xc) = 0;
  for (int k = 0; k < 6; k++) I32(sf, 0x20 + 4 * k) = File_ReadLong(f);
  PTR(sf, 0x48) = Mem_Alloc(U32(f, 0x90) - 0x18);
  File_Read(f, PTR(sf, 0x48), I32(f, 0x90) - 0x18);
  for (int k = 0; k < 4; k++) {
    u32 n = U32(sf, 0x20 + 4 * k);
    u8 *a = n ? op_new(n << 4) : 0;   /* (Star_ctor does nothing) */
    PTR(sf, 0x38 + 4 * k) = a;
  }
  X_Generate(sf);
  U8(sf, 0x1c) |= 0x80;
  return sf;
}

/* 00418ba0 */
u8 *__thiscall StarField_DeletingDtor(u8 *sf, u32 flags) {
  X_SfDtor(sf);
  if (flags & 1) op_delete(sf);
  return sf;
}

/* 00418bd0 */
void __fastcall StarField_dtor(u8 *sf) {
  I32(sf, 0) = 0x0049bc10;
  for (int k = 0; k < 4; k++) { op_delete(PTR(sf, 0x38 + 4 * k)); PTR(sf, 0x38 + 4 * k) = 0; }
  Mem_Free(PTR(sf, 0x48));
  PTR(sf, 0x48) = 0;
  Resource_dtor(sf);
}

/* 00419740: the lens table, size x size offsets into a size-wide square:
   inside the circle of radius^2 half^2 - scale^2 a point (x, y) maps to
   (scale x, scale y) / sqrt(half^2 - x^2 - y^2), rounded; outside it maps
   to itself */
/* (stdcall: the original ends ret 8) */
s32 *__stdcall Lens_BuildTable(s32 size, s32 scale) {
  s32 half = size >> 1;
  s32 *t = (s32 *)Mem_Alloc((u32)(size * size) << 2);
  s32 lo = -half, hi = size - half;
  if (hi <= lo) return t;
  s32 x0 = (scale * lo) << 8, step = scale << 8, yy = x0;
  s32 rowbase = half + (lo + half) * size;
  for (s32 y = lo; y < hi; y++, yy += step, rowbase += size) {
    s32 *e = t + rowbase + lo;
    s32 xx = x0;
    s32 lim = half * half - scale * scale;
    for (s32 x = lo; x < hi; x++, xx += step) {
      s32 px, py;
      if (y * y + x * x >= lim) { px = x; py = y; }
      else {
        s32 q = (half * half - y * y - x * x) << 8, z;
        z = *FixedSqrt(&z, &q);
        px = (FixedDiv(xx, z) + 0x80) >> 8;
        py = (FixedDiv(yy, z) + 0x80) >> 8;
      }
      *e++ = (py + half) * size + half + px;
    }
  }
  return t;
}

/* 004196a0: once: the size and table; a buffer when +8 is set */
void __thiscall Lens_Init(u8 *l, s32 size, s32 scale) {
  if (U8(l, 0x1d)) return;
  I32(l, 4) = size;
  U8(l, 0x1d) = 1;
  PTR(l, 0x14) = (u8 *)X_BuildTable(size, scale);
  if (U8(l, 8) && !PTR(l, 0x10)) PTR(l, 0x10) = Mem_Alloc((u32)(size * size));
}

/* 004196f0 */
void __fastcall Lens_Free(u8 *l) {
  U8(l, 0x1d) = 0;
  U8(l, 0x1c) = 0;
  Mem_Free(PTR(l, 0x14)); PTR(l, 0x14) = 0;
  Mem_Free(PTR(l, 0x18)); PTR(l, 0x18) = 0;
  if (U8(l, 8)) {
    Mem_Free(PTR(l, 0x10)); PTR(l, 0x10) = 0;
    Mem_Free(PTR(l, 0xc)); PTR(l, 0xc) = 0;
  }
}

/* 004198e0: the square centred on (x, y): remapped in place on the screen
   through a scratch copy, or (+8 set) remapped into the buffer (rows a
   screen pitch apart); returns the buffer */
u8 *__thiscall Lens_Draw(u8 *l, s32 x, s32 y) {
  s32 size = I32(l, 4), half = size >> 1;
  u32 *scr = (u32 *)g_Screen[0];
  s32 pitch = (s32)scr[1] + 1;
  u8 *at = (u8 *)scr[0] + pitch * (y - half) + (x - half);
  u8 *dst = PTR(l, 0x10), *tmp = 0;
  if (!U8(l, 8)) { dst = at; tmp = Mem_Alloc((u32)(size * size)); }
  X_Remap(at, dst, size, pitch, (const s32 *)PTR(l, 0x14), tmp);
  Mem_Free(tmp);
  return PTR(l, 0x10);
}

/* 0043e490: rows of width bytes from a packed source to rows pitch apart */
void __cdecl Blit_CopyRect(u8 *dst, const u8 *src, s32 rows, u32 width, s32 pitch) {
  while (--rows >= 0) {
    for (u32 k = 0; k < width; k++) *dst++ = *src++;
    dst += pitch - (s32)width;
  }
}

/* 0043e4d0: n x n through the table (offsets): with a scratch buffer the
   source square is packed into it first and the table indexes it; without
   one the table indexes from each source row (rows pitch apart) */
void __cdecl Lens_Remap(u8 *src, u8 *dst, s32 n, s32 pitch, const s32 *t, u8 *tmp) {
  u32 rows = (u32)n;
  if (tmp) {
    u8 *o = tmp;
    const u8 *s = src;
    do { for (u32 k = 0; k < (u32)n; k++) *o++ = s[k]; s += pitch; } while (--rows);
    rows = (u32)n;
    do {
      u8 *d = dst;
      u32 c = (u32)n;
      do { *d++ = tmp[*t++]; } while (--c);
      dst += pitch;
    } while (--rows);
  } else {   /* (the destination runs on: only the source steps by the pitch) */
    u8 *d = dst;
    do {
      u32 c = (u32)n;
      do { *d++ = src[*t++]; } while (--c);
      src += pitch;
    } while (--rows);
  }
}

/* 00420a90 */
s32 __cdecl Flight_Begin(void) {
  GLOBAL(0x004a26f0, s32) = 0;
  GLOBAL(0x004a2718, u8) = 0;
  GLOBAL(0x004a9b80, s32) = 0;
  GLOBAL(0x004a9b68, s32) = 0;
  s32 r = FUN_0048ccd0((u8 *)0x004b1830);
  if (!r) FatalError((const char *)0x004a2928);
  Palette_ApplyToScreen((u8 *)0x004b3648);
  return r;
}

const Hook starfield_hooks[] = {
  {0x00418a00, (void *)StarField_Load, "StarField_Load"},
  {0x00418ba0, (void *)StarField_DeletingDtor, "StarField_DeletingDtor"},
  {0x00418bd0, (void *)StarField_dtor, "StarField_dtor"},
  {0x004192e0, (void *)StarField_Generate, "StarField_Generate"},
  {0x004196a0, (void *)Lens_Init, "Lens_Init"},
  {0x004196f0, (void *)Lens_Free, "Lens_Free"},
  {0x00419740, (void *)Lens_BuildTable, "Lens_BuildTable"},
  {0x004198e0, (void *)Lens_Draw, "Lens_Draw"},
  {0x00420a90, (void *)Flight_Begin, "Flight_Begin"},
  {0x0043e490, (void *)Blit_CopyRect, "Blit_CopyRect"},
  {0x0043e4d0, (void *)Lens_Remap, "Lens_Remap"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: one arena restored per side; allocations bump through it;
   stubbed values from a per-case hash and a call counter */
#define g_RandSeed GLOBAL(0x004a834c, u32)
#define SF_AR 0x20000
static u8 g_sf_ar[SF_AR] __attribute__((aligned(256))), g_sf_ar0[SF_AR], g_sf_out[2][SF_AR];
static u32 g_sf_heap, g_sf_seed, g_sf_n;
static u32 sfh(u32 k) { u32 h = g_sf_seed ^ (k * 0x9e3779b9u); h ^= h >> 15; h *= 0x2c1b3c6du; h ^= h >> 12; h *= 0x297a2d39u; return h ^ (h >> 15); }
static s32 sfr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 sf_alloc(u32 ecx, const u32 *a) {
  u32 n = (a[0] + 15) & ~15u;
  if (n > 0x6000 || (sfh(0x100 + g_sf_n++) & 15) == 0) return 0;
  if (g_sf_heap + n > SF_AR) g_sf_heap = 0x8000;
  u8 *p = g_sf_ar + g_sf_heap;
  g_sf_heap += n;
  return (s32)p;
}
static s32 sf_alloc1(u32 ecx, const u32 *a) {   /* never null (unchecked callers) */
  u32 n = (a[0] + 15) & ~15u;
  if (g_sf_heap + n > SF_AR) g_sf_heap = 0x8000;
  u8 *p = g_sf_ar + g_sf_heap;
  g_sf_heap += n;
  return (s32)p;
}
static s32 sf_long(u32 ecx, const u32 *a) { u32 v = sfh(0x200 + g_sf_n++); return (v & 3) ? (s32)(v >> 8 & 0x3f) : (s32)(v & 0x1ff); }
static s32 sf_ret(u32 ecx, const u32 *a) { return (sfh(0x300) & 3) ? (s32)(sfh(0x301) | 1) : 0; }

static int t_starfield(void) {
  int bad = 0;
  const TraceDef common[] = {
    {0x00480b0b, 1, 0, 1, 0, 0, sf_alloc1}, {0x00480c92, 1, 0, 1}, {0x00491080, 1, 0, 1, 0, 0, sf_alloc},
    {0x00490810, 1, 0, 1}, {0x00486f10, 0, 1, 0}, {0x00486f70, 0, 1, 0}, {0x00483e70, 0, 1, 0, 0, 0, sf_long},
    {0x00483c50, 2, 1, 0}, {0x004192e0, 0, 1, 0}, {0x00418bd0, 0, 1, 0}, {0x00419740, 2, 0, 0, 0, 0, sf_alloc1},
    {0x0043e4d0, 6, 0, 1}, {0x0048ccd0, 0, 1, 0, 0, 0, sf_ret}, {0x004702b0, 1, 0, 1}, {0x00488c60, 0, 1, 0},
  };
  enum { NC = sizeof common / sizeof common[0] };
  TraceDef defs[NC];
  u32 seedsave = g_RandSeed;
  u32 *scrsave = g_Screen;
  u32 gsave[4] = {GLOBAL(0x004a26f0, u32), GLOBAL(0x004a2718, u8), GLOBAL(0x004a9b80, u32), GLOBAL(0x004a9b68, u32)};
  static u32 scr[2], clip[5];
  for (int it = 0; it < 6000; it++) {
    int which = it % 10;
    u32 x;
    rng_fill(g_sf_ar0, 0x8000);
    for (u32 k = 0x8000; k < SF_AR; k++) g_sf_ar0[k] = 0xcc;
    u8 *sf = g_sf_ar + 0x100, *f = g_sf_ar + 0x200, *l = g_sf_ar + 0x300;
    u8 *sf0 = g_sf_ar0 + 0x100, *f0 = g_sf_ar0 + 0x200, *l0 = g_sf_ar0 + 0x300;
    /* star field: counts and stars */
    for (int k = 0; k < 4; k++) {
      I32(sf0, 0x20 + 4 * k) = sfr(0, 3) ? sfr(0, 40) : 0;
      PTR(sf0, 0x38 + 4 * k) = g_sf_ar + 0x1000 + 0x400 * k;
    }
    I32(sf0, 0x30) = sfr(0, 3) ? sfr(0, 100) : sfr(-5, 120);
    I32(sf0, 0x34) = sfr(0, 3) ? sfr(1, 0x400) : sfr(-0x400, 0x400);
    PTR(sf0, 0x48) = sfr(0, 1) ? g_sf_ar + 0x3000 : 0;
    I32(f0, 0x90) = sfr(0x18, 0x200);
    /* lens */
    s32 size = sfr(0, 7) ? sfr(2, 48) : sfr(0, 3), scale = sfr(0, 3) ? sfr(0, size) : sfr(-8, 64);
    U8(l0, 8) = (u8)sfr(0, 1); U8(l0, 0x1d) = (u8)(sfr(0, 3) == 0);
    I32(l0, 4) = size < 1 ? 1 : size;
    for (int k = 0; k < 5; k++) if (sfr(0, 2)) PTR(l0, 0xc + 4 * k) = 0;
    if (which == 6) {   /* a table and buffer for Draw */
      s32 n = I32(l0, 4);
      s32 *t = (s32 *)(g_sf_ar0 + 0x4000);
      for (s32 i = 0; i < n * n; i++) t[i] = sfr(0, 3) ? i : (s32)(rng_next() % (u32)(n * n));
      PTR(l0, 0x14) = g_sf_ar + 0x4000;
      PTR(l0, 0x10) = g_sf_ar + 0x7000;
    }
    s32 rx = sfr(30, 70), ry = sfr(30, 70), pitch = sfr(100, 140), flags = sfr(0, 3);
    s32 rows = sfr(-1, 20); u32 width = (u32)sfr(0, 40);
    s32 rn = sfr(1, 20), rpitch = rn + sfr(0, 20), withtmp = sfr(0, 1);
    s32 *rt = (s32 *)(g_sf_ar0 + 0x5000);
    for (s32 i = 0; i < rn * rn; i++) rt[i] = withtmp ? (s32)(rng_next() % (u32)(rn * rn)) : sfr(0, 3) ? (i % rn) : (s32)(rng_next() % (u32)(rn * rpitch - rn + 1));
    u32 seed = rng_next(), rseed = rng_next();
    x = (u32[]){0x4192e0, 0x418a00, 0x418ba0, 0x418bd0, 0x419740, 0x4196a0, 0x4198e0, 0x4196f0, 0x43e490, 0x43e4d0}[which];
    if (which == 0 && sfr(0, 3) == 0) x = 0x420a90;
    s32 rv[2];
    u32 h[2], so[2], gv[2][4];
    for (int s = 0; s < 2; s++) {
      GLOBAL(0x004a26f0, u32) = 7; GLOBAL(0x004a2718, u8) = 7; GLOBAL(0x004a9b80, u32) = 7; GLOBAL(0x004a9b68, u32) = 7;
      for (u32 k = 0; k < SF_AR; k++) g_sf_ar[k] = g_sf_ar0[k];
      g_sf_heap = 0x8000; g_sf_seed = seed; g_sf_n = 0; g_RandSeed = rseed;
      scr[0] = (u32)(g_sf_ar + 0x9000); scr[1] = (u32)pitch - 1;
      clip[0] = (u32)scr; g_Screen = clip;
      for (int k = 0; k < NC; k++) { defs[k] = common[k]; if (defs[k].addr == x) defs[k].addr = 0; }
      /* BuildTable runs for real only when under test */
      trace_begin(defs, NC);
      switch (x) {
        case 0x4192e0: if (s) StarField_Generate(sf); else ORIG(0x4192e0, void(__fastcall *)(u8 *))(sf); rv[s] = 0; break;
        case 0x418a00: rv[s] = (s32)(s ? StarField_Load(sf, f) : ORIG(0x418a00, u8 *(__thiscall *)(u8 *, u8 *))(sf, f)); break;
        case 0x418ba0: rv[s] = (s32)(s ? StarField_DeletingDtor(sf, (u32)flags) : ORIG(0x418ba0, u8 *(__thiscall *)(u8 *, u32))(sf, (u32)flags)); break;
        case 0x418bd0: if (s) StarField_dtor(sf); else ORIG(0x418bd0, void(__fastcall *)(u8 *))(sf); rv[s] = 0; break;
        case 0x419740: rv[s] = (s32)(s ? Lens_BuildTable(size, scale) : ORIG(0x419740, s32 *(__stdcall *)(s32, s32))(size, scale)); break;
        case 0x4196a0: if (s) Lens_Init(l, size, scale); else ORIG(0x4196a0, void(__thiscall *)(u8 *, s32, s32))(l, size, scale); rv[s] = 0; break;
        case 0x4198e0: rv[s] = (s32)(s ? Lens_Draw(l, rx, ry) : ORIG(0x4198e0, u8 *(__thiscall *)(u8 *, s32, s32))(l, rx, ry)); break;
        case 0x4196f0: if (s) Lens_Free(l); else ORIG(0x4196f0, void(__fastcall *)(u8 *))(l); rv[s] = 0; break;
        case 0x43e490: {
          u8 *d = g_sf_ar + 0x9000, *sr = g_sf_ar + 0x400;
          if (s) Blit_CopyRect(d, sr, rows, width, pitch); else ORIG(0x43e490, void(__cdecl *)(u8 *, const u8 *, s32, u32, s32))(d, sr, rows, width, pitch);
          rv[s] = 0; break; }
        case 0x43e4d0: {
          u8 *sr = g_sf_ar + 0x400, *d = g_sf_ar + 0x9000, *tm = withtmp ? g_sf_ar + 0x6000 : 0;
          const s32 *t = (const s32 *)(g_sf_ar + 0x5000);
          if (s) Lens_Remap(sr, d, rn, rpitch, t, tm); else ORIG(0x43e4d0, void(__cdecl *)(u8 *, u8 *, s32, s32, const s32 *, u8 *))(sr, d, rn, rpitch, t, tm);
          rv[s] = 0; break; }
        default: rv[s] = s ? Flight_Begin() : ORIG(0x420a90, s32(__cdecl *)(void))(); break;
      }
      trace_end();
      h[s] = trace_hash(); so[s] = g_RandSeed;
      gv[s][0] = GLOBAL(0x004a26f0, u32); gv[s][1] = GLOBAL(0x004a2718, u8); gv[s][2] = GLOBAL(0x004a9b80, u32); gv[s][3] = GLOBAL(0x004a9b68, u32);
      GLOBAL(0x004a26f0, u32) = 7; GLOBAL(0x004a2718, u8) = 7; GLOBAL(0x004a9b80, u32) = 7; GLOBAL(0x004a9b68, u32) = 7;
      for (u32 k = 0; k < SF_AR; k++) g_sf_out[s][k] = g_sf_ar[k];
    }
    int d = h[0] != h[1] || so[0] != so[1] || rv[0] != rv[1];
    for (int k = 0; k < 4; k++) d |= gv[0][k] != gv[1][k];
    u32 at = 0;
    for (u32 k = 0; k < SF_AR; k++) if (g_sf_out[0][k] != g_sf_out[1][k]) { if (!d) at = k; d = 1; }
    if (d) {
      if (bad < 6)
        log_fmt("  starfield case %d (%x) at %x h %d rv %x/%x seed %x/%x g %x/%x %x/%x %x/%x %x/%x\n", it, x, at, h[0] != h[1], rv[0], rv[1], so[0], so[1],
                gv[0][0], gv[1][0], gv[0][1], gv[1][1], gv[0][2], gv[1][2], gv[0][3], gv[1][3]);
      bad++;
    }
  }
  g_RandSeed = seedsave;
  g_Screen = scrsave;
  GLOBAL(0x004a26f0, u32) = gsave[0]; GLOBAL(0x004a2718, u8) = (u8)gsave[1]; GLOBAL(0x004a9b80, u32) = gsave[2]; GLOBAL(0x004a9b68, u32) = gsave[3];
  return bad;
}
const Test starfield_tests[] = {{"starfield gen / lens", t_starfield}, {0}};
#else
const Test starfield_tests[] = {{0}};
#endif
