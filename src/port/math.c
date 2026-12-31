/* Fixed-point math (24.8). Ported from WC3W.EXE; each function notes its
   original address. Semantics checked against the original machine code:
   FixedMul = imul; shrd eax,edx,8.  FixedDiv = cdq; shld/shl 8; idiv (faults
   on overflow or /0 like the original, hence inline asm).  */
#include "../port.h"

/* 0046eacf */
s32 __cdecl FixedMul(s32 a, s32 b) { return (s32)(((s64)a * b) >> 8); }

/* 0046eabc */
s32 __cdecl FixedDiv(s32 a, s32 b) {
  s32 q;
  __asm__ volatile("cdq\n\tshld $8, %%eax, %%edx\n\tshl $8, %%eax\n\tidivl %2"
                   : "=a"(q) : "a"(a), "rm"(b) : "edx", "cc");
  return q;
}

/* 0046eade: (a*b)/c with a 64-bit intermediate. */
s32 __cdecl Int_MulDiv(s32 a, s32 b, s32 c) {
  s32 q;
  __asm__ volatile("imull %2\n\tidivl %3" : "=a"(q) : "a"(a), "rm"(b), "rm"(c) : "edx", "cc");
  return q;
}

/* 0046f652 */
s32 __cdecl Vec3_Dot(const s32 *a, const s32 *b) {
  s64 s = (s64)a[0] * b[0] + (s64)a[1] * b[1] + (s64)a[2] * b[2];
  return (s32)(s >> 8);
}

/* 0046d5e0: out = a x b; returns out (Ghidra typed it void, but every
   caller uses the pointer left in EAX). */
s32 *__cdecl Vec3_Cross(s32 *out, const s32 *a, const s32 *b) {
  s32 x = FixedMul(a[1], b[2]) - FixedMul(a[2], b[1]);
  s32 y = FixedMul(a[2], b[0]) - FixedMul(a[0], b[2]);
  s32 z = FixedMul(a[0], b[1]) - FixedMul(a[1], b[0]);
  out[0] = x; out[1] = y; out[2] = z;
  return out;
}

/* 0046f683: v = M v (rows of a 3x3 matrix), in place; returns v. */
s32 *__cdecl Vec3_MulMatrix(s32 *v, const s32 *m) {
  s32 x = v[0], y = v[1], z = v[2];
  for (int r = 0; r < 3; r++)
    v[r] = (s32)(((s64)x * m[3 * r] + (s64)y * m[3 * r + 1] + (s64)z * m[3 * r + 2]) >> 8);
  return v;
}

/* 0046f717: v = M^T v, in place; returns v. */
s32 *__cdecl Vec3_MulMatrixT(s32 *v, const s32 *m) {
  s32 x = v[0], y = v[1], z = v[2];
  for (int c = 0; c < 3; c++)
    v[c] = (s32)(((s64)x * m[c] + (s64)y * m[3 + c] + (s64)z * m[6 + c]) >> 8);
  return v;
}

/* 0046f320: max + 11/32 mid + 1/4 min (approximate Euclidean length). */
s32 __cdecl Vec3_ApproxLength(s32 x, s32 y, s32 z) {
  u32 a = (u32)(x < 0 ? -x : x), b = (u32)(y < 0 ? -y : y), c = (u32)(z < 0 ? -z : z), t;
  if (a < b) { t = a; a = b; b = t; }      /* a >= b */
  if (a < c) { t = a; a = c; c = t; }      /* a = max */
  if (b < c) { t = b; b = c; c = t; }      /* b = mid, c = min */
  return (s32)(a + (c >> 2) + (b >> 2) + (b >> 3) - (b >> 5));
}

/* 0047512b: *out = (a*b + 0x8000) >> 16 (16.16 multiply, rounded). */
void __cdecl Fixed16_MulTo(s32 a, s32 b, s32 *out) { *out = (s32)(((s64)a * b + 0x8000) >> 16); }


/* 00490730: (a*b + 2^29) >> 30, low 32 bits (2.30 fixed multiply, rounded). */
s32 __cdecl Fixed30_Mul(s32 a, s32 b) { return (s32)(u32)((u64)((s64)a * b + 0x20000000) >> 30); }

