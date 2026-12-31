/* The window's messages: the pump (peeked when the window has the focus
   and the caller will not wait, else waited for; accelerators, then
   dispatched), the handler list the window procedure offers each message
   to (newest first; the one the walk is at kept in a global, so a handler
   can pass a message on), focus and activation, quitting, and whether
   there is a mouse. Ported from the assembly (WC3W.EXE 482fb0-4832f1). */
#include "../port.h"
#include "trace.h"

#define I32(p, o) (*(s32 *)((u8 *)(p) + (o)))
#define B(a) GLOBAL(a, u8)

#define HWND GLOBAL(0x004a5aac, u32)
#define QUIT B(0x004a7e44)
#define FOCUS B(0x004a7e48)
#define STOP B(0x004a7e2c)
#define HANDLERS GLOBAL(0x004a7e4c, u32 *P32)   /* {next, fn} */
#define AT GLOBAL(0x004a7e50, u32 *P32)
#define MOUSE GLOBAL(0x004a7e54, s32)

typedef u8(__cdecl *Handler)(u32, u32, u32, u32);
typedef int(__stdcall *PeekMessageA_t)(void *, u32, u32, u32, u32);
typedef int(__stdcall *GetMessageA_t)(void *, u32, u32, u32);
typedef int(__stdcall *TranslateAcceleratorA_t)(u32, u32, void *);
typedef int(__stdcall *Msg1_t)(void *);
typedef void(__stdcall *PostQuitMessage_t)(int);
typedef s32(__stdcall *DefWindowProcA_t)(u32, u32, u32, u32);
typedef int(__stdcall *GetSystemMetrics_t)(int);
#define PeekMessageA NAT(GLOBAL(0x004b5490, PeekMessageA_t P32))
#define GetMessageA NAT(GLOBAL(0x004b548c, GetMessageA_t P32))
#define TranslateAcceleratorA NAT(GLOBAL(0x004b5488, TranslateAcceleratorA_t P32))
#define TranslateMessage NAT(GLOBAL(0x004b5494, Msg1_t P32))
#define DispatchMessageA NAT(GLOBAL(0x004b5498, Msg1_t P32))
#define PostQuitMessage NAT(GLOBAL(0x004b547c, PostQuitMessage_t P32))
#define DefWindowProcA NAT(GLOBAL(0x004b5484, DefWindowProcA_t P32))
#define GetSystemMetrics NAT(GLOBAL(0x004b5430, GetSystemMetrics_t P32))

#define crt_exit ORIG(0x00490ef0, void(__cdecl *)(int))
#define op_new ORIG(0x00491080, u32 *(__cdecl *)(u32))
#define op_delete ORIG(0x00490810, void(__cdecl *)(void *))
#define X_PushHandler ORIG(0x00483090, u8(__cdecl *)(void *))

/* 00482fb0: messages until none is waiting (focus, flags bit 0 clear), or
   until a handler sets the stop byte (bit 0 set); that byte back */
u32 __cdecl App_PumpMessages(s32 unused, u32 flags) {
  u8 msg[0x1c];
  u32 r = 0;
  STOP = 0;
  for (;;) {
    if (QUIT) {
      crt_exit(0);
      return r;
    }
    if (FOCUS && !(flags & 1) && !PeekMessageA(msg, 0, 0, 0, 0)) break;
    if (!GetMessageA(msg, 0, 0, 0)) break;
    if (!TranslateAcceleratorA(HWND, GLOBAL(0x004a9770, u32), msg)) {
      TranslateMessage(msg);
      DispatchMessageA(msg);
    }
    u8 s = STOP;
    if ((flags & 1) && s) {
      r = s;
      break;
    }
  }
  if (QUIT) crt_exit(0);
  return r;
}
/* 00483090: a handler first in the list (0 without one, or memory) */
u8 __cdecl WndProc_PushHandler(void *fn) {
  if (!fn) return 0;
  u32 *e = op_new(8);
  if (!e) return 0;
  e[0] = (u32)HANDLERS;
  HANDLERS = e;
  e[1] = (u32)fn;
  return 1;
}
/* 004830d0: the first entry with the handler taken out (1 if found) */
u8 __cdecl WndProc_RemoveHandler(void *fn) {
  u32 *e = HANDLERS;
  if (!e) return 0;
  if (e[1] == (u32)fn) {
    HANDLERS = (u32 *)e[0];
    op_delete(e);
    return 1;
  }
  if (!e[0]) return 0;
  for (u32 *n = (u32 *)e[0]; n; e = n, n = (u32 *)n[0]) {
    if (n[1] == (u32)fn) {
      e[0] = n[0];
      op_delete(n);
      return 1;
    }
  }
  return 0;
}
/* 00483130 */
s32 __stdcall WndProc_Main(u32 hwnd, u32 msg, u32 wp, u32 lp) {
  switch (msg) {
    case 2:
      QUIT = 1;
      PostQuitMessage(0);
      break;
    case 7: FOCUS = 1; break;
    case 8: FOCUS = 0; break;
    case 0x1c: FOCUS = (u8)wp; break;
    case 0x120: return 0x10000;
  }
  u32 *saved = AT;
  AT = HANDLERS;
  while (AT) {
    if (((Handler)AT[1])(hwnd, msg, wp, lp)) {
      AT = saved;
      return 0;
    }
    if (!AT) break;
    AT = (u32 *)AT[0];
  }
  AT = saved;
  return DefWindowProcA(hwnd, msg, wp, lp);
}
/* 00483240: the message to the handlers after the one now asked (1 when
   one takes it; the walk then ends) */
