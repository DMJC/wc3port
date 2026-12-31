/* Functions that Ghidra has inside others (it found no function start for
   them): reached through vtables, callback pointers and calls the ported
   code still makes by address. The standalone build has no original code
   to fall back on, so each is ported here; under the harness they replace
   the originals like any port. Names are port-only (by vtable or address)
   where the function's role is not certain. */
#include "../win32.h"
#include "../port.h"
#include "trace.h"
u32 rng_next(void);
void rng_fill(void *p, u32 n);

#define D32(a) (*(u32 *)(a))
#define B8(a) (*(u8 *)(a))
#define op_delete_ ORIG(0x00490810, void(__cdecl *)(void *))
#define op_new_ ORIG(0x00491080, void *(__cdecl *)(u32))
#define exit_ ORIG(0x00490ef0, void(__cdecl *)(s32))
#define FatalError_ ORIG(0x004702b0, void(__cdecl *)(const char *, ...))

/* 00404540: printf(msg) (msg as the format), then exit(0) */
void __cdecl App_PrintAndExit(const char *msg) {
  ORIG(0x00491000, s32(__cdecl *)(const char *, ...))(msg);
  exit_(0);
}

/* 00405780 (callback at 49f9b0): palette entry idx (0-255) of the DIB
   colours at 4a9778 copied out as 3 bytes; eax left at the entry's
   address with its third byte in al, as the original's last load did */
u32 __cdecl Video_GetPaletteEntry(u32 idx, u8 *out) {
  u8 *p = (u8 *)0x004a9778 + 3 * (idx & 0xff);
  *(u16 *)out = *(u16 *)p;
  out[2] = p[2];
  return ((u32)p & ~0xffu) | p[2];
}
/* 004057b0 (callback at 49f9b4): 405630(b, a, 1) */
u32 __cdecl Video_SetPaletteEntryCb(u32 a, u32 b) {
  return ORIG(0x00405630, u32(__cdecl *)(u32, u32, u32))(b, a, 1);
}
/* 00405dc0 (callback at 49f9c0): 405890(*a, c, e - c + 1) */
u32 __cdecl Video_SetPaletteRangeCb(u32 *a, u32 b, u32 c, u32 d, u32 e) {
  return ORIG(0x00405890, u32(__cdecl *)(u32, u32, u32))(*a, c, e - c + 1);
}

/* GameGlobals, the object at 4a9578 (vtable 49b3b0, built by StaticInit_403c50) */
/* 0040f6b0 (slot 0): set-up with (a, b) */
u32 __thiscall GameGlobals_Init(u8 *o, u32 a, u32 b) {
  *(u32 *)(o + 0x3c) = 0xffffffffu;
  *(u32 *)(o + 0x40) = 0xffffffffu;
  ORIG(0x0040e9f0, void(__thiscall *)(u8 *))(o);
  void *p = op_new_(1);
  if (p) ORIG(0x00452f10, void(__thiscall *)(void *))(p);
  ORIG(0x0040f780, void(__thiscall *)(u8 *, u32, u32))(o, a & 0xffff, b);
  void *q = op_new_(0x34);
  u8 *r = q ? ORIG(0x0044b8e0, u8 *(__thiscall *)(void *))(q) : 0;
  ORIG(0x0044be70, void(__thiscall *)(u8 *))(r);
  ORIG(0x00408430, void(__thiscall *)(u8 *))(o + 4);
  return ORIG(0x004709c0, u32(__cdecl *)(void))();
}
/* 0040f730 (slot 2): shut-down: the music (GameGlobals_DtorMember8), then
   the mouse (Mouse_Shutdown; the original jumps there with whatever ecx the
   first left: unused) */
void __fastcall GameGlobals_Shutdown(u8 *o) {
  ORIG(0x0040f720, void(__fastcall *)(u8 *))(o);
  ORIG(0x00483300, void(__cdecl *)(void))();
}

/* 0040f790: GameGlobals' destructor: the blocks at +0x20, +0x24, +0x28
   freed (Mem_Free; each cleared after the next is read), then the member
   at +4 destroyed (4084d0) */
