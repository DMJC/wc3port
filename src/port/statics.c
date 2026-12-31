/* Static destructors run at exit (most guarded by a bit in a byte so each
   runs once), and small methods the game calls that had no port: setters,
   constructors, deleting destructors, constant getters. Ported from the
   assembly. Functions of fewer than five bytes (ret, ret 4, mov al,1/ret,
   mov eax,ecx/ret, xor eax,eax/ret) cannot be hooked and are not listed:
   403530 40c220 40d5b0 424710 4270e0 429200 42a500 4393d0 43a830 4424e0
   4597c0 45b900 460900 4623a0 (ret 4); 4057d0 4251f0 426a70 429210 42a510
   431b90 434f10 4393e0 43f760 4433c0 445050 44b7e0 44b840 458160 4581c0
   45b6f0 45b750 45c7b0 45dd00 460810 4623b0 463630 4709c0 482690 48a3c0
   48de60 48dec0 (ret); 406030 (this); 4192d0 424750 (1); 486f90 48d400
   (0); 425270 (0, ret 0xc); 425220 (ret 4). */
#include "../port.h"
#include "trace.h"

#define B(a) GLOBAL(a, u8)
#define U8(p, o) (*((u8 *)(p) + (o)))
#define U32(p, o) (*(u32 *)((u8 *)(p) + (o)))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define DTOR(a) ORIG(a, void(__fastcall *)(u8 *))

#define GUARDED(name, flag, bit, obj, dtor) \
  void __cdecl name(void) {                 \
    u8 v = B(flag);                         \
    if (v & (bit)) return;                  \
    B(flag) = v | (bit);                    \
    DTOR(dtor)((u8 *)(obj));                \
  }
#define PLAIN(name, obj, dtor) \
  void __cdecl name(void) { DTOR(dtor)((u8 *)(obj)); }

GUARDED(GameFlags_StaticDtor, 0x004a9b18, 1, 0x004a9ad0, 0x0046c7c0)              /* 00406c10 */
GUARDED(VduCamera_StaticDtor, 0x004aabe0, 1, 0x004aab18, 0x0045a260)              /* 004199a0 */
GUARDED(HudMessage_StaticDtor, 0x004ab204, 1, 0x004ab128, 0x00459220)             /* 0041f340 */
GUARDED(Lens_StaticDtor, 0x004ab2cc, 1, 0x004ab2d8, 0x004196f0)                   /* 00421060 */
GUARDED(InflightMovie_StaticDtor, 0x004ab2d0, 1, 0x004ab340, 0x0041c040)          /* 00422d80 */
GUARDED(PlayerShipRef_StaticDtor, 0x004ab3bc, 1, 0x004ab3c0, 0x0048cb20)          /* 004268f0 */
GUARDED(PlayerShipRef2_StaticDtor, 0x004ab3bc, 2, 0x004ab3b8, 0x0048cb20)         /* 00426940 */
GUARDED(GameflowAccumStack_StaticDtor, 0x004aba04, 1, 0x004b0910, 0x00408760)     /* 00435140 */
GUARDED(GameflowLoopStack_StaticDtor, 0x004aba04, 2, 0x004ab9c0, 0x00408760)      /* 00435190 */
GUARDED(GameflowRoom_StaticDtor, 0x004aba04, 4, 0x004b0608, 0x0046c3f0)           /* 00435200 */
GUARDED(TerrainTextures_StaticDtor, 0x004b1800, 1, 0x004b17f0, 0x00487a10)        /* 00452fb0 */
GUARDED(Screen_StaticDtor, 0x004b1ff8, 1, 0x004b1ee8, 0x00482690)                 /* 00481820 */
PLAIN(GameGlobals_StaticDtor, 0x004a9578, 0x0040f790)                             /* 00403cc0 */
PLAIN(CameraManager_AtExit, 0x004b1830, 0x0048ce60)                               /* 0045a430 */
PLAIN(Gfx2d_StaticDtor, 0x004b1980, 0x00470010)                                   /* 0046fd50 */
PLAIN(FileCache_StaticDtor, 0x004b2538, 0x00485b00)                               /* 004853c0 */
PLAIN(ObjectList_StaticDtor, 0x004b2540, 0x004867a0)                              /* 00486750 */
PLAIN(Lights_StaticDtor, 0x004b35c0, 0x00488640)                                  /* 004885d0 */
PLAIN(VertexCache_StaticDtor, 0x004b35e0, 0x00488ae0)                             /* 004889c0 */
PLAIN(Palette_StaticDtor, 0x004b3648, 0x00489490)                                 /* 00488c50 */
PLAIN(ObjRefList_StaticDtor, 0x004b3968, 0x0048ce60)                              /* 0048cba0 */

