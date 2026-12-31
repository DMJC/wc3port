/* The space background: the star field (dots into the render list) and the
   sky object. Ported from the assembly. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
s32 __cdecl FixedMul(s32 a, s32 b);
#define Vec3_MulMatrix ORIG(0x0046f683, s32 *(__cdecl *)(s32 *, const s32 *))
#define RenderList_Add ORIG(0x0046fe80, void(__thiscall *)(u8 *, u8 *))
#define RenderList_PushGroup ORIG(0x00470090, void(__thiscall *)(u8 *, u32, u32))
#define ObjList_DrawAll ORIG(0x00486af0, void(__fastcall *)(u8 *))
#define ObjList_UpdateAll ORIG(0x00486b00, void(__fastcall *)(u8 *))
#define ObjList_Clear ORIG(0x00486930, void(__fastcall *)(u8 *))
#define ObjList_dtor ORIG(0x004867a0, void(__fastcall *)(u8 *))
#define Resource_dtor ORIG(0x00486f70, void(__fastcall *)(u8 *))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define g_RenderList GLOBAL(0x004a5a48, u8 *P32)
#define g_PolyPool GLOBAL(0x004a5a68, u8 *P32)
#define g_PolyPoolOffset GLOBAL(0x004a5a70, s32)
#define g_PolyCount GLOBAL(0x004a5a74, s32)
#define g_ViewOrient ((const s32 *)0x004b3568)
#define g_ViewNear GLOBAL(0x004b3548, s32)
#define g_ViewW GLOBAL(0x004b354c, s16)
#define g_ViewH GLOBAL(0x004b354e, s16)
#define g_ViewCX GLOBAL(0x004b3550, s16)
#define g_ViewCY GLOBAL(0x004b3552, s16)
#define g_ProjX ((const s32 *)0x004b2d48)        /* per depth (>> 8) */
#define g_ProjY ((const s32 *)0x004b2548)
#define g_LowRes GLOBAL(0x004a2d1c, u8)           /* shift for the half-size view */
#define g_StarsDrawn GLOBAL(0x004a21f8, s32)
#define g_SkyOn GLOBAL(0x004a800c, u8)

/* a 0x1c-byte record from the polygon pool (0 when it is out) */
static u8 *pool_item(void) {
  g_PolyPoolOffset -= 0x1c;
  g_PolyCount++;
  return g_PolyPoolOffset - 0xd2 < 0 ? 0 : g_PolyPool + g_PolyPoolOffset;
}
static s32 clampc(s32 v) { return v > 0x7fff ? 0x7fff : v < -0x7d00 ? -0x7d00 : v; }
/* a star into the view: 1 with (sx, sy) inside it, beyond `near` */
static int project(const u8 *star, s32 near, s32 *sx, s32 *sy) {
  s32 v[3] = {I32(star, 0), I32(star, 4), I32(star, 8)};
  Vec3_MulMatrix(v, g_ViewOrient);
  if (v[1] <= near) return 0;
  s32 k = v[1] >> 8, sh = g_LowRes & 31;
  *sx = clampc(((FixedMul(v[0], g_ProjX[k]) >> 8) >> sh) + g_ViewCX);
  *sy = clampc(g_ViewCY - ((FixedMul(v[2], g_ProjY[k]) >> 8) >> sh));
  return *sx > 0 && g_ViewW > *sx && *sy > 0 && g_ViewH > *sy;
}
static u8 *dot_colour(s32 sx, s32 sy, s32 colour, s32 big) {   /* vtable 0x49bc2c */
  u8 *d = pool_item();
  if (d) I32(d, 0) = 0x0049bc2c;
  I32(d, 0x14) = sx; I32(d, 0x18) = sy; I32(d, 4) = 0x3ffffffb; I32(d, 0xc) = colour; I32(d, 0x10) = big;
  return d;
}
static u8 *dot_fixed(s32 sx, s32 sy, u8 colour) {             /* vtable 0x49b3dc */
  u8 *d = pool_item();
  if (d) { I32(d, 0) = 0x0049b3dc; U8(d, 0x18) = 0; }
  I32(d, 0x10) = sx; I32(d, 0x14) = sy; I32(d, 4) = 0x3ffffffb; U8(d, 0xc) = colour;
  return d;
}
static void add(u8 *d) { RenderList_Add(g_RenderList, d); g_StarsDrawn++; }
/* 00418c50: four star sets (count +0x20.., stars +0x38.., 0x10 each):
   far stars (beyond the near plane) in the field's colour (+0x48); then,
   beyond 0x19: set 1 the same (colour 0x8d when low-res), set 2 colour
   0x15, set 3 colour 0x11 (not when low-res) */