void __fastcall GameGlobals_dtor(u8 *o) {
  u32 b = *(u32 *)(o + 0x20);
  *(u32 *)o = 0x0049b3b0;
  ORIG(0x00480c92, void(__cdecl *)(u32))(b);
  b = *(u32 *)(o + 0x24);
  *(u32 *)(o + 0x20) = 0;
  ORIG(0x00480c92, void(__cdecl *)(u32))(b);
  b = *(u32 *)(o + 0x28);
  *(u32 *)(o + 0x24) = 0;
  ORIG(0x00480c92, void(__cdecl *)(u32))(b);
  *(u32 *)(o + 0x28) = 0;
  ORIG(0x004084d0, void(__thiscall *)(u8 *))(o + 4);
}
/* 00424550 (vtable 49bdf8, deleting): 423f90 run with the vtable 49bdf8,
   then 49be08 set; freed when flags bit 0 */
u8 *__thiscall Vt49bdf8_DeletingDtor(u8 *o, u32 flags) {
  *(u32 *)o = 0x0049bdf8;
  ORIG(0x00423f90, void(__thiscall *)(u8 *))(o);
  *(u32 *)o = 0x0049be08;
  if (flags & 1) op_delete_(o);
  return o;
}
/* 00424590 (vtable 49be08, deleting) */
u8 *__thiscall Vt49be08_DeletingDtor(u8 *o, u32 flags) {
  *(u32 *)o = 0x0049be08;
  if (flags & 1) op_delete_(o);
  return o;
}
/* 00425240 (vtable slot at 49bf4c): three dwords at out cleared */
u32 *__stdcall Face_ZeroVector(THIS_(void *this_unused) u32 *out, u32 unused) {
  out[0] = 0;
  out[1] = 0;
  out[2] = 0;
  return out;
}
/* 0042c550 (SuprTri*Proto vtables): the hit test handed to the
   sub-instance at +0x18 (its slot 8), false without one. Only al is the
   result: the original clears no more of eax. */
u8 __thiscall SuprTri_HitTestSubInstance(u8 *o, u32 a, u32 b, u32 c, u32 d) {
  u8 *sub = *(u8 *P32 *)(o + 0x18);
  if (!sub) return 0;
  return NAT(*(u8(__thiscall *P32 *)(u8 *, u32, u32, u32, u32))(*(u8 *P32 *)sub + 0x20))(sub, a, b, c, d);
}
/* 00434ee0: the object killed: when the type registry (4ab360) accepts
   it (4560a0), the flag at 4a2c90 cleared and the object list (4b2540)
   told (486970) */
void __cdecl Object_Kill(u8 *obj, s32 how) {
  if (!ORIG(0x004560a0, u8(__thiscall *)(u32, u8 *, s32))(0x004ab360, obj, how)) return;
  B8(0x004a2c90) = 0;
  ORIG(0x00486970, void(__thiscall *)(u32, u8 *))(0x004b2540, obj);
}
/* 00449660 (vtable slot at 49ce3c): the bucket at +0xc updated when +8 is set */
void __fastcall TerrainObjects_UpdateBucket(u8 *o) {
  if (*(u32 *)(o + 8)) ORIG(0x00486cc0, void(__fastcall *)(u32))(*(u32 *)(o + 0xc));
}
/* 0044b850: Weapons_InitFields (44b840) with the same object; one argument popped */
void __thiscall Weapons_InitFieldsArg(u8 *o, u32 unused) { ORIG(0x0044b840, void(__thiscall *)(u8 *))(o); }
/* 004563d0: LocalFree */
u32 __cdecl Mem_LocalFree(void *p) { return NAT(*(u32(__stdcall *P32 *)(void *))0x004b534c)(p); }
/* 00470450 (atexit, from 470410): the object at 4a5adc released (its slot 2), once */
void __cdecl App_ReleaseObject4a5adc(void) {
  u8 *p = *(u8 *P32 *)0x004a5adc;
  if (!p) return;
  D32(0x004a5adc) = 0;
  NAT(*(void(__thiscall *P32 *)(u8 *))(*(u8 *P32 *)p + 8))(p);
}
/* 004826e0 ScreenBase_Update (vtables 49c760, 49d650): the current
   screen (4b2000[4a7b4c]) checked (FatalError without one), its 4812e0(0)
   run, then the object's slot 1 */
