/* Renderer odds and ends: the Resource base class (0x20 bytes: vtable, name
   +4 (8 chars + NUL), +0x10..+0x18 zero, +0x1c flags), View_Init, the
   ApprInst base methods, the static render list's constructor and the
   World_Load sky / space dust loaders. Ported from the assembly.

   Sky (0x24): Resource, +0x20 ObjectList * of distant objects. SKYS chunk:
   0x18-byte records: name[8], s32 x, y, z (a direction, normalised from
   24.8), s32 distance (object +0x7c; the object type must be 0x46).
   SpaceDust: Resource, +0x20 particle count, +0x24 particles (12 bytes
   each), +0x30 three longs, +0x3c/+0x3e shorts, +0x40 range, +0x44/+0x46
   shorts, all read in that order. */
#include "../port.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define I16(p, o) (*(s16 *)((u8 *)(p) + (o)))
#define U8(p, o) (*(u8 *)((u8 *)(p) + (o)))
#define PTR(p, o) (*(u8 *P32 *)((u8 *)(p) + (o)))
#define op_new ORIG(0x00491080, u8 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define crt_strncpy ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))
#define crt_sprintf ORIG(0x00490820, int(__cdecl *)(char *, const char *, ...))
#define FatalError ORIG(0x004702b0, void(__cdecl *)(const char *))
#define Matrix3_ctor ORIG(0x0046e0c0, s32 *(__fastcall *)(s32 *))
#define Matrix3_SetIdentity ORIG(0x0046e0d0, void(__fastcall *)(s32 *))
#define Resource_ctor_ ORIG(0x00486f10, u8 *(__fastcall *)(u8 *))
#define File_Read ORIG(0x00483c50, u32(__thiscall *)(void *, void *, u32))
#define File_ReadShort ORIG(0x00483e50, u32(__fastcall *)(void *))   /* u16 in ax */
#define File_ReadLong ORIG(0x00483e70, s32(__fastcall *)(void *))
#define IffFile_FindChunk ORIG(0x00483830, s32(__thiscall *)(void *, u32, s32))
#define Cache_Preload ORIG(0x00456100, void(__thiscall *)(void *, const char *))
#define Object_Spawn ORIG(0x00434ec0, u8 *(__cdecl *)(const char *))
#define Vec3_Normalize ORIG(0x0046dc80, void(__fastcall *)(s32 *))
#define ObjectList_ctor ORIG(0x00486790, u8 *(__fastcall *)(u8 *))
#define ObjectList_Add ORIG(0x004867b0, void(__thiscall *)(u8 *, u8 *))
#define SpaceDust_Scatter_ ORIG(0x00406480, void(__fastcall *)(u8 *))
#define Sky_Load_ ORIG(0x00407d80, u8 *(__thiscall *)(u8 *, u8 *))
#define g_ErrorMsg ((char *)0x004aa2a8)
#define g_TypeRegistry ((void *)0x004ab360)
#define g_ObjectList ((u8 *)0x004b2540)
#define g_Sky GLOBAL(0x004a270c, u8 *P32)
#define g_DefaultNear GLOBAL(0x004a7f0c, s32)
#define g_DefaultFov GLOBAL(0x004a7f08, s32)

/* 00486f10 */
u8 *__fastcall Resource_ctor(u8 *r) {
  I32(r, 4) = 0; I32(r, 8) = 0; U8(r, 0xc) = 0;
  I32(r, 0) = 0x0049d658;
  I32(r, 0x10) = 0; I32(r, 0x14) = 0; I32(r, 0x18) = 0; U8(r, 0x1c) = 0;
  crt_strncpy((char *)r + 4, (const char *)0x004a7f10, 8);
  U8(r, 0xc) = 0;
  return r;
}
void __fastcall Resource_dtor(u8 *r) { I32(r, 0) = 0x0049d658; }   /* 00486f70 */
u8 *__thiscall Resource_DeletingDtor(u8 *r, u32 flags) {          /* 00486f50 */
  ORIG(0x00486f70, void(__fastcall *)(u8 *))(r);
  if (flags & 1) op_delete(r);
  return r;
}

