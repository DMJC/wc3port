/* Trigonometry: the lookup tables (in the code segment) and the Angle_*
   wrappers, plus the 2D vector helpers. Ported from the assembly.
   Angles: 1/256 degree (0x5a00 = 90 degrees); the tables step in 1/4 degree
   (angle >> 6); results are 8.8 fixed. */
#include "../port.h"

#define COS_TAB ((const u8 *)0x0046eaec)    /* cos, 0x169 bytes (entry 0 = 0x100 is implied) */
#define ACOS_TAB 0x0046ec55u                /* acos, u16 per 1/256 */
#define TAN_TAB 0x0046ee57u                 /* tan, u16 per 1/4 degree */
#define g_TanInf GLOBAL(0x004b1970, s32)
s32 __cdecl FixedMul(s32 a, s32 b);
#define FixedDiv_ ORIG(0x0046eabc, s32(__cdecl *)(s32, s32))
#define ApproxLen ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))
#define ShiftUp ORIG(0x0046daf0, u8(__thiscall *)(s32 *, s32, u32))
#define ShiftDown ORIG(0x0046db80, u8(__thiscall *)(s32 *, s32, u32))
#define FixedSqrt_ ORIG(0x0046fbf0, s32 *(__cdecl *)(s32 *, const s32 *))

static s32 cos_entry(s32 d) { return d ? COS_TAB[d] : 0x100; }

/* 0046f127 */
s32 __cdecl SinLookup(s32 a) {
  s32 d = a >> 6, neg = 0;
  if (d < 0) d += 0x5a0;
  d -= 0x168;
  if (d < 0) d = -d;
  else {
    d -= 0x168;
    if (d < 0) d += 0x168;
    else { neg = 1; d -= 0x168; if (d < 0) d = -d; }
  }
  s32 r = cos_entry(d);
  return neg ? -r : r;
}
/* 0046f16e */
s32 __cdecl CosLookup(s32 a) {
  s32 d = a >> 6, neg = 0;
  if (d < 0) d = -d;
  if ((u32)d >= 0x168) {
    neg = 1;
    d -= 0x2d0;
    if (d < 0) d = -d;
    else if (d >= 0x168) { neg = 0; d = -(d - 0x2d0); }
  }
  s32 r = cos_entry(d);
  return neg ? -r : r;
}
/* 0046f1bc. For a negative angle the original adds 0x5a0 to bx instead
   (sic: d is left negative, and the caller's ebx is changed; its one caller,
   Angle_Tan from Camera_ComputeProjection, does not use ebx after it) */
s32 __cdecl TanLookup(s32 a) {
  s32 d = a >> 6, neg = 0, r;
  if ((u32)d < 0x168) goto look;
  d -= 0x2d0;
  if (d >= 0) {
    if ((u32)d < 0x168) goto look;
    d -= 0x2d0;
  }
  d = -d;
  neg = 1;
  if (d == 0x167) { r = 0x7fffffff; goto done; }
look:
  r = *(const u16 *)(TAN_TAB + (u32)d * 2);
done:
  return neg ? -r : r;
}
/* 0046f26f / 0046f29e: an out-of-range input leaves eax as it came in,
   which in the only callers is the input itself */
s32 __cdecl AsinLookup(s32 x) {
  u32 d = x < 0 ? -(u32)x : (u32)x;
  if (d > 0x100) return x;
  s32 r = 0x5a00 - *(const u16 *)(ACOS_TAB + d * 2);
  return x < 0 ? -r : r;
}
s32 __cdecl AcosLookup(s32 x) {
  u32 d = x < 0 ? -(u32)x : (u32)x;
  if (d > 0x100) return x;
  s32 r = *(const u16 *)(ACOS_TAB + d * 2);
  return x < 0 ? 0xb400 - r : r;
}

