/* The game's own heap (the C library's malloc replaced by a hand-written
   allocator in one VirtualAlloc block). Blocks have a header of four
   words: size (bit 0 set while in use), the block physically before, and
   for free blocks the previous and next block of a ring sorted by size,
   smallest first (the ring's head is the smallest). The heap ends in a
   block of size 1 (in use, empty). Ported from the assembly (WC3W.EXE
   480950-481036). */
#include "../port.h"
#include "trace.h"

#define B(a) GLOBAL(a, u8)
#define HEAD GLOBAL(0x004a7930, u8 *P32)
#define BASE GLOBAL(0x004a7934, u8 *P32)
#define TOP GLOBAL(0x004a7938, u8 *P32)
#define BAD GLOBAL(0x004a793c, u32)   /* the bad frees and failed checks (the check counts in its low byte) */
#define HEAP_SIZE GLOBAL(0x0049f6d8, u32)
#define REPORT B(0x0049f6e0)
typedef s32(__cdecl *ReportFn)(const char *, ...);
#define g_FatalErrorHook NAT(GLOBAL(0x004a09d4, ReportFn P32))
typedef void *(__stdcall *VirtualAlloc_t)(void *, u32, u32, u32);
typedef s32(__stdcall *MessageBoxA_t)(void *, const char *, const char *, u32);
#define VirtualAlloc NAT(GLOBAL(0x004b5344, VirtualAlloc_t P32))
#define MessageBoxA NAT(GLOBAL(0x004b549c, MessageBoxA_t P32))
#define crt_exit ORIG(0x00490ef0, u32(__cdecl *)(s32))
#define crt_printf ORIG(0x00491000, s32(__cdecl *)(const char *, ...))
#define crt_sprintf ORIG(0x00490820, s32(__cdecl *)(char *, const char *, ...))

#define SZ(b) (*(u32 *)(b))
#define PHYS(b) (*(u8 *P32 *)((u8 *)(b) + 4))
#define RPREV(b) (*(u8 *P32 *)((u8 *)(b) + 8))
#define RNEXT(b) (*(u8 *P32 *)((u8 *)(b) + 0xc))

#define MSG_FAILED ((const char *)0x004a7940)   /* malloc() failed. Requested: %d, Available: %d */
#define MSG_ZERO ((const char *)0x004a7971)
#define MSG_OVERFLOW ((const char *)0x004a798f)
#define MSG_NOFREE ((const char *)0x004a79a5)
#define MSG_BADFREE ((const char *)0x004a79d0)
#define MSG_REALLOC ((const char *)0x004a79e0)
#define MSG_NOMEM ((const char *)0x004a79f8)

void __cdecl Mem_HeapCheck(u32 print, u32 free_only, const char *name);

/* 00480950's body: the error hook with the message and what the caller
   left in edx and ecx (the failed allocation's size and the largest
   block; garbage for the other messages) */
__attribute__((used)) s32 __cdecl mem_report(const char *msg, u32 edx, u32 ecx) {
  ReportFn f = g_FatalErrorHook;
  if (!f) return 0;
  return f(msg, edx, ecx);
}
#if defined(__x86_64__)   /* (register-argument entries for the original's callers: none in the standalone build) */
s32 __cdecl Mem_CallErrorHandler(const char *msg) { __builtin_trap(); }
#else
__attribute__((naked)) s32 __cdecl Mem_CallErrorHandler(const char *msg) {
  __asm__ volatile("pushl %ecx\n\tpushl %edx\n\tpushl 12(%esp)\n\tcall " SYM(mem_report) "\n\taddl $12, %esp\n\tret");
}
#endif
/* a free block out of the ring */
static void ring_unlink(u8 *b) {
  if (RNEXT(b) == b) { HEAD = 0; return; }
  if (b == HEAD) HEAD = RNEXT(b);
  u8 *n = RNEXT(b), *p = RPREV(b);
  RPREV(n) = p;
  RNEXT(p) = n;
}
/* a free block into the ring before the first block at least its size */
static void ring_insert(u8 *b) {
  if (!HEAD) { HEAD = b; RPREV(b) = b; RNEXT(b) = b; return; }
  u8 *h = HEAD, *e = h;
  u32 s = SZ(b);
  if (s < SZ(e)) HEAD = b;
  else for (;;) { e = RNEXT(e); if (e == h || s <= SZ(e)) break; }
  e = RPREV(e);
  u8 *n = RNEXT(e);
  RNEXT(b) = n; RPREV(b) = e; RNEXT(e) = b; RPREV(n) = b;
}
/* 00480a42 (block in ebx): a free block whose size changed moved to its
   place in the ring */