/* 004907d0: (a << 30) / b on magnitudes, rounded half up, sign applied
   after (divl: faults on overflow or /0 like the original). */
s32 __cdecl Fixed30_Div(s32 a, s32 b) {
  int neg = 0;
  u32 n = (u32)a, d = (u32)b, q, r;
  if (a < 0) { neg++; n = -n; }
  if (b < 0) { neg--; d = -d; }
  __asm__ volatile("divl %4" : "=a"(q), "=d"(r) : "a"(n << 30), "d"((u32)((s32)n >> 2)), "rm"(d) : "cc");
  if ((d >> 1) + (d & 1) - 1 < r) q++;
  return neg ? -(s32)q : (s32)q;
}

/* 0046f365: floor(sqrt(v << 8)) bit by bit, 20 steps of 2 bits over the
   40-bit value (24.8 result); negative gives 0 */
s32 __cdecl Fixed_Isqrt(s32 v) {
  if (v < 0) return 0;
  u64 n = (u64)(u32)v << 8;
  u32 rem = 0, root = 0;
  for (int i = 0; i < 20; i++) {
    rem = (rem << 2) | (u32)(n >> 38 & 3);
    n = (n << 2) & 0xffffffffffull;
    root <<= 1;
    u32 t = (root << 1) | 1;
    if (t <= rem) { rem -= t; root++; }
  }
  return (s32)root;
}
/* 0046fbf0: *out = sqrt(*in); negative gives 0xb505 */
s32 *__cdecl FixedSqrt(s32 *out, const s32 *in) { *out = *in < 0 ? 0xb505 : Fixed_Isqrt(*in); return out; }
static s32 iabs(s32 x) { return x < 0 ? -x : x; }
/* 0046daf0: shift left by step until a component (absolute) reaches
   limit << 8; returns the total shift (u8). All zero: 0. */
u8 __thiscall Vec3_ShiftUpToRange(s32 *v, s32 limit, u32 step) {
  s32 a = iabs(v[0]), b = iabs(v[1]), c = iabs(v[2]);
  if (!(a | b | c)) return 0;
  u8 sh = 0;
  s32 lim = limit << 8;
  while (a < lim && b < lim && c < lim) { a <<= (u8)step; b <<= (u8)step; c <<= (u8)step; sh = (u8)(sh + step); }
  if (sh) { v[0] <<= sh; v[1] <<= sh; v[2] <<= sh; }
  return sh;
}
/* 0046db80: shift right (arithmetic) by step until no component exceeds limit << 8 */
u8 __thiscall Vec3_ShiftDownToRange(s32 *v, s32 limit, u32 step) {
  s32 a = iabs(v[0]), b = iabs(v[1]), c = iabs(v[2]);
  u8 sh = 0;
  s32 lim = limit << 8;
  while (a > lim || b > lim || c > lim) { a >>= (u8)step; b >>= (u8)step; c >>= (u8)step; sh = (u8)(sh + step); }
  if (sh) { v[0] >>= sh; v[1] >>= sh; v[2] >>= sh; }
  return sh;
}
/* 0046d4c0: exact length: scale |v| up (to 0x1000) or down (to 0x40000),
   sqrt of the FixedMul squares, scale back */
s32 *__thiscall Vec3_Length(const s32 *v, s32 *out) {   /* returns out */
  s32 a[3] = {iabs(v[0]), iabs(v[1]), iabs(v[2])}, sq, len;
  u8 down = 0, up = Vec3_ShiftUpToRange(a, 0x10, 1);
  if (!up) down = Vec3_ShiftDownToRange(a, 0x400, 1);
  sq = FixedMul(a[0], a[0]) + FixedMul(a[1], a[1]) + FixedMul(a[2], a[2]);
  FixedSqrt(&len, &sq);
  if (up) len >>= up;
  else if (down) len <<= down;
  *out = len;
  return out;
}
/* 16.16 with rounding (00490694-004906fe). Mul: (a*b + 0x8000) >> 16, the
   low dword; MulHi: (a*b + 0x80000000) >> 32. Div: |a| << 16 over |b|
   unsigned (faulting like the original on overflow or /0), rounded up when
   the remainder reaches ceil(|b|/2), negated when exactly one is negative. */
