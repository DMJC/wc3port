/* The nav route: the player's mission program as a list of route orders
   (nav points, landing, escort / destroy parts, ...), stepping through
   them, and the per-frame check that completes the current one. Ported
   from the assembly.

   NavRoute (mission +0x95): +0 entries (8 bytes: order, done), +4 count,
   +8 current, +0xc / +0x10 the current order's opcode and operand,
   +0x14 / +0x18 its 0xfeed00ac / 0xfeed0009 modifiers (-1: none).
   An order is an (opcode, operand) pair in the program; modifiers follow
   it; 0xfeed0000 ends the program. */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define VT(o, off, T) ((T)((*(void *P32 *P32 *)(o))[(off) / 4]))

#define Vec2_Normalize ORIG(0x0046dfa0, s32 *(__fastcall *)(s32 *))
#define Angle_Atan2 ORIG(0x00468be0, void(__cdecl *)(s32 *, s32 *, s32 *))
#define operator_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define FatalErrorF ORIG(0x004702b0, void(__cdecl *)(const char *, ...))
#define SpotList_GetPosition ORIG(0x0044f8a0, s32 *(__thiscall *)(u8 *, s32 *, s32))
#define Part_GetPosition ORIG(0x0044ea80, s32 *(__thiscall *)(u8 *, s32 *))
#define Spot_GetPosition ORIG(0x0044c4d0, s32 *(__thiscall *)(u8 *, s32 *))
#define PartList_FindById ORIG(0x0044f120, u8 *(__thiscall *)(u8 *, s32))
#define Vec3_ApproxLength ORIG(0x0046f320, s32(__cdecl *)(s32, s32, s32))

#define g_Mission GLOBAL(0x004a41ac, u8 *P32)
#define OP(n) ((s32)(0xfeed0000u + (n)))

/* 00468c40: the signed heading change from a to b (2D), in degrees*0x100/0x100 */
s32 __cdecl Vec2_HeadingDelta(const s32 *a, const s32 *b) {
  s32 va[2] = {a[0], a[1]}, vb[2] = {b[0], b[1]}, ha, hb;
  Vec2_Normalize(va);
  Vec2_Normalize(vb);
  Angle_Atan2(&ha, &va[1], &va[0]);
  Angle_Atan2(&hb, &vb[1], &vb[0]);
  s32 d = ha - hb;
  if (d > 0xb400) return (d - 0x16800) >> 8;
  if (d < -0xb400) d += 0x16800;
  return d >> 8;
}

/* 00468ce0: the next route order after p (skipping modifiers), 0 at the end */
s32 *__cdecl MissionProg_NextRouteOrder(s32 *p) {
  if (!p) return 0;
  s32 c;
  do { c = p[2]; p += 2; } while (c == OP(0xac) || c == OP(9));
  return c == OP(0) ? 0 : p;
}

/* 00468d10: the part a nav-point order refers to (its spot's object) */
u8 *__fastcall NavEntry_GetSpotObject(u8 *e) {
  s32 *o = (s32 *)PTR(e, 0);
  if (o[0] != OP(0xa6) && o[0] != OP(0xa7)) return 0;
  s32 n = o[1];
  u8 *m = g_Mission;
  if (I32(m, 0x23) > n) return PTR(PTR(m, 0x27) + n * 16, 0);
  return *(u8 *volatile P32 *)0;   /* the original reads through null */
}

/* 00468e20 */
void __fastcall NavRoute_LoadCurrent(u8 *r) {
  if (!PTR(r, 0)) { I32(r, 0xc) = OP(0); return; }
  u8 *e = PTR(r, 0) + I32(r, 8) * 8;
  s32 *o = (s32 *)PTR(e, 0);
  I32(r, 0xc) = o[0];
  I32(r, 0x10) = o[1];
  s32 k = o[2] == OP(0xac) ? 2 : 1, v = -1;
  if (o[k * 2] == OP(9)) v = o[k * 2 + 1];
  I32(r, 0x18) = v;
  k = o[2] == OP(9) ? 2 : 1; v = -1;
  if (o[k * 2] == OP(0xac)) v = o[k * 2 + 1];
  I32(r, 0x14) = v;
}

