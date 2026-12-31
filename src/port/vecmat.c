/* The rest of the vector / matrix library: projections, pitch / heading
   angles, 2D rotations, row rotations of a 3x3 matrix (pitch / roll / yaw
   with re-orthonormalization), orientation from a forward vector. Ported
   from the assembly. Matrices: 3 rows of 3 s32 (8.8); angles 1/256 degree. */
#include "../port.h"

#define FixedMul_ ORIG(0x0046eacf, s32(__cdecl *)(s32, s32))
#define Normalize ORIG(0x0046dc80, s32 *(__fastcall *)(s32 *))
#define NormalizeFast ORIG(0x0046dc20, s32 *(__fastcall *)(s32 *))
#define DotTo ORIG(0x0046d5b0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Cross ORIG(0x0046d5e0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define Length ORIG(0x0046d4c0, s32 *(__thiscall *)(const s32 *, s32 *))
#define LengthXY ORIG(0x0046ded0, s32 *(__thiscall *)(const s32 *, s32 *))
#define ShiftDown ORIG(0x0046db80, u8(__thiscall *)(s32 *, s32, u32))
#define SinL ORIG(0x0046f127, s32(__cdecl *)(s32))
#define CosL ORIG(0x0046f16e, s32(__cdecl *)(s32))
#define AngleCos ORIG(0x0046f940, s32 *(__cdecl *)(s32 *, const s32 *))
#define AngleSin ORIG(0x0046f970, s32 *(__cdecl *)(s32 *, const s32 *))
#define AcosRatio ORIG(0x0046fa80, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))
#define AsinRatio ORIG(0x0046fae0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))

static void cp3(s32 *d, const s32 *s) { d[0] = s[0]; d[1] = s[1]; d[2] = s[2]; }

/* 00427dd0 */
s32 *__cdecl FixedMul_To(s32 *out, const s32 *a, const s32 *b) { *out = FixedMul_(*a, *b); return out; }
/* 0046dc00: shift right by 3 until within limit; returns v */
s32 *__thiscall Vec3_ShiftDownToRange3(s32 *v, s32 limit) { ShiftDown(v, limit, 3); return v; }
#define ShiftDown3 ORIG(0x0046dc00, s32 *(__thiscall *)(s32 *, s32))
/* 0046dd90 */
s32 *__fastcall Vec3_ShiftDownTo256(s32 *v) { return ShiftDown3(v, 0x100); }
/* 0046d6a0: the part of v along axis */
s32 *__thiscall Vec3_ProjectOnto(const s32 *v, s32 *out, const s32 *axis) {
  s32 u[3], d;
  cp3(u, axis);
  Normalize(u);
  d = *DotTo(&d, v, u);
  u[0] = FixedMul_(u[0], d); u[1] = FixedMul_(u[1], d); u[2] = FixedMul_(u[2], d);
  cp3(out, u);
  return out;
}
/* 0046d740: v less its part along axis */
s32 *__thiscall Vec3_RejectFrom(const s32 *v, s32 *out, const s32 *axis) {
  s32 p[3], t[3];
  cp3(p, ORIG(0x0046d6a0, s32 *(__thiscall *)(const s32 *, s32 *, const s32 *))(v, t, axis));
  out[0] = v[0] - p[0]; out[1] = v[1] - p[1]; out[2] = v[2] - p[2];
  return out;
}
/* 0046d7c0: elevation of v (+-90 degrees; 0 length: 0x2d000) */
s32 *__thiscall Vec3_Pitch(const s32 *v, s32 *out) {
  s32 w[3], xy[2], h, len, t, r;
  cp3(w, v);
  ShiftDown3(w, 0x3e8);
  xy[0] = w[0]; xy[1] = w[1];
  LengthXY(xy, &h);
  s32 az = w[2] < 0 ? -w[2] : w[2];
  Length(w, &len);
  if (!len) r = 0x2d000;
  else if (az < h) r = *AsinRatio(&t, &w[2], &len);
  else { r = *AcosRatio(&t, &h, &len); if (w[2] < 0) r = -r; }
  *out = r;
  return out;
}
/* 0046d8a0: heading of v in the x-y plane (0 length: 0x2d000) */
s32 *__thiscall Vec3_Heading(const s32 *v, s32 *out) {
  s32 w[3], len, t, r;
  cp3(w, v);
  ShiftDown3(w, 0x3e8);
  w[2] = 0;
  Length(w, &len);
  s32 ax = v[0] < 0 ? -v[0] : v[0], ay = v[1] < 0 ? -v[1] : v[1];
  if (!len) { *out = 0x2d000; return out; }
  if (ay >= ax) {
    if (v[1] >= 0) r = *AsinRatio(&t, &w[0], &len);
    else if (v[0] >= 0) r = 0xb400 - *AsinRatio(&t, &w[0], &len);
    else r = -0xb400 - *AsinRatio(&t, &w[0], &len);
  } else {
    r = *AcosRatio(&t, &w[1], &len);
    if (v[0] < 0) r = -r;
  }
  *out = r;
  return out;
}
/* 0046d9d0 / 0046da60: rotate (y, z) / (x, y) by the raw angle (no
   normalization) */
