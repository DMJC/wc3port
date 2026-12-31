/* app.c's tests: App_Main, FatalError, FatalErrorResource and
   File_ReportError run as the original and as the port, through the same
   call tracer. Internal callees are redirected; imports are traded in their
   slots for trace thunks. The data section (49f000-4b5000) is saved before
   each side and compared after, along with the memory the stubbed
   allocators gave out. */
#include "trace.h"
u32 rng_next(void);

enum { AT_LO = 0x0049f000, AT_N = 0x16000 };
static u8 g_at_save[AT_N], g_at_res[AT_N];
static u8 g_at_arena[0x1000] __attribute__((aligned(16))), g_at_arena_res[0x1000];
static u32 g_at_used, g_at_side, g_at_case, g_at_mix[2], g_at_pumps;

static void at_mix(u32 v) { g_at_mix[g_at_side] = g_at_mix[g_at_side] * 0x01000193u ^ v; }
static s32 at_new(u32 ecx, const u32 *a) {
  u32 n = (a[0] + 15) & ~15u;
  if (g_at_used + n > sizeof g_at_arena) return 0;
  u8 *p = g_at_arena + g_at_used;
  g_at_used += n;
  for (u32 i = 0; i < n; i++) p[i] = 0xcd;
  return (s32)p;
}
static s32 at_bit(int b) { return (g_at_case >> b) & 1; }
static s32 at_inst(u32 ecx, const u32 *a) { return at_bit(0) ? 0x101 : 0; }     /* App_CheckSingleInstance */
static s32 at_dib(u32 ecx, const u32 *a) { return at_bit(1) ? 1 : 0; }
static s32 at_ds(u32 ecx, const u32 *a) { return at_bit(2) ? 0x7701 : 0x7700; }
static s32 at_cw(u32 ecx, const u32 *a) {   /* CreateWindowExA: all 12 arguments (the tracer logs 6) */
  for (int i = 0; i < 12; i++) at_mix(a[i]);
  return at_bit(3) ? 0x10010 : 0;
}
static s32 at_qpf(u32 ecx, const u32 *a) {
  *(u32 *)a[0] = 0x1234567u + g_at_case * 0x3011u;
  *(u32 *)(a[0] + 4) = g_at_case & 3;
  return at_bit(4);
}
static s32 at_sm(u32 ecx, const u32 *a) { return (s32)(a[0] * 3 + g_at_case); }
static s32 at_wc(u32 ecx, const u32 *a) {   /* RegisterClassA: the class's fields */
  const u32 *wc = (const u32 *)a[0];
  for (int i = 0; i < 10; i++) at_mix(wc[i]);
  return 0xc1a5;
}
static s32 at_ls(u32 ecx, const u32 *a) {   /* LoadStringA: a format, or none */
  if (!at_bit(5)) return 0;
  const char *s = "load %d %s %x.";
  char *d = (char *)a[2];
  int i = 0;
  for (; s[i] && i + 1 < (int)a[3]; i++) d[i] = s[i];
  d[i] = 0;
  return i;
}
static s32 at_mb(u32 ecx, const u32 *a) {   /* MessageBoxA: the text and caption */
  for (const char *s = (const char *)a[1]; *s; s++) at_mix((u8)*s);
  for (const char *s = (const char *)a[2]; *s; s++) at_mix((u8)*s);
  return at_bit(6) ? 6 : 7;
}
static s32 at_pump(u32 ecx, const u32 *a) {   /* the message pump: the window gone at the third call */
  if (++g_at_pumps >= 3) HWND_ = 0;
  return 0;
}
static s32 at_handler(u32 ecx, const u32 *a) {   /* File_ReportError's handler */
  for (const char *s = (const char *)a[0]; *s; s++) at_mix((u8)*s);
  return 0;
}

typedef struct { u32 slot; u8 nargs; s32 ret; s32 (*P32 fn)(u32, const u32 *); } AtImp;
static const AtImp g_at_imps[] = {
  {0x004b5428, 4, 5, at_ls}, {0x004b535c, 1, 0, 0}, {0x004b53c8, 0, -1, 0}, {0x004b53cc, 2, 1, 0},
  {0x004b5470, 2, 0x1111, 0}, {0x004b5434, 2, 0x2222, 0}, {0x004b52f4, 1, 0x3333, 0}, {0x004b5474, 1, 0, at_wc},
  {0x004b544c, 2, 0x4444, 0}, {0x004b5430, 1, 0, at_sm}, {0x004b5448, 12, 0, at_cw}, {0x004b5360, 1, 0, at_qpf},
  {0x004b52f0, 1, 0x5555, 0}, {0x004b5444, 2, 1, 0}, {0x004b5440, 4, 0, 0}, {0x004b543c, 1, 0, 0},
  {0x004b549c, 4, 0, at_mb},
};
enum { AT_NI = sizeof g_at_imps / sizeof g_at_imps[0], AT_MAXD = 40 };
static TraceDef g_at_defs[AT_MAXD];
static u32 g_at_slotsave[AT_NI];