/* 00468d50 */
void __thiscall NavRoute_Build(u8 *r, u8 *mission) {
  I32(r, 8) = 0;
  I32(r, 4) = 0;
  s32 *first = (s32 *)PTR(PTR(mission, 0x81), 0x72), *p = first;
  if (p) do { I32(r, 4)++; p = MissionProg_NextRouteOrder(p); } while (p);
  s32 n = I32(r, 4);
  if (n) {
    u8 *buf = operator_new((u32)n * 8);
    PTR(r, 0) = buf;   /* (the entries' constructor does nothing) */
  }
  p = first;
  for (s32 i = 0; I32(r, 4) > i; i++) {
    u8 *e = PTR(r, 0) + i * 8;
    PTR(e, 0) = (u8 *)p;
    U8(e, 4) = 0;
    p = MissionProg_NextRouteOrder(p);
  }
  NavRoute_LoadCurrent(r);
}

/* 00468ea0: whether route order i can be selected: landing / return
   orders always, nav points whose spot object is an active objective */
u8 __thiscall NavRoute_IsSelectable(u8 *r, s32 i) {
  u8 *e = PTR(r, 0) + i * 8;
  u8 *t = NavEntry_GetSpotObject(e);
  s32 op = *(s32 *)PTR(e, 0);
  if (op == OP(0xa1) || op == OP(0xa2)) return 1;
  if (!t) return 0;
  u8 *m = g_Mission;
  s32 n = I32(m, 0x43);
  for (s32 k = 0; k < n; k++) {
    u8 *rec = n > k ? PTR(m, 0x47) + k * 45 : 0;
    if (PTR(rec, 6) != t) continue;
    return U8(rec, 0) && PTR(rec, 6) && U8(PTR(rec, 6), 0x30);
  }
  return 0;
}

/* 00468f50 */
u8 __thiscall NavRoute_Next(u8 *r, u8 wrap) {
  if (!PTR(r, 0)) return 0;
  if (!wrap) {
    s32 c = I32(r, 8) + 1;
    if (I32(r, 4) <= c) return 0;
    I32(r, 8) = c;
    NavRoute_LoadCurrent(r);
    return 1;
  }
  for (s32 k = 0; I32(r, 4) > k; k++) {
    I32(r, 8)++;
    if (I32(r, 4) <= I32(r, 8)) I32(r, 8) = 0;
    if (NavRoute_IsSelectable(r, I32(r, 8))) { NavRoute_LoadCurrent(r); return 1; }
  }
  return 0;
}

/* 00468fd0 */
u8 __thiscall NavRoute_Prev(u8 *r, u8 wrap) {
  if (!PTR(r, 0)) return 0;
  if (!wrap) {
    s32 c = I32(r, 8);
    if (c <= 0) return 0;
    I32(r, 8) = c - 1;
    NavRoute_LoadCurrent(r);
    return 1;
  }
  for (s32 k = 0; I32(r, 4) > k; k++) {
    if (--I32(r, 8) < 0) I32(r, 8) = I32(r, 4) - 1;
    if (NavRoute_IsSelectable(r, I32(r, 8))) { NavRoute_LoadCurrent(r); return 1; }
  }
  return 0;
}

/* 00469050 */
u8 __fastcall NavRoute_IsLandingNext(u8 *r) {
  u8 *es = PTR(r, 0);
  if (!es) return 0;
  s32 op = I32(r, 0xc);
  if (op == OP(0xa2)) return 1;
  if (op != OP(0xa6) && op != OP(0xa7)) return 0;
  s32 n = I32(r, 8) + 1;
  return I32(r, 4) > n && *(s32 *)PTR(es, n * 8) == OP(0xa2);
}

/* 00469090 */
void __fastcall NavRoute_CompleteCurrent(u8 *r) {
  u8 *es = PTR(r, 0);
  if (!es || I32(r, 4) <= I32(r, 8)) return;
  U8(es, I32(r, 8) * 8 + 4) = 1;
  NavRoute_Next(r, 0);
}