u8 __cdecl WndProc_Default(u32 hwnd, u32 msg, u32 wp, u32 lp) {
  if (!AT) return 0;
  AT = (u32 *)AT[0];
  while (AT) {
    if (((Handler)AT[1])(hwnd, msg, wp, lp)) {
      AT = 0;
      return 1;
    }
    if (!AT) return 0;
    AT = (u32 *)AT[0];
  }
  return 0;
}
/* 004832c0: whether there is a mouse (its handler added the first time) */
s32 __cdecl Mouse_Detect(void) {
  s32 m = MOUSE;
  if (!m) {
    m = MOUSE = GetSystemMetrics(0x13);
    if (m) {
      X_PushHandler((void *)0x00483410);
      m = MOUSE;
    }
  }
  MOUSE = m;
  return m;
}

const Hook winproc_hooks[] = {
  {0x00482fb0, (void *)App_PumpMessages, "App_PumpMessages"},
  {0x00483090, (void *)WndProc_PushHandler, "WndProc_PushHandler"},
  {0x004830d0, (void *)WndProc_RemoveHandler, "WndProc_RemoveHandler"},
  {0x00483130, (void *)WndProc_Main, "WndProc_Main"},
  {0x00483240, (void *)WndProc_Default, "WndProc_Default"},
  {0x004832c0, (void *)Mouse_Detect, "Mouse_Detect"},
  {0, 0, 0}};