/* the internal callees, then the imports (addr 0: their slots) */
enum { AT_HANDLER = 16 };   /* (its thunk: File_ReportError's handler) */
static int at_defs(u32 self) {
  static const TraceDef in[] = {
    {0x00404a10, 1, 0, 1, 0, 0, at_inst}, {0x004703b0, 1, 0, 1}, {0x004702b0, 1, 0, 1}, {0x00490a00, 1, 0, 1},
    {0x00491080, 1, 0, 1, 0, 0, at_new}, {0x00480b0b, 1, 0, 1, 0, 0, at_new}, {0x004054b0, 1, 0, 1, 0, 0, at_dib},
    {0x00483090, 1, 0, 1}, {0x0041e100, 1, 0, 1, 0, 0, at_ds}, {0x004055b0, 0, 0, 1}, {0x00405600, 0, 0, 1},
    {0x00405060, 1, 0, 1}, {0x00404560, 1, 0, 1, 0x1234}, {0x00490ef0, 1, 0, 1}, {0x00490f10, 1, 0, 1},
    {0x00482fb0, 2, 0, 1, 0, 0, at_pump}, {0, 1, 0, 1, 0, 0, at_handler},
  };
  int n = 0;
  for (u32 i = 0; i < sizeof in / sizeof in[0]; i++) { g_at_defs[n] = in[i]; if (in[i].addr == self) g_at_defs[n].addr = 0; n++; }
  for (int i = 0; i < AT_NI; i++) {
    TraceDef d = {0, g_at_imps[i].nargs, 0, 0, g_at_imps[i].ret, 0, g_at_imps[i].fn};
    g_at_defs[n++] = d;
  }
  return n;
}
static void at_slots(int n, int on) {
  int base = n - AT_NI;
  DWORD old;
  VirtualProtect((void *)0x004b5000, 0x1000, PAGE_READWRITE, &old);
  for (int i = 0; i < AT_NI; i++) {
    u32 *s = (u32 *)g_at_imps[i].slot;
    if (on) { g_at_slotsave[i] = *s; *s = (u32)g_trace_thunks[base + i]; }
    else *s = g_at_slotsave[i];
  }
  VirtualProtect((void *)0x004b5000, 0x1000, old, &old);
}
static int at_hooked(u32 addr, void *fn) {   /* (our hook in place: not under WC3PORT_TRACE's stand-ins) */
  const u8 *p = (const u8 *)addr;
  return p[0] == 0xe9 && *(const s32 *)(p + 1) == (s32)((u32)fn - (addr + 5));
}

/* one case: run(side) calls the original (0) or the port (1) */
static int at_run(const char *name, u32 self, void (*run)(int), const Hook *table) {
  int n = at_defs(self);
  u32 hs[2];
  for (u32 i = 0; i < AT_N; i++) g_at_save[i] = ((u8 *)AT_LO)[i];
  for (int s = 0; s < 2; s++) {
    for (u32 i = 0; i < AT_N; i++) ((u8 *)AT_LO)[i] = g_at_save[i];
    for (u32 i = 0; i < sizeof g_at_arena; i++) g_at_arena[i] = 0;
    g_at_used = 0; g_at_side = (u32)s; g_at_mix[s] = 0; g_at_pumps = 0;
    if (!s) port_set_hooks(table, 0);
    trace_begin(g_at_defs, n);
    at_slots(n, 1);
    run(s);
    at_slots(n, 0);
    trace_end();
    if (!s) port_set_hooks(table, 1);
    hs[s] = trace_hash();
    if (!s) for (u32 i = 0; i < AT_N; i++) g_at_res[i] = ((u8 *)AT_LO)[i];
    if (!s) for (u32 i = 0; i < sizeof g_at_arena; i++) g_at_arena_res[i] = g_at_arena[i];
  }
  int at = -1;
  for (u32 i = 0; i < AT_N; i++) if (g_at_res[i] != ((u8 *)AT_LO)[i]) { at = (int)i; break; }
  for (u32 i = 0; i < AT_N; i++) ((u8 *)AT_LO)[i] = g_at_save[i];
  int ad = -1;
  for (u32 i = 0; i < sizeof g_at_arena; i++) if (g_at_arena_res[i] != g_at_arena[i]) { ad = (int)i; break; }
  int bad = at >= 0 || ad >= 0 || hs[0] != hs[1] || g_at_mix[0] != g_at_mix[1];
  if (bad) log_fmt("  %s case %x: calls %x/%x, args %x/%x, data %x, arena %x\n", name, g_at_case, hs[0], hs[1],
                   g_at_mix[0], g_at_mix[1], at < 0 ? 0 : AT_LO + (u32)at, ad);
  return bad;
}