/* 00481880: forty screen objects (0x20 each, ending at 4b1ed8), last first */
void __cdecl Screens_StaticDtor(void) {
  u8 v = B(0x004b1ff8);
  if (v & 2) return;
  B(0x004b1ff8) = v | 2;
  for (u32 p = 0x004b1ed8 - 0x20; p >= 0x004b1ed8 - 0x20 * 40; p -= 0x20) DTOR(0x00482690)((u8 *)p);
}
/* 00424b40: the type registry's members, each dtor after its vtable */
void __cdecl TypeRegistry_StaticDtor(void) {
  U32(0x004ab360, 0) = 0x0049bea0;
  DTOR(0x004560c0)((u8 *)0x004ab360);
  U32(0x004ab36c, 0) = 0x0049bec4;
  DTOR(0x00456290)((u8 *)0x004ab36c);
  U32(0x004ab36c, 0) = 0x0049bd24;
  DTOR(0x00470570)((u8 *)0x004ab36c);
  DTOR(0x0048cf30)((u8 *)0x004ab360);
}
/* 004084b0 */
void __cdecl Flag49fe60_Clear(void) { if (B(0x0049fe60)) B(0x0049fe60) = 0; }
/* 004084e0 */
u32 __thiscall CargoType_Load(u8 *t, u8 *iff) { return ORIG(0x0046c9e0, u32(__thiscall *)(u8 *, u8 *))(t, iff); }
/* 004084f0: a cargo object of this type (0x9c: resource, orientation,
   object, mobile, then cargo vtables, each base constructed in turn) */
u8 *__thiscall CargoType_Create(u8 *t) {
  u8 *o = ORIG(0x00491080, u8 *(__cdecl *)(u32))(0x9c);
  if (!o) return 0;
  DTOR(0x00486f10)(o);
  DTOR(0x0046e0c0)(o + 0x34);
  U32(o, 0) = 0x0049b460;
  DTOR(0x0048c880)(o);
  U32(o, 0x74) = 0;
  U32(o, 0) = 0x0049b430;
  DTOR(0x0045dd10)(o);
  U32(o, 0) = 0x0049b488;
  ORIG(0x00408630, void(__thiscall *)(u8 *, u8 *))(o, t);
  return o;
}
/* 00425270: a face method that is always false (3 args) */
u8 __thiscall Face_False3(u8 *f, u32 a, u32 b, u32 c) { return 0; }
/* 00408580 */
u8 *__thiscall Mobile_DeletingDtor(u8 *o, u32 flags) {
  DTOR(0x0045dd60)(o);
  if (flags & 1) op_delete(o);
  return o;
}
/* 0040f720: the member at +8 destroyed */
void __fastcall GameGlobals_DtorMember8(u8 *g) { DTOR(0x004397a0)(g + 8); }
/* 0040f780 */
u32 __stdcall Global4a09d8_Set(THIS_(void *this_unused) u32 v, u32 unused) { (void)unused; GLOBAL(0x004a09d8, u32) = v; return v; }
/* 0040fc60, 00424fe0 */
s32 *__thiscall Fixed_FromInt(s32 *f, s32 v) { *f = (s32)((u32)v << 8); return f; }
s32 *__thiscall Fixed_FromInt_2(s32 *f, s32 v) { *f = (s32)((u32)v << 8); return f; }
/* 00430000 */
u8 *__fastcall Screen49c760_ctor(u8 *s) {
  ORIG(0x004826c0, u8 *(__fastcall *)(u8 *))(s);
  U32(s, 0) = 0x0049c760;
  U32(s, 4) = 0;
  return s;
}
/* 0043a910 */
u32 __fastcall MissileDynamics_Reset(u8 *d) { U8(d, 0x18) = 0; U8(d, 0x19) = 0; return 0; }
/* 0044bea0 */
void __cdecl Global4a4040_Clear(void) { GLOBAL(0x004a4040, u32) = 0; }
/* 004826c0: the screen made the current one */
u8 *__fastcall ScreenBase_ctor(u8 *s) {
  U32(s, 0) = 0x0049d650;
  GLOBAL(0x004a7dfc, u8 *P32) = s;
  return s;
}
/* 0048cbf0: the base's deleting destructor */
u8 *__thiscall Base49bd2c_DeletingDtor(u8 *o, u32 flags) {
  U32(o, 0) = 0x0049bd2c;
  if (flags & 1) op_delete(o);
  return o;
}
/* 00405da0: a dirty-rectangle callback: the rows from y0 to y1 of the
   bitmap behind two pointers presented */