void __fastcall StarField_Draw(u8 *sf) {
  g_StarsDrawn = 0;
  RenderList_PushGroup(g_RenderList, 0x3fffffc9, 1);
  s32 sx, sy;
  const u8 *st = PTR(sf, 0x38);
  for (u32 n = (u32)I32(sf, 0x20); n; n--, st += 0x10)
    if (project(st, g_ViewNear, &sx, &sy)) add(dot_colour(sx, sy, I32(sf, 0x48), g_LowRes != 0));
  st = PTR(sf, 0x3c);
  for (u32 n = (u32)I32(sf, 0x24); n; n--, st += 0x10) {
    if (!project(st, 0x19, &sx, &sy)) continue;
    if (!g_LowRes) add(dot_colour(sx, sy, I32(sf, 0x48), 1));
    else { u8 *d = dot_fixed(sx, sy, 0x8d); U8(d, 0x18) = 1; add(d); }
  }
  st = PTR(sf, 0x40);
  for (u32 n = (u32)I32(sf, 0x28); n; n--, st += 0x10)
    if (project(st, 0x19, &sx, &sy)) { u8 *d = dot_fixed(sx, sy, 0x15); U8(d, 0x18) = g_LowRes; add(d); }
  if (g_LowRes) return;
  st = PTR(sf, 0x44);
  for (u32 n = (u32)I32(sf, 0x2c); n; n--, st += 0x10)
    if (project(st, 0x19, &sx, &sy)) add(dot_fixed(sx, sy, 0x11));
}

/* the sky object: an object list (+0x20) */
/* 00407f40 */
void __fastcall Sky_Draw(u8 *sky) { if (g_SkyOn) ObjList_DrawAll(PTR(sky, 0x20)); }
/* 00407f60 */
u8 __fastcall Sky_Update(u8 *sky) { ObjList_UpdateAll(PTR(sky, 0x20)); return 1; }
/* 00407f00 */
void __fastcall Sky_dtor(u8 *sky) {
  I32(sky, 0) = 0x0049b410;
  ObjList_Clear(PTR(sky, 0x20));
  u8 *l = PTR(sky, 0x20);
  if (l) { ObjList_dtor(l); op_delete(l); }
  I32(sky, 0x20) = 0;
  Resource_dtor(sky);
}
/* 00407ee0 */
u8 *__thiscall Sky_DeletingDtor(u8 *sky, u32 flags) { ORIG(0x00407f00, void(__fastcall *)(u8 *))(sky); if (flags & 1) op_delete(sky); return sky; }

/* ---- random numbers: the C runtime's rand (seed 0x4a834c) */
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
/* 0046fc30: 0..n-1 (n 0: 0) */
s32 __cdecl Random_Int(s32 n) { return n ? crt_rand() % n : 0; }
/* 0046fc50: -n..n-1 */
s32 __cdecl Random_Signed(s32 n) { return ORIG(0x0046fc30, s32(__cdecl *)(s32))(2 * n) - n; }
/* 0046fc70: a percent chance (al) */
u8 __cdecl Random_Percent(s32 pct) { return ORIG(0x0046fc30, s32(__cdecl *)(s32))(100) < pct; }
/* 0046d460: a point in the box +-ext (s16 x3), z drawn first */
s16 *__thiscall Vec3s_RandomInBox(const s16 *ext, s16 *out) {
  s16 ez = ext[2], ey = ext[1], ex = ext[0];
  s16 z = (s16)(ORIG(0x0046fc30, s32(__cdecl *)(s32))(2 * ez) - ez);
  s16 y = (s16)(ORIG(0x0046fc30, s32(__cdecl *)(s32))(2 * ey) - ey);
  s16 x = (s16)(ORIG(0x0046fc30, s32(__cdecl *)(s32))(2 * ex) - ex);
  out[0] = x; out[1] = y; out[2] = z;
  return out;
}
#define RandomInBox ORIG(0x0046d460, s16 *(__thiscall *)(const s16 *, s16 *))
/* 00406440 */
s32 *__thiscall Fixed_MulAssign(s32 *v, const s32 *k) { *v = FixedMul(*v, *k); return v; }