static char g_at_cmd[64];
static u32 g_at_ret[2];
static void run_main(int s) {
  u32 inst = at_bit(7) ? 0x00400000 : 0;
  g_at_ret[s] = s ? App_Main(inst, 0, g_at_cmd, 10) : ((u32(__stdcall *)(u32, u32, char *, u32))0x00404cd0)(inst, 0, g_at_cmd, 10);
  at_mix(g_at_ret[s]);
}
static void run_fatal(int s) {
  B8(0x004a5a78) = (u8)at_bit(8);
  B8(0x0049f984) = (u8)at_bit(9);
  HWND_ = at_bit(10) ? 0x10010 : 0;
  ((void(__cdecl *)(const char *, ...))(s ? (void *)App_FatalError : (void *)0x004702b0))("fatal %d [%s] %x", (s32)g_at_case - 9, "msg", g_at_case * 77);
}
static void run_fatalres(int s) {
  HWND_ = 0;
  B8(0x004a5a78) = 0;
  ((void(__cdecl *)(u32))(s ? (void *)App_FatalErrorResource : (void *)0x004703b0))(g_at_case & 0x3f);
}
static void run_report(int s) {
  D32(0x004a7e60) = (u32)at_bit(8);
  D32(0x004a09d4) = at_bit(9) ? (u32)g_trace_thunks[AT_HANDLER] : 0;
  ((void(__cdecl *)(u32, ...))(s ? (void *)File_ReportError : (void *)0x004840a0))(g_at_case & 0x3f, (s32)g_at_case * 3, "arg", 0xbeef);
}

static int t_appmain(void) {
  static const char *const cmds[] = {"", "-no_sound", "-no_full_screen", "5 -Mitchell -no_sound -no_full_screen", "x"};
  int bad = 0;
  for (int c = 0; c < 64; c++) {
    g_at_case = c < 8 ? 0xff ^ (1u << c) : (c == 8 ? 0xff : rng_next());
    const char *m = cmds[c % 5];
    int i = 0;
    for (; m[i]; i++) g_at_cmd[i] = m[i];
    g_at_cmd[i] = 0;
    bad += at_run("App_Main", 0x00404cd0, run_main, app_hooks);
  }
  return bad;
}
static int t_fatal(void) {
  if (!at_hooked(0x004702b0, (void *)App_FatalError)) { log_str("  (FatalError not ours: skipped)\n"); return 0; }
  int bad = 0;
  for (int c = 0; c < 48; c++) {
    g_at_case = c < 16 ? (u32)c << 6 : rng_next();
    bad += at_run("FatalError", 0x004702b0, run_fatal, app_error_hooks);
  }
  return bad;
}
static int t_fatalres(void) {
  int bad = 0;
  for (int c = 0; c < 16; c++) {
    g_at_case = (u32)c << 2 | (c & 1 ? 0x20 : 0);
    bad += at_run("FatalErrorResource", 0x004703b0, run_fatalres, app_hooks);
  }
  return bad;
}
static int t_report(void) {
  if (!at_hooked(0x004840a0, (void *)File_ReportError)) { log_str("  (File_ReportError not ours: skipped)\n"); return 0; }
  int bad = 0;
  for (int c = 0; c < 32; c++) {
    g_at_case = (u32)c << 5 | (rng_next() & 0x1f);
    bad += at_run("File_ReportError", 0x004840a0, run_report, app_error_hooks);
  }
  return bad;
}
const Test app_tests[] = {{"App_Main", t_appmain}, {"FatalError", t_fatal}, {"FatalErrorResource", t_fatalres},
                          {"File_ReportError", t_report}, {0}};
