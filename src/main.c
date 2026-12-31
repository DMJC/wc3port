/* WC3EN.dll replacement: forwards DirectDrawCreate to the system ddraw.dll and
   patches ported functions into the running WC3W.EXE.

   Environment:
     WC3PORT_VERIFY=1  run every self-test (ported vs original) before hooking
     WC3PORT_NOHOOK=1  install no hooks (run the original engine untouched)
     WC3PORT_PROBE=1   log the first call of each unported function (probe.c)  */
#include <stdarg.h>
#include "win32.h"
#include "port.h"

static HANDLE g_log = INVALID_HANDLE_VALUE;

void log_str(const char *s) {
  DWORD n = 0, w;
  while (s[n]) n++;
  if (g_log != INVALID_HANDLE_VALUE) { WriteFile(g_log, s, n, &w, 0); FlushFileBuffers(g_log); }
  OutputDebugStringA(s);
}

static char *put_u(char *p, u32 v, int base, int width) {
  char tmp[12]; int n = 0;
  do { tmp[n++] = "0123456789abcdef"[v % base]; v /= base; } while (v);
  while (n < width) tmp[n++] = '0';
  while (n) *p++ = tmp[--n];
  return p;
}

void log_fmt(const char *fmt, ...) {
  char buf[512], *p = buf, *end = buf + sizeof buf - 16;
  va_list ap; va_start(ap, fmt);
  for (; *fmt && p < end; fmt++) {
    if (*fmt != '%') { *p++ = *fmt; continue; }
    switch (*++fmt) {
      case 's': { const char *s = va_arg(ap, const char *); while (*s && p < end) *p++ = *s++; break; }
      case 'd': { int v = va_arg(ap, int); if (v < 0) { *p++ = '-'; v = -v; } p = put_u(p, (u32)v, 10, 1); break; }
      case 'u': p = put_u(p, va_arg(ap, u32), 10, 1); break;
      case 'x': p = put_u(p, va_arg(ap, u32), 16, 8); break;
      default: *p++ = *fmt;
    }
  }
  va_end(ap); *p = 0; log_str(buf);
}

void log_hex(const char *label, u32 v) { log_fmt("%s %x\n", label, v); }

static u32 g_rng = 0x12345678;
u32 rng_next(void) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 17; g_rng ^= g_rng << 5; return g_rng; }
/* a random dword that cannot be mistaken for a pointer into the DLL (where
   the tests' side structs live): the side-copy relocation would move it */
u32 rng_scrub(u32 v) { u32 base = (u32)&g_rng & 0xfc000000u; return v - base < 0x04000000u ? v ^ 0x80000000u : v; }
void rng_fill(void *p, u32 n) {
  u8 *b = (u8 *)p;
  for (u32 i = 0; i < n; i++) b[i] = (u8)rng_next();
  for (u32 i = 0; i + 4 <= n; i += 4) *(u32 *)(b + i) = rng_scrub(*(u32 *)(b + i));
}

static int env_set(const char *name) {
  char b[8]; return GetEnvironmentVariableA(name, b, sizeof b) > 0 && b[0] != '0';
}

int port_env(const char *name) { return env_set(name); }

/* WC3PORT_SKIP=a,b,...: leave out hooks whose name starts with any entry. */
static char g_skip[512];
static int skipped(const char *name) {
  const char *p = g_skip;
  while (*p) {
    const char *q = name;
    while (*p && *p != ',' && *p == *q) { p++; q++; }
    if (!*p || *p == ',') return 1;
    while (*p && *p != ',') p++;
    if (*p == ',') p++;
  }
  return 0;
}

/* Write "JMP rel32" over the first 5 bytes of the original function. */
static struct { u32 addr; u8 bytes[5]; } g_saved[4096];   /* original first bytes of each patched function */
static int g_nsaved;
/* Tests running after install: put a table's original code back (on = 0)
   or re-patch it (on = 1). */
void port_set_hooks(const Hook *t, int on) {
  for (; t->addr; t++)
    for (int k = 0; k < g_nsaved; k++)
      if (g_saved[k].addr == t->addr) {
        u8 tmp[5];
        if (on) { tmp[0] = 0xE9; *(s32 *)(tmp + 1) = (s32)((u32)t->fn - (t->addr + 5)); }
        else for (int i = 0; i < 5; i++) tmp[i] = g_saved[k].bytes[i];
        u8 *p = (u8 *)t->addr; DWORD old;
        VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
        for (int i = 0; i < 5; i++) p[i] = tmp[i];
        VirtualProtect(p, 5, old, &old);
        FlushInstructionCache(GetCurrentProcess(), p, 5);
      }
}
static int install(const Hook *h) {
  if (skipped(h->name)) { log_fmt("skip %s\n", h->name); return 0; }
  u8 *p = (u8 *)h->addr; DWORD old;
  if (h->addr >= 0x004b5000 && h->addr < 0x004b6000) {       /* import slot: replace the pointer */
    if (!VirtualProtect(p, 4, PAGE_READWRITE, &old)) return 0;
    *(void **)p = h->fn;
    VirtualProtect(p, 4, old, &old);
    return 1;
  }
  if (!VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old)) { log_fmt("hook %s %x: VirtualProtect failed\n", h->name, h->addr); return 0; }
  if (g_nsaved < 4096) { g_saved[g_nsaved].addr = h->addr; for (int i = 0; i < 5; i++) g_saved[g_nsaved].bytes[i] = p[i]; g_nsaved++; }
  else log_fmt("hook %s %x: no room to save its bytes\n", h->name, h->addr);
  s32 rel = (s32)((u32)h->fn - (h->addr + 5));
  p[0] = 0xE9; *(s32 *)(p + 1) = rel;
  VirtualProtect(p, 5, old, &old);
  FlushInstructionCache(GetCurrentProcess(), p, 5);
  return 1;
}