#ifndef PORT_NO_TESTS   /* (the self-tests: the DLL build only) */
/* ---- test: every hook against the original on the same random state */
static u32 g_wp_seed, g_wp_fold, g_wp_nodes[8][2], g_wp_calls;
static u32 wp_rand(void) { g_wp_seed = g_wp_seed * 1103515245u + 12345u; return g_wp_seed >> 8; }
static s32 wp_r(s32 lo, s32 hi) { return lo + (s32)(wp_rand() % (u32)(hi - lo + 1)); }
static u32 wp_word(void) { return ((wp_rand() << 8) ^ wp_rand()) | 0x10000000u; }
static u32 wp_canon(u32 v) { u32 sp = (u32)&v; return v - sp < 0x20000 ? 0x57ac0000u : v; }
static void wp_mix(u32 v) { g_wp_fold = g_wp_fold * 31 + v; }
static s32 wp_fold_n(u32 ecx, const u32 *a, int n) { u32 v = wp_canon(ecx); for (int i = 0; i < n; i++) v = v * 7 + wp_canon(a[i]); wp_mix(v); return (s32)wp_word(); }
static s32 wp_f1(u32 ecx, const u32 *a) { return wp_fold_n(ecx, a, 1); }
static s32 wp_f4(u32 ecx, const u32 *a) { return wp_fold_n(ecx, a, 4); }
static s32 wp_b(u32 ecx, const u32 *a, int n) { wp_fold_n(ecx, a, n); return wp_rand() % 3 ? (s32)wp_word() : 0; }
static s32 wp_b1(u32 ecx, const u32 *a) { return wp_b(ecx, a, 1); }
static s32 wp_b3(u32 ecx, const u32 *a) { return wp_b(ecx, a, 3); }
static s32 wp_b4(u32 ecx, const u32 *a) { return wp_b(ecx, a, 4); }
static s32 wp_b5(u32 ecx, const u32 *a) { return wp_b(ecx, a, 5); }
/* a message: sometimes a handler sets the stop byte or the quit flag */
static s32 wp_dispatch(u32 ecx, const u32 *a) {
  wp_fold_n(ecx, a, 1);
  if (wp_rand() % 4 == 0) STOP = (u8)wp_r(0, 3);
  if (wp_rand() % 16 == 0) QUIT = 1;
  if (++g_wp_calls > 6) QUIT = 1;
  return 0;
}
static s32 wp_exit(u32 ecx, const u32 *a) { wp_mix(a[0] + 99); QUIT = 0; FOCUS = 1; return 0; }
static s32 wp_new(u32 ecx, const u32 *a) { wp_mix(a[0]); return wp_rand() % 5 ? (s32)g_wp_nodes[7] : 0; }
/* a handler: takes the message, passes it on, or unhooks the walk */
static s32 wp_handler(u32 ecx, const u32 *a) {
  wp_mix(a[0] * 3 + a[1] * 5 + a[2] * 7 + a[3] * 11 + (u32)AT);
  int k = wp_r(0, 7);
  if (k == 0) AT = 0;
  if (k == 1 && g_wp_calls++ < 4) return ORIG(0x00483240, u8(__cdecl *)(u32, u32, u32, u32))(a[0], a[1] + 1, a[2], a[3]);
  return k >= 5 ? (s32)(wp_word() & ~0xffu) | 1 : (s32)(wp_word() & ~0xffu);
}
static const u32 g_wp_b[] = {0x004a7e44, 0x004a7e48, 0x004a7e2c};
static const u32 g_wp_w[] = {0x004a5aac, 0x004a9770, 0x004a7e4c, 0x004a7e50, 0x004a7e54,
                             0x004b5490, 0x004b548c, 0x004b5488, 0x004b5494, 0x004b5498, 0x004b547c, 0x004b5484, 0x004b5430};