s32 *__thiscall Vec3_RotateYZ(s32 *v, const s32 *a) {
  s32 y = v[1], s = SinL(*a), c = CosL(*a);
  v[1] = FixedMul_(v[1], c);
  v[1] += FixedMul_(v[2], s);
  v[2] = FixedMul_(v[2], c);
  v[2] -= FixedMul_(y, s);
  return v;
}
s32 *__thiscall Vec2_Rotate(s32 *v, const s32 *a) {
  s32 x = v[0], s = SinL(*a), c = CosL(*a);
  v[0] = FixedMul_(v[0], c);
  v[0] += FixedMul_(v[1], s);
  v[1] = FixedMul_(v[1], c);
  v[1] -= FixedMul_(x, s);
  return v;
}
/* 0046dd40: normalize, then scale (unless 1.0) */
s32 *__thiscall Vec3_SetLength(s32 *v, const s32 *len) {
  NormalizeFast(v);
  if (*len != 0x100) { v[0] = FixedMul_(v[0], *len); v[1] = FixedMul_(v[1], *len); v[2] = FixedMul_(v[2], *len); }
  return v;
}
/* 0046dda0: the angle between a and b (0 when either has no length) */
s32 *__thiscall Vec3_AngleBetween(const s32 *a, s32 *out, const s32 *b) {
  s32 wa[3], wb[3], la, lb, d;
  cp3(wa, a); cp3(wb, b);
  ShiftDown3(wa, 0x3e8);
  ShiftDown3(wb, 0x3e8);
  s32 *pb = Length(wb, &lb);
  s32 *pa = Length(wa, &la);
  s32 prod = FixedMul_(*pa, *pb);
  if (!prod) { *out = 0; return out; }
  d = *DotTo(&d, wa, wb);
  AcosRatio(out, &d, &prod);
  return out;
}
/* 0046de80: integer components; returns z << 8 */
s32 __thiscall Vec3_SetInt(s32 *v, s32 x, s32 y, s32 z) { v[0] = x << 8; v[1] = y << 8; v[2] = z << 8; return v[2]; }

/* rows a, b of m: a' = a cos + sg b sin, b' = b cos - sg a sin (sg -1
   for roll); under 0x38 (0.22 degree) nothing */