/* ---- space dust: particles (+0x24, +0x20 of them, 0xc each) around the
   view. +0x28 s16 x3 the spawn box (all +0x40), +0x30 the drift, +0x3c
   colour, +0x3e fade, +0x40 range, +0x44 fade depth, +0x46 max depth */
#define Int_MulDiv ORIG(0x0046eade, s32(__cdecl *)(s32, s32, s32))
#define Vec3_MulMatrixT ORIG(0x0046f717, s32 *(__cdecl *)(s32 *, const s32 *))
#define g_ViewPos ((const s32 *)0x004b355c)
#define g_ViewScaleX GLOBAL(0x004b3554, s32)
#define g_ViewScaleY GLOBAL(0x004b3558, s32)
#define g_DustDrawn GLOBAL(0x004ab208, u8)          /* once per frame */
#define g_DustSpeed ((s32 *)0x004ab280)
#define g_DustOn GLOBAL(0x004a4c3c, u8)
/* 00406080: a visible particle becomes a dot (fading with depth) and
   drifts; any other one respawns in the box around the view */
void __fastcall SpaceDust_Draw(u8 *sd) {
  if (g_DustDrawn) return;
  g_DustDrawn = 1;
  u32 n = (u32)I32(sd, 0x20);
  s32 *p = (s32 *)PTR(sd, 0x24);
  RenderList_PushGroup(g_RenderList, 0x3fffff97, 1);
  for (; n; n--, p += 3) {
    s32 q[3] = {p[0], p[1], p[2]};
    s32 v[3] = {p[0] - g_ViewPos[0], p[1] - g_ViewPos[1], p[2] - g_ViewPos[2]};
    Vec3_MulMatrix(v, g_ViewOrient);
    s32 depth = v[1] >> 8;
    int out = !(v[1] & 0xffff0000) && ((v[0] >> 16) || (v[2] >> 16));
    u8 drawn = 0;
    if (v[1] > 0xa00 && (s32)*(u16 *)(sd + 0x46) > depth && !out) {
      s32 sx = clampc((Int_MulDiv(v[0], g_ViewScaleX, v[1]) >> 8) + g_ViewCX);
      s32 sy = clampc(g_ViewCY - (Int_MulDiv(v[2], g_ViewScaleY, v[1]) >> 8));
      if (sx > 0 && g_ViewW > sx && sy > 0 && g_ViewH > sy) {
        u8 *d = pool_item();
        if (d) { I32(d, 0) = 0x0049b3dc; U8(d, 0x18) = 0; }
        I32(d, 0x10) = sx; I32(d, 0x14) = sy;
        u8 c = U8(sd, 0x3c);
        if (I32(sd, 0x40) >= depth) c = (u8)(c - (u8)(((s32)*(u16 *)(sd + 0x3e) * depth) / (s32)*(u16 *)(sd + 0x44)));
        else c = (u8)(c - U8(sd, 0x3e));
        U8(d, 0xc) = c;
        if (g_LowRes || (I32(sd, 0x40) >> 1) < depth) U8(d, 0x18) = 1;
        I32(d, 4) = 0x3ffffffb;
        RenderList_Add(g_RenderList, d);
        drawn = 1;
        s32 r[3] = {I32(sd, 0x30), I32(sd, 0x34), I32(sd, 0x38)};
        r[0] = FixedMul(r[0], *g_DustSpeed);
        r[1] = FixedMul(r[1], *g_DustSpeed);
        ORIG(0x00406440, s32 *(__thiscall *)(s32 *, const s32 *))(&r[2], g_DustSpeed);
        q[0] += r[0]; q[1] += r[1]; q[2] += r[2];
      }
    }
    if (!drawn) {
      q[0] = g_ViewPos[0]; q[1] = g_ViewPos[1]; q[2] = g_ViewPos[2];
      s32 w[3] = {0, (I32(sd, 0x40) & ~1) << 7, 0};
      s16 b[3], *r = RandomInBox((const s16 *)(sd + 0x28), b);
      s16 rs[3] = {r[0], r[1], r[2]};
      w[0] += rs[0] << 8; w[1] += rs[1] << 8; w[2] += rs[2] << 8;
      Vec3_MulMatrixT(w, g_ViewOrient);
      q[0] += w[0]; q[1] += w[1]; q[2] += w[2];
    }
    p[0] = q[0]; p[1] = q[1]; p[2] = q[2];
  }
}
/* 00406480: every particle anywhere in the box (all sides = +0x40) */
void __fastcall SpaceDust_Scatter(u8 *sd) {
  s16 e = *(s16 *)(sd + 0x40);
  *(s16 *)(sd + 0x2a) = e; *(s16 *)(sd + 0x2c) = e; *(s16 *)(sd + 0x28) = e;
  s32 *p = (s32 *)PTR(sd, 0x24);
  for (u32 n = (u32)I32(sd, 0x20); n; n--, p += 3) {
    s16 b[3], *r = RandomInBox((const s16 *)(sd + 0x28), b);
    s16 rs[3] = {r[0], r[1], r[2]};
    p[0] = rs[0] << 8; p[1] = rs[1] << 8; p[2] = rs[2] << 8;
  }
}
/* 00406460 */
u8 __fastcall SpaceDust_Update(u8 *sd) { if (g_DustOn) ORIG(0x00406480, void(__fastcall *)(u8 *))(sd); return 1; }
/* 00406060 */
void __fastcall SpaceDust_dtor(u8 *sd) { I32(sd, 0) = 0x0049b3c0; op_delete(PTR(sd, 0x24)); Resource_dtor(sd); }
/* 00406040 */
u8 *__thiscall SpaceDust_DeletingDtor(u8 *sd, u32 flags) { ORIG(0x00406060, void(__fastcall *)(u8 *))(sd); if (flags & 1) op_delete(sd); return sd; }