enum { WP_NB = sizeof g_wp_b / 4, WP_NW = sizeof g_wp_w / 4, WP_NI = 8 };
static u32 wp_state(void) {
  u32 h = 0;
  for (int i = 0; i < WP_NB; i++) h = h * 31 + B(g_wp_b[i]);
  for (int i = 0; i < WP_NW; i++) h = h * 31 + *(u32 *)g_wp_w[i];
  for (int k = 0; k < 8; k++) h = h * 31 + g_wp_nodes[k][0] * 3 + g_wp_nodes[k][1];
  return h;
}
static int t_winproc(void) {
  static const TraceDef defs[] = {
    {0x00490ef0, 1, 0, 1, 0, 0, wp_exit}, {0x00491080, 1, 0, 1, 0, 0, wp_new}, {0x00490810, 1, 0, 1, 0, 0, wp_f1},
    {0x00483090, 1, 0, 1, 0, 0, wp_b1},
    /* imports in g_wp_w's order from PeekMessageA */
    {0, 5, 0, 0, 0, 0, wp_b5}, {0, 4, 0, 0, 0, 0, wp_b4}, {0, 3, 0, 0, 0, 0, wp_b3}, {0, 1, 0, 0, 0, 0, wp_f1},
    {0, 1, 0, 0, 0, 0, wp_dispatch}, {0, 1, 0, 0, 0, 0, wp_f1}, {0, 4, 0, 0, 0, 0, wp_f4}, {0, 1, 0, 0, 0, 0, wp_b1},
    /* the handlers */
    {0, 4, 0, 1, 0, 0, wp_handler},
  };
  enum { ND = sizeof defs / sizeof defs[0], T0 = 4, NH = sizeof winproc_hooks / sizeof winproc_hooks[0] - 1 };
  static TraceDef wd[ND];
  u8 keepb[WP_NB];
  u32 keepw[WP_NW];
  for (int i = 0; i < WP_NB; i++) keepb[i] = B(g_wp_b[i]);
  for (int i = 0; i < WP_NW; i++) keepw[i] = *(u32 *)g_wp_w[i];
  int bad = 0;
  for (int it = 0; it < 4200; it++) {
    const Hook *hk = &winproc_hooks[it % NH];
    u32 x = hk->addr, seed = rng_next(), h[2], st[2], rv[2], fo[2];
    for (int s = 0; s < 2; s++) {
      g_wp_seed = seed; g_wp_fold = 0; g_wp_calls = 0;
      for (int i = 0; i < WP_NB; i++) B(g_wp_b[i]) = wp_rand() & 1 ? 0 : (u8)(wp_rand() & 1 ? 1 : wp_rand());
      if (wp_rand() % 4) QUIT = 0;
      for (int i = 0; i < WP_NW; i++) *(u32 *)g_wp_w[i] = wp_rand() & 1 ? (u32)wp_r(0, 9) : wp_word();
      for (int k = 0; k < WP_NI; k++) *(u32 *)g_wp_w[5 + k] = (u32)g_trace_thunks[T0 + k];
      /* a list of up to 7 handlers, each a few known functions */
      static const u32 fns[3] = {0x00483410, 0x00411111, 0x00422222};
      int n = wp_r(0, 7);
      for (int k = 0; k < 8; k++) { g_wp_nodes[k][0] = wp_word(); g_wp_nodes[k][1] = (u32)g_trace_thunks[ND - 1]; }
      for (int k = 0; k < n; k++) {
        g_wp_nodes[k][0] = k + 1 < n ? (u32)g_wp_nodes[k + 1] : 0;
        if (x == 0x004830d0 || x == 0x00483090) g_wp_nodes[k][1] = fns[wp_r(0, 2)];
      }
      HANDLERS = n ? g_wp_nodes[0] : 0;
      AT = wp_rand() & 1 && n ? g_wp_nodes[wp_r(0, n - 1)] : (wp_rand() & 1 ? 0 : g_wp_nodes[7]);
      if (x == 0x00483240 && AT == g_wp_nodes[7]) AT = 0;
      if (x == 0x00483130 && wp_rand() & 1) AT = g_wp_nodes[7];
      MOUSE = wp_rand() & 1 ? 0 : (s32)wp_word();
      static const u32 msgs[] = {2, 7, 8, 0x1c, 0x120, 0x100, 0x200, 5};
      u32 msg = msgs[wp_r(0, 7)], wp = wp_rand() & 1 ? (u32)wp_r(0, 2) : wp_word(), lp = wp_word(), hw = wp_word();
      u32 flags = wp_rand() & 1 ? (u32)wp_r(0, 3) : wp_word();
      void *fn_arg = wp_rand() % 6 ? (void *)fns[wp_r(0, 2)] : 0;
      for (int j = 0; j < ND; j++) { wd[j] = defs[j]; if (wd[j].addr == x) wd[j].addr = 0; }
      trace_begin(wd, ND);
      void *fn = s ? hk->fn : (void *)x;
      u32 r = 0;
      switch (x) {
        case 0x00482fb0: r = ((u32(__cdecl *)(s32, u32))fn)((s32)wp_word(), flags); break;
        case 0x00483090: case 0x004830d0: r = ((u8(__cdecl *)(void *))fn)(fn_arg) & 0xff; break;
        case 0x00483130: r = (u32)((s32(__stdcall *)(u32, u32, u32, u32))fn)(hw, msg, wp, lp); break;
        case 0x00483240: r = ((u8(__cdecl *)(u32, u32, u32, u32))fn)(hw, msg, wp, lp) & 0xff; break;
        case 0x004832c0: r = (u32)((s32(__cdecl *)(void))fn)(); break;
      }
      trace_end();
      h[s] = trace_hash(); st[s] = wp_state(); rv[s] = r; fo[s] = g_wp_fold;
    }
    int dd = h[0] != h[1] || st[0] != st[1] || rv[0] != rv[1] || fo[0] != fo[1];
    if (dd && bad < 12) log_fmt("  %s step %d: hash %x/%x (%u calls) state %x/%x ret %x/%x fold %x/%x\n", hk->name, it, h[0], h[1], g_trace_n, st[0], st[1], rv[0], rv[1], fo[0], fo[1]);
    bad += dd;
  }
  for (int i = WP_NW - 1; i >= 0; i--) *(u32 *)g_wp_w[i] = keepw[i];
  for (int i = 0; i < WP_NB; i++) B(g_wp_b[i]) = keepb[i];
  return bad;
}
const Test winproc_tests[] = {{"window messages", t_winproc}, {0}};
#else
const Test winproc_tests[] = {{0}};
#endif