__attribute__((used)) void __cdecl ring_reposition(u8 *b) {
  u8 *h = HEAD, *e = RNEXT(b);
  u32 s = SZ(b);
  if (e == RPREV(b)) {   /* one or two blocks */
    if (e == b) return;
    HEAD = b;
    if (s > SZ(e)) HEAD = e;
    return;
  }
  if (!(s > SZ(e) && e != h)) {
    e = RPREV(b);
    if (s >= SZ(e) || b == h) return;
  }
  ring_unlink(b);   /* b keeps its old links */
  h = HEAD;
  u8 *p, *n, *a = e, *c;
  if (RPREV(b) == e) {   /* smaller: back from the old previous block */
    for (;;) { c = a; a = RPREV(a); if (c == h || SZ(a) <= s) break; }
    p = a; n = c;
  } else {               /* bigger: on from the old next block */
    for (;;) { c = a; a = RNEXT(a); if (a == h || SZ(a) >= s) break; }
    p = c; n = a;
  }
  RPREV(b) = p; RNEXT(b) = n; RNEXT(p) = b; RPREV(n) = b;
  if (s < SZ(h)) HEAD = b;
}
#if defined(__x86_64__)
void Mem_RingReposition(void) { __builtin_trap(); }
#else
__attribute__((naked)) void Mem_RingReposition(void) {
  __asm__ volatile("pushl %ebx\n\tcall " SYM(ring_reposition) "\n\taddl $4, %esp\n\tret");
}
#endif
/* 0048096a: the heap's one block (a message and exit when there is no
   memory: the address goes on from what exit returns) */
s32 __cdecl Mem_InitHeap(void) {
  u32 size = HEAP_SIZE;
  u8 *b = VirtualAlloc(0, size, 0x1000, 4);
  if (!b) {
    MessageBoxA(0, MSG_NOMEM, 0, 0x10);
    b = (u8 *)crt_exit(1);
  }
  BASE = b;
  u8 *t = (u8 *)(((u32)b + size - 0x10) & ~3u);
  u32 s = (u32)(t - b);
  SZ(b) = s;
  PHYS(b) = 0;
  SZ(t) = 1;
  *(u32 *)(t + 8) = 0x1209;
  PHYS(t) = b;
  TOP = t;
  u32 *w = (u32 *)(b + 0x10);
  for (u32 k = (s - 0x10) >> 2; k; k--) *w++ = 0xffffffffu;
  ring_insert(b);
  return 1;
}
/* 00480b0b: the first block big enough (size + 8 rounded to words, at
   least 16); a remainder of 20 or more stays free in front, the block
   taken from its end */
void *__cdecl Mem_Alloc(u32 n) {
  const char *msg;
  u32 edx = 0, ecx = 0;
  if (!n) { msg = MSG_ZERO; goto fail; }
  u32 sz = (n + 0xb) & ~3u;
  if (sz < 0x10) sz = 0x10;
  if (sz < n) { msg = MSG_OVERFLOW; goto fail; }
  u8 *b = HEAD;
  if (!b) { msg = MSG_NOFREE; goto fail; }
  u8 *h = b;
  while (SZ(b) < sz) {
    ecx = SZ(b);
    b = RNEXT(b);
    if (b == h) { edx = n; msg = MSG_FAILED; goto fail; }
  }
  u32 rem = SZ(b) - sz;
  if (rem < 0x14) {
    SZ(b) |= 1;
    ring_unlink(b);
    return b + 8;
  }
  *(u32 *)(b + SZ(b) + 4) += rem;
  SZ(b) = rem;
  u8 *u = b + rem;
  SZ(u) = sz | 1;
  PHYS(u) = b;
  ring_reposition(b);
  return u + 8;
fail:
  if (REPORT) mem_report(msg, edx, ecx);
  return 0;
}
/* 00480afb */
void *__cdecl Mem_AllocThunk(u32 n) { return Mem_Alloc(n); }
/* 00480bf0: whether a block may be freed (in use, its neighbours pointing
   at it); a free block after it joins it */