void __fastcall ScreenBase_Update(u8 *o) {
  s32 i = (s32)D32(0x004a7b4c);
  if (i == -1 || !D32(0x004b2000 + 4 * i)) FatalError_((const char *)0x004a414c, 0x004a7e00, 0x45);
  u32 scr = 0;
  if ((s32)D32(0x004a7b4c) != -1) scr = D32(0x004b2000 + 4 * D32(0x004a7b4c));
  ORIG(0x004812e0, void(__thiscall *)(u32, u32))(scr, 0);
  NAT(*(void(__thiscall *P32 *)(u8 *))(*(u8 *P32 *)o + 4))(o);
}
/* 00482f90 App_WaitForMessage: the pump (482fb0(0, 1)) until it gives one */
u32 __cdecl App_WaitForMessage(void) {
  u32 r;
  do r = ORIG(0x00482fb0, u32(__cdecl *)(u32, u32))(0, 1);
  while (!r);
  return r;
}
/* 00483580 (the IFF clean-up callback, from IffFile_ctor): the chain at
   +0x88 freed, node by node (each node's first dword the next) */
void __fastcall IffFile_FreeChain(u8 *o) {
  while (*(u32 *)(o + 0x88)) {
    u32 *n = *(u32 *P32 *)(o + 0x88);
    u32 next = *n;
    op_delete_(n);
    *(u32 *)(o + 0x88) = next;
  }
}

const Hook inner_hooks[] = {
  {0x00404540, (void *)App_PrintAndExit, "App_PrintAndExit"},
  {0x00405780, (void *)Video_GetPaletteEntry, "Video_GetPaletteEntry"},
  {0x004057b0, (void *)Video_SetPaletteEntryCb, "Video_SetPaletteEntryCb"},
  {0x00405dc0, (void *)Video_SetPaletteRangeCb, "Video_SetPaletteRangeCb"},
  {0x0040f6b0, (void *)GameGlobals_Init, "GameGlobals_Init"},
  {0x0040f730, (void *)GameGlobals_Shutdown, "GameGlobals_Shutdown"},
  {0x0040f790, (void *)GameGlobals_dtor, "GameGlobals_dtor"},
  {0x00424550, (void *)Vt49bdf8_DeletingDtor, "Vt49bdf8_DeletingDtor"},
  {0x00424590, (void *)Vt49be08_DeletingDtor, "Vt49be08_DeletingDtor"},
  {0x00425240, (void *)Face_ZeroVector, "Face_ZeroVector"},
  {0x0042c550, (void *)SuprTri_HitTestSubInstance, "SuprTri_HitTestSubInstance"},
  {0x00434ee0, (void *)Object_Kill, "Object_Kill"},
  {0x00449660, (void *)TerrainObjects_UpdateBucket, "TerrainObjects_UpdateBucket"},
  {0x0044b850, (void *)Weapons_InitFieldsArg, "Weapons_InitFieldsArg"},
  {0x004563d0, (void *)Mem_LocalFree, "Mem_LocalFree"},
  {0x00470450, (void *)App_ReleaseObject4a5adc, "App_ReleaseObject4a5adc"},
  {0x004826e0, (void *)ScreenBase_Update, "ScreenBase_Update"},
  {0x00482f90, (void *)App_WaitForMessage, "App_WaitForMessage"},
  {0x00483580, (void *)IffFile_FreeChain, "IffFile_FreeChain"},
  {0}
};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- tests: each function as the original and as the port, through the
   call tracer (every callee stubbed), on a random object; compared: the
   call log, the object, eax (al for the bool), and the data section */