/* 00486e00: the default view (320x200, centre 160,100, unit scales, near
   and fov from the defaults in 24.8, far 0x4e2000) */
u8 *__fastcall View_Init(u8 *v) {
  Matrix3_ctor((s32 *)(v + 0x20));
  I16(v, 4) = 0x140; I16(v, 6) = 200; I16(v, 8) = 0xa0; I16(v, 0xa) = 100;
  I32(v, 0) = g_DefaultNear << 8;
  I32(v, 0xc) = 0x100; I32(v, 0x10) = 0x100;
  I32(v, 0x1c) = 0; I32(v, 0x18) = 0; I32(v, 0x14) = 0;
  Matrix3_SetIdentity((s32 *)(v + 0x20));
  I32(v, 0x44) = 0x4e2000;
  I32(v, 0x48) = g_DefaultFov << 8;
  return v;
}

/* 0048d340 / 0048d350: +4 appearance, +8 owner, +0xc drawn, +0xd enabled,
   +0x10 shade */
void __fastcall ApprInst_dtor(u8 *i) { I32(i, 0) = 0x0049c0b0; }
u32 __thiscall ApprInst_Init(u8 *i, void *appr, void *owner) {
  PTR(i, 4) = appr; PTR(i, 8) = owner;
  U8(i, 0xd) = 1; U8(i, 0xc) = 0; I32(i, 0x10) = 0;
  return 0;
}

/* 0046fd30: the static render list at 0x4b1980 (CRT initialiser 0046fd20;
   RenderList_Free at exit) */
u32 __cdecl RenderList_StaticCtor(void) { GLOBAL(0x004b1980, u32) = 0; GLOBAL(0x004b1984, u32) = 0; return 0; }

/* 00407d80 */
u8 *__thiscall Sky_Load(u8 *sky, u8 *iff) {
  Resource_ctor_(sky);
  I32(sky, 0) = 0x0049b410;
  u8 *l = op_new(8);
  PTR(sky, 0x20) = l ? ObjectList_ctor(l) : 0;
  char name[12];
  for (int i = 0; i < 12; i++) name[i] = 0;
  s32 rec[6];
  for (s32 n = (s32)((u32)I32(iff, 0x90) / 0x18); n > 0; n--) {
    File_Read(iff, rec, 0x18);
    crt_strncpy(name, (const char *)rec, 8);
    name[8] = 0;
    Cache_Preload(g_TypeRegistry, name);
    u8 *o = Object_Spawn(name);
    if (!o) continue;
    s32 v[3];
    v[0] = rec[2] << 8; v[1] = rec[3] << 8; v[2] = rec[4] << 8;
    Vec3_Normalize(v);
    I32(o, 0x28) = v[0]; I32(o, 0x2c) = v[1]; I32(o, 0x30) = v[2];
    s32 dist = rec[5];
    if (((s32(__fastcall *)(u8 *))(*(void *P32 *P32 *)o)[7])(o) == 0x46) I32(o, 0x7c) = dist;
    else { crt_sprintf(g_ErrorMsg, (const char *)0x0049fe38, name); FatalError(g_ErrorMsg); }
    ObjectList_Add(PTR(sky, 0x20), o);
  }
  U8(sky, 0x1c) |= 0x80;
  return sky;
}

/* 004208c0: World_Load's SKYS chunk */
void __cdecl Sky_ctor(u8 *iff) {
  if (!IffFile_FindChunk(iff, 0x53594b53, 0)) return;
  u8 *p = op_new(0x24);
  u8 *sky = p ? Sky_Load_(p, iff) : 0;
  g_Sky = sky;
  ObjectList_Add(g_ObjectList, sky);
}

