/* AI missile firing: the AiMissiles maneuver (vtable 0x49d3f8), whose
   Score slot a fighter's Think calls each frame. It keeps two reload
   timers, one for dogfight missiles and one for the rear-firing kind
   (0x12), and picks a missile by target kind, geometry and range.

   AiMissiles (0x50 bytes, a Maneuver): +4 target, +0x1c control, +0x20
   ship, +0x24 input, +0x2c set up, +0x30 the weapons' per-kind loaded
   table (weapons +0x1c, by kind - 0xb), +0x34 hardpoints (0x30 bytes each: +9 kind,
   +0x10 missile, +0x20 selected, +0x2c mount), +0x38 / +0x3c last
   fired, +0x40 / +0x44 intervals, +0x48 hardpoint count, +0x4c toggle.
   Slots 1 and 2 (0x43b3a0, 0x43b3b0) are bare returns, too short to
   hook. Ported from the assembly. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define crt_rand ORIG(0x00491050, s32(__cdecl *)(void))
#define ObjRef_Set ORIG(0x0048cb40, void(__thiscall *)(u8 *, u8 *))
#define AiMissiles_ChooseAndFire_ ORIG(0x0043b5e0, s32(__thiscall *)(u8 *, u32))
#define g_AiGeom0 GLOBAL(0x004b18a4, s32)
#define g_AiGeomC GLOBAL(0x004b18b0, s32)
#define g_AiRange GLOBAL(0x004b18c0, s32)
#define KIND_FIGHTER 0xbeef0002u
#define KIND_CAPITAL 0xbeef0003u
#define M_CTRL(m) PTR(m, 0x1c)
#define M_SHIP(m) PTR(m, 0x20)
#define SKILL(m) U8(M_CTRL(m), 0x635)

/* 0043b3c0: the reload timers; the argument is not used (the target is
   read from the control) */
u32 __thiscall AiMissiles_Update(u8 *m, u8 *unused) {
  (void)unused;
  if (!U8(m, 0x2c)) {
    I32(m, 0x38) = 0; I32(m, 0x3c) = 0;
    u8 *w = PTR(M_SHIP(m), 0x9c);
    I32(m, 0x48) = I32(PTR(w, 8), 8);
    PTR(m, 0x34) = PTR(w, 0x18);
    PTR(m, 0x30) = w + 0x1c;
    s32 r = crt_rand() % 30;
    I32(m, 0x40) = 0x78 - r - (0xf >> (SKILL(m) & 31));
    r = crt_rand() % 30;
    I32(m, 0x44) = 0x41 - r - (8 >> (SKILL(m) & 31));
    if (SKILL(m) == 2 && U8(M_CTRL(m), 0x634) == 2) { I32(m, 0x40) = 0xe; I32(m, 0x44) = 8; }
    I32(m, 0x4c) = 0;
    U8(m, 0x2c) = 1;
  }
  if ((u32)I32(M_SHIP(m), 0xd0) != KIND_FIGHTER || !GLOBAL(0x004a2ca0, u8)) return 0;
  u8 *c = M_CTRL(m);
  s32 t = I32(c, 0x694) >> 8;
  u32 due = (t - I32(m, 0x3c) > I32(m, 0x44)) | ((t - I32(m, 0x38) > I32(m, 0x40)) << 1);
  if (!due) return 0;
  ObjRef_Set(m + 4, PTR(c, 0x7ac));
  s32 k = AiMissiles_ChooseAndFire_(m, due);
  if (k == -1) return 0;
  t = I32(c, 0x694) >> 8;
  if (k == 0x12) {
    I32(m, 0x3c) = t;
    s32 base = (s32)(0xfffffff8u << (SKILL(m) & 31));
    I32(m, 0x44) = base - crt_rand() % 10 + 0x2d;
  } else {
    I32(m, 0x38) = t;
    s32 base = (s32)(0xfffffff1u << (SKILL(m) & 31));
    I32(m, 0x40) = base - crt_rand() % 10 + 0x78;
  }
  if (SKILL(m) == 2 && (I32(m, 0x4c) ^= 1)) {   /* aces fire in pairs */
    I32(m, 0x44) = 1 << (crt_rand() % 2 & 31);
    I32(m, 0x40) = 1 << (crt_rand() % 2 & 31);
  }
  if (U8(M_SHIP(m), 0x87)) {
    I32(m, 0x44) = crt_rand() % 2 + 1;
    I32(m, 0x40) = crt_rand() % 2 + 1;
  }
  return 0;
}
/* 0043b5e0: choose a missile kind; when its timer is due (bit 2, or bit
   1 for kind 0x12) select the first loaded hardpoint of that kind and
   press fire */
