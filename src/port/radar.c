/* The cockpit radar (type 1 instrument, 0x8c bytes, vtable 0x49b3a8):
   projecting a world point into the scope through the player's
   orientation, contact colours by class and state, the nav point marker
   and the target marker. Ported from the assembly.

   Radar: the instrument fields (instrument.c), +0x54 / +0x58 the last
   projected point, +0x5c the player's position, +0x68 the view matrix. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define Instrument_ctor ORIG(0x004210c0, u8 *(__thiscall *)(u8 *, u8 *, u8 *, u32))
#define Matrix3_ctor ORIG(0x0046e0c0, void(__fastcall *)(u8 *))
#define Matrix3_Copy ORIG(0x0046e130, void(__thiscall *)(u8 *, const void *))
#define Vec3_MulMatrix ORIG(0x0046f683, void(__cdecl *)(s32 *, u8 *))
#define Vec3_Pitch ORIG(0x0046d7c0, s32 *(__thiscall *)(s32 *, s32 *))
#define Vec3_Heading ORIG(0x0046d8a0, s32 *(__thiscall *)(s32 *, s32 *))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define Surface_PutPixel ORIG(0x00470a28, void(__cdecl *)(u8 *, s32, s32, u32))
#define Shape_Draw ORIG(0x00471714, void(__cdecl *)(u8 *, u8 *, s32, s32, s32))
#define NavRoute_GetSpotPosition ORIG(0x00469270, u8(__thiscall *)(u8 *, s32 *))
#define ObjectList_Next ORIG(0x00486a40, u8 *(__thiscall *)(u8 *, u8 *P32 *))
#define Radar_Setup ((void(__thiscall *)(u8 *, u8 *))0x00403530)   /* empty */

#define g_Screen GLOBAL(0x0049f97c, u8 *P32)
#define g_RadarScale ((const s32 *)0x0049f620)
#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define g_Objects ((u8 *)0x004b2540)
#define g_ViewMatrix ((const void *)0x004b3568)

/* 004034f0 */
u8 *__thiscall Radar_ctor(u8 *r, u8 *f, u8 *c) {
  Instrument_ctor(r, f, c, 1);
  Matrix3_ctor(r + 0x68);
  PTR(r, 0) = (u8 *)0x0049b3a8;
  Radar_Setup(r, f);
  return r;
}

/* 00403540: blips: 0xc for class 0x32, capital ships 0x1a / 0xa and others
   0x17 / 8 by whether +0x70 (the side) is set */
u8 __thiscall Radar_ContactColour(u8 *r, u8 *o, s32 cls) {
  (void)r;
  if (cls == 0x32) return 0xc;
  if (cls == 0x28 && I32(o, 0xd0) == (s32)0xbeef0003) return I32(o, 0x70) <= -1 ? 0xa : 0x1a;
  return I32(o, 0x70) > -1 ? 0x17 : 8;
}

/* 00403580 */
void __thiscall Radar_ProjectPoint(u8 *r, s32 x, s32 y, s32 z) {
  s32 v[3], out;
  v[0] = x - I32(r, 0x5c); v[2] = z - I32(r, 0x64); v[1] = y - I32(r, 0x60);
  Vec3_MulMatrix(v, r + 0x68);
  s32 p = *Vec3_Pitch(v, &out) >> 8;
  s32 h = *Vec3_Heading(v, &out) >> 8;
  if (h == 0x2d0) h = 0;
  if (p == 0x2d0) p = 0;
  s32 py = p * 45 / 0x5a;
  I32(r, 0x58) = py;
  s32 px = g_RadarScale[py < 0 ? -py : py] * h / 0xb4;
  I32(r, 0x54) = px;
  I32(r, 0x54) = I32(r, 0x24) + I32(r, 0x4c) + px;
  I32(r, 0x58) = I32(r, 0x28) + I32(r, 0x50) - py;
}