s32 __cdecl Mem_ValidateFree(u8 *b) {
  u32 s = SZ(b);
  if (!(s & 1) || *(u8 *P32 *)(b + s + 3) != b) goto bad;
  u8 *p = PHYS(b);
  if (p && (u8 *)(((u32)p + SZ(p)) & ~1u) != b) goto bad;
  s &= ~1u;
  u8 *nx = b + s;
  u32 ns = SZ(nx);
  if (!(ns & 1)) {
    s += ns;
    SZ(b) = s | 1;
    PHYS(b + s) = b;
    ring_unlink(nx);
  }
  return 1;
bad:
  Mem_HeapCheck(0, 0, 0);
  BAD++;
  mem_report(MSG_BADFREE, 0, 0);
  return 0;
}
/* 00480c92: a block back (joined to a free block before it, else into
   the ring) */
void __cdecl Mem_Free(void *ptr) {
  if (!ptr) return;
  u8 *b = (u8 *)ptr - 8;
  if (b < BASE) mem_report(MSG_BADFREE, 0, 0);
  if (!Mem_ValidateFree(b)) return;
  u8 *p = PHYS(b);
  if (p && !(SZ(p) & 1)) {
    SZ(p) += SZ(b) & ~1u;
    PHYS(p + SZ(p)) = p;
    ring_reposition(p);
    return;
  }
  SZ(b) &= ~1u;
  ring_insert(b);
}
/* 00480d4a: the free bytes (0 after a bad free, or past 10000 blocks) */
u32 __cdecl Mem_TotalFree(void) {
  if (BAD) return 0;
  u32 t = 0;
  s32 k = 10000;
  u8 *h = HEAD, *b = h;
  do {
    b = RNEXT(b);
    t += SZ(b) - 8;
    if (!--k) return 0;
  } while (b != h);
  return t;
}
/* 00480d7e: the biggest free block (the ring's last) */
u32 __cdecl Mem_LargestFreeBlock(void) {
  if (BAD || !HEAD) return 0;
  return SZ(RPREV(HEAD)) - 8;
}
/* 00480d9e */
s32 __cdecl Mem_ReallocUnsupported(void) {
  mem_report(MSG_REALLOC, 0, 0);
  return 0;
}
/* 00480dae: a cleared block of n * m (0 when that overflows) */
void *__cdecl Mem_Calloc(u32 n, u32 m) {
  u64 t = (u64)n * m;
  if (t >> 32) return 0;
  u32 sz = (u32)t;
  u8 *p = Mem_Alloc(sz);
  if (p) for (u32 i = 0; i < sz; i++) p[i] = 0;
  return p;
}
/* 00480df5 */
void __cdecl Mem_HeapCheckAll(void) { Mem_HeapCheck(0, 0, 0); }
/* 00480e04: a block's usable size */
u32 __cdecl Mem_BlockSize(u8 *p) { return (*(u32 *)(p - 8) - 8) & ~3u; }
/* 00480e20: every block checked against its neighbours (and a free one
   against the ring), listed when asked (free ones only, when free_only);
   a failure counted and reported with the name */
void __cdecl Mem_HeapCheck(u32 print, u32 free_only, const char *name) {
  u8 *b = BASE;
  if (!b || B(0x004a793c) || SZ(b) == 1) return;
  do {
    u8 *p = PHYS(b);
    if (p && (u8 *)((SZ(p) & ~1u) + (u32)p) != b) goto fail;
    u32 s = SZ(b), sz = s & ~1u;
    if (*(u8 *P32 *)(b + sz + 4) != b) goto fail;
    if (!(s & 1) && !(RNEXT(RPREV(b)) == b && RPREV(RNEXT(b)) == b)) goto fail;
    if ((u8)print && (!(s & 1) || !(u8)free_only))
      crt_printf((const char *)0x004a7aa8, (const char *)(s & 1 ? 0x004a7ad4 : 0x004a7acc), b, sz);
    b += SZ(b) & ~1u;
  } while (SZ(b) != 1);
  return;
fail:
  B(0x004a793c)++;
  if (!g_FatalErrorHook) return;
  char buf[0xa4];
  if (name) crt_sprintf(buf, (const char *)0x004a7aa0, (const char *)0x004a7a88, name);
  else crt_sprintf(buf, (const char *)0x004a7a88);
  g_FatalErrorHook(buf);
}