/* 0046f8e0: into (-180, 180] degrees */
s32 *__thiscall Angle_Normalize(const s32 *a, s32 *out) {
  s32 v = *a;
  if (v < -0xb400) v += (s32)(((u32)(0xb3ff - v) / 0x16800u) * 0x16800u);
  if (v > 0xb400) v -= (s32)(((u32)(v + 0xb3ff) / 0x16800u) * 0x16800u);
  *out = v;
  return out;
}
#define Normalize ORIG(0x0046f8e0, s32 *(__thiscall *)(const s32 *, s32 *))
/* 0046f940 / 0046f970 */
s32 *__cdecl Angle_Cos(s32 *out, const s32 *a) { s32 n; *out = ORIG(0x0046f16e, s32(__cdecl *)(s32))(*Normalize(a, &n)); return out; }
s32 *__cdecl Angle_Sin(s32 *out, const s32 *a) { s32 n; *out = ORIG(0x0046f127, s32(__cdecl *)(s32))(*Normalize(a, &n)); return out; }
/* 0046f9a0: +-90 degrees give +-g_TanInf */
s32 *__cdecl Angle_Tan(s32 *out, const s32 *a) {
  s32 n, r;
  Normalize(a, &n);
  if ((n < 0 ? -n : n) == 0x5a00) r = n > 0 ? g_TanInf : -g_TanInf;
  else r = TanLookup(n);   /* direct: the original changes ebx (see TanLookup) */
  *out = r;
  return out;
}
/* 0046fa00 / 0046fa40: 0 outside -1..1 */
s32 *__cdecl Angle_Acos(s32 *out, const s32 *x) {
  s32 r = 0;
  if ((*x < 0 ? -*x : *x) <= 0x100) r = ORIG(0x0046f29e, s32(__cdecl *)(s32))(*x);
  *out = r;
  return out;
}
s32 *__cdecl Angle_Asin(s32 *out, const s32 *x) {
  s32 r = 0;
  if ((*x < 0 ? -*x : *x) <= 0x100) r = ORIG(0x0046f26f, s32(__cdecl *)(s32))(*x);
  *out = r;
  return out;
}
/* 0046fa80 / 0046fae0: of a / b (0 when b is 0) */
s32 *__cdecl Angle_AcosRatio(s32 *out, const s32 *a, const s32 *b) {
  if (!*b) { *out = 0; return out; }
  s32 q = FixedDiv_(*a, *b), r;
  *out = *ORIG(0x0046fa00, s32 *(__cdecl *)(s32 *, const s32 *))(&r, &q);
  return out;
}
s32 *__cdecl Angle_AsinRatio(s32 *out, const s32 *a, const s32 *b) {
  if (!*b) { *out = 0; return out; }
  s32 q = FixedDiv_(*a, *b), r;
  *out = *ORIG(0x0046fa40, s32 *(__cdecl *)(s32 *, const s32 *))(&r, &q);
  return out;
}

/* 0046ded0: |(x, y)|, scaled into range for the square root and back */
s32 *__thiscall Vec3_LengthXY(const s32 *v, s32 *out) {
  s32 a[3] = {v[0] < 0 ? -v[0] : v[0], v[1] < 0 ? -v[1] : v[1], 0}, len;
  u8 down = 0, up = ShiftUp(a, 0x10, 1);
  if (!up) down = ShiftDown(a, 0x400, 1);
  s32 sq = FixedMul(a[0], a[0]) + FixedMul(a[1], a[1]);
  FixedSqrt_(&len, &sq);
  if (up) len >>= up;
  else if (down) len <<= down;
  *out = len;
  return out;
}
/* 0046dfa0 */
s32 *__fastcall Vec2_Normalize(s32 *v) {
  s32 len = ApproxLen(v[0], v[1], 0);
  if (len) { v[0] = FixedDiv_(v[0], len); v[1] = FixedDiv_(v[1], len); }
  return v;
}
/* 0046dff0: returns 0x100 */
s32 __fastcall Matrix34_SetIdentity(s32 *m) {
  for (int i = 1; i < 12; i++) m[i] = 0;
  m[0] = m[5] = m[10] = 0x100;
  return 0x100;
}