static s32 *rot_rows(s32 *m, const s32 *ang, int ra, int rb, int sg) {
  if ((*ang < 0 ? -*ang : *ang) < 0x38) return m;
  s32 c, s, t;
  c = *AngleCos(&t, ang);
  s = *AngleSin(&t, ang);
  s32 *A = m + 3 * ra, *B = m + 3 * rb, a0[3];
  cp3(a0, A);
  A[0] = FixedMul_(A[0], c); A[1] = FixedMul_(A[1], c); A[2] = FixedMul_(A[2], c);
  s32 b0 = FixedMul_(B[0], s), b1 = FixedMul_(B[1], s), b2 = FixedMul_(B[2], s);
  if (sg > 0) { A[0] += b0; A[1] += b1; A[2] += b2; }
  else { A[0] -= b0; A[1] -= b1; A[2] -= b2; }
  B[0] = FixedMul_(B[0], c); B[1] = FixedMul_(B[1], c); B[2] = FixedMul_(B[2], c);
  s32 p0 = FixedMul_(a0[0], s), p1 = FixedMul_(a0[1], s), p2 = FixedMul_(a0[2], s);
  if (sg > 0) { B[0] -= p0; B[1] -= p1; B[2] -= p2; }
  else { B[0] += p0; B[1] += p1; B[2] += p2; }
  return m;
}
/* 0046e1b0 / 0046e360 / 0046e510 */
s32 *__thiscall Matrix3_ApplyPitch(s32 *m, const s32 *a) { return rot_rows(m, a, 1, 2, 1); }
s32 *__thiscall Matrix3_ApplyRoll(s32 *m, const s32 *a) { return rot_rows(m, a, 0, 2, -1); }
s32 *__thiscall Matrix3_ApplyYaw(s32 *m, const s32 *a) { return rot_rows(m, a, 0, 1, 1); }
/* 0046e780 / 0046e7f0 / 0046e860: rebuild two rows by cross products
   (keeping row 0 / rows 0-1 / row 2), then normalize all three */