/* Tests: point an original function at fn (saving its first 5 bytes in
   save), or put the saved bytes back when fn is 0. */
void port_redirect(u32 addr, void *fn, u8 *save) {
  u8 *p = (u8 *)addr; DWORD old;
  VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
  if (fn) { for (int i = 0; i < 5; i++) save[i] = p[i]; p[0] = 0xE9; *(s32 *)(p + 1) = (s32)((u32)fn - (addr + 5)); }
  else for (int i = 0; i < 5; i++) p[i] = save[i];
  VirtualProtect(p, 5, old, &old);
  FlushInstructionCache(GetCurrentProcess(), p, 5);
}

/* Late tests: swap every installed hook's first 5 bytes with the saved
   original bytes (call again to swap back), so one side of a test can run
   the whole original game code. */
void port_hooks_swap(void) {
  for (int k = 0; k < g_nsaved; k++) {
    u8 *p = (u8 *)g_saved[k].addr; DWORD old;
    VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &old);
    for (int i = 0; i < 5; i++) { u8 t = p[i]; p[i] = g_saved[k].bytes[i]; g_saved[k].bytes[i] = t; }
    VirtualProtect(p, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), p, 5);
  }
}

/* app_hooks (compatibility fixes) go in at DLL load. The port tables go in
   from App_MakeRasterCodeWritable (port_install_deferred), which App_Main
   calls after the C runtime is up and before Game_Init opens any archive, so
   the self-tests there can call original code safely. */
static const Hook *const early_tables[] = { app_hooks, app_error_hooks, 0 };
#include "hooklist.h"
static const Test *const test_tables[] = { math_tests, file_tests, mem_tests, xan_tests, sig_tests, sigmovie_tests, xanlib_tests, gfx2d_tests, raster_tests, polydraw_tests, appr_tests, render_tests, face_tests, light_tests, list_tests, hit_tests, frame_tests, sky_tests, trig_tests, vecmat_tests, camera_tests, apprinst_tests, laser_tests, facemat_tests, terrain_tests, asteroid_tests, rmisc_tests, objcore_tests, typereg_tests, collide_tests, world_tests, clipset_tests, dynamics_tests, weapons_tests, parts_tests, missile_tests, turret_tests, capweap_tests, shields_tests, damage_tests, ship_tests, maneuver_tests, fighter_tests, capital_tests, aimissile_tests, playerctl_tests, flight_tests, comms_tests, radioset_tests, pilot_tests, objtypes_tests, camviews_tests, camman_tests, autocam_tests, cockpit_tests, instrument_tests, cptext_tests, radar_tests, ctarget_tests, ckeys_tests, hudmsg_tests, navroute_tests, movietext_tests, navmap_tests, navitems_tests, missionvm_tests, mparts_tests, mflow_tests, starfield_tests, animscreen_tests, sndctl_tests, sndbank_tests, mapblock_tests, dsound_tests, musicbank_tests, debugstats_tests, flyentry_tests, inputpoll_tests, kbmouse_tests, gameflow_tests, savegame_tests, gamedata_tests, gumpcore_tests, gumpbase_tests, gumpimg_tests, pointer_tests, gumpload_tests, gumpctl_tests, gumplist_tests, gumpchoice_tests, gumphint_tests, gumpopt_tests, gumpbrief_tests, gumpcall_tests, gumpdebug_tests, gumploadout_tests, flightopt_tests, startup_tests, video_tests, ddmode_tests, globload_tests, winproc_tests, heap_tests, pakfile_tests, room_tests, statics_tests, facehit_tests, replay_tests, statinit_tests, app_tests, inner_tests, 0 };
/* tests that need the game initialised (its memory pool): run at the first gameflow movie */
static const Test *const late_test_tables[] = { palette_tests, polyface_tests, render_late_tests, face_late_tests, loader_late_tests, asteroid_late_tests, typereg_late_tests, 0 };
static int g_nohook;
void port_probe_install(void);