static void Radar_Plot(u8 *r, const s8 (*d)[2], int n, u32 col) {
  for (int i = 0; i < n; i++) Surface_PutPixel(g_Screen, I32(r, 0x54) + d[i][0], I32(r, 0x58) + d[i][1], col);
}
static const s8 g_RadarDot[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
static const s8 g_RadarMark[16][2] = {{0, -2}, {1, -2}, {1, -1}, {0, -1}, {2, 0}, {3, 0}, {3, 1}, {2, 1},
  {0, 2}, {1, 2}, {1, 3}, {0, 3}, {-2, 0}, {-1, 0}, {-1, 1}, {-2, 1}};

/* 00403a80: four ticks round the last projected point */
void __thiscall Radar_DrawTargetMarker(u8 *r, u32 col) {
  Radar_Plot(r, g_RadarMark, 16, (u8)col);
}

/* 00403640 */
void __fastcall Radar_Draw(u8 *r) {
  s32 v[3];
  if (PTR(r, 0x14)) Shape_Draw(g_Screen, PTR(r, 0x14), 0, I32(r, 0x4c), I32(r, 0x50));
  if (NavRoute_GetSpotPosition(g_Mission + 0x95, v)) {
    Radar_ProjectPoint(r, v[0], v[1], v[2]);
    Radar_Plot(r, g_RadarDot, 4, 0x1f);
    Radar_Plot(r, g_RadarMark, 16, 0x1f);
  }
  Matrix3_Copy(r + 0x68, g_ViewMatrix);
  u8 *pos = PTR(PTR(r, 4), 0x50) + 0x28;
  I32(r, 0x5c) = I32(pos, 0); I32(r, 0x60) = I32(pos, 4); I32(r, 0x64) = I32(pos, 8);
  u8 *P32 it = 0;
  for (;;) {
    if (it && PTR(it, 0x10)) it = PTR(it, 0x10);
    else if (!ObjectList_Next(g_Objects, &it)) return;
    if (!VT(it, 0xc, s32(__fastcall *)(u8 *))(it)) continue;
    s32 cls = VT(it, 0x1c, s32(__fastcall *)(u8 *))(it);
    if (!(cls == 0x28 && !U8(it, 0xc5) && PTR(PTR(r, 4), 0x50) != it)) {
      if (cls != 0x32) continue;
    }
    if (cls == 0x32 && U8(it, 0xc5)) continue;
    s32 p[3] = {I32(it, 0x28), I32(it, 0x2c), I32(it, 0x30)};
    if ((s32)((u32)Vec3_ApproxLength(I32(r, 0x5c) - p[0], I32(r, 0x60) - p[1], I32(r, 0x64) - p[2]) & 0xffffff00u) >= 0x1388000) continue;
    Radar_ProjectPoint(r, p[0], p[1], p[2]);
    u8 col = Radar_ContactColour(r, it, cls);
    Radar_Plot(r, g_RadarDot, 4, col);
    if (PTR(PTR(PTR(r, 4), 0x5c), 0x68) == it) Radar_DrawTargetMarker(r, col);
  }
}

const Hook radar_hooks[] = {
  {0x004034f0, (void *)Radar_ctor, "Radar_ctor"}, {0x00403540, (void *)Radar_ContactColour, "Radar_ContactColour"},
  {0x00403580, (void *)Radar_ProjectPoint, "Radar_ProjectPoint"}, {0x00403640, (void *)Radar_Draw, "Radar_Draw"},
  {0x00403a80, (void *)Radar_DrawTargetMarker, "Radar_DrawTargetMarker"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a radar on a fake cockpit with a pool of objects */
static u8 g_rd_ar[0x800];
enum { RD_R = 0, RD_C = 0x90, RD_SHIP = 0x150, RD_WS = 0x1d0, RD_MIS = 0x250, RD_POOL = 0x300 };   /* 6 objects of 0xd8 */
static void *g_rd_vt[8];
static u32 g_rd_seen, g_rd_k, g_rd_nx;
static u32 rdh(u32 k) { u32 x = g_rd_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 rdr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 rds(u32 k, s32 lo, s32 hi) { return lo + (s32)(rdh(k) % (u32)(hi - lo + 1)); }
static s32 rd_nav(u32 ecx, const u32 *a) { s32 *v = (s32 *)a[0]; for (int i = 0; i < 3; i++) v[i] = rds(10 + i, -0x100000, 0x100000); return rds(13, 0, 2) != 0; }
static s32 rd_mul(u32 ecx, const u32 *a) { s32 *v = (s32 *)a[0]; s32 t = v[0]; v[0] = v[1] ^ 0x1234; v[1] = v[2] + t; v[2] = t - v[2]; g_rd_seen = g_rd_seen * 31 + (u32)v[0]; return 0; }
static s32 rd_ang(u32 ecx, const u32 *a) { s32 *v = (s32 *)ecx; *(s32 *)a[0] = rdh(20 + ((u32)v[0] & 0xff)) % 7 == 0 ? 0x2d000 : rds(30 + ((u32)v[1] & 0xff), -0xb400, 0xb400); return (s32)a[0]; }
static s32 rd_len(u32 ecx, const u32 *a) { return (a[0] ^ a[1]) & 4 ? 0x1388000 - 0x80 + (s32)(a[2] & 0xff) : (s32)((a[0] ^ a[1] ^ a[2]) & 0x3ffffff); }   /* often at the range edge */
static s32 rd_next(u32 ecx, const u32 *a) {
  if (g_rd_nx++ >= 6 || !rds(40 + g_rd_nx, 0, 5)) return 0;
  *(u8 *P32 *)a[0] = g_rd_ar + RD_POOL + 0xd8 * rds(50 + g_rd_nx, 0, 5);
  return 1;
}
static s32 rd_valid(u32 ecx, const u32 *a) { return rds(60 + (ecx & 0xfff), 0, 3) != 0; }
static s32 rd_class(u32 ecx, const u32 *a) { static const s32 cl[4] = {0x28, 0x32, 0x28, 0x14}; return cl[rds(70 + (ecx & 0xfff), 0, 3)]; }
static int t_radar(void) {
  static TraceDef defs[] = {
    {0x4210c0, 3, 1, 0}, {0x46e0c0, 0, 1, 0}, {0x46e130, 1, 1, 0}, {0x46f683, 2, 0, 1, 0, 0, rd_mul},
    {0x46d7c0, 1, 1, 0, 0, 0, rd_ang}, {0x46d8a0, 1, 1, 0, 0, 0, rd_ang}, {0x46f320, 3, 0, 1, 0, 0, rd_len}, {0x470a28, 4, 0, 1},
    {0x471714, 5, 0, 1}, {0x469270, 1, 1, 0, 0, 0, rd_nav}, {0x486a40, 1, 1, 0, 0, 0, rd_next}, {0x403530, 1, 1, 0},
    {0, 0, 1, 0, 0, 0, rd_valid}, {0, 0, 1, 0, 0, 0, rd_class},   /* 12 / 13: object vt +0xc / +0x1c */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static const u32 rg[][2] = {{0x49f97c, 4}, {0x4a41ac, 4}};
  static u8 save[sizeof g_rd_ar], mout[2][sizeof g_rd_ar];
  u32 gsave[2] = {GLOBAL(0x49f97c, u32), GLOBAL(0x4a41ac, u32)};
  (void)rg;
  int bad = 0;
  enum { NH = sizeof radar_hooks / sizeof radar_hooks[0] - 1 };
  for (int it = 0; it < 10000; it++) {
    const Hook *hk = &radar_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_rd_ar, sizeof g_rd_ar);
    for (int i = 0; i < 8; i++) g_rd_vt[i] = 0;
    g_rd_vt[3] = g_trace_thunks[12]; g_rd_vt[7] = g_trace_thunks[13];
    u8 *r = g_rd_ar + RD_R, *c = g_rd_ar + RD_C;
    PTR(r, 4) = c; PTR(r, 0x14) = rdr(0, 2) ? (u8 *)0x00ab0000 : 0;
    PTR(c, 0x50) = g_rd_ar + RD_SHIP; PTR(c, 0x5c) = g_rd_ar + RD_WS;
    for (int k = 0; k < 6; k++) {
      u8 *o = g_rd_ar + RD_POOL + 0xd8 * k;
      PTR(o, 0) = (u8 *)g_rd_vt; PTR(o, 0x10) = k < 5 && rdr(0, 1) ? o + 0xd8 : 0; U8(o, 0xc5) = (u8)(rdr(0, 2) == 0);
      I32(o, 0x70) = rdr(-2, 1); I32(o, 0xd0) = rdr(0, 1) ? (s32)0xbeef0003 : 7;
    }
    s32 pk = rdr(0, 7);
    if (pk < 6) PTR(c, 0x50) = g_rd_ar + RD_POOL + 0xd8 * pk;
    PTR(g_rd_ar + RD_WS, 0x68) = rdr(0, 1) ? g_rd_ar + RD_POOL + 0xd8 * rdr(0, 5) : 0;
    u32 seed = rng_next(), a1 = rng_next(), a2 = rng_next(), a3 = rng_next();
    u8 *o0 = g_rd_ar + RD_POOL + 0xd8 * rdr(0, 5);
    for (u32 i = 0; i < sizeof g_rd_ar; i++) save[i] = g_rd_ar[i];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_rd_ar; i++) g_rd_ar[i] = save[i];
      GLOBAL(0x49f97c, u32) = 0x00ab1000; GLOBAL(0x4a41ac, u8 *P32) = g_rd_ar + RD_MIS;
      g_rd_seen = 0; g_rd_k = seed; g_rd_nx = 0;
      void *fn = s ? hk->fn : (void *)x;
      trace_begin(defs, ND);
      switch (x) {
        case 0x004034f0: g_rd_seen ^= (u32)((u8 *(__thiscall *)(u8 *, u8 *, u8 *))fn)(r, (u8 *)0x00ab2000, c); break;
        case 0x00403540: g_rd_seen ^= ((u8(__thiscall *)(u8 *, u8 *, s32))fn)(r, o0, a1 & 1 ? 0x28 : a1 & 2 ? 0x32 : (s32)(a1 >> 8 & 0x3f)); break;
        case 0x00403580: ((void(__thiscall *)(u8 *, s32, s32, s32))fn)(r, (s32)a1 >> 4, (s32)a2 >> 4, (s32)a3 >> 4); break;
        case 0x00403a80: ((void(__thiscall *)(u8 *, u32))fn)(r, a1); break;
        default: ((void(__fastcall *)(u8 *))fn)(r); break;
      }
      trace_end();
      h[s] = trace_hash() ^ g_rd_seen;
      for (u32 i = 0; i < sizeof g_rd_ar; i++) mout[s][i] = g_rd_ar[i];
    }
    int d = h[0] != h[1], md = 0;
    for (u32 i = 0; i < sizeof g_rd_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    d |= md != 0;
    if (d && bad < 10) log_fmt("  %s step %d: hash %x/%x mem %x\n", hk->name, it, h[0], h[1], md ? md - 1 : 0);
    bad += d;
  }
  GLOBAL(0x49f97c, u32) = gsave[0]; GLOBAL(0x4a41ac, u32) = gsave[1];
  return bad;
}
const Test radar_tests[] = {{"radar", t_radar}, {0}};
#else
const Test radar_tests[] = {{0}};
#endif