const Hook heap_hooks[] = {
  {0x00480950, (void *)Mem_CallErrorHandler, "Mem_CallErrorHandler"},
  {0x0048096a, (void *)Mem_InitHeap, "Mem_InitHeap"},
  {0x00480a42, (void *)Mem_RingReposition, "Mem_RingReposition"},
  {0x00480afb, (void *)Mem_AllocThunk, "Mem_AllocThunk"},
  {0x00480b0b, (void *)Mem_Alloc, "Mem_Alloc"},
  {0x00480bf0, (void *)Mem_ValidateFree, "Mem_ValidateFree"},
  {0x00480c92, (void *)Mem_Free, "Mem_Free"},
  {0x00480d4a, (void *)Mem_TotalFree, "Mem_TotalFree"},
  {0x00480d7e, (void *)Mem_LargestFreeBlock, "Mem_LargestFreeBlock"},
  {0x00480d9e, (void *)Mem_ReallocUnsupported, "Mem_ReallocUnsupported"},
  {0x00480dae, (void *)Mem_Calloc, "Mem_Calloc"},
  {0x00480df5, (void *)Mem_HeapCheckAll, "Mem_HeapCheckAll"},
  {0x00480e04, (void *)Mem_BlockSize, "Mem_BlockSize"},
  {0x00480e20, (void *)Mem_HeapCheck, "Mem_HeapCheck"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: each function on a private heap (the heap's globals pointed
   at it), the original and the port run from the same saved state */
enum { HP_GUARD = 0x100, HP_ARENA = 0x3400, HP_LIVE = 96 };
static u8 g_hp_arena[HP_ARENA] __attribute__((aligned(16))), g_hp_save[HP_ARENA], g_hp_res[HP_ARENA];
static u8 *g_hp_live[HP_LIVE];
static int g_hp_nlive;
static u32 g_hp_seed, g_hp_fold, g_hp_exitret;
static u32 hp_rand(void) { g_hp_seed = g_hp_seed * 1103515245u + 12345u; return g_hp_seed >> 8; }
static s32 hp_r(s32 lo, s32 hi) { return lo + (s32)(hp_rand() % (u32)(hi - lo + 1)); }
static void hp_mix(u32 v) { g_hp_fold = g_hp_fold * 31 + v; }
static int hp_in(u32 p) { return p - (u32)g_hp_arena < HP_ARENA; }
static void hp_str(const char *s) { for (int i = 0; s[i] && i < 0x100; i++) hp_mix((u8)s[i]); }
static s32 hp_report(u32 ecx, const u32 *a) {   /* the hook: the message, its numbers for malloc() failed */
  u32 m = a[0];
  if (m >= 0x004a7940 && m < 0x004a7a88) {
    hp_mix(m);
    if (m == 0x004a7940) { hp_mix(a[1]); hp_mix(a[2]); }
  } else hp_str((const char *)m);
  return (s32)(hp_rand() | 1);
}
static s32 hp_printf(u32 ecx, const u32 *a) { hp_mix(a[0]); hp_mix(a[1]); hp_mix(a[2]); hp_mix(a[3]); return 7; }
static s32 hp_sprintf(u32 ecx, const u32 *a) {
  hp_mix(a[1]);
  char *d = (char *)a[0];
  int n = 0;
  if (a[1] == 0x004a7aa0) { hp_mix(a[2]); for (const char *q = (const char *)a[3]; *q && n < 0x60; q++) d[n++] = *q; }
  d[n++] = 'h'; d[n] = 0;
  return n;
}
static s32 hp_valloc(u32 ecx, const u32 *a) { hp_mix(a[0]); hp_mix(a[1]); hp_mix(a[2]); hp_mix(a[3]); return hp_rand() % 6 ? (s32)(g_hp_arena + HP_GUARD) : 0; }
static s32 hp_msgbox(u32 ecx, const u32 *a) { hp_mix(a[0]); hp_mix(a[1]); hp_mix(a[2]); hp_mix(a[3]); return 1; }
static s32 hp_exit(u32 ecx, const u32 *a) { hp_mix(a[0] + 99); return (s32)g_hp_exitret; }
/* calls with registers set */
__attribute__((naked)) static s32 __cdecl hp_call_regs(void *fn, u32 arg, u32 ecx, u32 edx) {
  __asm__ volatile("movl 12(%esp), %ecx\n\tmovl 16(%esp), %edx\n\tmovl 4(%esp), %eax\n\tpushl 8(%esp)\n\tcall *%eax\n\taddl $4, %esp\n\tret");
}
__attribute__((naked)) static void __cdecl hp_call_ebx(void *fn, u32 b) {
  __asm__ volatile("pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tpushl %ebp\n\tmovl 24(%esp), %ebx\n\tcall *20(%esp)\n\tpopl %ebp\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\tret");
}
/* the original's free check clobbers ebx, esi and edi */
__attribute__((naked)) static s32 __cdecl hp_call_saved1(void *fn, u32 a) {
  __asm__ volatile("pushl %ebx\n\tpushl %esi\n\tpushl %edi\n\tpushl %ebp\n\tpushl 24(%esp)\n\tcall *24(%esp)\n\taddl $4, %esp\n\tpopl %ebp\n\tpopl %edi\n\tpopl %esi\n\tpopl %ebx\n\tret");
}
static u32 hp_state(void) {
  u32 h = (u32)HEAD * 3 + (u32)BASE * 5 + (u32)TOP * 7 + BAD * 11;
  for (int i = 0; i < HP_ARENA; i += 4) h = h * 31 + *(u32 *)(g_hp_arena + i);
  return h;
}
/* blocks in the heap's walk: in use (1) or free (0) */
static int hp_blocks(u8 **out, int max, int used) {
  int n = 0;
  u8 *b = BASE;
  if (!hp_in((u32)b)) return 0;
  for (int k = 0; k < 400 && SZ(b) != 1 && n < max; k++) {
    if ((SZ(b) & 1) == (u32)used) out[n++] = b;
    u32 s = SZ(b) & ~1u;
    if (!s || !hp_in((u32)b + s)) break;
    b += s;
  }
  return n;
}
static u8 g_hp_ring[10010][16] __attribute__((aligned(16)));
static u32 hp_big_total(int n, void *fn) {   /* a ring of n blocks outside the heap */
  for (int i = 0; i < n; i++) {
    SZ(g_hp_ring[i]) = 0x10u + 4u * (u32)(i % 7);
    RNEXT(g_hp_ring[i]) = g_hp_ring[(i + 1) % n];
    RPREV(g_hp_ring[i]) = g_hp_ring[(i + n - 1) % n];
  }
  u8 *keep = HEAD;
  u32 keepbad = BAD;
  HEAD = g_hp_ring[0];
  BAD = 0;
  u32 r = ((u32(__cdecl *)(void))fn)();
  HEAD = keep;
  BAD = keepbad;
  return r;
}
static int t_heap(void) {
  {   /* the total gives up past 10000 blocks */
    static const int ns[] = {9998, 9999, 10000, 10001, 10005};
    for (int k = 0; k < 5; k++) {
      u32 a = hp_big_total(ns[k], (void *)0x00480d4a), b = hp_big_total(ns[k], (void *)Mem_TotalFree);
      if (a != b) { log_fmt("  Mem_TotalFree with %d blocks: %x/%x\n", ns[k], a, b); return 1; }
    }
  }
  static const TraceDef defs[] = {
    {0, 1, 0, 1, 0, 0, hp_report}, {0x00491000, 0, 0, 1, 0, 0, hp_printf}, {0x00490820, 0, 0, 1, 0, 0, hp_sprintf},
    {0, 4, 0, 0, 0, 0, hp_valloc}, {0, 4, 0, 0, 0, 0, hp_msgbox}, {0x00490ef0, 1, 0, 1, 0, 0, hp_exit},
  };
  enum { ND = sizeof defs / sizeof defs[0] };
  u8 *keephead = HEAD, *keepbase = BASE, *keeptop = TOP;
  u32 keepbad = BAD, keepsize = HEAP_SIZE, keephook = GLOBAL(0x004a09d4, u32), keepva = GLOBAL(0x004b5344, u32), keepmb = GLOBAL(0x004b549c, u32);
  u8 keeprep = REPORT;
  int bad = 0;
  for (int it = 0; it < 30000; it++) {
    int fresh = it % 90 == 0;
    int op = fresh ? 0 : hp_r(1, 15);
    u32 seed = rng_next();
    g_hp_seed = seed;
    /* the state both runs start from */
    if (fresh) {
      for (int i = 0; i < HP_ARENA; i += 4) *(u32 *)(g_hp_arena + i) = rng_next();
      for (int i = 0; i < HP_GUARD; i++) g_hp_arena[i] = 0;
      HEAP_SIZE = (u32)hp_r(0x400, HP_ARENA - HP_GUARD - 0x20);
      HEAD = hp_rand() % 4 ? 0 : (u8 *)(g_hp_arena + HP_ARENA - 0x10);   /* rarely a ring already there (a 1-block ring) */
      if (HEAD) { SZ(HEAD) = 0x10; RPREV(HEAD) = HEAD; RNEXT(HEAD) = HEAD; }
      g_hp_nlive = 0;
      BAD = 0;
    }
    if (hp_rand() % 40 == 0) BAD = hp_rand() & 1 ? 1 : hp_rand() & 1 ? 0x100 : 0x2ff;   /* (0x2ff: the count is a byte) */
    else if (BAD && hp_rand() % 3 == 0) BAD = 0;
    REPORT = (u8)(hp_rand() % 4 ? 1 : 0);
    if (!fresh && !BAD && HEAD && hp_in((u32)BASE) && hp_rand() % 6 == 0) {   /* a run of equal blocks, some given back: equal free blocks in the ring */
      u8 *run[16];
      int n = hp_r(4, 16), cls = hp_r(1, 3), m = 0;
      REPORT = 0;
      for (int i = 0; i < n; i++) {
        u32 sz = 0x10u * (u32)(hp_rand() % 3 ? cls : hp_r(1, 4)) - 8;
        u8 *q = ((u8 *(__cdecl *)(u32))0x00480b0b)(sz);
        if (q) run[m++] = q;
      }
      for (int i = 0; i < m; i++) {
        if (i % 2 == 0 ? hp_rand() % 5 != 0 : hp_rand() % 6 == 0) hp_call_saved1((void *)0x00480c92, (u32)run[i]);
        else if (g_hp_nlive < HP_LIVE) g_hp_live[g_hp_nlive++] = run[i];
      }
      REPORT = (u8)(hp_rand() % 4 ? 1 : 0);
    }
    g_hp_exitret = (u32)(g_hp_arena + HP_GUARD);
    /* the arguments */
    u32 a0 = 0, a1 = 0, a2 = 0;
    u8 *blk[200];
    int nb;
    switch (op) {
      case 1: case 2: case 3: case 4: {   /* an allocation */
        int k = hp_r(0, 9);
        if (k < 3) a0 = (u32)hp_r(1, 0x180);
        else if (k < 6) a0 = 0x10u * (u32)hp_r(1, 4) - 8;   /* blocks of a few sizes: equal free blocks */
        else if (k == 6) a0 = hp_rand() & 1 ? 0 : 0xfffffff0u + (u32)hp_r(0, 15);
        else if (k == 7) a0 = (u32)hp_r(0x800, 0x4000);
        else if ((nb = hp_blocks(blk, 200, 0))) {   /* near a free block's size: the remainder at 20 */
          u32 s = SZ(blk[hp_r(0, nb - 1)]);
          a0 = s - 8 - (u32)hp_r(0x10, 0x18) + (u32)hp_r(-3, 3);
          if ((s32)a0 <= 0) a0 = 1;
        } else a0 = 4;
        break;
      }
      case 5: case 6: case 7: case 8: {   /* a free */
        int k = hp_r(0, 11);
        if (k < 8 && g_hp_nlive) { int i = hp_r(0, g_hp_nlive - 1); a0 = (u32)g_hp_live[i]; g_hp_live[i] = g_hp_live[--g_hp_nlive]; }
        else if (k == 8) a0 = 0;
        else if (k == 9 && (nb = hp_blocks(blk, 200, 0))) a0 = (u32)blk[hp_r(0, nb - 1)] + 8;   /* a free block */
        else if (k == 10) a0 = (u32)g_hp_arena + 0x40;   /* below the heap (a cleared header) */
        else if ((nb = hp_blocks(blk, 200, 1)) > 1) {   /* a block whose neighbour no longer points at it */
          u8 *b = blk[hp_r(1, nb - 1)];
          if (hp_rand() & 1) PHYS(b) = blk[0];
          else PHYS(b + (SZ(b) & ~1u)) = blk[0];
          a0 = (u32)b + 8;
          fresh = 2;
          for (int i = 0; i < g_hp_nlive; i++) if (g_hp_live[i] == (u8 *)a0) { g_hp_live[i] = g_hp_live[--g_hp_nlive]; break; }
        }
        break;
      }
      case 9:   /* calloc: small, too big, overflowing */
        a0 = (u32)hp_r(0, 0x40); a1 = (u32)hp_r(0, 0x30);
        if (hp_rand() % 8 == 0) a1 = 0x10000u + (u32)hp_r(0, 0x40000);
        if (hp_rand() % 8 == 0) { a0 = 0x10000u + (u32)hp_r(0, 0x40); a1 = 0x10000u + (u32)hp_r(0, 0x40); }
        break;
      case 10: case 11: break;   /* totals */
      case 12: if (g_hp_nlive) a0 = (u32)g_hp_live[hp_r(0, g_hp_nlive - 1)]; else op = 10; break;
      case 13: case 14: {   /* the check, now and then on a broken heap */
        a0 = (u32)(hp_rand() & 1 ? hp_r(1, 3) : hp_rand() & 1 ? 0 : 0x100);
        a1 = (u32)(hp_rand() & 1 ? 1 : hp_rand() & 1 ? 0 : 0x200);
        a2 = hp_rand() & 1 ? 0 : 0x004a7acc;
        if (hp_rand() % 2 == 0 && (nb = hp_blocks(blk, 200, hp_rand() & 1)) > 1) {
          u8 *b = blk[hp_r(1, nb - 1)];
          int k = hp_r(0, 4);
          if (k == 0) PHYS(b) = blk[0];
          else if (k == 1 && !(SZ(b) & 1)) RNEXT(b) = blk[0];
          else if (k == 2 && !(SZ(b) & 1)) RPREV(b) = blk[0];
          else if (!(SZ(b) & 1) && RNEXT(b) != b) { u8 *n = RNEXT(b); RNEXT(b) = RNEXT(n); }   /* a block skipped one way only */
          g_hp_nlive = 0;   /* a broken heap is not used again */
          fresh = 2;
        }
        break;
      }
      case 15: a0 = (u32)hp_rand(); break;   /* the error hook, the reposition */
    }
    if (op == 10 || op == 11) { if (!HEAD) op = 11; }   /* the total needs a ring */
    u32 x = 0, rep_b = 0;
    if (op == 15 && (nb = hp_blocks(blk, 200, 0)) && HEAD && hp_rand() & 1) {   /* a free block resized (the heap given up after) */
      u8 *b = hp_rand() % 3 ? blk[hp_r(0, nb - 1)] : HEAD;   /* now and then the first block */
      rep_b = (u32)b;
      SZ(b) = hp_rand() % 4 ? (u32)hp_r(0x10, 0x800) & ~3u : 0x8000u + ((u32)hp_r(0, 0x100) & ~3u);
      if (hp_rand() % 4 == 0 && nb > 1) SZ(b) = SZ(blk[hp_r(0, nb - 1)]);   /* equal to another */
      int eq = hp_r(0, 5);
      if (eq == 0) SZ(b) = SZ(RNEXT(b));   /* equal to a ring neighbour */
      else if (eq == 1) SZ(b) = SZ(RPREV(b));
      else if (eq == 2) SZ(b) = SZ(HEAD);   /* down to the first block's size */
      fresh = 2;
    }
    for (int i = 0; i < HP_ARENA; i++) g_hp_save[i] = g_hp_arena[i];
    u8 *sv_head = HEAD, *sv_base = BASE, *sv_top = TOP;
    u32 sv_bad = BAD;
    u32 h[2], st[2], fo[2], rv[2];
    u8 *g_head[2];
    for (int s = 0; s < 2; s++) {
      for (int i = 0; i < HP_ARENA; i++) g_hp_arena[i] = g_hp_save[i];
      HEAD = sv_head; BASE = sv_base; TOP = sv_top; BAD = sv_bad;
      g_hp_seed = seed * 3 + 1; g_hp_fold = 0;
      GLOBAL(0x004a09d4, u32) = hp_rand() % 6 ? (u32)g_trace_thunks[0] : 0;
      GLOBAL(0x004b5344, u32) = (u32)g_trace_thunks[3];
      GLOBAL(0x004b549c, u32) = (u32)g_trace_thunks[4];
      trace_begin(defs, ND);
      u32 r = 0;
      switch (op) {
        case 0: x = 0x0048096a; r = (u32)((s32(__cdecl *)(void))(s ? (void *)Mem_InitHeap : (void *)x))(); break;
        case 1: case 2: case 3: x = 0x00480b0b; r = (u32)((void *(__cdecl *)(u32))(s ? (void *)Mem_Alloc : (void *)x))(a0); break;
        case 4: x = 0x00480afb; r = (u32)((void *(__cdecl *)(u32))(s ? (void *)Mem_AllocThunk : (void *)x))(a0); break;
        case 5: case 6: case 7: x = 0x00480c92; r = (u32)hp_call_saved1(s ? (void *)Mem_Free : (void *)x, a0); r = 0; break;
        case 8:
          x = 0x00480bf0;
          if (a0) r = (u32)hp_call_saved1(s ? (void *)Mem_ValidateFree : (void *)x, a0 - 8);
          break;
        case 9: x = 0x00480dae; r = (u32)((void *(__cdecl *)(u32, u32))(s ? (void *)Mem_Calloc : (void *)x))(a0, a1); break;
        case 10: x = 0x00480d4a; r = ((u32(__cdecl *)(void))(s ? (void *)Mem_TotalFree : (void *)x))(); break;
        case 11: x = 0x00480d7e; r = ((u32(__cdecl *)(void))(s ? (void *)Mem_LargestFreeBlock : (void *)x))(); break;
        case 12: x = 0x00480e04; r = ((u32(__cdecl *)(u8 *))(s ? (void *)Mem_BlockSize : (void *)x))((u8 *)a0); break;
        case 13: x = 0x00480e20; ((void(__cdecl *)(u32, u32, const char *))(s ? (void *)Mem_HeapCheck : (void *)x))(a0, a1, (const char *)a2); break;
        case 14:
          if (hp_rand() & 1) { x = 0x00480df5; ((void(__cdecl *)(void))(s ? (void *)Mem_HeapCheckAll : (void *)x))(); }
          else { x = 0x00480d9e; r = (u32)((s32(__cdecl *)(void))(s ? (void *)Mem_ReallocUnsupported : (void *)x))(); }
          break;
        case 15:
          if (rep_b) { x = 0x00480a42; hp_call_ebx(s ? (void *)Mem_RingReposition : (void *)x, rep_b); }
          else { x = 0x00480950; r = (u32)hp_call_regs(s ? (void *)Mem_CallErrorHandler : (void *)x, 0x004a7940 + (a0 & 1) * 0x31, a0 * 7, a0 * 13); }
          break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = hp_state(); fo[s] = g_hp_fold; rv[s] = r; g_head[s] = HEAD;
      if (!s) for (int i = 0; i < HP_ARENA; i++) g_hp_res[i] = g_hp_arena[i];
    }
    int dd = h[0] != h[1] || st[0] != st[1] || fo[0] != fo[1] || rv[0] != rv[1];
    if (dd && bad < 12) {
      int at = -1;
      for (int i = 0; i < HP_ARENA; i++) if (g_hp_res[i] != g_hp_arena[i]) { at = i; break; }
      log_fmt("  op %d (%x) step %d: a %x %x %x hash %x/%x state %x/%x (first byte %x) fold %x/%x ret %x/%x head %x/%x\n", op, x, it, a0, a1, a2,
              h[0], h[1], st[0], st[1], at, fo[0], fo[1], rv[0], rv[1], (u32)g_head[0], (u32)g_head[1]);
    }
    bad += dd;
    /* the blocks now in use */
    if ((op >= 1 && op <= 4) || op == 9) { if (rv[1] && g_hp_nlive < HP_LIVE) g_hp_live[g_hp_nlive++] = (u8 *)rv[1]; }
    if (fresh == 2) g_hp_nlive = 0;
    if (fresh == 2 || BAD) {   /* a broken heap: start again next step */
      if (fresh == 2 || (op >= 5 && op <= 8)) { it += 89 - it % 90; }
    }
  }
  HEAD = keephead; BASE = keepbase; TOP = keeptop; BAD = keepbad; HEAP_SIZE = keepsize; REPORT = keeprep;
  GLOBAL(0x004a09d4, u32) = keephook; GLOBAL(0x004b5344, u32) = keepva; GLOBAL(0x004b549c, u32) = keepmb;
  return bad;
}
const Test heap_tests[] = {{"heap allocator", t_heap}, {0}};
#else
const Test heap_tests[] = {{0}};
#endif