enum { IN_LO = 0x0049f000, IN_N = 0x16000 };
static u8 g_in_save[IN_N], g_in_res[IN_N];
static u8 g_in_obj[0x200] __attribute__((aligned(16))), g_in_objres[0x200], g_in_objsave[0x200];
static u32 g_in_vt[16];   /* a vtable for objects the functions call into: every slot a trace thunk */
static u32 g_in_pumps, g_in_ret;
static s32 in_new(u32 ecx, const u32 *a) { return (g_in_ret & 1) ? 0 : (s32)(g_in_obj + 0x100); }
static s32 in_r(u32 ecx, const u32 *a) { return (s32)g_in_ret; }
static s32 in_pump(u32 ecx, const u32 *a) { return ++g_in_pumps >= 1 + (g_in_ret & 3); }
static s32 in_args(u32 ecx, const u32 *a) { return (s32)(a[0] * 3 + a[1] + ecx); }

#define FN(s, h, t) ((t)((s) ? (h)->fn : (void *)(h)->addr))
static const Hook *in_hook(u32 a) { for (const Hook *h = inner_hooks; h->addr; h++) if (h->addr == a) return h; return 0; }
static void r_print(int s, u32 *eax) { FN(s, in_hook(0x00404540), void(__cdecl *)(const char *))("x%d"); }
static void r_getpal(int s, u32 *eax) {
  for (u32 i = 0; i < 0x300; i++) ((u8 *)0x004a9778)[i] = (u8)(i * 37 + g_in_ret);   /* (the colours: zero this early) */
  *eax = FN(s, in_hook(0x00405780), u32(__cdecl *)(u32, u8 *))(g_in_ret, g_in_obj + 8); }
static void r_setpal(int s, u32 *eax) { *eax = FN(s, in_hook(0x004057b0), u32(__cdecl *)(u32, u32))(g_in_ret, g_in_ret * 7); }
static void r_setrange(int s, u32 *eax) {
  *eax = FN(s, in_hook(0x00405dc0), u32(__cdecl *)(u32 *, u32, u32, u32, u32))((u32 *)g_in_obj, 1, g_in_ret & 0xff, 3, 0xff - (g_in_ret >> 8 & 0x7f));
}
static void r_init(int s, u32 *eax) { *eax = FN(s, in_hook(0x0040f6b0), u32(__thiscall *)(u8 *, u32, u32))(g_in_obj, g_in_ret, ~g_in_ret); }
static void r_shut(int s, u32 *eax) { FN(s, in_hook(0x0040f730), void(__fastcall *)(u8 *))(g_in_obj); }
static void r_gdtor(int s, u32 *eax) { FN(s, in_hook(0x0040f790), void(__fastcall *)(u8 *))(g_in_obj); }
static void r_dtor1(int s, u32 *eax) { *eax = (u32)FN(s, in_hook(0x00424550), u8 *(__thiscall *)(u8 *, u32))(g_in_obj, g_in_ret); }
static void r_dtor2(int s, u32 *eax) { *eax = (u32)FN(s, in_hook(0x00424590), u8 *(__thiscall *)(u8 *, u32))(g_in_obj, g_in_ret); }
static void r_zero(int s, u32 *eax) { *eax = (u32)FN(s, in_hook(0x00425240), u32 *(__stdcall *)(u32 *, u32))((u32 *)(g_in_obj + 4 * (g_in_ret & 7)), g_in_ret); }
static void r_hit(int s, u32 *eax) {
  *(u32 *)(g_in_obj + 0x18) = (g_in_ret & 1) ? 0 : (u32)(g_in_obj + 0x100);
  *(u32 *)(g_in_obj + 0x100) = (u32)g_in_vt;
  *eax = FN(s, in_hook(0x0042c550), u8(__thiscall *)(u8 *, u32, u32, u32, u32))(g_in_obj, 1, g_in_ret, 3, 4);
}
static void r_kill(int s, u32 *eax) { FN(s, in_hook(0x00434ee0), void(__cdecl *)(u8 *, s32))(g_in_obj, (s32)g_in_ret); }
static void r_bucket(int s, u32 *eax) {
  if (g_in_ret & 1) *(u32 *)(g_in_obj + 8) = 0;
  FN(s, in_hook(0x00449660), void(__fastcall *)(u8 *))(g_in_obj); }