s32 __thiscall AiMissiles_ChooseAndFire(u8 *m, u32 due) {
  s32 r = -1;
  if (!PTR(m, 4)) return -1;
  s32 avail[9] = {0, 0, 0, 0, 0, 0, 0, 0, 0};
  u8 behind = 0, facing = 0, ahead = 0, tail = 0;
  u8 *hp = PTR(m, 0x34);
  for (s32 i = 0; i < I32(m, 0x48); i++, hp += 0x30)
    if ((u32)U8(hp, 9) - 0xb < 9) avail[U8(hp, 9) - 0xb] = PTR(hp, 0x10) && U8(PTR(hp, 0x2c), 0x94);   /* by kind - 0xb; the original writes outside its 9 entries for other kinds */
  s32 gc = g_AiGeomC < 0 ? -g_AiGeomC : g_AiGeomC;
  if (gc < 0x23) ahead = 1;
  else if (gc > 0x91) behind = 1;
  if (g_AiGeom0 <= 0x28) facing = 1;
  else if (g_AiGeom0 >= 0x96) tail = 1;
  s32 *tbl = (s32 *)PTR(m, 0x30), rg = g_AiRange;
#define OK(k, lim) (tbl[k] && avail[k] && rg <= (lim))
  if ((u32)I32(PTR(m, 4), 0xd0) == KIND_CAPITAL) {
    if (!ahead) goto done;
    if (tail && OK(1, 0x4e20)) r = 0xc;
    if (r == -1) {
      if (OK(3, 0x2ee0)) r = 0xe;
      else if (OK(4, 0x7d0)) r = 0xf;
      else if (OK(0, 0x7530)) r = 0xb;
    }
  } else if (behind && facing) {
    if (OK(7, 0x7d0) && (due & 1)) r = 0x12;
  } else if (ahead) {
    if (tail && OK(1, 0x4e20)) r = 0xc;
    if (r == -1) {
      if (OK(0, 0x7530)) r = 0xb;
      else if (OK(2, 0x9c40)) r = 0xd;
    }
  } else if (OK(2, 0x9c40)) r = 0xd;
#undef OK
done:
  if (r == -1) return -1;
  if (!(due & 2) && r != 0x12) return r;
  u8 first = 1;
  hp = PTR(m, 0x34);
  for (s32 i = 0; i < I32(m, 0x48); i++, hp += 0x30) {
    if (first && U8(hp, 9) == r) {
      if (PTR(hp, 0x10)) { U8(hp, 0x20) = 1; first = 0; }
    } else U8(hp, 0x20) = 0;
  }
  u8 *s = M_SHIP(m);
  if (!U8(s, 0xc6)) {
    if (U8(s, 0xc5)) { U8(PTR(m, 0x24), 5) |= 0x80; r = -1; }
    else U8(PTR(m, 0x24), 4) |= 4;
  }
  return r;
}
u8 *__thiscall AiMissiles_DeletingDtor(u8 *m, u8 flags);
u8 *__thiscall AiMissiles_DeletingDtor(u8 *m, u8 flags) {                                          /* 00463490 */
  ORIG(0x0043b2e0, void(__fastcall *)(u8 *))(m);
  if (flags & 1) ORIG(0x00490810, void(__cdecl *)(void *))(m);
  return m;
}