const Hook trig_hooks[] = {
  {0x0046f127, (void *)SinLookup, "SinLookup"}, {0x0046f16e, (void *)CosLookup, "CosLookup"},
  {0x0046f1bc, (void *)TanLookup, "TanLookup"}, {0x0046f26f, (void *)AsinLookup, "AsinLookup"},
  {0x0046f29e, (void *)AcosLookup, "AcosLookup"}, {0x0046f8e0, (void *)Angle_Normalize, "Angle_Normalize"},
  {0x0046f940, (void *)Angle_Cos, "Angle_Cos"}, {0x0046f970, (void *)Angle_Sin, "Angle_Sin"},
  {0x0046f9a0, (void *)Angle_Tan, "Angle_Tan"}, {0x0046fa00, (void *)Angle_Acos, "Angle_Acos"},
  {0x0046fa40, (void *)Angle_Asin, "Angle_Asin"}, {0x0046fa80, (void *)Angle_AcosRatio, "Angle_AcosRatio"},
  {0x0046fae0, (void *)Angle_AsinRatio, "Angle_AsinRatio"}, {0x0046ded0, (void *)Vec3_LengthXY, "Vec3_LengthXY"},
  {0x0046dfa0, (void *)Vec2_Normalize, "Vec2_Normalize"}, {0x0046dff0, (void *)Matrix34_SetIdentity, "Matrix34_SetIdentity"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests */
/* calls fn(a, b) (cdecl) keeping ebx, for the original TanLookup */
s32 __cdecl ebx_safe(u32 fn, u32 a, u32 b);
__asm__(".globl " SYM(ebx_safe) "\n" SYM(ebx_safe) ":\n push %ebx\n pushl 0x10(%esp)\n pushl 0x10(%esp)\n call *0x10(%esp)\n add $8, %esp\n pop %ebx\n ret\n");
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
/* angles: mostly within a few turns (the tables are read past their end
   otherwise, as in the original), with the quadrant boundaries */
static s32 angle(void) {
  switch (rng_next() % 4) {
    case 0: return fr(-3, 3) * 0x5a00 + fr(-0x80, 0x80);
    case 1: return fr(-0x5a00, 0x5a00);
    default: return fr(-0x2d000, 0x2d000);
  }
}
static int t_lookup(void) {
  int bad = 0;
  for (int i = 0; i < 60000; i++) {
    s32 a = angle(), x = i % 4 == 0 ? fr(-0x110, 0x110) : fr(-0x100, 0x100);
    if (i < 0x2000) a = (i - 0x1000) * 64 + (i & 63);   /* every table step near 0, both signs */
    s32 ta = a;
    if (ta < 0 && ta >> 6 < -0x2d0) ta = -ta;   /* the negative tan path reads 2 * d past the table */
    bad += SinLookup(a) != ORIG(0x46f127, s32(__cdecl *)(s32))(a);
    bad += CosLookup(a) != ORIG(0x46f16e, s32(__cdecl *)(s32))(a);
    bad += TanLookup(ta) != ebx_safe(0x46f1bc, (u32)ta, 0);
    if ((x < 0 ? -x : x) <= 0x100) {
      bad += AsinLookup(x) != ORIG(0x46f26f, s32(__cdecl *)(s32))(x);
      bad += AcosLookup(x) != ORIG(0x46f29e, s32(__cdecl *)(s32))(x);
    }
  }
  return bad;
}
static int t_angle(void) {
  int bad = 0;
  for (int i = 0; i < 60000; i++) {
    s32 a = i % 5 == 0 ? (s32)rng_next() : angle(), o[2], *r[2];
    if (i % 7 == 0) a = fr(-4, 4) * 0xb400 + fr(-1, 1);
    r[0] = ORIG(0x46f8e0, s32 *(__thiscall *)(const s32 *, s32 *))(&a, &o[0]); r[1] = Angle_Normalize(&a, &o[1]);
    if (o[0] != o[1] || r[0] != &o[0] || r[1] != &o[1]) { if (bad < 6) log_fmt("  norm a %x: %x %x\n", a, o[0], o[1]); bad++; }
    if (i % 5 == 0) continue;
    if (i % 3 == 0) a = fr(-3, 3) * 0x5a00 + fr(-0x40, 0x40);
    s32 *(__cdecl *fn[3])(s32 *, const s32 *) = {Angle_Cos, Angle_Sin, Angle_Tan};
    static const u32 oa[3] = {0x46f940, 0x46f970, 0x46f9a0};
    for (int k = 0; k < 3; k++) {
      s32 *p1 = fn[k](&o[1], &a), *p0 = (s32 *)ebx_safe(oa[k], (u32)&o[0], (u32)&a);
      if (o[0] != o[1] || p0 != &o[0] || p1 != &o[1]) { if (bad < 6) log_fmt("  angle fn %d a %x: %x %x\n", k, a, o[0], o[1]); bad++; }
    }
    s32 x = i % 2 ? fr(-0x110, 0x110) : (s32)rng_next(), y = fr(-0x30000, 0x30000);
    /* (x = INT_MIN reaches the lookup out of range, which returns the eax it
       came in with: the input in game, the call address under ORIG here) */
    s32 p1 = *Angle_Acos(&o[1], &x), p0 = *ORIG(0x46fa00, s32 *(__cdecl *)(s32 *, const s32 *))(&o[0], &x);
    if (p0 != p1) { if (bad < 6) log_fmt("  acos %x: %x %x\n", x, p0, p1); bad++; }
    p1 = *Angle_Asin(&o[1], &x); p0 = *ORIG(0x46fa40, s32 *(__cdecl *)(s32 *, const s32 *))(&o[0], &x);
    if (p0 != p1) { if (bad < 6) log_fmt("  asin %x: %x %x\n", x, p0, p1); bad++; }
    if (i % 13 == 0) y = 0;
    s32 xr = fr(-0x30000, 0x30000);
    bad += *Angle_AcosRatio(&o[1], &xr, &y) != *ORIG(0x46fa80, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))(&o[0], &xr, &y);
    bad += *Angle_AsinRatio(&o[1], &xr, &y) != *ORIG(0x46fae0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))(&o[0], &xr, &y);
  }
  return bad;
}
static int t_vec2(void) {
  int bad = 0;
  for (int i = 0; i < 30000; i++) {
    s32 sh = fr(0, 22), v[2] = {fr(-0x7fffff, 0x7fffff) >> sh, fr(-0x7fffff, 0x7fffff) >> sh}, o[2], w[2][2];
    if (i % 9 == 0) v[0] = 0;
    if (i % 17 == 0) v[0] = v[1] = 0;
    s32 *r1 = Vec3_LengthXY(v, &o[1]), *r0 = ORIG(0x46ded0, s32 *(__thiscall *)(const s32 *, s32 *))(v, &o[0]);
    bad += o[0] != o[1] || r0 != &o[0] || r1 != &o[1];
    s32 sv = fr(0, 3) ? 0x7fff : 0x7fffff;   /* FixedDiv by the length must not overflow */
    w[0][0] = w[1][0] = fr(-sv, sv); w[0][1] = w[1][1] = fr(-sv, sv);
    if (i % 9 == 0) w[0][0] = w[1][0] = w[0][1] = w[1][1] = 0;
    s32 *q0 = ORIG(0x46dfa0, s32 *(__fastcall *)(s32 *))(w[0]), *q1 = Vec2_Normalize(w[1]);
    bad += w[0][0] != w[1][0] || w[0][1] != w[1][1] || q0 != w[0] || q1 != w[1];
    s32 m[2][12];
    for (int k = 0; k < 12; k++) m[0][k] = m[1][k] = (s32)rng_next();
    bad += ORIG(0x46dff0, s32(__fastcall *)(s32 *))(m[0]) != Matrix34_SetIdentity(m[1]);
    for (int k = 0; k < 12; k++) bad += m[0][k] != m[1][k];
  }
  return bad;
}
const Test trig_tests[] = {{"trig lookups", t_lookup}, {"trig angles", t_angle}, {"vec2 helpers", t_vec2}, {0}};
#else
const Test trig_tests[] = {{0}};
#endif