/* 00405f40 (the particles' constructor, 00406030, does nothing) */
u8 *__thiscall SpaceDust_Load(u8 *sd, void *file) {
  Resource_ctor_(sd);
  I32(sd, 0) = 0x0049b3c0;
  I32(sd, 0x18) = 0;
  crt_strncpy((char *)sd + 4, (const char *)0x0049fa58, 8);
  U8(sd, 0xc) = 0;
  I32(sd, 0x20) = (s32)(File_ReadShort(file) & 0xffff);
  I32(sd, 0x30) = File_ReadLong(file);
  I32(sd, 0x34) = File_ReadLong(file);
  I32(sd, 0x38) = File_ReadLong(file);
  I32(sd, 0x40) = (s32)(File_ReadShort(file) & 0xffff);
  I16(sd, 0x3c) = (s16)File_ReadShort(file);
  I16(sd, 0x3e) = (s16)File_ReadShort(file);
  I16(sd, 0x44) = (s16)File_ReadShort(file);
  I16(sd, 0x46) = (s16)File_ReadShort(file);
  u32 n = (u32)I32(sd, 0x20);
  PTR(sd, 0x24) = n ? op_new(n * 12) : 0;
  SpaceDust_Scatter_(sd);
  U8(sd, 0x1c) |= 0x80;
  return sd;
}