static void r_weap(int s, u32 *eax) { FN(s, in_hook(0x0044b850), void(__thiscall *)(u8 *, u32))(g_in_obj, g_in_ret); }
static void r_lfree(int s, u32 *eax) { *eax = FN(s, in_hook(0x004563d0), u32(__cdecl *)(void *))(g_in_obj); }
static void r_release(int s, u32 *eax) {
  D32(0x004a5adc) = (g_in_ret & 1) ? 0 : (u32)g_in_obj;
  *(u32 *)g_in_obj = (u32)g_in_vt;
  FN(s, in_hook(0x00470450), void(__cdecl *)(void))();
}
static void r_screen(int s, u32 *eax) {
  D32(0x004a7b4c) = (g_in_ret & 3) == 3 ? 0xffffffffu : (g_in_ret & 3);
  *(u32 *)g_in_obj = (u32)g_in_vt;
  FN(s, in_hook(0x004826e0), void(__fastcall *)(u8 *))(g_in_obj);
}
static void r_wait(int s, u32 *eax) { *eax = FN(s, in_hook(0x00482f90), u32(__cdecl *)(void))(); }
static void r_chain(int s, u32 *eax) {   /* a chain of 0-4 nodes in the object */
  u32 n = g_in_ret & 3, *p = (u32 *)(g_in_obj + 0x88);
  for (u32 i = 0; i < n; i++) { *p = (u32)(g_in_obj + 0x100 + 0x10 * i); p = (u32 *)*p; }
  *p = 0;
  FN(s, in_hook(0x00483580), void(__fastcall *)(u8 *))(g_in_obj);
}
static void (*const g_in_cases[])(int, u32 *) = {
  r_print, r_getpal, r_setpal, r_setrange, r_init, r_shut, r_gdtor, r_dtor1, r_dtor2, r_zero,
  r_hit, r_kill, r_bucket, r_weap, r_lfree, r_release, r_screen, r_wait, r_chain,
};
static const u32 g_in_addr[] = {0x00404540, 0x00405780, 0x004057b0, 0x00405dc0, 0x0040f6b0, 0x0040f730, 0x0040f790, 0x00424550,
                                0x00424590, 0x00425240, 0x0042c550, 0x00434ee0, 0x00449660, 0x0044b850, 0x004563d0, 0x00470450,
                                0x004826e0, 0x00482f90, 0x00483580};