/* 004690b0: complete the current order when its condition holds */
void __fastcall NavScript_Update(u8 *r) {
  u8 *prog = PTR(g_Mission, 0x81);
  if (!prog || !PTR(r, 0)) return;
  u8 done = 0;
  s32 arg = I32(r, 0x10), t[3], a[3], *v;
  u8 *m, *o;
  switch ((u32)(I32(r, 0xc) - OP(0xa1))) {
    case 0: if (U8(g_Mission, 0x19)) done = 1; break;   /* a1: leave / jump out */
    case 1: done = 0; break;
    case 5:   /* a6: within 0x6d6 of the spot (flat) */
      v = SpotList_GetPosition(g_Mission + 0x23, t, arg);
      s32 s0 = v[0], s1 = v[1];
      v = Part_GetPosition(prog, t);
      a[0] = v[0]; a[1] = v[1]; a[2] = v[2];
      a[0] -= s0; a[1] -= s1;
      done = Vec3_ApproxLength(a[0], a[1], 0) < 0x6d600;
      break;
    case 6:   /* a7: the spot's object says it is reached */
      m = g_Mission;
      o = I32(m, 0x23) > arg ? PTR(PTR(m, 0x27) + arg * 16, 0) : *(u8 *volatile P32 *)0;
      if (!o) break;
      v = Part_GetPosition(prog, t);
      a[0] = v[0]; a[1] = v[1]; a[2] = v[2];
      done = VT(o, 4, u8(__thiscall *)(u8 *, s32 *))(o, a);
      break;
    case 7: case 8: case 10:   /* a8 / a9 / ab: the part's "done" flag */
      o = PartList_FindById(g_Mission + 0x3b, arg);
      if (!o) break;
      done = (u8)((s32)((u32)I32(o, 0x50) << 0x1e) >> 0x1f);
      break;
    case 9: case 11: break;
    default: FatalErrorF((const char *)0x004a57b4); break;
  }
  if (done) NavRoute_CompleteCurrent(r);
}

/* 00469270 */
u8 __thiscall NavRoute_GetSpotPosition(u8 *r, s32 *out) {
  s32 op = I32(r, 0xc), t[3];
  if (op != OP(0xa6) && op != OP(0xa7)) return 0;
  s32 n = I32(r, 0x10);
  u8 *m = g_Mission, *spot = I32(m, 0x23) > n ? PTR(m, 0x27) + n * 16 : 0;
  if (!spot) return 0;
  s32 *v = Spot_GetPosition(spot, t);
  out[0] = v[0]; out[1] = v[1]; out[2] = v[2];
  return 1;
}

/* 004692d0: whether the route has passed the nav point(s) at a spot object */
u8 __thiscall NavRoute_SpotVisited(u8 *r, u8 *obj) {
  u8 seen = 0;
  if (!obj) return 0;
  u8 *e = PTR(r, 0);
  if (!e) return 0;
  for (s32 i = 0; I32(r, 4) > i; i++, e += 8) {
    if (NavEntry_GetSpotObject(e) != obj) continue;
    if (seen && !U8(e, 4)) return 0;
    if (U8(e, 4)) seen = 1;
  }
  return seen;
}