s32 *__fastcall Matrix3_OrthonormalizeKeepRow0(s32 *m) {
  s32 t[3];
  cp3(m + 6, Cross(t, m, m + 3));
  cp3(m + 3, Cross(t, m + 6, m));
  Normalize(m); Normalize(m + 3); Normalize(m + 6);
  return m;
}
s32 *__fastcall Matrix3_Orthonormalize(s32 *m) {
  s32 t[3];
  cp3(m + 6, Cross(t, m, m + 3));
  cp3(m, Cross(t, m + 3, m + 6));
  Normalize(m); Normalize(m + 3); Normalize(m + 6);
  return m;
}
s32 *__fastcall Matrix3_OrthonormalizeKeepRow2(s32 *m) {
  s32 t[3];
  cp3(m, Cross(t, m + 3, m + 6));
  cp3(m + 3, Cross(t, m + 6, m));
  Normalize(m); Normalize(m + 3); Normalize(m + 6);
  return m;
}
/* 0046e6c0 / 0046e6f0 / 0046e720: rotate, and re-orthonormalize above 0x38 */
s32 *__thiscall Matrix3_Pitch(s32 *m, const s32 *a) {
  ORIG(0x0046e1b0, s32 *(__thiscall *)(s32 *, const s32 *))(m, a);
  if ((*a < 0 ? -*a : *a) > 0x38) ORIG(0x0046e780, s32 *(__fastcall *)(s32 *))(m);
  return m;
}
s32 *__thiscall Matrix3_Roll(s32 *m, const s32 *a) {
  ORIG(0x0046e360, s32 *(__thiscall *)(s32 *, const s32 *))(m, a);
  if ((*a < 0 ? -*a : *a) > 0x38) ORIG(0x0046e7f0, s32 *(__fastcall *)(s32 *))(m);
  return m;
}
s32 *__thiscall Matrix3_Yaw(s32 *m, const s32 *a) {
  ORIG(0x0046e510, s32 *(__thiscall *)(s32 *, const s32 *))(m, a);
  if ((*a < 0 ? -*a : *a) > 0x38) ORIG(0x0046e860, s32 *(__fastcall *)(s32 *))(m);
  return m;
}
#define M3Pitch ORIG(0x0046e6c0, s32 *(__thiscall *)(s32 *, const s32 *))
#define M3Roll ORIG(0x0046e6f0, s32 *(__thiscall *)(s32 *, const s32 *))
#define M3Yaw ORIG(0x0046e720, s32 *(__thiscall *)(s32 *, const s32 *))
/* 0046e750 / 0046e180 */
s32 *__thiscall Matrix3_RotatePRY(s32 *m, const s32 *p, const s32 *r, const s32 *y) { M3Pitch(m, p); M3Roll(m, r); M3Yaw(m, y); return m; }
s32 *__thiscall Matrix3_RotatePRYVec(s32 *m, const s32 *v) { M3Pitch(m, v); M3Roll(m, v + 1); M3Yaw(m, v + 2); return m; }
/* 0046e8d0 / 0046e9c0: pitch / heading of row 1 */
s32 *__thiscall Matrix3_GetPitch(const s32 *m, s32 *out) {
  s32 t;
  *out = *ORIG(0x0046d7c0, s32 *(__thiscall *)(const s32 *, s32 *))(m + 3, &t);
  return out;
}
s32 *__thiscall Matrix3_GetHeading(const s32 *m, s32 *out) {
  s32 t;
  *out = *ORIG(0x0046d8a0, s32 *(__thiscall *)(const s32 *, s32 *))(m + 3, &t);
  return out;
}
/* 0046e8f0: roll: the angle of row 2 against (r1.y, -r1.x, 0) */
s32 *__thiscall Matrix3_GetRoll(const s32 *m, s32 *out) {
  if (!m[8]) { *out = 0; return out; }
  s32 w[3] = {m[4], -m[3], 0}, d, len, t, r;
  DotTo(&d, w, m + 6);
  Length(w, &len);
  r = len ? -*AcosRatio(&t, &d, &len) : 0;
  r += 0x5a00;
  if (m[8] < 0) {
    if (r > 0) r = 0xb400 - r;
    else if (r < 0) r = -0xb400 - r;
  }
  *out = r;
  return out;
}
/* 0046e9e0: row 1 = fwd (shifted down and normalized in place), row 0
   level and to the right, row 2 = row 0 x row 1. Straight up / down: fixed
   rows, returns 0; else returns the last Normalize's value */
u32 __thiscall Matrix3_FromForward(s32 *m, s32 *fwd) {
  ORIG(0x0046dd90, s32 *(__fastcall *)(s32 *))(fwd);
  Normalize(fwd);
  if (!fwd[0] && !fwd[1]) {
    m[0] = 0x100; m[8] = m[6] = m[4] = m[3] = m[2] = m[1] = 0;
    if (fwd[2] > 0) { m[5] = 0x100; m[7] = -0x100; }
    else { m[5] = -0x100; m[7] = 0x100; }
    return 0;
  }
  s32 t[3];
  cp3(m + 3, fwd);
  m[0] = fwd[1] << 5;
  m[1] = -(fwd[0] << 5);
  m[2] = 0;
  Normalize(m);
  cp3(m + 6, Cross(t, m, m + 3));
  return (u32)Normalize(m + 6);
}