static int t_inner(void) {
  /* the callees: thiscall ones log ecx; the vtable thunk logs its object */
  static TraceDef defs[] = {
    {0x00491000, 1, 0, 1}, {0x00490ef0, 1, 0, 1}, {0x00405630, 3, 0, 1, 0, 0, in_args}, {0x00405890, 3, 0, 1, 0, 0, in_args},
    {0x0040e9f0, 0, 1, 0}, {0x00491080, 1, 0, 1, 0, 0, in_new}, {0x00452f10, 0, 1, 0}, {0x0040f780, 2, 1, 0},
    {0x0044b8e0, 0, 1, 0, 0, 0, in_r}, {0x0044be70, 0, 1, 0}, {0x00408430, 0, 1, 0}, {0x004709c0, 0, 0, 1, 0, 0, in_r},
    {0x004397a0, 0, 1, 0}, {0x00483300, 0, 0, 1}, {0x00423f90, 0, 1, 0}, {0x00490810, 1, 0, 1},
    {0x004560a0, 2, 1, 0, 0, 0, in_r}, {0x00486970, 1, 1, 0}, {0x00486cc0, 0, 1, 0}, {0x0044b840, 0, 1, 0},
    {0x004702b0, 3, 0, 1}, {0x004812e0, 1, 1, 0}, {0x00482fb0, 2, 0, 1, 0, 0, in_pump}, {0x0040f720, 0, 1, 0}, {0x00480c92, 1, 0, 1}, {0x004084d0, 0, 1, 0},
    {0, 1, 0, 0, 0, 0, in_r},                                             /* IN_LFREE: LocalFree's slot */
    {0, 4, 1, 0, 0, 0, in_args},                                          /* IN_VT8: vtable slot 8 (4 arguments popped) */
    {0, 0, 1, 0, 0x99},                                                   /* IN_VT: the other slots (no arguments) */
  };
  enum { ND = sizeof defs / sizeof defs[0], IN_LFREE = ND - 3, IN_VT8 = ND - 2, IN_VT = ND - 1 };
  int bad = 0;
  for (u32 c = 0; c < sizeof g_in_cases / sizeof g_in_cases[0]; c++) {
    const Hook *h = in_hook(g_in_addr[c]);
    if (!h) { bad++; continue; }
    for (int it = 0; it < 24; it++) {
      u32 seed = rng_next(), eax[2] = {0, 0}, hs[2];
      rng_fill(g_in_objsave, sizeof g_in_objsave);
      for (u32 i = 0; i < IN_N; i++) g_in_save[i] = ((u8 *)IN_LO)[i];
      for (int s = 0; s < 2; s++) {
        for (u32 i = 0; i < IN_N; i++) ((u8 *)IN_LO)[i] = g_in_save[i];
        for (u32 i = 0; i < sizeof g_in_obj; i++) g_in_obj[i] = g_in_objsave[i];
        g_in_ret = seed; g_in_pumps = 0;
        /* (the function under test not redirected) */
        TraceDef d2[ND];
        for (int i = 0; i < ND; i++) { d2[i] = defs[i]; if (d2[i].addr == h->addr) d2[i].addr = 0; }
        if (!s) port_set_hooks(inner_hooks, 0);
        trace_begin(d2, ND);
        u32 slot = D32(0x004b534c);
        { DWORD old; VirtualProtect((void *)0x004b534c, 4, PAGE_READWRITE, &old); D32(0x004b534c) = (u32)g_trace_thunks[IN_LFREE]; VirtualProtect((void *)0x004b534c, 4, old, &old); }
        for (int i = 0; i < 16; i++) g_in_vt[i] = (u32)g_trace_thunks[i == 8 ? IN_VT8 : IN_VT];   /* (slot 8: the hit test's 4 arguments) */
        g_in_cases[c](s, &eax[s]);
        { DWORD old; VirtualProtect((void *)0x004b534c, 4, PAGE_READWRITE, &old); D32(0x004b534c) = slot; VirtualProtect((void *)0x004b534c, 4, old, &old); }
        trace_end();
        if (!s) port_set_hooks(inner_hooks, 1);
        hs[s] = trace_hash();
        if (!s) { for (u32 i = 0; i < IN_N; i++) g_in_res[i] = ((u8 *)IN_LO)[i]; for (u32 i = 0; i < sizeof g_in_obj; i++) g_in_objres[i] = g_in_obj[i]; }
      }
      if (h->addr == 0x0042c550) { eax[0] &= 0xff; eax[1] &= 0xff; }
      int at = -1, ao = -1;
      for (u32 i = 0; i < IN_N; i++) if (g_in_res[i] != ((u8 *)IN_LO)[i]) { at = (int)i; break; }
      for (u32 i = 0; i < sizeof g_in_obj; i++) if (g_in_objres[i] != g_in_obj[i]) { ao = (int)i; break; }
      for (u32 i = 0; i < IN_N; i++) ((u8 *)IN_LO)[i] = g_in_save[i];
      int d = at >= 0 || ao >= 0 || hs[0] != hs[1] || eax[0] != eax[1];
      if (d && bad < 12) log_fmt("  %s seed %x: calls %x/%x eax %x/%x data %x obj %x\n", h->name, seed, hs[0], hs[1], eax[0], eax[1],
                                 at < 0 ? 0 : IN_LO + (u32)at, ao);
      bad += d;
    }
  }
  return bad;
}
const Test inner_tests[] = {{"inner functions", t_inner}, {0}};
#else
const Test inner_tests[] = {{0}};
#endif
