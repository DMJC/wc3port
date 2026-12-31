/* The static initialisers: what the C runtime's _cinit runs from the C++
   initialiser table (49f000-49f240) before WinMain. Each thunk there calls
   one or two of these: the global objects' constructors and constant
   fields, and the atexit registrations of their destructors (statics.c).

   They run before the DLL's hooks go in, so in the game under the harness
   they are always the originals; the standalone build runs these. The
   bodies are translated from the assembly by sa/tools/initgen.py
   (statinit_gen.h); the test below runs each original and its port from
   the same state. */
#include "../port.h"
#include "trace.h"
u32 rng_next(void);
void rng_fill(void *p, u32 n);

#define G32(a) (*(u32 *)(a))
#define G16(a) (*(u16 *)(a))
#define G8(a) (*(u8 *)(a))
#define atexit_ ORIG(0x00490a00, s32(__cdecl *)(void *))
#define strncpy_ ORIG(0x00490b20, char *(__cdecl *)(char *, const char *, u32))

#include "statinit_gen.h"

/* ---- constructors only the initialisers call */
/* 00403cd0 (no Ghidra function): a 0x80-byte object, 1 at +0 and the
   -1/0 defaults */
u8 *__fastcall Init_Ctor403cd0(u8 *o) {
  *(u32 *)o = 1;
  *(u32 *)(o + 4) = 0;
  *(u32 *)(o + 0x40) = 0;
  *(u32 *)(o + 0x18) = 0xffffffffu;
  *(u32 *)(o + 0x1c) = 0xffffffffu;
  *(u32 *)(o + 0x24) = 0xffffffffu;
  *(u32 *)(o + 0x28) = 0xffffffffu;
  *(u32 *)(o + 0x2c) = 0xffffffffu;
  *(u32 *)(o + 0x44) = 0;
  *(u32 *)(o + 0x48) = 0;
  for (int i = 0; i < 0x2d; i++) o[0x4c + i] = 0;   /* (11 dwords and a byte) */
  o[0x79] = 0;
  o[0x7a] = 0;
  o[0x7d] = 1;
  o[0x7c] = 1;
  o[0x7b] = 1;
  return 0;   /* (eax: the zero the fill left; nothing reads it) */
}
/* 00422b90 (no Ghidra function) */
u8 *__fastcall Init_Ctor422b90(u8 *o) {
  for (int i = 0; i < 4; i++) *(u32 *)(o + 0x10 + 4 * i) = 0xffffffffu;
  for (int i = 0; i < 4; i++) *(u32 *)(o + 4 * i) = 0;
  *(u32 *)(o + 0x24) = 0;
  *(u32 *)(o + 0x28) = 0x40;
  o[0x20] = 1;
  return o;
}
/* 00470400: the vtable 49d5a8 */
u8 *__fastcall Init_Ctor470400(u8 *o) { *(u32 *)o = 0x0049d5a8; return o; }
/* 004818e0: +0 cleared */
u8 *__fastcall Init_Ctor4818e0(u8 *o) { *(u32 *)o = 0; return o; }
const Hook statinit_ctor_hooks[] = {
  {0x00403cd0, (void *)Init_Ctor403cd0, "Init_Ctor403cd0"},
  {0x00422b90, (void *)Init_Ctor422b90, "Init_Ctor422b90"},
  {0x00470400, (void *)Init_Ctor470400, "Init_Ctor470400"},
  {0x004818e0, (void *)Init_Ctor4818e0, "Init_Ctor4818e0"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: the data section saved, the original run, the result kept,
   the section restored, the port run; both compared with the call logs
   (atexit and the allocators stubbed: memory from one arena, reset for
   each side) */
enum { SI_LO = 0x0049f000, SI_N = 0x16000 };
static u8 g_si_save[SI_N], g_si_res[SI_N];
static u8 g_si_arena[0x8000] __attribute__((aligned(16)));
static u32 g_si_used;
static s32 si_new(u32 ecx, const u32 *a) {
  u32 n = (a[0] + 15) & ~15u;
  if (g_si_used + n > sizeof g_si_arena) return 0;
  u8 *p = g_si_arena + g_si_used;
  g_si_used += n;
  for (u32 i = 0; i < n; i++) p[i] = 0xcd;
  return (s32)p;
}
static int t_statinit(void) {
  static const TraceDef defs[] = {
    {0x00490a00, 1, 0, 1, 0, 0, 0}, {0x00491080, 1, 0, 1, 0, 0, si_new}, {0x00480b0b, 1, 0, 1, 0, 0, si_new},
    {0x00480afb, 2, 0, 1, 0, 0, si_new},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  int bad = 0;
  for (const Hook *h = statinit_hooks; h->addr; h++) {
    u32 hs[2], ret = 0;
    for (u32 i = 0; i < SI_N; i++) g_si_save[i] = ((u8 *)SI_LO)[i];
    for (int s = 0; s < 2; s++) {
      for (u32 i = 0; i < SI_N; i++) ((u8 *)SI_LO)[i] = g_si_save[i];
      for (u32 i = 0; i < sizeof g_si_arena; i++) g_si_arena[i] = 0;
      g_si_used = 0;
      trace_begin(defs, ND);
      ((void(__cdecl *)(void))(s ? h->fn : (void *)h->addr))();
      trace_end();
      hs[s] = trace_hash();
      if (!s) for (u32 i = 0; i < SI_N; i++) g_si_res[i] = ((u8 *)SI_LO)[i];
    }
    int at = -1;
    for (u32 i = 0; i < SI_N; i++) if (g_si_res[i] != ((u8 *)SI_LO)[i]) { at = (int)i; break; }
    for (u32 i = 0; i < SI_N; i++) ((u8 *)SI_LO)[i] = g_si_save[i];
    (void)ret;
    if (at >= 0 || hs[0] != hs[1]) {
      if (bad < 12) log_fmt("  %s: calls %x/%x, first difference at %x\n", h->name, hs[0], hs[1], at < 0 ? 0 : SI_LO + (u32)at);
      bad++;
    }
  }
  return bad;
}
static int t_initctors(void) {   /* on a random object: the bytes and eax */
  static u8 obj[2][0x100];
  int bad = 0;
  for (int it = 0; it < 400; it++) {
    const Hook *h = &statinit_ctor_hooks[it % 4];
    u32 r[2];
    rng_fill(obj[0], sizeof obj[0]);
    for (u32 i = 0; i < sizeof obj[0]; i++) obj[1][i] = obj[0][i];
    for (int s = 0; s < 2; s++) {
      r[s] = (u32)((u8 *(__fastcall *)(u8 *))(s ? h->fn : (void *)h->addr))(obj[s]);
      if (r[s] - (u32)obj[s] < sizeof obj[0]) r[s] -= (u32)obj[s];   /* (the object: as an offset) */
    }
    int d = r[0] != r[1];
    for (u32 i = 0; i < sizeof obj[0]; i++) d |= obj[0][i] != obj[1][i];
    if (d && bad < 8) log_fmt("  %s: eax %x/%x\n", h->name, r[0], r[1]);
    bad += d;
  }
  return bad;
}
const Test statinit_tests[] = {{"static initialisers", t_statinit}, {"initialiser constructors", t_initctors}, {0}};
#else
const Test statinit_tests[] = {{0}};
#endif