const Hook aimissile_hooks[] = {
  {0x0043b3c0, (void *)AiMissiles_Update, "AiMissiles_Update"}, {0x0043b5e0, (void *)AiMissiles_ChooseAndFire, "AiMissiles_ChooseAndFire"},
  {0x00463490, (void *)AiMissiles_DeletingDtor, "AiMissiles_DeletingDtor"},
  {0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-test */
typedef struct {
  u8 m[0x60], ctrl[0x800], ship[0x100], tgt[0x100], inp[0x20], w[0x40], wt[0x20], hp[10][0x30], mount[4][0x100];
} ASide;
static ASide g_as[2];
static int g_asd;
static u32 g_alog[2][128], g_aln[2], g_astream[64], g_apos[2];
static void alog(u32 v) { if (g_aln[g_asd] < 128) g_alog[g_asd][g_aln[g_asd]] = v; g_aln[g_asd]++; }
static u32 aoff(const void *p) {
  const u8 *b = (const u8 *)&g_as[g_asd];
  if ((const u8 *)p >= b && (const u8 *)p < b + sizeof(ASide)) return 0x80000000u | (u32)((const u8 *)p - b);
  return (u32)p;
}
static s32 __cdecl ar_rand(void) { alog(0x802); return (s32)(g_astream[g_apos[g_asd]++ & 63] & 0x7fff); }
static void __thiscall ar_refset(u8 *r, u8 *o) { alog(0x807); alog(aoff(r)); alog(aoff(o)); *(u8 *P32 *)r = o; }
static void __fastcall ar_mdtor(u8 *m) { alog(0x808); alog(aoff(m)); }
static void __cdecl ar_delete(void *p) { alog(0x801); alog(aoff(p)); }
static s32 arnd(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
static void a_build(ASide *S) {
  rng_fill(S, sizeof(ASide));
  u8 *m = S->m;
  PTR(m, 4) = arnd(0, 7) ? S->tgt : 0;
  PTR(m, 0x1c) = S->ctrl; PTR(m, 0x20) = S->ship; PTR(m, 0x24) = S->inp;
  U8(m, 0x2c) = (u8)arnd(0, 1);
  PTR(m, 0x30) = S->w + 0x1c; PTR(m, 0x34) = S->hp[0];
  I32(m, 0x48) = arnd(0, 10);
  I32(m, 0x38) = arnd(-0x100, 0x100); I32(m, 0x3c) = arnd(-0x100, 0x100);
  I32(m, 0x40) = arnd(0, 0x80); I32(m, 0x44) = arnd(0, 0x80); I32(m, 0x4c) = arnd(0, 1);
  PTR(S->ship, 0x9c) = S->w; PTR(S->w, 8) = S->wt; I32(S->wt, 8) = arnd(0, 10); PTR(S->w, 0x18) = S->hp[0];
  for (int k = 0; k < 9; k++) I32(S->w, 0x1c + 4 * k) = arnd(0, 2) ? (s32)rng_next() | 1 : 0;
  static const u32 kinds[3] = {KIND_FIGHTER, KIND_CAPITAL, 0xbeef0001u};
  I32(S->ship, 0xd0) = (s32)kinds[arnd(0, 4) ? 0 : arnd(1, 2)];
  I32(S->tgt, 0xd0) = (s32)kinds[arnd(0, 2) ? 0 : arnd(1, 2)];
  U8(S->ship, 0x87) = (u8)(arnd(0, 3) == 0); U8(S->ship, 0xc5) = (u8)(arnd(0, 3) == 0); U8(S->ship, 0xc6) = (u8)(arnd(0, 3) == 0);
  U8(S->ctrl, 0x635) = (u8)(arnd(0, 7) ? arnd(0, 2) : rng_next()); U8(S->ctrl, 0x634) = (u8)arnd(0, 3);
  I32(S->ctrl, 0x694) = arnd(0, 0x40000);
  PTR(S->ctrl, 0x7ac) = arnd(0, 7) ? S->tgt : 0;
  for (int i = 0; i < 10; i++) {
    static const u8 hk[] = {0, 1, 2, 3, 4, 7, 5, 6, 8, 0xb, 0xc, 0xd, 0xe, 0xf, 0x12};
    U8(S->hp[i], 9) = (u8)(arnd(0, 3) ? arnd(0xb, 0x13) : hk[arnd(0, 14)]);
    if ((u32)U8(S->hp[i], 9) - 0xb >= 9) U8(S->hp[i], 9) = (u8)arnd(0xb, 0x13);   /* the original indexes a 9-entry array by kind - 0xb */
    PTR(S->hp[i], 0x10) = arnd(0, 3) ? S->mount[3] : 0;
    PTR(S->hp[i], 0x2c) = S->mount[arnd(0, 3)];
  }
  for (int i = 0; i < 4; i++) U8(S->mount[i], 0x94) = (u8)arnd(0, 2);
}
static int t_aimissile(void) {
  static const struct { u32 at; void *fn; } R[] = {{0x491050, (void *)ar_rand}, {0x48cb40, (void *)ar_refset}, {0x43b2e0, (void *)ar_mdtor}, {0x490810, (void *)ar_delete}};
  static u8 sv[4][5];
  static const u32 G[] = {0x004a2ca0, 0x004b18a4, 0x004b18b0, 0x004b18c0};
  u32 gsave[4];
  for (int i = 0; i < 4; i++) gsave[i] = GLOBAL(G[i], u32);
  for (int i = 0; i < 4; i++) port_redirect(R[i].at, R[i].fn, sv[i]);
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    int op = it % 3;
    a_build(&g_as[0]);
    for (int i = 0; i < 64; i++) g_astream[i] = rng_next();
    u32 gv[4] = {(u32)arnd(0, 3) != 0, 0, 0, 0}, a = rng_next(), r[2];
    static const s32 g0t[] = {0x28, 0x96}, gct[] = {0x23, 0x91, -0x23, -0x91}, rgt[] = {0x7d0, 0x2ee0, 0x4e20, 0x7530, 0x9c40};
    gv[1] = (u32)(arnd(0, 1) ? g0t[arnd(0, 1)] + arnd(-1, 1) : arnd(0, 0xb4));
    gv[2] = (u32)(arnd(0, 1) ? gct[arnd(0, 3)] + arnd(-1, 1) : arnd(-0xb4, 0xb4));
    gv[3] = (u32)(arnd(0, 1) ? rgt[arnd(0, 4)] + arnd(-1, 1) : arnd(0, 0xa000));
    const u8 *A = (const u8 *)&g_as[0]; u8 *Bp = (u8 *)&g_as[1];
    for (u32 i = 0; i + 4 <= sizeof(ASide); i += 4) {
      u32 v = *(const u32 *)(A + i);
      if (v >= (u32)A && v < (u32)A + sizeof(ASide)) v = v - (u32)A + (u32)Bp;
      *(u32 *)(Bp + i) = v;
    }
    u32 gres[2][4];
    for (int s = 0; s < 2; s++) {
      ASide *S = &g_as[s];
      g_asd = s; g_aln[s] = 0; g_apos[s] = 0;
      GLOBAL(G[0], u8) = (u8)gv[0];
      for (int i = 1; i < 4; i++) *(volatile u32 *)G[i] = gv[i];
      __asm__ volatile("" ::: "memory");
      if (op == 0) r[s] = s ? AiMissiles_Update(S->m, S->tgt) : ORIG(0x0043b3c0, u32(__thiscall *)(u8 *, u8 *))(S->m, S->tgt);
      else if (op == 1) r[s] = (u32)(s ? AiMissiles_ChooseAndFire(S->m, a & 3) : ORIG(0x0043b5e0, s32(__thiscall *)(u8 *, u32))(S->m, a & 3));
      else r[s] = aoff(s ? AiMissiles_DeletingDtor(S->m, (u8)a) : ORIG(0x00463490, u8 *(__thiscall *)(u8 *, u8))(S->m, (u8)a));
      __asm__ volatile("" ::: "memory");
      for (int i = 0; i < 4; i++) gres[s][i] = *(volatile u32 *)G[i];
    }
    int d = r[0] != r[1] || g_aln[0] != g_aln[1];
    for (u32 i = 0; !d && i < g_aln[0] && i < 128; i++) d = g_alog[0][i] != g_alog[1][i];
    for (int i = 0; i < 4; i++) d |= gres[0][i] != gres[1][i];
    u32 md = 0;
    for (u32 i = 0; !d && i < sizeof(ASide); i++) {
      if (A[i] == Bp[i]) continue;
      int ok = 0;
      for (u32 j = i > 3 ? i - 3 : 0; j <= i && j + 4 <= sizeof(ASide); j++) {
        u32 p = *(const u32 *)(A + j), q = *(const u32 *)(Bp + j);
        if (p >= (u32)A && p < (u32)A + sizeof(ASide) && p - (u32)A == q - (u32)Bp) { i = j + 3; ok = 1; break; }
      }
      if (!ok) { md = i + 1; d = 1; }
    }
    if (d && bad < 10) {
      log_fmt("  op %d step %d: ret %x/%x log %u/%u mem %x g %x/%x %x/%x %x/%x %x/%x\n", op, it, r[0], r[1], g_aln[0], g_aln[1], md ? md - 1 : 0,
              gres[0][0], gres[1][0], gres[0][1], gres[1][1], gres[0][2], gres[1][2], gres[0][3], gres[1][3]);
      for (int s2 = 0; s2 < 2; s2++) { log_fmt("   side %d:", s2); for (u32 i = 0; i < g_aln[s2] && i < 16; i++) log_fmt(" %x", g_alog[s2][i]); log_fmt("\n"); }
    }
    bad += d;
  }
  for (int i = 0; i < 4; i++) port_redirect(R[i].at, 0, sv[i]);
  for (int i = 0; i < 4; i++) GLOBAL(G[i], u32) = gsave[i];
  return bad;
}
const Test aimissile_tests[] = {{"aimissiles", t_aimissile}, {0}};
#else
const Test aimissile_tests[] = {{0}};
#endif