void __cdecl Video_PresentRectRows(u8 ***p, s32 x0, s32 y0, s32 x1, s32 y1) {
  (void)x0; (void)x1;
  ORIG(0x00405890, void(__cdecl *)(u8 *, s32, s32))(**p, y0, y1 - y0 + 1);
}
/* 00487ab0, 0048f150 */
u32 __cdecl Const1_487ab0(void) { return 1; }
u32 __cdecl TriTex_TypeId(void) { return 6; }

const Hook statics_hooks[] = {
  {0x00406c10, (void *)GameFlags_StaticDtor, "GameFlags_StaticDtor"},
  {0x004199a0, (void *)VduCamera_StaticDtor, "VduCamera_StaticDtor"},
  {0x0041f340, (void *)HudMessage_StaticDtor, "HudMessage_StaticDtor"},
  {0x00421060, (void *)Lens_StaticDtor, "Lens_StaticDtor"},
  {0x00422d80, (void *)InflightMovie_StaticDtor, "InflightMovie_StaticDtor"},
  {0x004268f0, (void *)PlayerShipRef_StaticDtor, "PlayerShipRef_StaticDtor"},
  {0x00426940, (void *)PlayerShipRef2_StaticDtor, "PlayerShipRef2_StaticDtor"},
  {0x00435140, (void *)GameflowAccumStack_StaticDtor, "GameflowAccumStack_StaticDtor"},
  {0x00435190, (void *)GameflowLoopStack_StaticDtor, "GameflowLoopStack_StaticDtor"},
  {0x00435200, (void *)GameflowRoom_StaticDtor, "GameflowRoom_StaticDtor"},
  {0x00452fb0, (void *)TerrainTextures_StaticDtor, "TerrainTextures_StaticDtor"},
  {0x00481820, (void *)Screen_StaticDtor, "Screen_StaticDtor"},
  {0x00481880, (void *)Screens_StaticDtor, "Screens_StaticDtor"},
  {0x00403cc0, (void *)GameGlobals_StaticDtor, "GameGlobals_StaticDtor"},
  {0x0045a430, (void *)CameraManager_AtExit, "CameraManager_AtExit"},
  {0x0046fd50, (void *)Gfx2d_StaticDtor, "Gfx2d_StaticDtor"},
  {0x004853c0, (void *)FileCache_StaticDtor, "FileCache_StaticDtor"},
  {0x00486750, (void *)ObjectList_StaticDtor, "ObjectList_StaticDtor"},
  {0x004885d0, (void *)Lights_StaticDtor, "Lights_StaticDtor"},
  {0x004889c0, (void *)VertexCache_StaticDtor, "VertexCache_StaticDtor"},
  {0x00488c50, (void *)Palette_StaticDtor, "Palette_StaticDtor"},
  {0x0048cba0, (void *)ObjRefList_StaticDtor, "ObjRefList_StaticDtor"},
  {0x00424b40, (void *)TypeRegistry_StaticDtor, "TypeRegistry_StaticDtor"},
  {0x004084b0, (void *)Flag49fe60_Clear, "Flag49fe60_Clear"},
  {0x004084e0, (void *)CargoType_Load, "CargoType_Load"},
  {0x004084f0, (void *)CargoType_Create, "CargoType_Create"},
  {0x00425270, (void *)Face_False3, "Face_False3"},
  {0x00408580, (void *)Mobile_DeletingDtor, "Mobile_DeletingDtor"},
  {0x0040f720, (void *)GameGlobals_DtorMember8, "GameGlobals_DtorMember8"},
  {0x0040f780, (void *)Global4a09d8_Set, "Global4a09d8_Set"},
  {0x0040fc60, (void *)Fixed_FromInt, "Fixed_FromInt"},
  {0x00424fe0, (void *)Fixed_FromInt_2, "Fixed_FromInt_2"},
  {0x00430000, (void *)Screen49c760_ctor, "Screen49c760_ctor"},
  {0x0043a910, (void *)MissileDynamics_Reset, "MissileDynamics_Reset"},
  {0x0044bea0, (void *)Global4a4040_Clear, "Global4a4040_Clear"},
  {0x004826c0, (void *)ScreenBase_ctor, "ScreenBase_ctor"},
  {0x0048cbf0, (void *)Base49bd2c_DeletingDtor, "Base49bd2c_DeletingDtor"},
  {0x00405da0, (void *)Video_PresentRectRows, "Video_PresentRectRows"},
  {0x00487ab0, (void *)Const1_487ab0, "Const1_487ab0"},
  {0x0048f150, (void *)TriTex_TypeId, "TriTex_TypeId"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook with its callees stubbed; the guard bytes and the
   globals it writes compared */
static u32 g_st_seed, g_st_fold;
static u8 g_st_obj[0x40];
static u8 *g_st_pp, g_st_bits[8], g_st_new[0xa0];
static u32 st_rand(void) { g_st_seed = g_st_seed * 1103515245u + 12345u; return g_st_seed >> 8; }
static u32 st_word(void) { return ((st_rand() << 8) ^ st_rand()) | 0x10000000u; }
static void st_mix(u32 v) { g_st_fold = g_st_fold * 31 + v; }
static s32 st_this(u32 ecx, const u32 *a) { st_mix(ecx * 3 + 1); return (s32)st_word(); }
static s32 st_one(u32 ecx, const u32 *a) { st_mix(ecx * 5 + a[0]); return (s32)st_word(); }
static s32 st_new(u32 ecx, const u32 *a) { st_mix(a[0]); return st_rand() % 4 ? (s32)g_st_new : 0; }
static s32 st_three(u32 ecx, const u32 *a) { st_mix(a[0] * 7 + a[1] * 3 + a[2]); return 0; }
static const u32 g_st_b[] = {0x004a9b18, 0x004aabe0, 0x004ab204, 0x004ab2cc, 0x004ab2d0, 0x004ab3bc, 0x004aba04, 0x004b1800, 0x004b1ff8, 0x0049fe60};
static const u32 g_st_w[] = {0x004a09d8, 0x004a4040, 0x004a7dfc, 0x004ab360, 0x004ab36c};
enum { ST_NB = sizeof g_st_b / 4, ST_NW = sizeof g_st_w / 4 };
static int t_statics(void) {
  static const TraceDef defs[] = {
    {0x0046c7c0, 0, 1, 0, 0, 0, st_this}, {0x0045a260, 0, 1, 0, 0, 0, st_this}, {0x00459220, 0, 1, 0, 0, 0, st_this},
    {0x004196f0, 0, 1, 0, 0, 0, st_this}, {0x0041c040, 0, 1, 0, 0, 0, st_this}, {0x0048cb20, 0, 1, 0, 0, 0, st_this},
    {0x00408760, 0, 1, 0, 0, 0, st_this}, {0x0046c3f0, 0, 1, 0, 0, 0, st_this}, {0x00487a10, 0, 1, 0, 0, 0, st_this},
    {0x00482690, 0, 1, 0, 0, 0, st_this}, {0x0040f790, 0, 1, 0, 0, 0, st_this}, {0x0048ce60, 0, 1, 0, 0, 0, st_this},
    {0x00470010, 0, 1, 0, 0, 0, st_this}, {0x00485b00, 0, 1, 0, 0, 0, st_this}, {0x004867a0, 0, 1, 0, 0, 0, st_this},
    {0x00488640, 0, 1, 0, 0, 0, st_this}, {0x00488ae0, 0, 1, 0, 0, 0, st_this}, {0x00489490, 0, 1, 0, 0, 0, st_this},
    {0x004560c0, 0, 1, 0, 0, 0, st_this}, {0x00456290, 0, 1, 0, 0, 0, st_this}, {0x00470570, 0, 1, 0, 0, 0, st_this},
    {0x0048cf30, 0, 1, 0, 0, 0, st_this}, {0x0046c9e0, 1, 1, 0, 0, 0, st_one}, {0x0045dd60, 0, 1, 0, 0, 0, st_this},
    {0x00490810, 1, 0, 1, 0, 0, st_one}, {0x004397a0, 0, 1, 0, 0, 0, st_this}, {0x004826c0, 0, 1, 0, 0, 0, st_this},
    {0x00405890, 3, 0, 1, 0, 0, st_three}, {0x00491080, 1, 0, 1, 0, 0, st_new}, {0x00486f10, 0, 1, 0, 0, 0, st_this},
    {0x0046e0c0, 0, 1, 0, 0, 0, st_this}, {0x0048c880, 0, 1, 0, 0, 0, st_this}, {0x0045dd10, 0, 1, 0, 0, 0, st_this},
    {0x00408630, 1, 1, 0, 0, 0, st_one},
  };
  enum { ND = sizeof defs / sizeof defs[0], NH = sizeof statics_hooks / sizeof statics_hooks[0] - 1 };
  static TraceDef wd[ND];
  u8 keepb[ST_NB];
  u32 keepw[ST_NW];
  for (int i = 0; i < ST_NB; i++) keepb[i] = B(g_st_b[i]);
  for (int i = 0; i < ST_NW; i++) keepw[i] = GLOBAL(g_st_w[i], u32);
  int bad = 0;
  for (int it = 0; it < 3000; it++) {
    const Hook *hk = &statics_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], fo[2], rv[2];
    for (int s = 0; s < 2; s++) {
      g_st_seed = seed; g_st_fold = 0;
      for (int i = 0; i < ST_NB; i++) B(g_st_b[i]) = (u8)st_rand();
      for (int i = 0; i < ST_NW; i++) GLOBAL(g_st_w[i], u32) = st_word();
      for (u32 i = 0; i < sizeof g_st_obj; i += 4) *(u32 *)(g_st_obj + i) = st_word();
      for (u32 i = 0; i < sizeof g_st_new; i += 4) *(u32 *)(g_st_new + i) = st_word();
      g_st_pp = g_st_bits;
      u8 **pp = &g_st_pp;
      u32 a0 = st_rand() & 1 ? st_word() : st_rand() % 4, a1 = st_word(), a2 = st_rand() % 600, a3 = st_rand() % 600;
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x004084e0: case 0x00408580: case 0x0040fc60: case 0x00424fe0: case 0x0048cbf0:
          r = ((u32(__thiscall *)(u8 *, u32))fn)(g_st_obj, a0); break;
        case 0x0040f720: case 0x00430000: case 0x0043a910: case 0x004826c0: r = ((u32(__fastcall *)(u8 *))fn)(g_st_obj); break;
        case 0x004084f0: r = ((u32(__thiscall *)(u8 *))fn)(g_st_obj); break;
        case 0x00425270: r = ((u32(__thiscall *)(u8 *, u32, u32, u32))fn)(g_st_obj, a0, a1, a2) & 0xff; break;
        case 0x0040f780: r = ((u32(__stdcall *)(u32, u32))fn)(a0, a1); break;
        case 0x00405da0: ((void(__cdecl *)(u8 *P32 *P32 *, u32, u32, u32, u32))fn)(&pp, a1, a2, a1, a3); break;
        case 0x00487ab0: case 0x0048f150: r = ((u32(__cdecl *)(void))fn)(); break;
        default: ((void(__cdecl *)(void))fn)(); break;
      }
      trace_end();
      u32 sh = 0;
      for (int i = 0; i < ST_NB; i++) sh = sh * 31 + B(g_st_b[i]);
      for (int i = 0; i < ST_NW; i++) sh = sh * 31 + GLOBAL(g_st_w[i], u32);
      for (u32 i = 0; i < sizeof g_st_obj; i++) sh = sh * 31 + g_st_obj[i];
      for (u32 i = 0; i < sizeof g_st_new; i++) sh = sh * 31 + g_st_new[i];
      h[s] = trace_hash(); st[s] = sh; fo[s] = g_st_fold; rv[s] = r;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1] || rv[0] != rv[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x fold %x/%x ret %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], fo[0], fo[1], rv[0], rv[1]);
    bad += dd;
  }
  for (int i = 0; i < ST_NB; i++) B(g_st_b[i]) = keepb[i];
  for (int i = 0; i < ST_NW; i++) GLOBAL(g_st_w[i], u32) = keepw[i];
  return bad;
}
const Test statics_tests[] = {{"static destructors and small methods", t_statics}, {0}};
#else
const Test statics_tests[] = {{0}};
#endif