const Hook sky_hooks[] = {
  {0x00418c50, (void *)StarField_Draw, "StarField_Draw"},
  {0x0046fc30, (void *)Random_Int, "Random_Int"}, {0x0046fc50, (void *)Random_Signed, "Random_Signed"},
  {0x0046fc70, (void *)Random_Percent, "Random_Chance"}, {0x0046d460, (void *)Vec3s_RandomInBox, "Vec3s_RandomInBox"},
  {0x00406440, (void *)Fixed_MulAssign, "Fixed_MulAssign"},
  {0x00406080, (void *)SpaceDust_Draw, "SpaceDust_Draw"}, {0x00406480, (void *)SpaceDust_Scatter, "SpaceDust_Scatter"},
  {0x00406460, (void *)SpaceDust_Update, "SpaceDust_Update"}, {0x00406060, (void *)SpaceDust_dtor, "SpaceDust_dtor"},
  {0x00406040, (void *)SpaceDust_DeletingDtor, "SpaceDust_DeletingDtor"},
  {0x00407f40, (void *)Sky_Draw, "Sky_Draw"}, {0x00407f60, (void *)Sky_Update, "Sky_Update"},
  {0x00407f00, (void *)Sky_dtor, "Sky_dtor"}, {0x00407ee0, (void *)Sky_DeletingDtor, "Sky_DeletingDtor"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early) */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static const struct { u32 addr, len; } g_sglob[] = {
  {0x4a5a48, 4}, {0x4a5a68, 4}, {0x4a5a70, 4}, {0x4a5a74, 4}, {0x4b3548, 0xc}, {0x4b3568, 0x24}, {0x4b2548, 0x1000},
  {0x4a2d1c, 1}, {0x4a21f8, 4}, {0x4a800c, 1}};
#define NSG (sizeof g_sglob / sizeof g_sglob[0])
static u8 g_ssave[0x1100], g_sin[0x1100], g_sout[2][0x1100];
static void sg_copy(u8 *buf, int out) {   /* out: globals -> buf */
  u32 o = 0;
  for (u32 i = 0; i < NSG; i++) for (u32 k = 0; k < g_sglob[i].len; k++, o++) {
    u8 *g = (u8 *)g_sglob[i].addr + k;
    if (out) buf[o] = *g; else *g = buf[o];
  }
}
static int t_stars(void) {
  int bad = 0;
  static const TraceDef defs[] = {{0x46fe80, 1, 1, 0}, {0x470090, 2, 1, 0}, {0x486af0, 0, 1, 0}, {0x486b00, 0, 1, 0},
    {0x486930, 0, 1, 0}, {0x4867a0, 0, 1, 0}, {0x486f70, 0, 1, 0}, {0x490810, 1, 0, 1}, {0x407f00, 0, 1, 0}};
  static u8 sf[0x50], stars[4][8][0x10], pool[2][0x600], sky[0x30], list[0x20];
  sg_copy(g_ssave, 1);
  for (int it = 0; it < 3000; it++) {
    int which = it % 7;
    for (int k = 0; k < 0x50; k++) sf[k] = (u8)rng_next();
    for (int l = 0; l < 4; l++) {
      I32(sf, 0x20 + 4 * l) = fr(0, 8); I32(sf, 0x38 + 4 * l) = (s32)stars[l];
      for (int i = 0; i < 8; i++) for (int k = 0; k < 4; k++) I32(stars[l][i], 4 * k) = k == 3 ? (s32)rng_next() : fr(-0x6000, 0x6000);
    }
    for (int k = 0; k < 0x30; k++) sky[k] = (u8)rng_next();
    I32(sky, 0x20) = fr(0, 3) ? (s32)list : 0;
    /* the globals: view, projection tables, pool */
    sg_copy(g_sin, 1);
    u32 o = 0;
    for (u32 i = 0; i < NSG; i++) for (u32 k = 0; k < g_sglob[i].len; k++) g_sin[o++] = (u8)rng_next();
    I32(g_sin, 4) = (s32)pool[0];                         /* g_PolyPool */
    I32(g_sin, 8) = fr(0xd2 + 0x1c * 33, 0x5e0);   /* room for every star (when out, the original writes through 0) */
    for (int k = 0; k < 9; k++) I32(g_sin, 0x1c + 4 * k) = fr(-0x100, 0x100);
    s16 W = (s16)fr(0, 700), H = (s16)fr(0, 500);
    *(s16 *)(g_sin + 0x14) = W; *(s16 *)(g_sin + 0x16) = H;
    *(s16 *)(g_sin + 0x18) = (s16)fr(0, W); *(s16 *)(g_sin + 0x1a) = (s16)fr(0, H);   /* the centre inside */
    for (int k = 0; k < 0x400; k++) I32(g_sin, 0x40 + 4 * k) = fr(0, 7) ? fr(0x40, 0x600) : (s32)rng_next();   /* projection factors */
    g_sin[0x1045] = (u8)(fr(0, 3) ? fr(0, 1) : rng_next());
    I32(g_sin, 0x10) = fr(-0x100, 0x2000);                /* near */
    if (fr(0, 1)) {   /* stars at the near distance: identity view, depth near or near + 1 */
      for (int k = 0; k < 9; k++) I32(g_sin, 0x1c + 4 * k) = k % 4 == 0 ? 0x100 : 0;
      for (int l = 0; l < 4; l++) for (int i = 0; i < 8; i++) I32(stars[l][i], 4) = (fr(0, 1) ? I32(g_sin, 0x10) : 0x19) + fr(0, 1);
    }
    g_sin[0x40 + 0x1000] = (u8)(fr(0, 2) == 0 ? fr(1, 3) : 0);   /* low-res shift */
    u32 h[2], fl = (u32)fr(0, 3);
    static u8 sky0[0x30], skyo[2][0x30];
    for (int k = 0; k < 0x30; k++) sky0[k] = sky[k];
    for (int s = 0; s < 2; s++) {
      for (int k = 0; k < 0x30; k++) sky[k] = sky0[k];
      sg_copy(g_sin, 0);
      g_PolyPool = pool[0];   /* one pool (the log holds item addresses); side 0 kept in pool[1] */
      if (s) for (int k = 0; k < 0x600; k++) pool[1][k] = pool[0][k];
      for (int k = 0; k < 0x600; k++) pool[0][k] = 0xcc;
      trace_begin(defs, which == 4 ? 9 : 8);
      switch (which) {
        case 0: case 1: case 2: if (s) StarField_Draw(sf); else ORIG(0x418c50, void(__fastcall *)(u8 *))(sf); break;
        case 3: if (s) Sky_Draw(sky); else ORIG(0x407f40, void(__fastcall *)(u8 *))(sky); break;
        case 4: if (s) Sky_DeletingDtor(sky, fl); else ORIG(0x407ee0, u8 *(__thiscall *)(u8 *, u32))(sky, fl); break;
        case 6: if (s) Sky_dtor(sky); else ORIG(0x407f00, void(__fastcall *)(u8 *))(sky); break;
        default: if (s) Sky_Update(sky); else ORIG(0x407f60, u8(__fastcall *)(u8 *))(sky); break;
      }
      trace_end();
      h[s] = trace_hash();
      for (int k = 0; k < 0x30; k++) skyo[s][k] = sky[k];
      sg_copy(g_sout[s], 1);
    }
    int d = h[0] != h[1];
    for (int k = 0; k < 0x30; k++) d |= skyo[0][k] != skyo[1][k];
    for (int k = 0; k < 0x600; k++) d |= pool[0][k] != pool[1][k];
    for (u32 k = 0; k < sizeof g_sout[0]; k++) d |= g_sout[0][k] != g_sout[1][k];
    if (d) { if (bad < 5) log_fmt("  stars case %d (%d)\n", it, which); bad++; }
  }
  sg_copy(g_ssave, 0);
  return bad;
}

/* space dust and the random helpers: one particle buffer and pool for both
   sides (the log holds addresses), the CRT seed reset per side */
#define g_RandSeed GLOBAL(0x004a834c, u32)
static int t_dust(void) {
  int bad = 0;
  static const TraceDef defs[] = {{0x46fe80, 1, 1, 0}, {0x470090, 2, 1, 0}, {0x486f70, 0, 1, 0}, {0x490810, 1, 0, 1}, {0x406060, 0, 1, 0}};
  static u8 sd[0x50], sd0[0x50], sdo[2][0x50], pool[2][0x800];
  static s32 parts[2][24][3], part0[24][3];
  u32 seedsave = g_RandSeed;
  sg_copy(g_ssave, 1);
  static u8 gx[0x24];
  for (int k = 0; k < 0x14; k++) gx[k] = ((u8 *)0x4b3554)[k];   /* view scales and position */
  u32 extra_save[3] = {GLOBAL(0x4ab208, u32), GLOBAL(0x4ab280, u32), GLOBAL(0x4a4c3c, u32)};
  for (int it = 0; it < 4000; it++) {
    int which = it % 8;
    for (int k = 0; k < 0x50; k++) sd0[k] = (u8)rng_next();
    I32(sd0, 0x20) = fr(0, 24);
    *(u16 *)(sd0 + 0x46) = (u16)fr(0, 0x200); *(u16 *)(sd0 + 0x44) = (u16)fr(1, 0x200); *(u16 *)(sd0 + 0x3e) = (u16)fr(0, 0x40);
    I32(sd0, 0x40) = fr(0, 3) ? fr(0, 0x200) : (s32)rng_next();
    for (int k = 0; k < 3; k++) *(s16 *)(sd0 + 0x28 + 2 * k) = (s16)fr(0, 0x2000);
    s32 vp[3] = {fr(-0x100000, 0x100000), fr(-0x100000, 0x100000), fr(-0x100000, 0x100000)};
    for (int i = 0; i < 24; i++) for (int k = 0; k < 3; k++) part0[i][k] = vp[k] + (fr(0, 3) ? fr(-0x30000, 0x30000) : fr(-0x200000, 0x200000));   /* far ones too; no overflow in the projection */
    /* view globals as in t_stars, plus position / scales / speed */
    u32 o = 0;
    for (u32 i = 0; i < NSG; i++) for (u32 k = 0; k < g_sglob[i].len; k++) g_sin[o++] = (u8)rng_next();
    I32(g_sin, 8) = 0x7e0;
    for (int k = 0; k < 9; k++) I32(g_sin, 0x1c + 4 * k) = fr(0, 2) ? (k % 4 == 0 ? 0x100 : 0) : fr(-0x100, 0x100);
    s16 W = (s16)fr(0, 700), H = (s16)fr(0, 500);
    *(s16 *)(g_sin + 0x14) = W; *(s16 *)(g_sin + 0x16) = H;
    *(s16 *)(g_sin + 0x18) = (s16)fr(0, W); *(s16 *)(g_sin + 0x1a) = (s16)fr(0, H);
    g_sin[0x1040] = (u8)(fr(0, 2) == 0 ? fr(1, 3) : 0);
    s32 sc[2] = {fr(0x100, 0x10000), fr(0x100, 0x10000)}, spd = fr(-0x200, 0x200);
    u8 drawn0 = (u8)(fr(0, 4) == 0), on = (u8)fr(0, 1);
    if (fr(0, 1)) {   /* boundaries: identity view, particles straight ahead at chosen depths */
      for (int k = 0; k < 9; k++) I32(g_sin, 0x1c + 4 * k) = k % 4 == 0 ? 0x100 : 0;
      I32(sd0, 0x40) = fr(0x0a, 0x40); *(u16 *)(sd0 + 0x46) = 0x200;
      for (int i = 0; i < 24; i++) {
        s32 dep;
        switch (fr(0, 3)) {
          case 0: dep = 0xa00 + fr(0, 1); break;
          case 1: dep = (I32(sd0, 0x40) << 8) + fr(-1, 0x100); break;
          case 2: dep = ((I32(sd0, 0x40) >> 1) << 8) + fr(-1, 0x100); break;
          default: dep = fr(0xa00, 0x8000); break;
        }
        part0[i][0] = vp[0] + fr(-0x100, 0x100); part0[i][1] = vp[1] + dep; part0[i][2] = vp[2] + fr(-0x100, 0x100);
      }
    }
    u32 seed = rng_next(), fl = (u32)fr(0, 3);
    s16 ext[3] = {(s16)fr(0, 0x3000), (s16)fr(0, 0x3000), (s16)fr(0, 0x3000)}, ob[2][3];
    s32 rv[2] = {0, 0}, arg = fr(-0x4000, 0x4000), kk = fr(-0x20000, 0x20000);
    u32 h[2], so[2];
    for (int s = 0; s < 2; s++) {
      sg_copy(g_sin, 0);
      g_PolyPool = pool[0];
      for (int k = 0; k < 0x800; k++) pool[0][k] = 0xcc;
      for (int k = 0; k < 0x50; k++) sd[k] = sd0[k];
      for (int i = 0; i < 24; i++) for (int k = 0; k < 3; k++) parts[0][i][k] = part0[i][k];
      I32(sd, 0x24) = (s32)parts[0];
      ((s32 *)0x4b355c)[0] = vp[0]; ((s32 *)0x4b355c)[1] = vp[1]; ((s32 *)0x4b355c)[2] = vp[2];
      g_ViewScaleX = sc[0]; g_ViewScaleY = sc[1]; *g_DustSpeed = spd; g_DustDrawn = drawn0; g_DustOn = on;
      g_RandSeed = seed;
      trace_begin(defs, which == 3 ? 5 : 4);
      switch (which) {
        case 0: case 1: if (s) SpaceDust_Draw(sd); else ORIG(0x406080, void(__fastcall *)(u8 *))(sd); break;
        case 2: if (s) SpaceDust_Update(sd); else ORIG(0x406460, u8(__fastcall *)(u8 *))(sd); break;
        case 3: if (s) SpaceDust_DeletingDtor(sd, fl); else ORIG(0x406040, u8 *(__thiscall *)(u8 *, u32))(sd, fl); break;
        case 4: if (s) SpaceDust_dtor(sd); else ORIG(0x406060, void(__fastcall *)(u8 *))(sd); break;
        case 5: { s16 *r = s ? Vec3s_RandomInBox(ext, ob[s]) : ORIG(0x46d460, s16 *(__thiscall *)(const s16 *, s16 *))(ext, ob[s]); rv[s] = r == ob[s]; break; }
        case 6: rv[s] = s ? Random_Signed(arg) + Random_Percent(arg & 0x7f) * 7 + Random_Int(arg)
                          : ORIG(0x46fc50, s32(__cdecl *)(s32))(arg) + (ORIG(0x46fc70, u8(__cdecl *)(s32))(arg & 0x7f) & 1) * 7 + ORIG(0x46fc30, s32(__cdecl *)(s32))(arg); break;
        default: { s32 x = arg; s32 *r = s ? Fixed_MulAssign(&x, &kk) : ORIG(0x406440, s32 *(__thiscall *)(s32 *, const s32 *))(&x, &kk); rv[s] = x ^ (r == &x); break; }
      }
      trace_end();
      h[s] = trace_hash() ^ g_DustDrawn; so[s] = g_RandSeed;
      for (int i = 0; i < 24; i++) for (int k = 0; k < 3; k++) parts[1 + 0][i][k] = s ? parts[1][i][k] : parts[0][i][k];
      if (!s) for (int i = 0; i < 24; i++) for (int k = 0; k < 3; k++) parts[1][i][k] = parts[0][i][k];
      for (int k = 0; k < 0x50; k++) sdo[s][k] = sd[k];
      if (!s) for (int k = 0; k < 0x800; k++) pool[1][k] = pool[0][k];
      sg_copy(g_sout[s], 1);
      if (!s) { so[0] = g_RandSeed; }
      if (!s) { static u8 dd; dd = g_DustDrawn; (void)dd; }
    }
    int d = h[0] != h[1] || so[0] != so[1] || rv[0] != rv[1];
    if (which == 5) for (int k = 0; k < 3; k++) d |= ob[0][k] != ob[1][k];
    for (int k = 0; k < 0x800; k++) d |= pool[0][k] != pool[1][k];
    for (int i = 0; i < 24; i++) for (int k = 0; k < 3; k++) d |= parts[0][i][k] != parts[1][i][k];
    for (int k = 0; k < 0x50; k++) d |= sdo[0][k] != sdo[1][k];
    for (u32 k = 0; k < sizeof g_sout[0]; k++) d |= g_sout[0][k] != g_sout[1][k];
    if (d) { if (bad < 5) log_fmt("  dust case %d (%d)\n", it, which); bad++; }
  }
  g_RandSeed = seedsave;
  sg_copy(g_ssave, 0);
  for (int k = 0; k < 0x14; k++) ((u8 *)0x4b3554)[k] = gx[k];
  GLOBAL(0x4ab208, u32) = extra_save[0]; GLOBAL(0x4ab280, u32) = extra_save[1]; GLOBAL(0x4a4c3c, u32) = extra_save[2];
  return bad;
}
const Test sky_tests[] = {{"star field / sky", t_stars}, {"space dust / random", t_dust}, {0}};
#else
const Test sky_tests[] = {{0}};
#endif