static void run_tests(const Test *const *tables, const char *done) {
  int bad = 0;
  char only[64] = {0};                /* WC3PORT_ONLY: run tests whose name starts with this */
  GetEnvironmentVariableA("WC3PORT_ONLY", only, sizeof only - 1);
  for (int t = 0; tables[t]; t++)
    for (const Test *x = tables[t]; x->name; x++) {
      int k = 0;
      while (only[k] && only[k] == x->name[k]) k++;
      if (only[k]) continue;
      log_fmt("start %s\n", x->name);   /* a crash shows which test */
      if (!env_set("WC3PORT_SEQRNG")) {   /* each test's inputs from its name: independent of the tests before it (SEQRNG=1: one sequence through all tests, as before) */
        u32 h = 2166136261u;
        for (const char *c = x->name; *c; c++) h = (h ^ (u8)*c) * 16777619u;
        g_rng = h ? h : 1;
      }
      int m = x->run(); bad += m;
      log_fmt("test %s: %s (%d mismatches)\n", x->name, m ? "FAIL" : "ok", m);
    }
  log_fmt("%s, %d mismatches\n", done, bad);
}
void port_run_late_tests(void) {      /* from the first gameflow movie */
  if (env_set("WC3PORT_VERIFY")) run_tests(late_test_tables, "late tests done");
}

void port_install_deferred(void) {
  static int done;
  if (done) return;
  done = 1;
  if (env_set("WC3PORT_VERIFY")) {
    run_tests(test_tables, "tests done");
  }
  if (g_nohook) return;
  /* WC3PORT_TABLES=a-b,c,...: only those hook tables (by their place in
     hook_tables), for bisecting */
  char rng[128];
  rng[0] = 0;
  int some = GetEnvironmentVariableA("WC3PORT_TABLES", rng, sizeof rng - 1) != 0;
  int n = 0;
  for (int t = 0; hook_tables[t]; t++) {
    int on = !some;
    for (const char *p = rng; some && *p && !on;) {
      int lo = 0, hi;
      while (*p >= '0' && *p <= '9') lo = lo * 10 + *p++ - '0';
      hi = lo;
      if (*p == '-') { p++; hi = 0; while (*p >= '0' && *p <= '9') hi = hi * 10 + *p++ - '0'; }
      if (t >= lo && t <= hi) on = 1;
      while (*p && *p != ',') p++;
      if (*p == ',') p++;
    }
    if (on)
      for (const Hook *h = hook_tables[t]; h->addr; h++) n += install(h);
  }
  log_fmt("installed %d port hooks%s\n", n, some ? " (some tables only)" : "");
  if (env_set("WC3PORT_PROBE")) port_probe_install();
}

static void start(void) {
  char logname[64];
  const char *dn = "wc3port.log";
  for (int i = 0; (logname[i] = dn[i]); i++) {}
  GetEnvironmentVariableA("WC3PORT_LOG", logname, sizeof logname - 1);
  g_log = CreateFileA(logname, GENERIC_WRITE, FILE_SHARE_READ, 0, CREATE_ALWAYS, 0, 0);
  log_str("wc3port: attached\n");
  if (*(u32 *)0x400000 != 0x00905a4d) log_str("wc3port: warning, exe not at 0x400000\n");
  g_nohook = env_set("WC3PORT_NOHOOK");
  GetEnvironmentVariableA("WC3PORT_SKIP", g_skip, sizeof g_skip - 1);
  int n = 0;
  for (int t = 0; early_tables[t]; t++)
    for (const Hook *h = early_tables[t]; h->addr; h++) n += install(h);
  if (env_set("WC3PORT_TRACE"))
    for (const Hook *h = debug_hooks; h->addr; h++) n += install(h);
  log_fmt("installed %d early hooks%s\n", n, g_nohook ? " (port hooks disabled)" : "");
}

BOOL WINAPI DllMain(HANDLE inst, DWORD reason, void *reserved) {
  if (reason == 1) { start(); log_fmt("wc3port: dll at %x (build/WC3EN.map is for 10000000)\n", (u32)inst); }
  return 1;
}

/* --- DirectDrawCreate forwarder (the exe imports it from WC3EN.dll). */
typedef HRESULT (WINAPI *DDCreateFn)(void *guid, void **dd, void *outer);
HRESULT WINAPI DirectDrawCreate(void *guid, void **dd, void *outer) {
  static DDCreateFn real;
  if (!real) {
    char path[300]; unsigned n = GetSystemDirectoryA(path, 260);
    const char *s = "\\ddraw.dll"; while (*s) path[n++] = *s++; path[n] = 0;
    HMODULE m = LoadLibraryA(path);
    real = m ? (DDCreateFn)GetProcAddress(m, "DirectDrawCreate") : 0;
    log_fmt("DirectDrawCreate: system ddraw %s\n", real ? "loaded" : "MISSING");
    if (!real) return (HRESULT)0x80004005;
  }
  return real(guid, dd, outer);
}