const Hook navroute_hooks[] = {
  {0x00468c40, (void *)Vec2_HeadingDelta, "Vec2_HeadingDelta"}, {0x00468ce0, (void *)MissionProg_NextRouteOrder, "MissionProg_NextRouteOrder"},
  {0x00468d10, (void *)NavEntry_GetSpotObject, "NavEntry_GetSpotObject"}, {0x00468d50, (void *)NavRoute_Build, "NavRoute_Build"},
  {0x00468e20, (void *)NavRoute_LoadCurrent, "NavRoute_LoadCurrent"}, {0x00468ea0, (void *)NavRoute_IsSelectable, "NavRoute_IsSelectable"},
  {0x00468f50, (void *)NavRoute_Next, "NavRoute_Next"}, {0x00468fd0, (void *)NavRoute_Prev, "NavRoute_Prev"},
  {0x00469050, (void *)NavRoute_IsLandingNext, "NavRoute_IsLandingNext"}, {0x00469090, (void *)NavRoute_CompleteCurrent, "NavRoute_CompleteCurrent"},
  {0x004690b0, (void *)NavScript_Update, "NavScript_Update"}, {0x00469270, (void *)NavRoute_GetSpotPosition, "NavRoute_GetSpotPosition"},
  {0x004692d0, (void *)NavRoute_SpotVisited, "NavRoute_SpotVisited"},
  {0, 0, 0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: a random program of route orders and modifiers, a route
   over it, the mission's spot / objective tables and spot objects */
static u8 g_nr_ar[0x1000];
enum { N_R = 0, N_M = 0x40, N_PROG = 0xe0, N_ORD = 0x100 /* 0x200 */, N_ENT = 0x300 /* 0x100 */, N_SPOT = 0x400 /* 8 x 16 */,
  N_OBJ = 0x480 /* 4 x 0x40 */, N_REC = 0x580 /* 6 x 45 */, N_NEW = 0x700, N_PART = 0x800 };
static void *g_nr_vt[4];
static u32 g_nr_k, g_nr_n;
static u32 nrh(u32 k) { u32 x = g_nr_k * 0x9e3779b9u + k * 0x85ebca6bu; x ^= x >> 15; x *= 0x2c1b3c6du; x ^= x >> 12; return x; }
static s32 nrs(s32 lo, s32 hi) { return lo + (s32)(nrh(g_nr_n++) % (u32)(hi - lo + 1)); }
static s32 nrr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static s32 nr_norm(u32 ecx, const u32 *a) { s32 *v = (s32 *)ecx; v[0] = (v[0] >> 3) ^ 0x55; v[1] = (v[1] >> 2) - 7; return (s32)ecx; }
static s32 nr_atan(u32 ecx, const u32 *a) { *(s32 *)a[0] = (s32)(nrh(((u32)*(s32 *)a[1] * 3) ^ (u32)*(s32 *)a[2]) % 0x16800) - 0xb400 + nrs(-0x10, 0x10) * 0x1000; return 0; }
static s32 nr_new(u32 ecx, const u32 *a) { return (s32)(g_nr_ar + N_NEW); }   /* (a failed allocation makes the original write through null) */
static s32 nr_pos(u32 ecx, const u32 *a) { s32 *v = (s32 *)a[0]; for (int i = 0; i < 3; i++) v[i] = nrs(-0x60000, 0x60000); return (s32)a[0]; }
static s32 nr_part(u32 ecx, const u32 *a) { return nrs(0, 3) ? (s32)(g_nr_ar + N_PART + 0x60 * nrs(0, 1)) : 0; }
static s32 nr_len(u32 ecx, const u32 *a) { return (s32)((a[0] ^ a[1] * 5) & 0xfffff); }
static s32 nr_reached(u32 ecx, const u32 *a) { return nrs(0, 1); }
static int t_navroute(void) {
  static TraceDef defs[] = {
    {0x46dfa0, 0, 1, 0, 0, 0, nr_norm}, {0x468be0, 3, 0, 1, 0, 0, nr_atan}, {0x491080, 1, 0, 1, 0, 0, nr_new}, {0x4702b0, 1, 0, 1},
    {0x44f8a0, 2, 1, 0, 0, 0, nr_pos}, {0x44ea80, 1, 1, 0, 0, 0, nr_pos}, {0x44c4d0, 1, 1, 0, 0, 0, nr_pos}, {0x44f120, 1, 1, 0, 0, 0, nr_part},
    {0x46f320, 3, 0, 1, 0, 0, nr_len},
    {0, 1, 1, 0, 0, 0, nr_reached},   /* 9: spot object vt +4 */
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  static u8 save[sizeof g_nr_ar], mout[2][sizeof g_nr_ar];
  u32 gsave = GLOBAL(0x4a41ac, u32);
  int bad = 0;
  enum { NH = sizeof navroute_hooks / sizeof navroute_hooks[0] - 1 };
  static const u32 ops[] = {0xa1, 0xa2, 0xa3, 0xa6, 0xa6, 0xa7, 0xa7, 0xa8, 0xa9, 0xaa, 0xab, 0xac, 0xb0};
  for (int it = 0; it < 16000; it++) {
    const Hook *hk = &navroute_hooks[it % NH];
    u32 x = hk->addr, h[2];
    rng_fill(g_nr_ar, sizeof g_nr_ar);
    g_nr_vt[1] = g_trace_thunks[9];
    u8 *r = g_nr_ar + N_R, *m = g_nr_ar + N_M;
    s32 nspot = nrr(1, 8), oob = x == 0x00469270;
    /* the program: orders with modifiers, then the end */
    s32 *p = (s32 *)(g_nr_ar + N_ORD), *ord[24];
    s32 no = nrr(0, 20);
    for (int i = 0; i < no; i++) {
      ord[i] = p;
      u32 op = ops[nrr(0, sizeof ops / 4 - 1)];
      *p++ = (s32)(0xfeed0000u + op);
      *p++ = (op == 0xa6 || op == 0xa7) ? (oob && !nrr(0, 3) ? nspot + nrr(0, 2) : nrr(0, nspot - 1)) : nrr(-1, 5);
      for (int k = nrr(0, 3) ? 0 : nrr(1, 2); k > 0; k--) { *p++ = nrr(0, 1) ? (s32)0xfeed00ac : (s32)0xfeed0009; *p++ = nrr(-1, 9); }
    }
    *p++ = (s32)0xfeed0000; *p++ = 0; *p++ = (s32)0xfeed0000;
    PTR(m, 0x81) = nrr(0, 7) || x == 0x00468d50 ? g_nr_ar + N_PROG : 0; PTR(g_nr_ar + N_PROG, 0x72) = no ? (u8 *)ord[0] : 0;
    U8(m, 0x19) = (u8)nrr(0, 1); I32(m, 0x23) = nspot; PTR(m, 0x27) = g_nr_ar + N_SPOT;
    for (int i = 0; i < 8; i++) PTR(g_nr_ar + N_SPOT + 16 * i, 0) = nrr(0, 4) ? g_nr_ar + N_OBJ + 0x40 * nrr(0, 3) : 0;
    for (int i = 0; i < 4; i++) { PTR(g_nr_ar + N_OBJ + 0x40 * i, 0) = (u8 *)g_nr_vt; U8(g_nr_ar + N_OBJ + 0x40 * i, 0x30) = (u8)nrr(0, 1); }
    I32(m, 0x43) = nrr(-1, 6); PTR(m, 0x47) = g_nr_ar + N_REC;
    for (int i = 0; i < 6; i++) { u8 *rc = g_nr_ar + N_REC + 45 * i; U8(rc, 0) = (u8)nrr(0, 1); PTR(rc, 6) = nrr(0, 4) ? g_nr_ar + N_OBJ + 0x40 * nrr(0, 3) : 0; }
    for (int i = 0; i < 2; i++) I32(g_nr_ar + N_PART + 0x60 * i, 0x50) = nrr(0, 7);
    /* the route */
    s32 ne = no ? nrr(1, no) : 0;
    PTR(r, 0) = ne || nrr(0, 3) ? g_nr_ar + N_ENT : 0; I32(r, 4) = ne; I32(r, 8) = ne ? nrr(0, ne - 1) : nrr(0, 1);
    for (int i = 0; i < 32; i++) PTR(g_nr_ar + N_ENT, 8 * i) = no ? (u8 *)ord[nrr(0, no - 1)] : (u8 *)(p - 3);   /* LoadCurrent ignores the count */
    for (int i = 0; i < ne; i++) { PTR(g_nr_ar + N_ENT, 8 * i) = (u8 *)ord[i]; U8(g_nr_ar + N_ENT, 8 * i + 4) = (u8)nrr(0, 1); }
    I32(r, 0xc) = no ? *(s32 *)PTR(g_nr_ar + N_ENT, 8 * (I32(r, 8) > 0 ? I32(r, 8) : 0)) : (s32)0xfeed0000;
    if (!ne && nrr(0, 1)) I32(r, 0xc) = (s32)(0xfeed0000u + ops[nrr(0, sizeof ops / 4 - 1)]);
    I32(r, 0x10) = ne ? ((s32 *)PTR(g_nr_ar + N_ENT, 8 * (I32(r, 8) > 0 ? I32(r, 8) : 0)))[1] : nrr(0, nspot - 1);
    if (oob && !nrr(0, 3)) I32(r, 0x10) = nspot + nrr(0, 2);
    u32 seed = rng_next(), a1 = rng_next();
    s32 va[2] = {(s32)rng_next(), (s32)rng_next()}, vb[2] = {(s32)rng_next(), (s32)rng_next()};
    u8 *pobj = nrr(0, 3) ? g_nr_ar + N_OBJ + 0x40 * nrr(0, 3) : 0;
    s32 *pord = no ? ord[nrr(0, no - 1)] : 0;
    for (u32 i = 0; i < sizeof g_nr_ar; i++) save[i] = g_nr_ar[i];
    u32 ret[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < sizeof g_nr_ar; i++) g_nr_ar[i] = save[i];
      GLOBAL(0x4a41ac, u8 *P32) = m;
      g_nr_k = seed; g_nr_n = 0;
      void *fn = s ? hk->fn : (void *)x;
      s32 out[3] = {0, 0, 0};
      trace_begin(defs, ND);
      switch (x) {
        case 0x00468c40: ret[s] = (u32)((s32(__cdecl *)(const s32 *, const s32 *))fn)(va, vb); break;
        case 0x00468ce0: ret[s] = (u32)((s32 *(__cdecl *)(s32 *))fn)(pord); break;
        case 0x00468d10: if (ne) ret[s] = (u32)((u8 *(__fastcall *)(u8 *))fn)(g_nr_ar + N_ENT + 8 * (a1 % ne)); break;
        case 0x00468d50: ((void(__thiscall *)(u8 *, u8 *))fn)(r, m); break;
        case 0x00468ea0: if (ne) ret[s] = ((u8(__thiscall *)(u8 *, s32))fn)(r, (s32)(a1 % ne)); break;
        case 0x00468f50: case 0x00468fd0: ret[s] = ((u8(__thiscall *)(u8 *, u32))fn)(r, a1 & 1 ? a1 & 0xffffff00u : a1); break;
        case 0x00469270: ret[s] = ((u8(__thiscall *)(u8 *, s32 *))fn)(r, out); ret[s] ^= (u32)(out[0] ^ out[1] * 3 ^ out[2] * 5); break;
        case 0x004692d0: ret[s] = ((u8(__thiscall *)(u8 *, u8 *))fn)(r, pobj); break;
        case 0x00469050: ret[s] = ((u8(__fastcall *)(u8 *))fn)(r); break;
        default: ((void(__fastcall *)(u8 *))fn)(r); break;
      }
      trace_end();
      h[s] = trace_hash();
      for (u32 i = 0; i < sizeof g_nr_ar; i++) mout[s][i] = g_nr_ar[i];
    }
    int dd = h[0] != h[1] || ret[0] != ret[1], md = 0;
    for (u32 i = 0; i < sizeof g_nr_ar; i++) if (mout[0][i] != mout[1][i]) { md = (int)i + 1; break; }
    dd |= md != 0;
    if (dd && bad < 10) log_fmt("  %s step %d: hash %x/%x ret %x/%x mem %x\n", hk->name, it, h[0], h[1], ret[0], ret[1], md ? md - 1 : 0);
    bad += dd;
  }
  GLOBAL(0x4a41ac, u32) = gsave;
  return bad;
}
const Test navroute_tests[] = {{"nav route", t_navroute}, {0}};
#else
const Test navroute_tests[] = {{0}};
#endif