s32 __cdecl Fixed16_MulRound(s32 a, s32 b) { return (s32)(u32)(((s64)a * b + 0x8000) >> 16); }
s32 __cdecl Fixed16_MulHiRound(s32 a, s32 b) { return (s32)(((s64)a * b + 0x80000000ll) >> 32); }
s32 __cdecl Fixed16_DivRound(s32 a, s32 b) {
  int neg = (a < 0) != (b < 0);
  u32 ua = a < 0 ? 0u - (u32)a : (u32)a, ub = b < 0 ? 0u - (u32)b : (u32)b, q, r;
  __asm__ volatile("divl %4" : "=a"(q), "=d"(r) : "a"(ua << 16), "d"(ua >> 16), "rm"(ub) : "cc");
  if ((ub >> 1) + (ub & 1) - 1 < r) q++;
  return neg ? (s32)(0u - q) : (s32)q;
}

const Hook math_hooks[] = {
  {0x00490694, (void *)Fixed16_MulRound, "Fixed16_MulRound"}, {0x004906ac, (void *)Fixed16_MulHiRound, "Fixed16_MulHiRound"},
  {0x004906c4, (void *)Fixed16_DivRound, "Fixed16_DivRound"},
  {0x0046f365, (void *)Fixed_Isqrt, "FUN_0046f365"}, {0x0046fbf0, (void *)FixedSqrt, "FixedSqrt"},
  {0x0046daf0, (void *)Vec3_ShiftUpToRange, "Vec3_ShiftUpToRange"}, {0x0046db80, (void *)Vec3_ShiftDownToRange, "Vec3_ShiftDownToRange"},
  {0x0046d4c0, (void *)Vec3_Length, "Vec3_Length"},
  {0x00490730, (void *)Fixed30_Mul, "Fixed30_Mul"},
  {0x004907d0, (void *)Fixed30_Div, "Fixed30_Div"},
  {0x0046eacf, (void *)FixedMul, "FixedMul"},
  {0x0046eabc, (void *)FixedDiv, "FixedDiv"},
  {0x0046eade, (void *)Int_MulDiv, "Int_MulDiv"},
  {0x0046f652, (void *)Vec3_Dot, "Vec3_Dot"},
  {0x0046d5e0, (void *)Vec3_Cross, "Vec3_Cross"},
  {0x0046f683, (void *)Vec3_MulMatrix, "Vec3_MulMatrix"},
  {0x0046f717, (void *)Vec3_MulMatrixT, "Vec3_MulMatrixT"},
  {0x0046f320, (void *)Vec3_ApproxLength, "Vec3_ApproxLength"},
  {0x0047512b, (void *)Fixed16_MulTo, "Fixed16_MulTo"},
  {0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests: ported vs original on deterministic random inputs */
#define N 20000
static s32 rnd(void) { u32 r = rng_next(); switch (r & 3) { case 0: return (s32)rng_next(); case 1: return (s32)(rng_next() >> 8) - 0x800000; case 2: return (s32)(rng_next() & 0xffff) - 0x8000; default: return (s32)(rng_next() >> 20) - 0x800; } }

static int t_mul(void) { int bad = 0; for (int i = 0; i < N; i++) { s32 a = rnd(), b = rnd(); bad += FixedMul(a, b) != ORIG(0x46eacf, s32(__cdecl *)(s32, s32))(a, b); } return bad; }
static int t_div(void) { int bad = 0; for (int i = 0; i < N; i++) { s32 a = (s32)(rng_next() >> 9) - 0x400000, b = rnd(); if (!b) continue; bad += FixedDiv(a, b) != ORIG(0x46eabc, s32(__cdecl *)(s32, s32))(a, b); } return bad; }
static int t_muldiv(void) { int bad = 0; for (int i = 0; i < N; i++) { s32 a = (s32)(rng_next() & 0xffff) - 0x8000, b = (s32)(rng_next() & 0xffff) - 0x8000, c = rnd(); if (!c) continue; bad += Int_MulDiv(a, b, c) != ORIG(0x46eade, s32(__cdecl *)(s32, s32, s32))(a, b, c); } return bad; }
static void rv(s32 *v, int n) { for (int i = 0; i < n; i++) v[i] = rnd(); }
static int t_dot(void) { int bad = 0; s32 a[3], b[3]; for (int i = 0; i < N; i++) { rv(a, 3); rv(b, 3); bad += Vec3_Dot(a, b) != ORIG(0x46f652, s32(__cdecl *)(const s32 *, const s32 *))(a, b); } return bad; }
static int t_cross(void) { int bad = 0; s32 a[3], b[3], o1[3], o2[3]; for (int i = 0; i < N; i++) { rv(a, 3); rv(b, 3); s32 *r1 = Vec3_Cross(o1, a, b); s32 *r2 = ORIG(0x46d5e0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))(o2, a, b); bad += r1 != o1 || r2 != o2 || o1[0] != o2[0] || o1[1] != o2[1] || o1[2] != o2[2]; } return bad; }
static int t_mat(u32 orig, s32 *(__cdecl *port)(s32 *, const s32 *)) { int bad = 0; s32 m[9], v1[3], v2[3]; for (int i = 0; i < N; i++) { rv(m, 9); rv(v1, 3); v2[0] = v1[0]; v2[1] = v1[1]; v2[2] = v1[2]; s32 *r1 = port(v1, m); s32 *r2 = ORIG(orig, s32 *(__cdecl *)(s32 *, const s32 *))(v2, m); bad += r1 != v1 || r2 != v2 || v1[0] != v2[0] || v1[1] != v2[1] || v1[2] != v2[2]; } return bad; }
static int t_mm(void) { return t_mat(0x46f683, Vec3_MulMatrix); }
static int t_mmt(void) { return t_mat(0x46f717, Vec3_MulMatrixT); }
static int t_alen(void) { int bad = 0; for (int i = 0; i < N; i++) { s32 x = rnd(), y = rnd(), z = rnd(); bad += Vec3_ApproxLength(x, y, z) != ORIG(0x46f320, s32(__cdecl *)(s32, s32, s32))(x, y, z); } return bad; }
static int t_m16(void) { int bad = 0; for (int i = 0; i < N; i++) { s32 a = rnd(), b = rnd(), o1, o2; Fixed16_MulTo(a, b, &o1); ORIG(0x47512b, void(__cdecl *)(s32, s32, s32 *))(a, b, &o2); bad += o1 != o2; } return bad; }

static int t_m30(void) { int bad = 0; for (int i = 0; i < N; i++) { s32 a = rnd(), b = rnd(); bad += Fixed30_Mul(a, b) != ORIG(0x490730, s32(__cdecl *)(s32, s32))(a, b); } return bad; }
static int t_d30(void) { int bad = 0; for (int i = 0; i < N; i++) { s32 b = rnd(), a = (s32)(rng_next() >> 12) - 0x80000; if (!b) continue;
  s64 lim = (s64)(b < 0 ? -(s64)b : b) << 1; if ((a < 0 ? -(s64)a : a) >= lim) a %= (s32)(lim > 0x7fffffff ? 0x7fffffff : lim);   /* quotient fits */
  bad += Fixed30_Div(a, b) != ORIG(0x4907d0, s32(__cdecl *)(s32, s32))(a, b); } return bad; }
static int t_f16(void) {
  int bad = 0;
  for (int i = 0; i < N; i++) {
    s32 a = rnd(), b = rnd();
    bad += Fixed16_MulRound(a, b) != ORIG(0x490694, s32(__cdecl *)(s32, s32))(a, b);
    bad += Fixed16_MulHiRound(a, b) != ORIG(0x4906ac, s32(__cdecl *)(s32, s32))(a, b);
    if (i & 1) a = (s32)(rng_next() >> (8 + (rng_next() & 15))) * (rng_next() & 2 ? -1 : 1);
    if (!b) continue;
    u32 ua = a < 0 ? 0u - (u32)a : (u32)a, ub = b < 0 ? 0u - (u32)b : (u32)b;
    if ((ua >> 16) >= ub) continue;   /* the quotient overflows: both fault */
    if ((i & 7) == 3) {   /* remainder exactly half: b = 2^(16+j), |a| = odd multiple of 2^(j-1) */
      u32 j = (rng_next() % 14) + 1;
      ub = 1u << (16 + j); ua = ((rng_next() & 0x3fff) << j) + (1u << (j - 1)) + (rng_next() % 3 == 0);
    } else if ((i & 7) == 5) {   /* remainder half less one: b = k*2^17 + 1, |a| = b*m + k */
      u32 k = (rng_next() & 0x3fff) + 1;
      ub = k * 0x20000u + 1; ua = ub * (rng_next() & 1) + k - (rng_next() % 3 == 0);
    }
    if ((i & 7) == 3 || (i & 7) == 5) { a = rng_next() & 1 ? -(s32)ua : (s32)ua; b = rng_next() & 1 ? -(s32)ub : (s32)ub; if ((ua >> 16) >= ub) continue; }
    bad += Fixed16_DivRound(a, b) != ORIG(0x4906c4, s32(__cdecl *)(s32, s32))(a, b);
  }
  return bad;
}

static s32 rnd_nomin(void) { s32 x = rnd(); return x == (s32)0x80000000 ? 0 : x; }
static int t_sqrt(void) {
  int bad = 0;
  for (int i = 0; i < N; i++) {
    s32 v = i & 1 ? rnd() : (s32)(rng_next() >> (rng_next() & 31)), o0, o1;
    if ((i & 7) == 2) { s32 r = (s32)(rng_next() & 0xffff); v = (s32)(((u32)r * r) >> 8) + (s32)(rng_next() % 3) - 1; }   /* near squares */
    bad += Fixed_Isqrt(v) != ORIG(0x46f365, s32(__cdecl *)(s32))(v);
    FixedSqrt(&o1, &v); ORIG(0x46fbf0, s32 *(__cdecl *)(s32 *, const s32 *))(&o0, &v);
    bad += o0 != o1;
  }
  return bad;
}
static int t_vlen(void) {
  int bad = 0;
  for (int i = 0; i < N; i++) {
    s32 v[3], a[3], b[3], o0, o1;
    for (int k = 0; k < 3; k++) { v[k] = rnd_nomin(); if ((rng_next() & 3) == 0) v[k] = 0; }
    if ((i & 15) == 0) v[0] = v[1] = v[2] = 0;
    s32 lim = (s32)(rng_next() & 0x7ff) + 1; u32 st = (rng_next() & 3) + 1;
    for (int k = 0; k < 3; k++) a[k] = b[k] = v[k];
    if (v[0] | v[1] | v[2]) bad += (Vec3_ShiftUpToRange(a, lim, st) != ORIG(0x46daf0, u8(__thiscall *)(s32 *, s32, u32))(b, lim, st)) + (a[0] != b[0]) + (a[1] != b[1]) + (a[2] != b[2]);
    for (int k = 0; k < 3; k++) a[k] = b[k] = v[k];
    bad += (Vec3_ShiftDownToRange(a, lim, st) != ORIG(0x46db80, u8(__thiscall *)(s32 *, s32, u32))(b, lim, st)) + (a[0] != b[0]) + (a[1] != b[1]) + (a[2] != b[2]);
    s32 *p1 = Vec3_Length(v, &o1), *p0 = ORIG(0x46d4c0, s32 *(__thiscall *)(const s32 *, s32 *))(v, &o0);
    bad += o0 != o1 || p1 != &o1 || p0 != &o0;
  }
  return bad;
}
const Test math_tests[] = {
  {"Fixed sqrt", t_sqrt}, {"Vec3_Length / shift to range", t_vlen},
  {"Fixed30_Mul", t_m30}, {"Fixed30_Div", t_d30},
  {"FixedMul", t_mul}, {"FixedDiv", t_div}, {"Int_MulDiv", t_muldiv}, {"Vec3_Dot", t_dot},
  {"Vec3_Cross", t_cross}, {"Vec3_MulMatrix", t_mm}, {"Vec3_MulMatrixT", t_mmt},
  {"Vec3_ApproxLength", t_alen}, {"Fixed16_MulTo", t_m16}, {"Fixed16 rounding mul/div", t_f16}, {0}
};
#else
const Test math_tests[] = {{0}};
#endif