const Hook rmisc_hooks[] = {
  {0x00486f10, (void *)Resource_ctor, "Resource_ctor"}, {0x00486f50, (void *)Resource_DeletingDtor, "Resource_DeletingDtor"},
  {0x00486f70, (void *)Resource_dtor, "Resource_dtor"}, {0x00486e00, (void *)View_Init, "View_Init"},
  {0x0048d340, (void *)ApprInst_dtor, "ApprInst_dtor"}, {0x0048d350, (void *)ApprInst_Init, "ApprInst_Init"},
  {0x0046fd30, (void *)RenderList_StaticCtor, "FUN_0046fd30"},
  {0x00407d80, (void *)Sky_Load, "Sky_Load"}, {0x004208c0, (void *)Sky_ctor, "Sky_ctor"},
  {0x00405f40, (void *)SpaceDust_Load, "SpaceDust_Load"},
  {0},
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- self-tests (early). Every callee with side effects outside the
   object is a recorder; pointers into a side are logged as offsets. */
static s32 fr(s32 lo, s32 hi) { return lo + (s32)(rng_next() % (u32)(hi - lo + 1)); }
#define NOBJ 8
typedef struct { u8 heap[0x4000]; u8 obj[NOBJ][0x80]; u8 self[0x100]; u8 iff[0x100]; } RSide;
static RSide g_rs[2];
static int g_side;
static u32 g_log[2][512], g_ln[2];
static void alog(u32 v) { if (g_ln[g_side] < 512) g_log[g_side][g_ln[g_side]] = v; g_ln[g_side]++; }
static u32 soff(const void *p) {
  const u8 *b = (const u8 *)&g_rs[g_side];
  return (const u8 *)p >= b && (const u8 *)p < b + sizeof(RSide) ? 0x80000000u | (u32)((const u8 *)p - b) : (u32)p;
}
static void lname(const char *n) { u32 w = 0; for (int i = 0; i < 9; i++) { w = w * 31 + (u8)n[i]; } alog(w); }
static u32 g_heapn[2], g_failbits, g_newk[2];
static u8 g_stream[0x400];
static u32 g_spos[2], g_spawnbits, g_spawnk[2], g_spawnn[2], g_found;
static s32 g_otype[NOBJ];

static u8 *__cdecl rec_new(u32 n) {
  alog(0x100); alog(n);
  u32 k = g_newk[g_side]++;
  if (g_failbits >> (k & 31) & 1) return 0;
  u32 at = (g_heapn[g_side] + 3) & ~3u;
  if (at + n > sizeof g_rs[0].heap) return 0;
  g_heapn[g_side] = at + n;
  return g_rs[g_side].heap + at;
}
static void __cdecl rec_delete(void *p) { alog(0x110); alog(soff(p)); }
static u8 sbyte(void) { return g_stream[g_spos[g_side]++ & 0x3ff]; }
static u32 sword(void) { u32 v = sbyte(); v |= (u32)sbyte() << 8; v |= (u32)sbyte() << 16; return v | (u32)sbyte() << 24; }
static u32 __thiscall rec_read(void *f, u8 *dst, u32 n) { alog(0x200); alog(soff(f)); alog(n); for (u32 i = 0; i < n; i++) dst[i] = sbyte(); return n; }
static u32 __fastcall rec_rshort(void *f) { alog(0x210); alog(soff(f)); return sword(); }
static s32 __fastcall rec_rlong(void *f) { alog(0x220); alog(soff(f)); return (s32)sword(); }
static void __thiscall rec_preload(void *reg, const char *n) { alog(0x300); alog((u32)reg); lname(n); }
static s32 __fastcall otype(u8 *o) { return g_otype[(o - g_rs[g_side].obj[0]) / 0x80]; }
static void *g_ovt[16];
static u8 *__cdecl rec_spawn(const char *n) {
  alog(0x310); lname(n);
  u32 k = g_spawnk[g_side]++;
  if (g_spawnbits >> (k & 31) & 1 || g_spawnn[g_side] >= NOBJ) return 0;
  u8 *o = g_rs[g_side].obj[g_spawnn[g_side]++];
  *(void *P32 *P32 *)o = g_ovt;
  return o;
}
static void __thiscall rec_listadd(u8 *l, u8 *o) { alog(0x400); alog(soff(l)); alog(soff(o)); }
static void __cdecl rec_fatal(const char *m) { alog(0x500); alog(soff(m)); lname(m); }
static void __fastcall rec_scatter(u8 *sd) { alog(0x600); alog(soff(sd)); }
static s32 __thiscall rec_find(u8 *iff, u32 id, s32 n) { alog(0x700); alog(soff(iff)); alog(id); alog((u32)n); return (s32)g_found; }
static u8 *__thiscall rec_skyload(u8 *p, u8 *iff) { alog(0x800); alog(soff(p)); alog(soff(iff)); return p; }

static int rs_diff(void) {
  const u8 *x = (const u8 *)&g_rs[0], *y = (const u8 *)&g_rs[1];
  for (u32 i = 0; i + 4 <= sizeof(RSide); i += 4) {
    u32 a = *(const u32 *)(x + i), b = *(const u32 *)(y + i);
    if (a == b) continue;
    if (a >= (u32)x && a < (u32)x + sizeof(RSide) && a - (u32)x == b - (u32)y) continue;
    return (int)i + 1;
  }
  return 0;
}
static int log_diff(void) {
  if (g_ln[0] != g_ln[1]) return 1;
  for (u32 i = 0; i < g_ln[0] && i < 512; i++) if (g_log[0][i] != g_log[1][i]) return 1;
  return 0;
}
static void rs_fill(void) {
  for (u32 i = 0; i < sizeof(RSide); i++) ((u8 *)&g_rs[0])[i] = (u8)rng_next();
  for (u32 i = 0; i < sizeof(RSide); i++) ((u8 *)&g_rs[1])[i] = ((u8 *)&g_rs[0])[i];
}
static void side_reset(int s) {
  g_side = s; g_ln[s] = 0; g_heapn[s] = 0; g_newk[s] = 0; g_spos[s] = 0; g_spawnk[s] = 0; g_spawnn[s] = 0;
}

/* the small methods on random objects */
static int t_rsmall(void) {
  int bad = 0;
  u8 sv[5];
  s32 snear = g_DefaultNear, sfov = g_DefaultFov;
  u32 rl[2] = {GLOBAL(0x004b1980, u32), GLOBAL(0x004b1984, u32)};
  port_redirect(0x00490810, (void *)rec_delete, sv);
  for (int it = 0; it < 3000; it++) {
    int which = it % 7;
    rs_fill();
    g_DefaultNear = fr(0, 3) ? fr(0, 0x1000) : (s32)rng_next();
    g_DefaultFov = fr(0, 3) ? fr(0, 0x1000) : (s32)rng_next();
    u32 a1 = rng_next(), a2 = rng_next(), r[2] = {0, 0}, gl[2][2];
    for (int s = 0; s < 2; s++) {
      side_reset(s);
      u8 *o = g_rs[s].self;
      GLOBAL(0x004b1980, u32) = 0x11111111; GLOBAL(0x004b1984, u32) = 0x22222222;
      if (!s) port_set_hooks(rmisc_hooks, 0);
      switch (which) {
        case 0: r[s] = soff(s ? Resource_ctor(o) : ORIG(0x00486f10, u8 *(__fastcall *)(u8 *))(o)); break;
        case 1: if (s) Resource_dtor(o); else ORIG(0x00486f70, void(__fastcall *)(u8 *))(o); break;
        case 2: r[s] = soff(s ? Resource_DeletingDtor(o, a1) : ORIG(0x00486f50, u8 *(__thiscall *)(u8 *, u32))(o, a1)); break;
        case 3: r[s] = soff(s ? View_Init(o) : ORIG(0x00486e00, u8 *(__fastcall *)(u8 *))(o)); break;
        case 4: if (s) ApprInst_dtor(o); else ORIG(0x0048d340, void(__fastcall *)(u8 *))(o); break;
        case 5: r[s] = s ? ApprInst_Init(o, (void *)a1, (void *)a2) : ORIG(0x0048d350, u32(__thiscall *)(u8 *, void *, void *))(o, (void *)a1, (void *)a2); break;
        case 6: r[s] = s ? RenderList_StaticCtor() : ORIG(0x0046fd30, u32(__cdecl *)(void))(); break;
      }
      if (!s) port_set_hooks(rmisc_hooks, 1);
      gl[s][0] = GLOBAL(0x004b1980, u32); gl[s][1] = GLOBAL(0x004b1984, u32);
    }
    int d = rs_diff() || log_diff() || r[0] != r[1] || gl[0][0] != gl[1][0] || gl[0][1] != gl[1][1];
    if (d && bad < 5) log_fmt("  small %d (%d): byte %d ret %x/%x\n", it, which, rs_diff(), r[0], r[1]);
    bad += d;
  }
  port_redirect(0x00490810, 0, sv);
  g_DefaultNear = snear; g_DefaultFov = sfov;
  GLOBAL(0x004b1980, u32) = rl[0]; GLOBAL(0x004b1984, u32) = rl[1];
  return bad;
}

/* Sky_Load / Sky_ctor / SpaceDust_Load with recorded callees (Resource
   and ObjectList ctors, strncpy, sprintf and Vec3_Normalize real) */
static int t_rload(void) {
  static const u32 at[10] = {0x491080, 0x483c50, 0x483e50, 0x483e70, 0x456100, 0x434ec0, 0x4867b0, 0x4702b0, 0x406480, 0x483830};
  static void *const fn[10] = {(void *)rec_new, (void *)rec_read, (void *)rec_rshort, (void *)rec_rlong, (void *)rec_preload,
                               (void *)rec_spawn, (void *)rec_listadd, (void *)rec_fatal, (void *)rec_scatter, (void *)rec_find};
  u8 sv[10][5], svs[5];
  static char errsave[0x100], err[2][0x100];
  for (int i = 0; i < 0x100; i++) errsave[i] = g_ErrorMsg[i];
  u8 *skysave = g_Sky;
  for (int i = 0; i < 16; i++) g_ovt[i] = (void *)otype;
  for (int i = 0; i < 10; i++) port_redirect(at[i], fn[i], sv[i]);
  int bad = 0, kinds[3] = {0};
  for (int it = 0; it < 6000; it++) {
    int which = it % 3;
    rs_fill();
    for (int i = 0; i < 0x400; i++) g_stream[i] = (u8)rng_next();
    g_failbits = fr(0, 3) ? 0 : rng_next();
    g_spawnbits = fr(0, 2) ? 0 : rng_next();
    g_found = fr(0, 3) ? (u32)fr(1, 0x7fffffff) : 0;
    for (int i = 0; i < NOBJ; i++) g_otype[i] = fr(0, 7) ? 0x46 : fr(0, 0x80);
    if (which == 0) {   /* sky records: names (some unterminated), moderate directions */
      s32 n = fr(0, 3) ? fr(0, 10) : fr(0, 40);
      I32(g_rs[0].iff, 0x90) = n * 0x18 + (fr(0, 1) ? fr(0, 0x17) : 0);
      for (s32 k = 0; k < 40; k++) {
        u8 *r = g_stream + k * 0x18;
        if (fr(0, 1)) r[fr(1, 7)] = 0;
        for (int c = 0; c < 3; c++) I32(r, 8 + 4 * c) = fr(0, 3) ? fr(-0x10000, 0x10000) : fr(-0x7fffff, 0x7fffff);
        if (!I32(r, 8)) I32(r, 8) = 1;
      }
    } else if (which == 1) {   /* dust: count small, zero or too big */
      s32 k = fr(0, 4);
      u32 cnt = k == 0 ? 0 : k < 4 ? (u32)fr(1, 400) : (u32)fr(0x400, 0xffff);
      I32(g_stream, 0) = (s32)((rng_next() << 16) | cnt);
    }
    for (u32 i = 0; i < sizeof(RSide); i++) ((u8 *)&g_rs[1])[i] = ((u8 *)&g_rs[0])[i];
    u32 r[2] = {0, 0}, gs[2] = {0, 0};
    for (int s = 0; s < 2; s++) {
      side_reset(s);
      u8 *o = g_rs[s].self, *iff = g_rs[s].iff;
      for (int i = 0; i < 0x100; i++) g_ErrorMsg[i] = 0;
      g_Sky = (u8 *)0x5a5a5a5a;
      if (!s) port_set_hooks(rmisc_hooks, 0);
      if (which == 0) r[s] = soff(s ? Sky_Load(o, iff) : ORIG(0x00407d80, u8 *(__thiscall *)(u8 *, u8 *))(o, iff));
      else if (which == 1) r[s] = soff(s ? SpaceDust_Load(o, iff) : ORIG(0x00405f40, u8 *(__thiscall *)(u8 *, void *))(o, iff));
      else {
        port_redirect(0x00407d80, (void *)rec_skyload, svs);
        if (s) Sky_ctor(iff); else ORIG(0x004208c0, void(__cdecl *)(u8 *))(iff);
        port_redirect(0x00407d80, 0, svs);
        gs[s] = soff(g_Sky);
      }
      if (!s) port_set_hooks(rmisc_hooks, 1);
      for (int i = 0; i < 0x100; i++) err[s][i] = g_ErrorMsg[i];
    }
    int e = 0;
    for (int i = 0; i < 0x100; i++) e |= err[0][i] != err[1][i];
    int d = rs_diff() || log_diff() || r[0] != r[1] || gs[0] != gs[1] || e;
    if (d && bad < 5) log_fmt("  load %d (%d): byte %d ret %x/%x sky %x/%x log %u/%u err %d\n", it, which, rs_diff(), r[0], r[1], gs[0], gs[1], g_ln[0], g_ln[1], e);
    bad += d;
    kinds[which] += g_ln[1] > 8;
  }
  for (int i = 0; i < 10; i++) port_redirect(at[i], 0, sv[i]);
  for (int i = 0; i < 0x100; i++) g_ErrorMsg[i] = errsave[i];
  g_Sky = skysave;
  log_fmt("  busy cases: sky %d, dust %d, sky ctor %d\n", kinds[0], kinds[1], kinds[2]);
  return bad;
}

const Test rmisc_tests[] = {{"renderer small", t_rsmall}, {"sky / dust load", t_rload}, {0}};
#else
const Test rmisc_tests[] = {{0}};
#endif