const Hook vecmat_hooks[] = {
  {0x00427dd0, (void *)FixedMul_To, "FixedMul_To"}, {0x0046dc00, (void *)Vec3_ShiftDownToRange3, "Vec3_ShiftDownToRange3"},
  {0x0046dd90, (void *)Vec3_ShiftDownTo256, "Vec3_ShiftDownTo256"}, {0x0046d6a0, (void *)Vec3_ProjectOnto, "Vec3_ProjectOnto"},
  {0x0046d740, (void *)Vec3_RejectFrom, "Vec3_RejectFrom"}, {0x0046d7c0, (void *)Vec3_Pitch, "Vec3_Pitch"},
  {0x0046d8a0, (void *)Vec3_Heading, "Vec3_Heading"}, {0x0046d9d0, (void *)Vec3_RotateYZ, "Vec3_RotateYZ"},
  {0x0046da60, (void *)Vec2_Rotate, "Vec2_Rotate"}, {0x0046dd40, (void *)Vec3_SetLength, "Vec3_SetLength"},
  {0x0046dda0, (void *)Vec3_AngleBetween, "Vec3_AngleBetween"}, {0x0046de80, (void *)Vec3_SetInt, "Vec3_SetInt"},
  {0x0046e1b0, (void *)Matrix3_ApplyPitch, "Matrix3_ApplyPitch"}, {0x0046e360, (void *)Matrix3_ApplyRoll, "Matrix3_ApplyRoll"},
  {0x0046e510, (void *)Matrix3_ApplyYaw, "Matrix3_ApplyYaw"}, {0x0046e780, (void *)Matrix3_OrthonormalizeKeepRow0, "Matrix3_OrthonormalizeKeepRow0"},
  {0x0046e7f0, (void *)Matrix3_Orthonormalize, "Matrix3_Orthonormalize"}, {0x0046e860, (void *)Matrix3_OrthonormalizeKeepRow2, "Matrix3_OrthonormalizeKeepRow2"},
  {0x0046e6c0, (void *)Matrix3_Pitch, "Matrix3_Pitch"}, {0x0046e6f0, (void *)Matrix3_Roll, "Matrix3_Roll"},
  {0x0046e720, (void *)Matrix3_Yaw, "Matrix3_Yaw"}, {0x0046e750, (void *)Matrix3_RotatePRY, "Matrix3_RotatePRY"},
  {0x0046e180, (void *)Matrix3_RotatePRYVec, "Matrix3_RotatePRYVec"}, {0x0046e8d0, (void *)Matrix3_GetPitch, "FUN_0046e8d0"},
  {0x0046e9c0, (void *)Matrix3_GetHeading, "Matrix3_GetHeading"}, {0x0046e8f0, (void *)Matrix3_GetRoll, "FUN_0046e8f0"},
  {0x0046e9e0, (void *)Matrix3_FromForward, "Matrix3_FromForward"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests (early: the callees are the originals) */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 comp(void) {   /* a vector component at a random scale, sometimes 0 */
  if (rng_next() % 9 == 0) return 0;
  return fr(-0x7fffff, 0x7fffff) >> fr(0, 16);
}
static void rvec(s32 *v) { v[0] = comp(); v[1] = comp(); v[2] = comp(); }
static s32 ang(void) {
  switch (rng_next() % 4) {
    case 0: return fr(-0x40, 0x40);   /* around the 0x38 threshold */
    case 1: return fr(-2, 2) * 0x5a00 + fr(-2, 2);
    default: return fr(-0xb400, 0xb400);
  }
}
/* a rotation-like matrix (normalized random rows) or random rows */
static void rmat(s32 *m) {
  for (int i = 0; i < 9; i++) m[i] = fr(-0x100, 0x100);
  if (rng_next() % 3) { m[0] = 0x100; m[1] = m[2] = 0; m[3] = 0; m[4] = 0x100; m[5] = 0; m[6] = m[7] = 0; m[8] = 0x100; }
  if (rng_next() % 4 == 0) for (int i = 0; i < 9; i++) m[i] = fr(-0x100, 0x100);
}
static int same(const s32 *a, const s32 *b, int n) { for (int i = 0; i < n; i++) if (a[i] != b[i]) return 0; return 1; }
typedef s32 *(__thiscall *V2)(s32 *, s32 *);
typedef s32 *(__thiscall *V3)(s32 *, s32 *, const s32 *);
static int t_vec(void) {
  int bad = 0;
  for (int i = 0; i < 40000; i++) {
    int which = i % 11;
    s32 v[2][3], w[3], o[2][3], a = ang(), k = i % 7 == 0 ? (i % 2 ? 0 : 0x100) : fr(-0x400, 0x400), *r[2];
    rvec(v[0]); rvec(w);
    if (which == 2 && i % 3 == 0) { v[0][1] = 0; v[0][2] = i % 2 ? v[0][0] : -v[0][0]; }   /* |z| == |xy| */
    cp3(v[1], v[0]);
    for (int q = 0; q < 3; q++) o[0][q] = o[1][q] = 0x5555 + q;   /* outputs left alone show */
    if (which == 3 || which == 4) { v[0][0] >>= 6; v[0][1] >>= 6; v[0][2] >>= 6; cp3(v[1], v[0]); }
    switch (which) {
      case 0: r[0] = ORIG(0x46d6a0, V3)(v[0], o[0], w); r[1] = Vec3_ProjectOnto(v[1], o[1], w); break;
      case 1: r[0] = ORIG(0x46d740, V3)(v[0], o[0], w); r[1] = Vec3_RejectFrom(v[1], o[1], w); break;
      case 2: r[0] = ORIG(0x46d7c0, V2)(v[0], o[0]); r[1] = Vec3_Pitch(v[1], o[1]); break;
      case 3: r[0] = ORIG(0x46d8a0, V2)(v[0], o[0]); r[1] = Vec3_Heading(v[1], o[1]); break;
      case 4: r[0] = ORIG(0x46d9d0, V2)(v[0], &a); r[1] = Vec3_RotateYZ(v[1], &a); break;
      case 5: r[0] = ORIG(0x46da60, V2)(v[0], &a); r[1] = Vec2_Rotate(v[1], &a); break;
      case 6: r[0] = ORIG(0x46dd40, V2)(v[0], &k); r[1] = Vec3_SetLength(v[1], &k); break;
      case 7: r[0] = ORIG(0x46dda0, V3)(v[0], o[0], w); r[1] = Vec3_AngleBetween(v[1], o[1], w); break;
      case 8: r[0] = (s32 *)ORIG(0x46de80, s32(__thiscall *)(s32 *, s32, s32, s32))(v[0], a, k, i);
              r[1] = (s32 *)Vec3_SetInt(v[1], a, k, i); break;
      case 9: r[0] = ORIG(0x46dd90, s32 *(__fastcall *)(s32 *))(v[0]); r[1] = Vec3_ShiftDownTo256(v[1]);
              r[0] = r[0] == v[0] ? 0 : r[0]; r[1] = r[1] == v[1] ? 0 : r[1]; break;
      default: r[0] = ORIG(0x427dd0, s32 *(__cdecl *)(s32 *, const s32 *, const s32 *))(o[0], w, &k);
               r[1] = FixedMul_To(o[1], w, &k); break;
    }
    /* returned pointers as offsets into each side's own arrays */
    s32 d0 = (s32)((u8 *)r[0] - (u8 *)v[0]), d1 = (s32)((u8 *)r[1] - (u8 *)v[1]);
    s32 e0 = (s32)((u8 *)r[0] - (u8 *)o[0]), e1 = (s32)((u8 *)r[1] - (u8 *)o[1]);
    int ok = same(v[0], v[1], 3) && same(o[0], o[1], 3) && (which == 8 || which == 9 ? r[0] == r[1] : (d0 == d1 || e0 == e1));
    if (!ok) { if (bad < 6) log_fmt("  vec case %d (%d): %x %x / %x %x\n", i, which, v[0][0], v[1][0], o[0][0], o[1][0]); bad++; }
  }
  return bad;
}
static int t_mat3(void) {
  int bad = 0;
  for (int i = 0; i < 40000; i++) {
    int which = i % 14;
    s32 m[2][9], o[2] = {0, 0}, a[3] = {ang(), ang(), ang()}, f[2][3];
    u32 r[2];
    rmat(m[0]);
    for (int k = 0; k < 9; k++) m[1][k] = m[0][k];
    rvec(f[0]); cp3(f[1], f[0]);
    if (i % 23 == 0) { f[0][0] = f[0][1] = 0; f[0][2] = fr(-0x1000, 0x1000); cp3(f[1], f[0]); }
    typedef s32 *(__thiscall *M1)(s32 *, const s32 *);
    static const u32 oa[] = {0x46e1b0, 0x46e360, 0x46e510, 0x46e6c0, 0x46e6f0, 0x46e720, 0x46e180};
    static M1 pa[] = {Matrix3_ApplyPitch, Matrix3_ApplyRoll, Matrix3_ApplyYaw, Matrix3_Pitch, Matrix3_Roll, Matrix3_Yaw, Matrix3_RotatePRYVec};
    if (which < 7) { r[0] = (u32)ORIG(oa[which], M1)(m[0], a) - (u32)m[0]; r[1] = (u32)pa[which](m[1], a) - (u32)m[1]; }
    else switch (which) {
      case 7: r[0] = (u32)ORIG(0x46e750, s32 *(__thiscall *)(s32 *, const s32 *, const s32 *, const s32 *))(m[0], a, a + 1, a + 2) - (u32)m[0];
              r[1] = (u32)Matrix3_RotatePRY(m[1], a, a + 1, a + 2) - (u32)m[1]; break;
      case 8: r[0] = (u32)ORIG(0x46e780, s32 *(__fastcall *)(s32 *))(m[0]) - (u32)m[0]; r[1] = (u32)Matrix3_OrthonormalizeKeepRow0(m[1]) - (u32)m[1]; break;
      case 9: r[0] = (u32)ORIG(0x46e7f0, s32 *(__fastcall *)(s32 *))(m[0]) - (u32)m[0]; r[1] = (u32)Matrix3_Orthonormalize(m[1]) - (u32)m[1]; break;
      case 10: r[0] = (u32)ORIG(0x46e860, s32 *(__fastcall *)(s32 *))(m[0]) - (u32)m[0]; r[1] = (u32)Matrix3_OrthonormalizeKeepRow2(m[1]) - (u32)m[1]; break;
      case 11: r[0] = (u32)ORIG(0x46e8d0, s32 *(__thiscall *)(const s32 *, s32 *))(m[0], &o[0]) - (u32)&o[0];
               r[1] = (u32)Matrix3_GetPitch(m[1], &o[1]) - (u32)&o[1];
               r[0] += (u32)*ORIG(0x46e9c0, s32 *(__thiscall *)(const s32 *, s32 *))(m[0], &o[0]) << 4;
               r[1] += (u32)*Matrix3_GetHeading(m[1], &o[1]) << 4; break;
      case 12: r[0] = (u32)ORIG(0x46e8f0, s32 *(__thiscall *)(const s32 *, s32 *))(m[0], &o[0]) - (u32)&o[0];
               r[1] = (u32)Matrix3_GetRoll(m[1], &o[1]) - (u32)&o[1]; break;
      default: {
        u32 x0 = ORIG(0x46e9e0, u32(__thiscall *)(s32 *, s32 *))(m[0], f[0]), x1 = Matrix3_FromForward(m[1], f[1]);
        /* the value is the last Normalize's (a pointer into m: as an offset) */
        r[0] = x0 ? x0 - (u32)m[0] : 0; r[1] = x1 ? x1 - (u32)m[1] : 0; break; }
    }
    int ok = r[0] == r[1] && o[0] == o[1] && same(m[0], m[1], 9) && same(f[0], f[1], 3);
    if (!ok) { if (bad < 6) log_fmt("  mat3 case %d (%d): %x %x\n", i, which, r[0], r[1]); bad++; }
  }
  return bad;
}
const Test vecmat_tests[] = {{"vector helpers", t_vec}, {"matrix rotations", t_mat3}, {0}};
#else
const Test vecmat_tests[] = {{0}};
#endif
